"""NEXUSWAVE-NODE-IP-MPX - the copy of the firmware base has not been edited by hand.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import hashlib
import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class LockTest(unittest.TestCase):
    def test_files_match_the_lock(self):
        lock = json.loads((ROOT / "firmware_base.lock").read_text(encoding="utf-8"))
        for name, digest in lock["files"].items():
            data = (ROOT / name).read_bytes().replace(b"\r\n", b"\n")
            self.assertEqual(hashlib.sha256(data).hexdigest(), digest, name)


if __name__ == "__main__":
    unittest.main()
