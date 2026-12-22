// NEXUSWAVE-AUDIO-DSP - checkword of an RDS block (10-bit cyclic code with offset word).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave::dsp {

constexpr std::uint16_t kRdsOffsetA = 0x0FC;
constexpr std::uint16_t kRdsOffsetB = 0x198;
constexpr std::uint16_t kRdsOffsetC = 0x168;
constexpr std::uint16_t kRdsOffsetD = 0x1B4;

// Remainder of information * x^10 divided by x^10 + x^8 + x^7 + x^5 + x^4 + x^3 + 1, added to the offset word.
inline std::uint16_t rds_checkword(std::uint16_t information, std::uint16_t offset) {
    std::uint32_t remainder = static_cast<std::uint32_t>(information) << 10;
    for (int bit = 25; bit >= 10; --bit) {
        if ((remainder & (1UL << bit)) != 0) {
            remainder ^= 0x5B9UL << (bit - 10);
        }
    }
    return static_cast<std::uint16_t>((remainder ^ offset) & 0x3FF);
}

}  // namespace nexuswave::dsp
