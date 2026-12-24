"""NEXUSWAVE-NODE-IP-MPX - the copy of the MPX analyser is the one recorded in monitor.lock.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class MonitorLockTest(unittest.TestCase):
    def test_the_copies_match_the_lock(self):
        done = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "sync_monitor.py"), "--check"],
                              capture_output=True, text=True, check=False)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)


if __name__ == "__main__":
    unittest.main()
