// NEXUSWAVE-AUDIO-DSP - the RDS engine of the project: it keeps the settings of the station and says which group goes next.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Produces groups only: nothing here transmits. Host simulation only.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "rds_config.hpp"
#include "rds_encoder.hpp"
#include "rds_group.hpp"
#include "rds_profile.hpp"

namespace nexuswave::dsp {

constexpr int kRds14bRepeats = 4;  // groups 14B sent when the announcement of another network changes

// Rotates 0A, 2A, 0A, 14A. Without other networks to announce, the slot of the 14A carries RadioText too; a slot with
// nothing to say becomes 0A, so half of the groups or more are 0A. Clock time goes first when a new minute begins. No group at all until valid settings have been accepted.
class RdsScheduler {
public:
    explicit RdsScheduler(RdsProfile profile = RdsProfile::kBasic) : profile_(profile) {}

    // Accepts the settings only when they are valid; otherwise the ones in use stay and the broken rules are returned.
    std::vector<std::string> set_config(const RdsConfig& config) {
        std::vector<std::string> errors = rds_validate(config);
        if (!errors.empty()) return errors;

        std::string text;
        rds_encode_text(config.radio_text, text);
        text = rds_radiotext_data(text);
        if (text != text_) {
            // A new message flips the flag, so receivers clear what they had.
            if (configured_) ab_ = !ab_;
            text_ = text;
            text_segment_ = 0;
        }

        if (configured_) {
            for (const RdsOtherNetwork& other : config.other_networks) {
                for (const RdsOtherNetwork& before : config_.other_networks) {
                    if (before.pi == other.pi && before.ta != other.ta) {
                        for (int i = 0; i < kRds14bRepeats; ++i) urgent_.push_back(other);
                    }
                }
            }
        }

        std::string name;
        rds_encode_text(config.scroll ? config.scroll_text : config.ps, name);
        std::vector<std::string> frames = config.scroll ? rds_scroll_frames(name, config.scroll_step)
                                                        : std::vector<std::string>{programme_service(name)};
        // Compared with what is about to go on air, so that a change taken back before it started is taken back too.
        if (frames != (frames_changed_ ? next_frames_ : frames_)) {
            next_frames_ = std::move(frames);
            frames_changed_ = true;
        }

        config_ = config;
        // Without clock time the minute is not followed: an old one would look like a minute that just began.
        if (!config_.clock) minute_.reset();
        eon_.clear();
        for (std::size_t n = 0; n < config_.other_networks.size(); ++n) {
            for (const auto& variant : rds_eon_variants(config_.other_networks[n])) eon_.push_back({n, variant});
        }
        eon_at_ = 0;
        af_ = rds_af_pairs(config_.af);
        af_at_ = 0;
        configured_ = true;
        return errors;
    }

    // True once valid settings have been accepted: before that there is no group to send.
    bool configured() const { return configured_; }

    // The settings in use.
    const RdsConfig& config() const { return config_; }

    // Forgets the settings: nothing is sent until new ones are accepted.
    void clear() {
        const bool stereo = signal_stereo_;
        *this = RdsScheduler(profile_);
        signal_stereo_ = stereo;
    }

    // Whoever modulates says whether the signal is stereo: a mono one never announces the stereo bit.
    void set_signal_stereo(bool stereo) { signal_stereo_ = stereo; }

    // The next group. utc_seconds is the time now, in seconds since 1970-01-01 UTC, or nothing when it is not known.
    std::optional<RdsGroup> next(std::optional<std::uint64_t> utc_seconds = std::nullopt) {
        if (!configured_) return std::nullopt;

        // Without the time the minute is not followed: when it comes back, the next group 4A waits for a new minute.
        if (!utc_seconds.has_value()) minute_.reset();
        if (config_.clock && profile_sends(profile_, 4) && utc_seconds.has_value()) {
            const std::uint64_t minute = *utc_seconds / 60U;
            // Sent only when the minute is seen to change, so the time it carries is the one that just began.
            const bool edge = minute_.has_value() && *minute_ != minute;
            minute_ = minute;
            if (edge) {
                return rds_group_4a(config_.pi, config_.tp, config_.pty, *utc_seconds, config_.clock_offset);
            }
        }

        if (!urgent_.empty() && profile_sends(profile_, 14)) {
            const RdsOtherNetwork other = urgent_.front();
            urgent_.pop_front();
            return rds_group_14b(config_, other);
        }

        const int slot = slot_;
        slot_ = (slot_ + 1) & 3;
        const bool other_networks = profile_sends(profile_, 14) && !eon_.empty();
        const bool text_slot = slot == 1 || (slot == 3 && !other_networks);
        if (text_slot && profile_sends(profile_, 2) && !text_.empty()) {
            const int segments = static_cast<int>(text_.size() / 4);
            const RdsGroup group = rds_group_2a(config_.pi, config_.tp, config_.pty, ab_, text_, text_segment_);
            text_segment_ = (text_segment_ + 1) % segments;
            return group;
        }
        if (slot == 3 && other_networks) {
            const auto& entry = eon_[eon_at_];
            eon_at_ = (eon_at_ + 1) % eon_.size();
            return rds_group_14a(config_, config_.other_networks[entry.first], entry.second.first, entry.second.second);
        }
        return name_group();
    }

private:
    // Group 0A. A new name, and the next frame of a scrolling one, begin only with segment 0.
    RdsGroup name_group() {
        if (segment_ == 0) {
            if (frames_changed_) {
                frames_ = next_frames_;
                frames_changed_ = false;
                frame_ = 0;
                sent_ = 0;
            } else if (config_.scroll && sent_ >= config_.scroll_repeat) {
                frame_ = (frame_ + 1) % frames_.size();
                sent_ = 0;
            }
        }
        RdsStation station;
        station.pi = config_.pi;
        station.ps = frames_[frame_];
        station.pty = config_.pty;
        station.tp = config_.tp;
        station.ta = config_.ta;
        station.music = config_.music;
        station.di = static_cast<std::uint8_t>((config_.dynamic_pty ? 8U : 0U) | (config_.compressed ? 4U : 0U) |
                                               (config_.artificial_head ? 2U : 0U) | (config_.stereo && signal_stereo_ ? 1U : 0U));
        const RdsGroup group = rds_group_0a(station, segment_, af_[af_at_]);
        af_at_ = (af_at_ + 1) % af_.size();
        segment_ = (segment_ + 1) & 3;
        if (segment_ == 0) ++sent_;
        return group;
    }

    RdsProfile profile_;
    RdsConfig config_;
    bool configured_ = false;
    bool signal_stereo_ = true;

    std::vector<std::string> frames_;
    std::vector<std::string> next_frames_;
    bool frames_changed_ = false;
    std::size_t frame_ = 0;
    int sent_ = 0;
    int segment_ = 0;

    std::vector<std::uint16_t> af_;
    std::size_t af_at_ = 0;

    std::string text_;
    int text_segment_ = 0;
    bool ab_ = false;

    std::vector<std::pair<std::size_t, std::pair<unsigned, std::uint16_t>>> eon_;
    std::size_t eon_at_ = 0;
    std::deque<RdsOtherNetwork> urgent_;

    std::optional<std::uint64_t> minute_;
    int slot_ = 0;
};

}  // namespace nexuswave::dsp
