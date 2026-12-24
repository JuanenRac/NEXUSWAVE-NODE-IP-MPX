#!/usr/bin/env python3
"""NEXUSWAVE-NODE-IP-MPX - sends a test tone as RTP (L24 stereo, 48 kHz), to try the network input of the chain.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

    python3 tools/send_rtp.py [HOST] [PORT] [SECONDS]      defaults: 127.0.0.1 5004 30
"""
from __future__ import annotations

import math
import socket
import struct
import sys
import time

RATE = 48000
FRAMES = 480  # 10 ms


def packet(number: int) -> bytes:
    """One RTP packet of a 1 kHz tone, payload type 96."""
    stamp = number * FRAMES
    data = bytearray(struct.pack(">BBHII", 0x80, 96, number & 0xFFFF, stamp & 0xFFFFFFFF, 0x4E585747))
    for index in range(stamp, stamp + FRAMES):
        sample = int(round(0.5 * math.sin(2 * math.pi * 1000 * index / RATE) * 8388607))
        data += sample.to_bytes(3, "big", signed=True) * 2
    return bytes(data)


def main(arguments: list[str]) -> int:
    host = arguments[0] if arguments else "127.0.0.1"
    port = int(arguments[1]) if len(arguments) > 1 else 5004
    seconds = float(arguments[2]) if len(arguments) > 2 else 30.0
    start = time.monotonic()
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        for number in range(int(seconds * RATE / FRAMES)):
            sock.sendto(packet(number), (host, port))
            time.sleep(max(0.0, start + (number + 1) * FRAMES / RATE - time.monotonic()))
    print(f"sent {seconds:g} s of tone to {host}:{port}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
