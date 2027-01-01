"""Generate the original ow_relay room. Supply textures from your own WAD."""
import argparse
import re
from pathlib import Path


def box(lo, hi, texture):
    assert all(a < b for a, b in zip(lo, hi))
    faces = []
    for axis in range(3):
        for high in (False, True):
            p = list(lo)
            if high:
                p[axis] = hi[axis]
            q, r = p.copy(), p.copy()
            q[(axis + 1) % 3] += 16
            r[(axis + 2) % 3] += 16
            # Classic plane normal uses (p-q) cross (r-q).
            points = (p, r, q) if high else (p, q, r)
            faces.append(" ".join("( %d %d %d )" % tuple(v) for v in points)
                         + f" {texture} 0 0 0 1 1")
    return "{\n" + "\n".join(faces) + "\n}"


def entity(kind, *brushes, **keys):
    fields = {"classname": kind, **keys}
    return "{\n" + "\n".join([f'"{k}" "{v}"' for k, v in fields.items()] + list(brushes)) + "\n}"


def room(wad, wall, trim, power, trigger, destination):
    shell = [
        box((-544, -352, -32), (544, 352, 0), wall),
        box((-544, -352, 256), (544, 352, 288), wall),
        box((-544, -352, 0), (-512, 352, 256), wall),
        box((512, -352, 0), (544, 352, 256), wall),
        box((-512, -352, 0), (512, -320, 256), wall),
        box((-512, 320, 0), (512, 352, 256), wall),
        box((-192, -192, 0), (192, 192, 8), trim),
        box((-24, -24, 8), (24, 24, 56), power),
        box((280, -320, 0), (360, -272, 72), power),
        box((436, -88, 152), (500, 88, 176), power),
    ]
    for y in (-1, 1):
        shell.append(box((436, y*76-12, 0), (500, y*76+12, 152), trim))
        shell.append(box((-72, y*112-12, 8), (72, y*112+12, 80), wall))
    parts = [entity("worldspawn", *shell, wad=wad, message="The Last Conduit"),
             entity("info_player_start", origin="-420 0 32", angle=0)]
    for x, y in [(-360, 0), (0, 0), (320, -192), (410, 96)]:
        parts.append(entity("light", origin=f"{x} {y} 192", light=320))
    parts.extend([
        entity("trigger_multiple", box((-192,-192,8),(192,192,248),trigger),
               targetname="ow_relay_cell"),
        entity("trigger_multiple", box((264,-272,0),(376,-216,144),trigger),
               targetname="ow_relay_socket"),
        entity("trigger_changelevel", box((448,-64,0),(500,64,152),trigger),
               targetname="ow_relay_exit", map=destination),
        # Ordinary game logic drives the hazard, independent of proof of survival.
        entity("trigger_multiple", box((-192,-192,8),(192,192,248),trigger),
               target="pulse", wait="1.5"),
    ])
    for x, y, angle in [(-144,-304,90), (144,304,270), (0,304,270)]:
        parts.append(entity("trap_spikeshooter", origin=f"{x} {y} 40",
                            angle=angle, targetname="pulse"))
    return "\n".join(parts) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("wad", "wall", "trim", "power", "trigger", "destination"):
        parser.add_argument(arg)
    args = parser.parse_args()
    for key, value in vars(args).items():
        pattern = r"[a-zA-Z0-9_.-]+[.]wad" if key == "wad" else r"[a-zA-Z0-9_+-]{1,15}"
        if not re.fullmatch(pattern, value):
            parser.error(f"Invalid {key}. Use a local WAD filename and simple texture and map names.")
    with Path("ow_relay.map").open("x", encoding="ascii") as out:
        out.write(room(**vars(args)))
