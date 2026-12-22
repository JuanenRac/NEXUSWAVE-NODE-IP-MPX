// NEXUSWAVE-NODE-IP-MPX - synthetic RTP packets: 10 ms of a 1 kHz tone, L24 stereo at 48 kHz.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

inline std::vector<std::uint8_t> tone_packet(std::uint32_t number) {
    constexpr std::uint32_t kFrames = 480;
    const std::uint32_t timestamp = number * kFrames;
    std::vector<std::uint8_t> packet = {0x80,
                                        96,
                                        static_cast<std::uint8_t>(number >> 8),
                                        static_cast<std::uint8_t>(number),
                                        static_cast<std::uint8_t>(timestamp >> 24),
                                        static_cast<std::uint8_t>(timestamp >> 16),
                                        static_cast<std::uint8_t>(timestamp >> 8),
                                        static_cast<std::uint8_t>(timestamp),
                                        1,
                                        2,
                                        3,
                                        4};
    for (std::uint32_t i = 0; i < kFrames; ++i) {
        const double value = 0.5 * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * (timestamp + i) / 48000.0);
        const std::int32_t sample = static_cast<std::int32_t>(std::lround(value * 8388607.0));
        for (int channel = 0; channel < 2; ++channel) {
            packet.push_back(static_cast<std::uint8_t>(sample >> 16));
            packet.push_back(static_cast<std::uint8_t>(sample >> 8));
            packet.push_back(static_cast<std::uint8_t>(sample));
        }
    }
    return packet;
}
