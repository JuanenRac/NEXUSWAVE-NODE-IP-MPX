// NEXUSWAVE-AUDIO-DSP - basic RDS data (IEC 62106): groups 0A (PS and alternative frequencies), 2A (RadioText) and 4A (clock time).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "rds_block.hpp"
#include "rds_charset.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kRdsBitsPerGroup = 104;
constexpr std::size_t kRdsPsLength = 8;
constexpr std::size_t kRdsRadioTextLength = 64;
constexpr std::size_t kRdsMaxAlternativeFrequencies = 25;
// Alternative frequencies are given in units of 100 kHz: 876 is 87.6 MHz.
constexpr std::uint16_t kRdsLowestFrequency = 876;
constexpr std::uint16_t kRdsHighestFrequency = 1079;

// The four information words of a group, blocks A to D.
using RdsGroup = std::array<std::uint16_t, 4>;
// The bits of a group in transmission order, one bit per element.
using RdsBits = std::array<std::uint8_t, kRdsBitsPerGroup>;

// True when every character of the UTF-8 text is in the basic RDS character set.
inline bool rds_text_is_valid(const std::string& text) {
    std::string codes;
    return rds_encode_text(text, text.size(), codes).ok();
}

// Appends the check word of each block and lays the 104 bits out, most significant first. No group built here is of version B.
inline RdsBits rds_group_bits(const RdsGroup& group) {
    const std::uint16_t offsets[4] = {kRdsOffsetA, kRdsOffsetB, kRdsOffsetC, kRdsOffsetD};
    RdsBits bits{};
    std::size_t at = 0;
    for (std::size_t block = 0; block < 4; ++block) {
        const std::uint32_t word = (static_cast<std::uint32_t>(group[block]) << 10) | rds_checkword(group[block], offsets[block]);
        for (int bit = 25; bit >= 0; --bit) {
            bits[at++] = static_cast<std::uint8_t>((word >> bit) & 1U);
        }
    }
    return bits;
}

struct RdsIdentity {
    std::uint16_t pi = 0x0000;  // programme identification: assigned by the regulator, there is no default
    std::uint8_t pty = 0;       // programme type, 0 to 31
    bool tp = false;            // traffic programme
    bool ta = false;            // traffic announcement
    bool music = true;          // music/speech switch
};

// The date and time that a 4A group carries: the date as a Modified Julian Day and the time in UTC, plus the local offset.
struct RdsClockTime {
    std::uint32_t modified_julian_day = 0;  // 0 to 131071; 51544 is 1 January 2000
    std::uint8_t hour = 0;                  // 0 to 23, UTC
    std::uint8_t minute = 0;                // 0 to 59
    std::int8_t local_offset = 0;           // half hours from UTC, -28 to 28
};

// Keeps the data of one programme and hands out the next group: 0A alone, or 0A and 2A in turn when there is RadioText.
// A clock time that was given goes out once, as a 4A group, before the next of those.
class RdsEncoder {
public:
    RdsEncoder() { ps_.fill(' '); }

    bool set_identity(const RdsIdentity& identity) {
        if (identity.pty > 31) {
            return false;
        }
        identity_ = identity;
        return true;
    }

    // True once a programme identification has been set. 0 means "not set": a generator sends no RDS without it.
    bool has_identity() const { return identity_.pi != 0; }

    // Set by the generator, so that the decoder information says what is really on air.
    void set_stereo(bool stereo) { stereo_ = stereo; }

    // UTF-8, up to 8 characters, padded with spaces. Returns false, and keeps the previous name, when the text is not valid;
    // error then says why.
    bool set_ps(const std::string& name, RdsTextError* error = nullptr) {
        std::string codes;
        const RdsTextError found = rds_encode_text(name, kRdsPsLength, codes);
        if (error != nullptr) {
            *error = found;
        }
        if (!found.ok()) {
            return false;
        }
        for (std::size_t i = 0; i < kRdsPsLength; ++i) {
            ps_[i] = i < codes.size() ? codes[i] : ' ';
        }
        ps_segment_ = 0;
        return true;
    }

    // UTF-8, up to 64 characters; an empty text stops the 2A groups. A different text flips the A/B flag of the receivers.
    // A refused text keeps the previous one, and error says why.
    bool set_radiotext(const std::string& value, RdsTextError* error = nullptr) {
        std::string text;
        const RdsTextError found = rds_encode_text(value, kRdsRadioTextLength, text);
        if (error != nullptr) {
            *error = found;
        }
        if (!found.ok()) {
            return false;
        }
        if (text == radiotext_) {
            return true;
        }
        radiotext_ = text;
        // Padded here, so that building a group never allocates memory.
        padded_ = text;
        if (padded_.size() < kRdsRadioTextLength) {
            padded_ += '\r';
        }
        while (padded_.size() % 4 != 0) {
            padded_ += ' ';
        }
        text_flag_ = !text_flag_;
        text_segment_ = 0;
        return true;
    }

