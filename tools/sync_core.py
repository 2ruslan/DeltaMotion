# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Check the ESPHome copies by default. Use --sync to refresh from src."""
import argparse
from pathlib import Path
import shutil

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--sync", action="store_true")
args = parser.parse_args()
for name in ("deltamotion_ab.c", "deltamotion_ab.h"):
    src = root/"src"/name
    dst = root/"components"/"deltamotion"/name
    if args.sync:
        shutil.copyfile(src, dst)
    if not dst.is_file() or dst.read_bytes() != src.read_bytes():
        raise SystemExit(f"{dst} differs from src. Run python tools/sync_core.py --sync")
print("ESPHome sources match src")
