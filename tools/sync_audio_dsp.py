#!/usr/bin/env python3
# =============================================================================
# NEXUSWAVE-NODE-IP-MPX - tools/sync_audio_dsp.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Keeps core/dsp/ equal to the core of NEXUSWAVE-AUDIO-DSP, which is the reference, and audio_dsp.lock equal to both.

    python tools/sync_audio_dsp.py            # refreshes the copy and the lock from NEXUSWAVE-AUDIO-DSP, next to this repository
    python tools/sync_audio_dsp.py --check    # exit 1 when the copy differs from NEXUSWAVE-AUDIO-DSP
    python tools/sync_audio_dsp.py --verify   # exit 1 when the copy was edited here (needs no NEXUSWAVE-AUDIO-DSP)

Edit the algorithms in NEXUSWAVE-AUDIO-DSP, never in the copy. audio_dsp.lock records the version of the library and the
digest of every copied file.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
COPY = ROOT / "core" / "dsp"
LOCK = ROOT / "audio_dsp.lock"
SOURCE = "NEXUSWAVE-AUDIO-DSP"


def headers(folder: Path) -> dict[str, str]:
    """file name -> text, with the line endings normalised."""
    if not folder.is_dir():
        return {}
    return {path.name: path.read_text(encoding="utf-8").replace("\r\n", "\n") for path in sorted(folder.glob("*.hpp"))}


def digests(files: dict[str, str]) -> dict[str, str]:
    return {name: hashlib.sha256(text.encode("utf-8")).hexdigest() for name, text in files.items()}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true")
    group.add_argument("--verify", action="store_true")
    parser.add_argument("--dsp", type=Path, default=ROOT.parent / SOURCE)
    options = parser.parse_args()

    current = headers(COPY)
    if options.verify:
        recorded = json.loads(LOCK.read_text(encoding="utf-8"))["files"]
        have = digests(current)
        differs = sorted(name for name in set(recorded) | set(have) if recorded.get(name) != have.get(name))
    else:
        wanted = headers(options.dsp / "core")
        if not wanted:
            print(f"AUDIO-DSP=FAIL no core headers in {options.dsp}", file=sys.stderr)
            return 1
        differs = sorted(name for name in set(wanted) | set(current) if wanted.get(name) != current.get(name))
        if not options.check:
            COPY.mkdir(parents=True, exist_ok=True)
            for name in differs:
                if name in wanted:
                    (COPY / name).write_text(wanted[name], encoding="utf-8", newline="\n")
                else:
                    (COPY / name).unlink()
            version = json.loads((options.dsp / "nexuswave.project.json").read_text(encoding="utf-8"))["version"]
            lock = {"source": SOURCE, "version": version, "files": digests(wanted)}
            LOCK.write_text(json.dumps(lock, indent=2) + "\n", encoding="utf-8", newline="\n")
            print(f"AUDIO-DSP=PASS refreshed={len(differs)} version={version}")
            return 0

    if differs:
        print(f"AUDIO-DSP=FAIL differs: {', '.join(differs)}", file=sys.stderr)
        return 1
    print(f"AUDIO-DSP=PASS files={len(current)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