    // Alternative frequencies of the programme (method A), sent in block C of the 0A groups. An empty list says there are
    // none. Returns false, and keeps the previous list, for more than 25, a repeated one or one outside 87.6 to 107.9 MHz.
    bool set_alternative_frequencies(const std::uint16_t* frequencies, std::size_t count) {
        if (count > kRdsMaxAlternativeFrequencies || (count > 0 && frequencies == nullptr)) {
            return false;
        }
        for (std::size_t i = 0; i < count; ++i) {
            if (frequencies[i] < kRdsLowestFrequency || frequencies[i] > kRdsHighestFrequency) {
                return false;
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (frequencies[j] == frequencies[i]) {
                    return false;
                }
            }
        }
        // Code 224 + n announces n frequencies, 205 fills the last pair.
        af_codes_.fill(205);
        af_codes_[0] = static_cast<std::uint8_t>(224 + count);
        for (std::size_t i = 0; i < count; ++i) {
            af_codes_[i + 1] = static_cast<std::uint8_t>(frequencies[i] - (kRdsLowestFrequency - 1));
        }
        af_pairs_ = count / 2 + 1;
        af_pair_ = 0;
        return true;
    }

    // The encoder has no clock: the caller gives the time at each change of minute, and it goes out once in the next group.
    bool set_clock_time(const RdsClockTime& time) {
        if (time.modified_julian_day > 0x1FFFFU || time.hour > 23 || time.minute > 59 || time.local_offset < -28 ||
            time.local_offset > 28) {
            return false;
        }
        clock_time_ = time;
        clock_pending_ = true;
        return true;
    }

    RdsGroup next_group() {
        if (clock_pending_) {
            clock_pending_ = false;
            return clock_group();
        }
        const bool text_turn = !radiotext_.empty() && turn_ == 1;
        turn_ = turn_ == 1 ? 0 : 1;
        return text_turn ? radiotext_group() : ps_group();
    }

private:
    std::uint16_t block_b(std::uint16_t type, std::uint16_t specific) const {
        return static_cast<std::uint16_t>((type << 12) | (identity_.tp ? 1U << 10 : 0U) |
                                          (static_cast<std::uint32_t>(identity_.pty) << 5) | specific);
    }

    static std::uint16_t pair(char first, char second) {
        return static_cast<std::uint16_t>((static_cast<unsigned char>(first) << 8) | static_cast<unsigned char>(second));
    }

    RdsGroup ps_group() {
        const std::uint16_t segment = ps_segment_;
        ps_segment_ = static_cast<std::uint16_t>((ps_segment_ + 1) % 4);
        // The last segment carries the stereo bit of the decoder information.
        const bool di = segment == 3 && stereo_;
        const std::uint16_t specific = static_cast<std::uint16_t>((identity_.ta ? 1U << 4 : 0U) | (identity_.music ? 1U << 3 : 0U) |
                                                                  (di ? 1U << 2 : 0U) | segment);
        // Block C of 0A carries alternative frequencies: 224 is "none follows", 205 is the filler.
        const std::size_t at = af_pair_ * 2;
        af_pair_ = (af_pair_ + 1) % af_pairs_;
        const std::uint16_t frequencies = static_cast<std::uint16_t>((af_codes_[at] << 8) | af_codes_[at + 1]);
        return {identity_.pi, block_b(0, specific), frequencies, pair(ps_[segment * 2U], ps_[segment * 2U + 1U])};
    }

    RdsGroup clock_group() const {
        const std::uint32_t day = clock_time_.modified_julian_day;
        const bool negative = clock_time_.local_offset < 0;
        const unsigned offset = static_cast<unsigned>(negative ? -clock_time_.local_offset : clock_time_.local_offset);
        const auto c = static_cast<std::uint16_t>(((day & 0x7FFFU) << 1) | (clock_time_.hour >> 4));
        const auto d = static_cast<std::uint16_t>(((clock_time_.hour & 0xFU) << 12) | (static_cast<unsigned>(clock_time_.minute) << 6) |
                                                  (negative ? 1U << 5 : 0U) | offset);
        return {identity_.pi, block_b(4, static_cast<std::uint16_t>(day >> 15)), c, d};
    }

    RdsGroup radiotext_group() {
        const std::size_t segments = padded_.size() / 4;
        const std::size_t segment = text_segment_ % segments;
        text_segment_ = (segment + 1) % segments;
        const std::uint16_t specific = static_cast<std::uint16_t>((text_flag_ ? 1U << 4 : 0U) | segment);
        const std::size_t at = segment * 4;
        return {identity_.pi, block_b(2, specific), pair(padded_[at], padded_[at + 1]), pair(padded_[at + 2], padded_[at + 3])};
    }

    RdsIdentity identity_{};
    std::array<char, kRdsPsLength> ps_{};
    std::string radiotext_;
    std::string padded_;
    std::size_t text_segment_ = 0;
    std::uint16_t ps_segment_ = 0;
    int turn_ = 0;
    bool text_flag_ = true;
    bool stereo_ = true;
    // 224 (no frequencies) and the filler, until a list is given; 26 codes hold the count and 25 frequencies.
    std::array<std::uint8_t, kRdsMaxAlternativeFrequencies + 1> af_codes_{224, 205};
    std::size_t af_pairs_ = 1;
    std::size_t af_pair_ = 0;
    RdsClockTime clock_time_{};
    bool clock_pending_ = false;
};

}  // namespace nexuswave::dsp
