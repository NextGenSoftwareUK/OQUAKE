"""Build The Last Conduit from original geometry and indexed texture patterns."""
import argparse
from pathlib import Path
import re
import struct
import subprocess

from make_relay import room


def pixel(tile, x, y):
    rim = min(x, y, 63-x, 63-y)
    if tile == "trigger":
        return 12
    if tile == "ow_plate":
        if rim < 2:
            return 1
        if rim == 2:
            return 10
        if min(abs(x-7), abs(x-56)) < 2 and min(abs(y-7), abs(y-56)) < 2:
            return 12
        return 4 + (x*7+y*11+x*y) % 3
    if tile == "ow_band":
        if rim < 5:
            return 108 if (x+y) % 16 < 8 else 2
        return 19 + ((x//8 + y//8) % 2)
    # Bright core in a diamond frame. Use fullbright indices only for highlights.
    distance = abs(x-32)+abs(y-32)
    if distance < 10 or 20 <= distance <= 22:
        return 228
    return 192 + max(1, 14-distance//2)


def textures():
    body = bytearray()
    directory = bytearray()
    tiles = ("ow_plate", "ow_band", "ow_core", "trigger")
    for tile in tiles:
        name = tile.encode("ascii")
        data = bytearray(struct.pack("<16s6I", name, 64, 64, 40, 4136, 5160, 5416))
        for scale in (1, 2, 4, 8):
            data.extend(pixel(tile, x+scale//2, y+scale//2)
                        for y in range(0, 64, scale) for x in range(0, 64, scale))
        directory.extend(struct.pack("<III4B16s", 12+len(body), len(data), len(data),
                                     68, 0, 0, 0, name))
        body.extend(data)
    return struct.pack("<4sII", b"WAD2", len(tiles), 12+len(body)) + body + directory


def verify(path, destination):
    data = path.read_bytes()
    if struct.unpack_from("<i", data)[0] != 29:
        raise ValueError("Expected a classic BSP29 map")
    def lump(index):
        offset, size = struct.unpack_from("<ii", data, 4+index*8)
        if offset < 124 or size <= 0 or offset+size > len(data):
            raise ValueError(f"Missing or invalid BSP lump {index}")
        return data[offset:offset+size]
    entities = lump(0).decode("ascii")
    models = lump(14)
    if len(models) != 5*64:
        raise ValueError("Missing trigger brush models")
    objects = [dict(re.findall(r'"([^"]+)" "([^"]*)"', body))
               for body in re.findall(r"\{([^{}]*)\}", entities)]
    zones = []
    for name, point in (("ow_relay_cell", (64, 0, 32)),
                        ("ow_relay_socket", (320, -240, 24)),
                        ("ow_relay_exit", (470, 0, 24))):
        matches = [e for e in objects if e.get("targetname") == name]
        if len(matches) != 1 or not re.fullmatch(r"\*[1-4]", matches[0].get("model", "")):
            raise ValueError(f"Missing or duplicate brush trigger {name}")
        obj = matches[0]
        if name == "ow_relay_exit":
            if obj.get("map") != destination or obj["classname"] != "trigger_changelevel":
                raise ValueError("Invalid exit")
        elif obj["classname"] != "trigger_multiple":
            raise ValueError(f"Invalid trigger {name}")
        bounds = struct.unpack_from("<6f", models, int(obj["model"][1:])*64)
        zones.append(bounds)
        if not all(bounds[i] < coord < bounds[i+3] for i, coord in enumerate(point)):
            raise ValueError(f"Displaced trigger {name}")
    lump(4)  # visibility
    lump(8)  # light
    tiles = lump(2)
    count, = struct.unpack_from("<i", tiles)
    if count < 3 or any(offset < 0 for offset in struct.unpack_from(f"<{count}i", tiles, 4)):
        raise ValueError("Missing embedded texture")

    return zones


def build(tools, output, destination):
    if not re.fullmatch(r"[A-Za-z0-9_]{1,15}", destination) or destination.lower() == "ow_relay":
        raise ValueError("Supply a different installed next map name without extension")
    output.mkdir(parents=True, exist_ok=False)
    (output/"relay.wad").write_bytes(textures())
    (output/"ow_relay.map").write_text(room("relay.wad", "ow_plate", "ow_band", "ow_core",
                                            "trigger", destination), encoding="ascii")
    for tool, source in (("qbsp", "ow_relay.map"), ("vis", "ow_relay.bsp"), ("light", "ow_relay.bsp")):
        subprocess.run([str(tools.resolve()/tool), source], cwd=output, check=True)
        if (output/"ow_relay.pts").exists() or (output/"ow_relay.lin").exists():
            raise ValueError("Room leaked")
    return verify(output/"ow_relay.bsp", destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tools", type=Path, help="ericw-tools bin directory")
    parser.add_argument("output", type=Path, help="new output directory")
    parser.add_argument("destination", help="installed next map name")
    build(**vars(parser.parse_args()))
