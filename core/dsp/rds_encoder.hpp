// NEXUSWAVE-AUDIO-DSP - RadioText (2A), clock time (4A), alternative frequencies and other networks (14A, 14B).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Field layout of IEC 62106 (EN 50067). Host simulation only: no receiver has decoded these groups.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "rds_config.hpp"
#include "rds_group.hpp"

namespace nexuswave::dsp {

// Code of a frequency in tenths of MHz: 87.6 MHz is 1 and 107.9 MHz is 204.
inline std::uint8_t rds_af_code(int frequency) { return static_cast<std::uint8_t>(frequency - 875); }

constexpr std::uint8_t kRdsAfFiller = 205;
constexpr std::uint8_t kRdsAfCountBase = 224;  // 224 + n says that n frequencies follow

inline std::uint16_t rds_pair(unsigned first, unsigned second) {
    return static_cast<std::uint16_t>(((first & 0xFFU) << 8) | (second & 0xFFU));
}

// A list sent with method A: the count with the first frequency, then two by two, with a filler if one is left over.
inline std::vector<std::uint16_t> rds_af_pairs(const std::vector<int>& list) {
    std::vector<std::uint8_t> codes;
    codes.push_back(static_cast<std::uint8_t>(kRdsAfCountBase + list.size()));
    for (const int frequency : list) codes.push_back(rds_af_code(frequency));
    if (codes.size() % 2 != 0) codes.push_back(kRdsAfFiller);
    std::vector<std::uint16_t> pairs;
    for (std::size_t i = 0; i < codes.size(); i += 2) pairs.push_back(rds_pair(codes[i], codes[i + 1]));
    return pairs;
}

// The characters of a RadioText as sent: a message shorter than 64 ends with a carriage return and is padded to a
// whole segment of four. An empty message gives no segment.
inline std::string rds_radiotext_data(const std::string& codes) {
    std::string data = codes.substr(0, kRdsTextLength);
    if (data.empty()) return data;
    if (data.size() < kRdsTextLength) data += '\r';
    while (data.size() % 4 != 0) data += ' ';
    return data;
}

// Group 2A: segment of four characters of data (from rds_radiotext_data) with the text A/B flag.
inline RdsGroup rds_group_2a(std::uint16_t pi, bool tp, std::uint8_t pty, bool ab, const std::string& data, int segment) {
    const std::size_t at = static_cast<std::size_t>(segment) * 4;
    const auto byte = [&data](std::size_t i) {
        return i < data.size() ? static_cast<unsigned>(static_cast<unsigned char>(data[i])) : 0x20U;
    };
    return rds_make_group({pi, rds_block_b(2, false, tp, pty, ((ab ? 1U : 0U) << 4) | (static_cast<unsigned>(segment) & 0x0FU)),
                           rds_pair(byte(at), byte(at + 1)), rds_pair(byte(at + 2), byte(at + 3))},
                          segment);
}

// Modified Julian Date of a time in seconds since 1970-01-01 UTC, which is day 40587.
inline std::uint32_t rds_modified_julian_date(std::uint64_t utc_seconds) {
    return static_cast<std::uint32_t>(40587U + utc_seconds / 86400U);
}

// Group 4A: date and time in UTC and the local offset in half hours (sign and magnitude).
inline RdsGroup rds_group_4a(std::uint16_t pi, bool tp, std::uint8_t pty, std::uint64_t utc_seconds, int offset) {
    const std::uint32_t mjd = rds_modified_julian_date(utc_seconds);
    const unsigned hour = static_cast<unsigned>((utc_seconds / 3600U) % 24U);
    const unsigned minute = static_cast<unsigned>((utc_seconds / 60U) % 60U);
    const unsigned magnitude = static_cast<unsigned>(offset < 0 ? -offset : offset) & 0x1FU;
    const std::uint16_t c = static_cast<std::uint16_t>(((mjd & 0x7FFFU) << 1) | (hour >> 4));
    const std::uint16_t d = static_cast<std::uint16_t>(((hour & 0x0FU) << 12) | (minute << 6) |
                                                      ((offset < 0 ? 1U : 0U) << 5) | magnitude);
    return rds_make_group({pi, rds_block_b(4, false, tp, pty, (mjd >> 15) & 0x03U), c, d});
}

// Group 14A: TP(ON) and the variant in block B, the information in block C and PI(ON) in block D.
inline RdsGroup rds_group_14a(const RdsConfig& own, const RdsOtherNetwork& other, unsigned variant, std::uint16_t info) {
    return rds_make_group({own.pi, rds_block_b(14, false, own.tp, own.pty, ((other.tp ? 1U : 0U) << 4) | (variant & 0x0FU)),
                           info, other.pi});
}

// Group 14B: the announcement of another network starts or ends. Block C repeats PI and uses offset C'.
inline RdsGroup rds_group_14b(const RdsConfig& own, const RdsOtherNetwork& other) {
    return rds_make_group({own.pi,
                           rds_block_b(14, true, own.tp, own.pty, ((other.tp ? 1U : 0U) << 4) | ((other.ta ? 1U : 0U) << 3)),
                           own.pi, other.pi});
}

constexpr std::uint16_t kRtPlusAid = 0x4BD7;  // application identification of RadioText Plus
constexpr unsigned kRtPlusGroup = 11;         // the group the tags travel in, announced by 3A
constexpr unsigned kRtPlusTitle = 1;          // content type ITEM.TITLE
constexpr unsigned kRtPlusArtist = 4;         // content type ITEM.ARTIST

// One tag of RadioText Plus: what it is, where it starts in the RadioText and how many characters follow the first one.
struct RdsTag {
    unsigned type = 0;  // 0: no tag
    unsigned start = 0;
    unsigned length = 0;
};

// The tags of a RadioText, both in codes of the table. The title goes first; a title of more than 32 characters only
// fits there, and an artist alone takes that place.
inline std::pair<RdsTag, RdsTag> rds_tags(const std::string& text, const std::string& title, const std::string& artist) {
    const auto tag = [&text](const std::string& part, unsigned type) {
        const std::size_t at = part.empty() ? std::string::npos : text.find(part);
        if (at == std::string::npos) return RdsTag{};
        return RdsTag{type, static_cast<unsigned>(at), static_cast<unsigned>(part.size() - 1)};
    };
    const RdsTag first = tag(title, kRtPlusTitle);
    const RdsTag second = tag(artist, kRtPlusArtist);
    return first.type != 0 ? std::make_pair(first, second) : std::make_pair(second, RdsTag{});
}

// Group 3A: says that the groups 11A carry RadioText Plus.
inline RdsGroup rds_group_3a_rtplus(std::uint16_t pi, bool tp, std::uint8_t pty) {
    return rds_make_group({pi, rds_block_b(3, false, tp, pty, kRtPlusGroup << 1), 0, kRtPlusAid});
}

// Group 11A of RadioText Plus: the item toggle and running bits and two tags.
inline RdsGroup rds_group_11a_rtplus(std::uint16_t pi, bool tp, std::uint8_t pty, bool toggle, const RdsTag& first,
                                     const RdsTag& second) {
    const bool running = first.type != 0;
    const unsigned low = ((toggle ? 1U : 0U) << 4) | ((running ? 1U : 0U) << 3) | ((first.type >> 3) & 0x07U);
    const std::uint16_t c = static_cast<std::uint16_t>(((first.type & 0x07U) << 13) | ((first.start & 0x3FU) << 7) |
                                                      ((first.length & 0x3FU) << 1) | ((second.type >> 5) & 0x01U));
    const std::uint16_t d = static_cast<std::uint16_t>(((second.type & 0x1FU) << 11) | ((second.start & 0x3FU) << 5) |
                                                      (second.length & 0x1FU));
    return rds_make_group({pi, rds_block_b(11, false, tp, pty, low), c, d});
}

// Group 1A: extended country code (variant 0) or language identification (variant 3); no programme item number.
inline RdsGroup rds_group_1a(std::uint16_t pi, bool tp, std::uint8_t pty, unsigned variant, unsigned value) {
    const std::uint16_t c = static_cast<std::uint16_t>(((variant & 0x07U) << 12) | (value & 0x0FFFU));
    return rds_make_group({pi, rds_block_b(1, false, tp, pty, 0), c, 0});
}

// Group 10A: half of the programme type name, with its A/B flag.
inline RdsGroup rds_group_10a(std::uint16_t pi, bool tp, std::uint8_t pty, bool ab, const std::string& name, int segment) {
    const std::size_t at = static_cast<std::size_t>(segment & 1) * 4;
    const auto byte = [&name](std::size_t i) {
        return i < name.size() ? static_cast<unsigned>(static_cast<unsigned char>(name[i])) : 0x20U;
    };
    return rds_make_group({pi, rds_block_b(10, false, tp, pty, ((ab ? 1U : 0U) << 4) | static_cast<unsigned>(segment & 1)),
                           rds_pair(byte(at), byte(at + 1)), rds_pair(byte(at + 2), byte(at + 3))});
}

// The bytes of a long programme name as sent: one shorter than 32 ends with a carriage return and fills its segment.
inline std::string rds_long_ps_data(const std::string& text) {
    std::string data = text.substr(0, kRdsLongPsBytes);
    if (data.empty()) return data;
    if (data.size() < kRdsLongPsBytes) data += '\r';
    while (data.size() % 4 != 0) data += ' ';
    return data;
}

// Group 15A: four bytes of the long programme name (from rds_long_ps_data).
inline RdsGroup rds_group_15a(std::uint16_t pi, bool tp, std::uint8_t pty, const std::string& data, int segment) {
    const std::size_t at = static_cast<std::size_t>(segment) * 4;
    const auto byte = [&data](std::size_t i) {
        return i < data.size() ? static_cast<unsigned>(static_cast<unsigned char>(data[i])) : 0x20U;
    };
    return rds_make_group({pi, rds_block_b(15, false, tp, pty, static_cast<unsigned>(segment) & 0x07U),
                           rds_pair(byte(at), byte(at + 1)), rds_pair(byte(at + 2), byte(at + 3))});
}

// The variants of 14A that describe one network, in the order they are sent: 0 to 3 name, 4 alternative frequencies,
// 5 to 8 mapped frequencies and 13 programme type and announcement.
inline std::vector<std::pair<unsigned, std::uint16_t>> rds_eon_variants(const RdsOtherNetwork& other) {
    std::vector<std::pair<unsigned, std::uint16_t>> list;
    std::string name;
    if (!other.ps.empty() && rds_encode_text(other.ps, name)) {
        name = programme_service(name);
        for (unsigned s = 0; s < 4; ++s) {
            list.emplace_back(s, rds_pair(static_cast<unsigned char>(name[2 * s]), static_cast<unsigned char>(name[2 * s + 1])));
        }
    }
    if (!other.af.empty()) {
        for (const std::uint16_t pair : rds_af_pairs(other.af)) list.emplace_back(4U, pair);
    }
    for (std::size_t i = 0; i < other.mapped.size() && i < kRdsMaxMapped; ++i) {
        list.emplace_back(5U + static_cast<unsigned>(i),
                          rds_pair(rds_af_code(other.mapped[i].first), rds_af_code(other.mapped[i].second)));
    }
    list.emplace_back(13U, static_cast<std::uint16_t>(((other.pty & 0x1FU) << 11) | (other.ta ? 1U : 0U)));
    return list;
}

// The frames of a scrolling name: windows of eight codes that move by step, the last one ending with the text.
inline std::vector<std::string> rds_scroll_frames(const std::string& codes, int step) {
    std::vector<std::string> frames;
    if (codes.size() <= kRdsPsLength) {
        frames.push_back(programme_service(codes));
        return frames;
    }
    const std::size_t last = codes.size() - kRdsPsLength;
    const std::size_t move = step < 1 ? 1 : static_cast<std::size_t>(step);
    for (std::size_t at = 0; at < last; at += move) frames.push_back(codes.substr(at, kRdsPsLength));
    frames.push_back(codes.substr(last, kRdsPsLength));
    return frames;
}

}  // namespace nexuswave::dsp
