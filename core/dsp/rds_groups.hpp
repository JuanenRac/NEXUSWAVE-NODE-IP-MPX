// NEXUSWAVE-AUDIO-DSP - basic RDS data (IEC 62106): groups 0A (PS) and 2A (RadioText) and their order.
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

// Keeps the data of one programme and hands out the next group: 0A alone, or 0A and 2A in turn when there is RadioText.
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

    RdsGroup next_group() {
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
        return {identity_.pi, block_b(0, specific), 0xE0CD, pair(ps_[segment * 2U], ps_[segment * 2U + 1U])};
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
};

}  // namespace nexuswave::dsp
