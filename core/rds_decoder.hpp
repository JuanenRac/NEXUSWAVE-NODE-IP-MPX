// NEXUSWAVE-NODE-MONITOR - RDS decoder (IEC 62106): block synchronisation and the programme data of the groups.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// It takes the data bits (after the differential decoding). A block with a wrong check word is dropped: no error
// correction is done, so nothing is guessed.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "dsp/rds_block.hpp"
#include "dsp/rds_charset.hpp"

namespace nexuswave {

struct RdsClockReading {
    std::uint32_t modified_julian_day = 0;
    std::uint8_t hour = 0;    // UTC
    std::uint8_t minute = 0;
    std::int8_t local_offset = 0;  // half hours from UTC
};

// What has been received from the station that is on air now.
struct RdsStation {
    std::optional<std::uint16_t> pi;
    std::uint8_t pty = 0;
    bool tp = false;
    bool ta = false;
    bool music = true;
    std::string ps;          // UTF-8, empty until the four segments have arrived
    std::string radiotext;   // UTF-8, empty until every segment up to the end of the text has arrived
    std::optional<RdsClockReading> clock;
};

struct RdsCounters {
    std::uint64_t blocks_good = 0;  // while synchronised
    std::uint64_t blocks_bad = 0;   // while synchronised
    std::uint64_t groups = 0;       // groups whose type could be read
    std::uint64_t sync_losses = 0;
};

class RdsDecoder {
public:
    // Consecutive wrong blocks after which the synchronisation is given up.
    static constexpr int kBadBlocksToLoseSync = 10;

    void push_bit(std::uint8_t bit) {
        shift_ = ((shift_ << 1) | (bit & 1U)) & 0x3FFFFFFU;
        ++bits_;
        if (!synced_) {
            search();
        } else if (++in_block_ == 26) {
            in_block_ = 0;
            take_block();
        }
    }

    bool synced() const { return synced_; }
    const RdsStation& station() const { return station_; }
    const RdsCounters& counters() const { return counters_; }

private:
    static constexpr std::uint16_t kOffsetCPrime = 0x350;

    bool matches(std::uint16_t offset) const {
        return dsp::rds_checkword(static_cast<std::uint16_t>(shift_ >> 10), offset) == (shift_ & 0x3FFU);
    }

    // Two good blocks a whole number of blocks apart, in the order of a group, synchronise the decoder.
    void search() {
        if (bits_ < 26) {
            return;
        }
        int position = -1;
        if (matches(dsp::kRdsOffsetA)) {
            position = 0;
        } else if (matches(dsp::kRdsOffsetB)) {
            position = 1;
        } else if (matches(dsp::kRdsOffsetC) || matches(kOffsetCPrime)) {
            position = 2;
        } else if (matches(dsp::kRdsOffsetD)) {
            position = 3;
        }
        if (position < 0) {
            return;
        }
        const std::uint64_t distance = bits_ - candidate_at_;
        if (candidate_position_ >= 0 && distance % 26 == 0 && distance <= 104 &&
            (candidate_position_ + static_cast<int>(distance / 26)) % 4 == position) {
            synced_ = true;
            in_block_ = 0;
            bad_in_a_row_ = 0;
            valid_.fill(false);
            position_ = position;
            // The block that was found first belongs to the same group when it came earlier in it.
            if (candidate_position_ < position && distance == 26U * static_cast<unsigned>(position - candidate_position_)) {
                const std::size_t first = static_cast<std::size_t>(candidate_position_);
                valid_[first] = true;
                words_[first] = candidate_word_;
            }
            keep_block(true);
            return;
        }
        candidate_position_ = position;
        candidate_at_ = bits_;
        candidate_word_ = static_cast<std::uint16_t>(shift_ >> 10);
    }

    void take_block() {
        position_ = (position_ + 1) % 4;
        if (position_ == 0) {
            valid_.fill(false);
        }
        bool good = false;
        if (position_ == 0) {
            good = matches(dsp::kRdsOffsetA);
        } else if (position_ == 1) {
            good = matches(dsp::kRdsOffsetB);
        } else if (position_ == 2) {
            // The version bit of block B says which of the two words block C carries.
            const bool known = valid_[1];
            const bool version_b = known && (words_[1] & 0x0800U) != 0;
            good = known ? matches(version_b ? kOffsetCPrime : dsp::kRdsOffsetC)
                         : matches(dsp::kRdsOffsetC) || matches(kOffsetCPrime);
        } else {
            good = matches(dsp::kRdsOffsetD);
        }
        if (good) {
            ++counters_.blocks_good;
            bad_in_a_row_ = 0;
        } else {
            ++counters_.blocks_bad;
            if (++bad_in_a_row_ >= kBadBlocksToLoseSync) {
                synced_ = false;
                candidate_position_ = -1;
                ++counters_.sync_losses;
                return;
            }
        }
        keep_block(good);
    }

    void keep_block(bool good) {
        const std::size_t at = static_cast<std::size_t>(position_);
        valid_[at] = good;
        words_[at] = static_cast<std::uint16_t>(shift_ >> 10);
        if (position_ == 3) {
            take_group();
        }
    }

