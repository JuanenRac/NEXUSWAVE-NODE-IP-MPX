// NEXUSWAVE-AUDIO-DSP - RDS groups: the block layout, group 0A and a programme service name sequencer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Host simulation only: the bit stream has not been checked against a real receiver.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "rds_block.hpp"
#include "rds_profile.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kRdsBitsPerGroup = 104;
// The bits of a group in transmission order, one bit per element.
using RdsBits = std::array<std::uint8_t, kRdsBitsPerGroup>;

struct RdsStation {
    std::uint16_t pi = 0;       // programme identification
    std::string ps = "        ";  // programme service name (exactly eight characters)
    std::uint8_t pty = 0;       // programme type, 0..31
    bool tp = false;            // traffic programme
    bool ta = false;            // traffic announcement in progress
    bool music = true;          // music/speech switch
    bool stereo = true;         // the MPX signal is stereo: sets the stereo bit of the decoder identification
    std::optional<std::uint8_t> di;  // decoder identification, four bits; when set by the operator it is used as given
};

// Decoder identification actually sent. The four bits are d3 dynamic programme type, d2 compressed, d1 artificial
// head and d0 stereo; segment s carries bit d(3 - s), so the stereo bit travels with segment 3. Unless the operator
// fixes the value, it is derived from the signal: stereo gives 0001, mono gives 0000. A fixed value always wins.
inline std::uint8_t rds_decoder_identification(const RdsStation& station) {
    if (station.di.has_value()) {
        return static_cast<std::uint8_t>(*station.di & 0x0FU);
    }
    return station.stereo ? 0x01U : 0x00U;
}

struct RdsGroup {
    std::array<std::uint16_t, 4> info{};
    std::array<std::uint32_t, 4> blocks{};
    int segment = 0;
};

// Block C of group 0A when there is no alternative frequency: the code "no AF follows" and the filler.
constexpr std::uint16_t kRdsNoAf = 0xE0CD;

// Adds the checkwords to four information words. Version B groups use offset C' for their third block.
inline RdsGroup rds_make_group(const std::array<std::uint16_t, 4>& info, int segment = 0) {
    RdsGroup group;
    group.info = info;
    group.segment = segment;
    const bool version_b = ((info[1] >> 11) & 1U) != 0;
    const RdsOffset offsets[4] = {RdsOffset::kA, RdsOffset::kB, version_b ? RdsOffset::kCPrime : RdsOffset::kC,
                                  RdsOffset::kD};
    for (int i = 0; i < 4; ++i) {
        group.blocks[i] = rds_encode_block(group.info[i], offsets[i]);
    }
    return group;
}

// Block B: group type, version, TP, programme type and the five bits of the group.
inline std::uint16_t rds_block_b(unsigned type, bool version_b, bool tp, unsigned pty, unsigned low) {
    return static_cast<std::uint16_t>(((type & 0x0FU) << 12) | ((version_b ? 1U : 0U) << 11) | ((tp ? 1U : 0U) << 10) |
                                      ((pty & 0x1FU) << 5) | (low & 0x1FU));
}

// Group 0A with two characters of the name per group and a pair of alternative frequency codes in block C.
// Segment s carries decoder identification bit (3 - s).
inline RdsGroup rds_group_0a(const RdsStation& station, int segment, std::uint16_t af_pair = kRdsNoAf) {
    const std::string name = programme_service(station.ps);
    const int s = segment & 3;
    const unsigned di_bit = (static_cast<unsigned>(rds_decoder_identification(station)) >> (3 - s)) & 1U;
    const std::uint16_t b = static_cast<std::uint16_t>(((station.tp ? 1U : 0U) << 10) | ((station.pty & 0x1FU) << 5) |
                                                      ((station.ta ? 1U : 0U) << 4) | ((station.music ? 1U : 0U) << 3) |
                                                      (di_bit << 2) | static_cast<unsigned>(s));
    const std::uint16_t d = static_cast<std::uint16_t>((static_cast<unsigned char>(name[2 * s]) << 8) |
                                                      static_cast<unsigned char>(name[2 * s + 1]));
    return rds_make_group({station.pi, b, af_pair, d}, s);
}

// The 104 bits of a group, most significant bit first.
inline RdsBits rds_group_bits(const RdsGroup& group) {
    RdsBits bits{};
    std::size_t index = 0;
    for (const std::uint32_t block : group.blocks) {
        for (int bit = 25; bit >= 0; --bit) {
            bits[index++] = static_cast<std::uint8_t>((block >> bit) & 1U);
        }
    }
    return bits;
}

// Sends group 0A cycling through the four segments of the name. The name is taken as a whole at the start of
// each cycle, so a change of name never mixes two names in one cycle.
class PsSequencer {
public:
    explicit PsSequencer(const RdsStation& station) : station_(station), cycle_station_(station) {}

    void set_station(const RdsStation& station) { station_ = station; }

    RdsGroup next() {
        if (segment_ == 0) {
            cycle_station_ = station_;
        }
        const RdsGroup group = rds_group_0a(cycle_station_, segment_);
        segment_ = (segment_ + 1) & 3;
        return group;
    }

    int next_segment() const { return segment_; }

private:
    RdsStation station_;
    RdsStation cycle_station_;
    int segment_ = 0;
};

}  // namespace nexuswave::dsp
