"""NEXUSWAVE-NODE-IP-MPX - the copy of the DSP library has not been edited by hand.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import hashlib
import json
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class AudioDspLockTest(unittest.TestCase):
    def setUp(self):
        self.lock = json.loads((ROOT / "audio_dsp.lock").read_text(encoding="utf-8"))

    def test_lock_names_its_source_and_version(self):
        self.assertEqual(self.lock["source"], "NEXUSWAVE-AUDIO-DSP")
        self.assertRegex(self.lock["version"], r"^\d+\.\d+\.\d+$")
        self.assertTrue(self.lock["files"])

    def test_copy_matches_the_lock(self):
        copied = {path.name for path in (ROOT / "core" / "dsp").glob("*.hpp")}
        self.assertEqual(copied, set(self.lock["files"]))
        for name, digest in self.lock["files"].items():
            data = (ROOT / "core" / "dsp" / name).read_bytes().replace(b"\r\n", b"\n")
            self.assertEqual(hashlib.sha256(data).hexdigest(), digest, name)

    def test_refresh_script_agrees(self):
        done = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "sync_audio_dsp.py"), "--verify"],
                              capture_output=True, text=True, check=False)
        self.assertEqual(done.returncode, 0, done.stderr)


if __name__ == "__main__":
    unittest.main()
