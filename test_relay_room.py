"""Compile the room, then exercise the actual cell bounds against RoundInterop."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from build_relay import build

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("tools", type=Path)
parser.add_argument("native", type=Path, help="compiled test_relay executable")
parser.add_argument("worker", type=Path, help="RoundInterop assembly")
args = parser.parse_args()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    zones = build(args.tools, root/"maps", "test_exit")
    bounds = root/"bounds.bin"
    bounds.write_bytes(b"".join(struct.pack("<6f", *zone) for zone in zones))
    spool = root/"spool"
    spool.mkdir()
    env = dict(os.environ, OASIS_RIFT_MAP="ow_relay", OASIS_RANKED_ROUNDS=str(spool))
    with subprocess.Popen([str(args.native.resolve()), str(bounds)], env=env) as native:
        try:
            subprocess.run(["dotnet", str(args.worker.resolve()), str(spool), "--relay"],
                           check=True, timeout=60, env=env)
            if native.wait(timeout=15) != 0:
                raise RuntimeError("Relay host failed")
        finally:
            if native.poll() is None:
                native.kill()
    print("Compiled room and defence checks passed.")
