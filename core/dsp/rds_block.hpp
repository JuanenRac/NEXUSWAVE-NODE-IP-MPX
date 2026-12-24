// NEXUSWAVE-AUDIO-DSP - checkword of an RDS block (10-bit cyclic code with offset word).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave::dsp {

// Offset words added to the checkword of each block (10 bits); C' replaces C in the groups of version B.
enum class RdsOffset : std::uint16_t { kA = 0x0FC, kB = 0x198, kC = 0x168, kCPrime = 0x350, kD = 0x1B4 };

constexpr std::uint16_t kRdsOffsetA = 0x0FC;
constexpr std::uint16_t kRdsOffsetB = 0x198;
constexpr std::uint16_t kRdsOffsetC = 0x168;
constexpr std::uint16_t kRdsOffsetCPrime = 0x350;
constexpr std::uint16_t kRdsOffsetD = 0x1B4;

constexpr std::uint32_t kRdsGenerator = 0x5B9;  // x^10 + x^8 + x^7 + x^5 + x^4 + x^3 + 1

// Remainder of the polynomial given by the low `bits` bits of `word`, divided by the generator.
inline std::uint16_t rds_remainder(std::uint32_t word, int bits) {
    std::uint32_t value = word;
    for (int bit = bits - 1; bit >= 10; --bit) {
        if ((value >> bit) & 1U) {
            value ^= kRdsGenerator << (bit - 10);
        }
    }
    return static_cast<std::uint16_t>(value & 0x3FFU);
}

// Remainder of information * x^10 divided by the generator, added to the offset word.
inline std::uint16_t rds_checkword(std::uint16_t information, std::uint16_t offset) {
    return static_cast<std::uint16_t>((rds_remainder(static_cast<std::uint32_t>(information) << 10, 26) ^ offset) & 0x3FF);
}

// A 26-bit block: 16 information bits followed by the 10-bit checkword with its offset.
inline std::uint32_t rds_encode_block(std::uint16_t info, RdsOffset offset) {
    return (static_cast<std::uint32_t>(info) << 10) | rds_checkword(info, static_cast<std::uint16_t>(offset));
}

// A received block is valid for a position when its syndrome equals the offset word of that position.
inline bool rds_block_valid(std::uint32_t block, RdsOffset offset) {
    return rds_remainder(block & 0x3FFFFFFU, 26) == static_cast<std::uint16_t>(offset);
}

}  // namespace nexuswave::dsp