    void take_group() {
        if (!valid_[1]) {
            return;  // without block B the group says nothing
        }
        const std::uint16_t b = words_[1];
        const unsigned type = b >> 12;
        const bool version_b = (b & 0x0800U) != 0;
        if (valid_[0] && !take_identity(words_[0])) {
            return;
        }
        if (!station_.pi) {
            return;
        }
        ++counters_.groups;
        station_.tp = (b & (1U << 10)) != 0;
        station_.pty = static_cast<std::uint8_t>((b >> 5) & 0x1FU);
        if (type == 0) {
            station_.ta = (b & (1U << 4)) != 0;
            station_.music = (b & (1U << 3)) != 0;
            if (valid_[3]) {
                take_name(b & 3U, words_[3]);
            }
        } else if (type == 2) {
            take_text(b, version_b);
        } else if (type == 4 && !version_b && valid_[2] && valid_[3]) {
            take_clock(b, words_[2], words_[3]);
        }
    }

    // A first programme identification is taken at once; another one must arrive twice in a row, and then everything
    // that was known about the previous station is forgotten. Returns false for a group that must be ignored.
    bool take_identity(std::uint16_t pi) {
        if (!station_.pi) {
            station_.pi = pi;
            return true;
        }
        if (*station_.pi == pi) {
            other_pi_.reset();
            return true;
        }
        if (other_pi_ && *other_pi_ == pi) {
            station_ = RdsStation{};
            station_.pi = pi;
            name_seen_ = 0;
            clear_text();
            other_pi_.reset();
            return true;
        }
        other_pi_ = pi;
        return false;
    }

    static void append_utf8(std::string& out, char32_t c) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }

    // A code without a character is shown as '?'.
    static std::string text_of(const std::uint8_t* codes, std::size_t count) {
        std::string out;
        for (std::size_t i = 0; i < count; ++i) {
            const char32_t c = dsp::rds_character(codes[i]);
            append_utf8(out, c == 0 ? U'?' : c);
        }
        return out;
    }

    void take_name(unsigned segment, std::uint16_t pair) {
        name_[segment * 2U] = static_cast<std::uint8_t>(pair >> 8);
        name_[segment * 2U + 1U] = static_cast<std::uint8_t>(pair & 0xFFU);
        name_seen_ |= 1U << segment;
        if (name_seen_ == 0xFU) {
            station_.ps = text_of(name_.data(), name_.size());
        }
    }

    void clear_text() {
        text_.fill(0);
        text_seen_.fill(false);
        station_.radiotext.clear();
    }

    void take_text(std::uint16_t b, bool version_b) {
        const bool flag = (b & (1U << 4)) != 0;
        if (!text_flag_ || *text_flag_ != flag || text_version_b_ != version_b) {
            clear_text();
            text_flag_ = flag;
            text_version_b_ = version_b;
        }
        const std::size_t segment = b & 0xFU;
        const std::size_t width = version_b ? 2 : 4;
        const auto put = [this](std::size_t at, std::uint16_t pair) {
            text_[at] = static_cast<std::uint8_t>(pair >> 8);
            text_[at + 1] = static_cast<std::uint8_t>(pair & 0xFFU);
            text_seen_[at] = true;
            text_seen_[at + 1] = true;
        };
        if (!version_b && valid_[2]) {
            put(segment * width, words_[2]);
        }
        if (valid_[3]) {
            put(segment * width + (version_b ? 0 : 2), words_[3]);
        }
        const std::size_t length = 16 * width;
        std::size_t end = 0;
        while (end < length && text_seen_[end] && text_[end] != '\r') {
            ++end;
        }
        if (end == length || (text_seen_[end] && text_[end] == '\r')) {
            station_.radiotext = text_of(text_.data(), end);
        }
    }

    void take_clock(std::uint16_t b, std::uint16_t c, std::uint16_t d) {
        RdsClockReading clock;
        clock.modified_julian_day = (static_cast<std::uint32_t>(b & 3U) << 15) | (c >> 1);
        clock.hour = static_cast<std::uint8_t>(((c & 1U) << 4) | (d >> 12));
        clock.minute = static_cast<std::uint8_t>((d >> 6) & 0x3FU);
        const int offset = d & 0x1F;
        clock.local_offset = static_cast<std::int8_t>((d & 0x20U) != 0 ? -offset : offset);
        if (clock.hour <= 23 && clock.minute <= 59) {
            station_.clock = clock;
        }
    }

    std::uint32_t shift_ = 0;
    std::uint64_t bits_ = 0;
    std::uint64_t candidate_at_ = 0;
    int candidate_position_ = -1;
    std::uint16_t candidate_word_ = 0;
    bool synced_ = false;
    int in_block_ = 0;
    int position_ = 0;
    int bad_in_a_row_ = 0;
    std::array<std::uint16_t, 4> words_{};
    std::array<bool, 4> valid_{};

    RdsStation station_{};
    RdsCounters counters_{};
    std::optional<std::uint16_t> other_pi_;
    std::array<std::uint8_t, 8> name_{};
    unsigned name_seen_ = 0;
    std::array<std::uint8_t, 64> text_{};
    std::array<bool, 64> text_seen_{};
    std::optional<bool> text_flag_;
    bool text_version_b_ = false;
};

}  // namespace nexuswave
