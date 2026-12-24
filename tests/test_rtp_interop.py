"""NEXUSWAVE-NODE-IP-MPX - end to end over the loopback: packets and a description built here, apart from the code of the node,
with packets lost, swapped and repeated, into the chain runner (tools/mpx_chain.cpp).

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The program is the one ctest builds in build/tests; without it (before a build, or on Windows) the test is skipped.
"""
import math
import re
import socket
import struct
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = ROOT / "build" / "tests" / "mpx_chain"

FRAMES = 48  # 1 ms at 48 kHz, the packet time of AES67
CHANNELS = 8
PACKETS = 2000


def datagram(number: int) -> bytes:
    """L24, eight channels: 1 kHz at half scale in the first, at a quarter in the second, loud noise in the other six."""
    data = bytearray(struct.pack("!BBHII", 0x80, 98, (65000 + number) & 0xFFFF, (number * FRAMES + 123456) & 0xFFFFFFFF, 77))
    for index in range(number * FRAMES, (number + 1) * FRAMES):
        wave = math.sin(2 * math.pi * 1000 * index / 48000)
        levels = [0.5 * wave, 0.25 * wave] + [0.9 if index % 2 else -0.9] * (CHANNELS - 2)
        for level in levels:
            data += struct.pack("!i", round(level * 8388607))[1:]
    return bytes(data)


def description(port: int) -> str:
    return "\r\n".join([
        "v=0", "o=- 1 1 IN IP4 127.0.0.1", "s=Loopback test", "c=IN IP4 127.0.0.1", "t=0 0",
        f"m=audio {port} RTP/AVP 98", f"a=rtpmap:98 L24/48000/{CHANNELS}", "a=ptime:1",
        "a=ts-refclk:local", "a=mediaclk:sender", ""])


@unittest.skipUnless(PROGRAM.is_file(), "mpx_chain is not built")
class RtpInteropTest(unittest.TestCase):
    def test_a_stream_with_loss_reordering_and_duplicates(self):
        lost = set(range(100, 1800, 97))
        swapped = set(range(150, 1800, 89)) - {n + d for n in lost for d in (-1, 0, 1)}
        repeated = set(range(175, 1800, 83)) - {n + d for n in lost | swapped for d in (-1, 0, 1)}
        order = []
        number = 0
        while number < PACKETS:
            if number in swapped:
                order += [number + 1, number]
                number += 2
                continue
            if number not in lost:
                order += [number] * (2 if number in repeated else 1)
            number += 1
        packets = {n: datagram(n) for n in set(order)}
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        with tempfile.TemporaryDirectory() as folder:
            sdp = Path(folder) / "stream.sdp"
            sdp.write_text(description(port), encoding="ascii", newline="")
            settings = (ROOT / "config" / "audio_input.conf").read_text(encoding="utf-8")
            settings = settings.replace("reorder_wait_ms = 0", "reorder_wait_ms = 30")
            conf = Path(folder) / "audio_input.conf"
            conf.write_text(settings, encoding="utf-8")
            command = [str(PROGRAM), "--rtp-config", str(conf), "--sdp", str(sdp), "--set", "input=rtp",
                       "--set", "processor=off", "--set", "seconds=6", "--set", "report_s=1"]
            chain = subprocess.Popen(command, cwd=ROOT, stderr=subprocess.PIPE, text=True)
            try:
                lines = []
                while not lines or "SIMULATED chain" not in lines[-1]:
                    lines.append(chain.stderr.readline())
                    self.assertTrue(lines[-1], "".join(lines))
                with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sender:
                    start = time.monotonic()
                    for at, n in enumerate(order):
                        time.sleep(max(0.0, start + at * 0.001 - time.monotonic()))
                        sender.sendto(packets[n], ("127.0.0.1", port))
                rest = chain.communicate(timeout=60)[1]
            finally:
                chain.kill()
                chain.wait()
        said = "".join(lines) + rest
        self.assertEqual(chain.returncode, 0, said)
        self.assertIn("not followed (ptp = off)", said)
        last = re.findall(r"rtp_packets=(\d+) rtp_lost=(\d+) rtp_reordered=(\d+) rtp_duplicates=(\d+)", said)[-1]
        self.assertEqual(tuple(map(int, last)), (PACKETS - len(lost), len(lost), len(swapped), len(repeated)), said)
        levels = [(float(a), float(b)) for a, b in re.findall(r"input=L (-?[\d.]+) R (-?[\d.]+) dBFS", said)]
        self.assertTrue(any(abs(left + 6.0) < 0.5 and abs(right + 12.0) < 0.5 for left, right in levels), said)


if __name__ == "__main__":
    unittest.main()
