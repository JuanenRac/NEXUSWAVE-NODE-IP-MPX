#!/usr/bin/env python3
"""NEXUSWAVE-NODE-IP-MPX - keeps the MPX analyser equal to the one of NEXUSWAVE-NODE-MONITOR.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

    python3 tools/sync_monitor.py            # copies the files from NEXUSWAVE-NODE-MONITOR, next to this repository
    python3 tools/sync_monitor.py --check    # exit 1 when a copy differs from the recorded digest

The files are edited in NEXUSWAVE-NODE-MONITOR, never here: the only change made on copying is that the analyser loses
measurements_of(). monitor.lock records their digests.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOCK = ROOT / "monitor.lock"
FILES = ("mpx_analyzer.hpp", "rds_decoder.hpp")


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()


def analyser_only(text: str) -> str:
    """The analyser without measurements_of() and its include: the types behind it clash with the chain status of the node."""
    start = text.find("// The values of a report as readings")
    end = text.find("class MpxAnalyzer {")
    if start >= 0 and end > start:
        text = text[:start] + text[end:]
    return text.replace('#include "broadcast.hpp"\n', "")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--monitor", type=Path, default=ROOT.parent / "NEXUSWAVE-NODE-MONITOR")
    options = parser.parse_args()
    if options.check:
        recorded = json.loads(LOCK.read_text(encoding="utf-8"))["files"]
        bad = [name for name in FILES if recorded.get(name) != digest(ROOT / "core" / name)]
        print(f"MONITOR={'FAIL ' + ' '.join(bad) if bad else 'PASS'}")
        return 1 if bad else 0
    source = options.monitor / "core"
    for name in FILES:
        text = (source / name).read_text(encoding="utf-8").replace("\r\n", "\n")
        (ROOT / "core" / name).write_text(analyser_only(text), encoding="utf-8", newline="\n")
    version = json.loads((options.monitor / "nexuswave.project.json").read_text(encoding="utf-8"))["version"]
    lock = {"source": "NEXUSWAVE-NODE-MONITOR", "version": version,
            "files": {name: digest(ROOT / "core" / name) for name in FILES}}
    LOCK.write_text(json.dumps(lock, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"MONITOR=PASS copied={len(FILES)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
