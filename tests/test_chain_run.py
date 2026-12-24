"""NEXUSWAVE-NODE-IP-MPX - the chain runner (tools/mpx_chain.cpp) on files and the loopback, and the reading of its monitor.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The program is the one ctest builds in build/tests; without it (before a build, or on Windows) those tests are skipped.
"""
import math
import struct
import subprocess
import sys
import tempfile
import time
import unittest
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = ROOT / "build" / "tests" / "mpx_chain"
sys.path.insert(0, str(ROOT / "deploy"))
import install_chain  # noqa: E402


def amplitude(samples, hz):
    real = sum(value * math.cos(2 * math.pi * hz * index / 192000) for index, value in enumerate(samples))
    imaginary = sum(value * math.sin(2 * math.pi * hz * index / 192000) for index, value in enumerate(samples))
    return 2 * math.hypot(real, imaginary) / len(samples)


class InstallerTest(unittest.TestCase):
    def test_a_good_reading_is_recognised(self):
        line = ('{"schema_version":"0.0.1","source":"mpx-monitor-sim","payload":{"metrics":'
                '{"deviation_khz":40.8,"pilot_percent":9.0,"rds_percent":2.6}}}')
        self.assertTrue(install_chain.readings_are_good(["noise", line]))
        self.assertFalse(install_chain.readings_are_good([line.replace("9.0", "0.0")]))
        self.assertFalse(install_chain.readings_are_good([line.replace("mpx-monitor-sim", "mpx-monitor")]))

    def test_nothing_is_switched_on_as_it_is_delivered(self):
        settings = (ROOT / "config" / "chain_run.conf").read_text(encoding="utf-8").splitlines()
        self.assertIn("output = off", settings)
        self.assertIn("device = off", settings)
        network = (ROOT / "config" / "audio_input.conf").read_text(encoding="utf-8").splitlines()
        self.assertIn("udp_listen = off", network)


@unittest.skipUnless(PROGRAM.is_file(), "mpx_chain is not built")
class ChainRunTest(unittest.TestCase):
    def run_chain(self, *settings, **options):
        command = [str(PROGRAM)]
        for setting in settings:
            command += ["--set", setting]
        return subprocess.run(command, cwd=ROOT, capture_output=True, timeout=120, check=False, **options)

    def test_a_wav_file_becomes_a_composite_with_a_pilot(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "in.wav"
            target = Path(folder) / "out.f32"
            with wave.open(str(source), "wb") as audio:
                audio.setnchannels(2)
                audio.setsampwidth(2)
                audio.setframerate(44100)
                frames = (int(12000 * math.sin(2 * math.pi * 1000 * n / 44100)) for n in range(22050))
                audio.writeframes(b"".join(struct.pack("<hh", value, value) for value in frames))
            done = self.run_chain("input=wav", f"file={source}", f"output={target}", "seconds=5")
            self.assertEqual(done.returncode, 0, done.stderr)
            self.assertIn(b"SIMULATED", done.stderr)
            data = target.read_bytes()
            samples = struct.unpack(f"<{len(data) // 4}f", data)
            # Half a second of audio, then the end of the file.
            self.assertAlmostEqual(len(samples) / 192000, 0.5, delta=0.02)
            middle = samples[38400:57600]
            self.assertAlmostEqual(amplitude(middle, 19000), 0.09, delta=0.003)
            self.assertGreater(amplitude(middle, 1000), 0.1)
            self.assertLessEqual(max(abs(value) for value in samples), 1.0)

    def test_without_an_output_nothing_is_written(self):
        done = self.run_chain("seconds=1")
        self.assertEqual((done.returncode, done.stdout), (0, b""), done.stderr)

    def test_what_is_not_accepted_is_refused(self):
        for settings in (["output=x.f32"], ["processor=loud"], ["unknown=1"], ["input=pcm", "file="], ["rds_pi=zz"],
                         ["device=hw:0;reboot", "seconds=1"]):
            self.assertEqual(self.run_chain(*settings).returncode, 2, settings)

    def test_rtp_on_the_loopback_reaches_the_chain(self):
        chain = subprocess.Popen([str(PROGRAM), "--set", "input=rtp", "--set", "seconds=3", "--set", "report_s=3"],
                                 cwd=ROOT, stderr=subprocess.PIPE, text=True)
        time.sleep(0.5)
        subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "send_rtp.py"), "127.0.0.1", "5004", "1.5"],
                       capture_output=True, timeout=60, check=True)
        _, messages = chain.communicate(timeout=60)
        self.assertEqual(chain.returncode, 0, messages)
        self.assertRegex(messages, r"rtp_packets=1[0-9]{2} rtp_lost=0")


if __name__ == "__main__":
    unittest.main()
