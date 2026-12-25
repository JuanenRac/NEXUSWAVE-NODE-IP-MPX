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
constexpr std::size_t kRdsMaxWaiting = 64;  // free groups given with send_once and not sent yet

// A group whose blocks the station writes: version B carries the PI in block C.
inline RdsGroup rds_group_free(std::uint16_t pi, bool tp, std::uint8_t pty, const RdsFreeGroup& group) {
    return rds_make_group({pi, rds_block_b(static_cast<unsigned>(group.type), group.version_b, tp, pty,
                                           static_cast<unsigned>(group.low)),
                           group.version_b ? pi : static_cast<std::uint16_t>(group.c), static_cast<std::uint16_t>(group.d)});
}

// Group 3A: announces one open data application.
inline RdsGroup rds_group_3a(std::uint16_t pi, bool tp, std::uint8_t pty, const RdsOda& oda) {
    const unsigned where = (static_cast<unsigned>(oda.type) << 1) | (oda.version_b ? 1U : 0U);
    return rds_make_group({pi, rds_block_b(3, false, tp, pty, where), static_cast<std::uint16_t>(oda.message),
                           static_cast<std::uint16_t>(oda.aid)});
}

// Rotates 0A, 2A, 0A and a fourth slot. That slot takes in turn what there is to say among: the other networks (14A),
// or RadioText again when there is none, the programme type name (10A), the country and language codes (1A), the long
// name (15A) and RadioText Plus (11A, with a 3A before every eighth). A slot with nothing to say becomes 0A, so half of
// the groups or more are 0A. A sequence in the settings replaces that rotation. Clock time goes first when a new minute
// begins. No group at all until valid settings have been accepted.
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
            if (configured_ && !config.keep_ab) ab_ = !ab_;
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

        std::string type_name;
        rds_encode_text(config.ptyn, type_name);
        if (!type_name.empty()) type_name = programme_service(type_name);
        if (type_name != ptyn_) {
            if (configured_) ptyn_ab_ = !ptyn_ab_;
            ptyn_ = type_name;
            ptyn_segment_ = 0;
        }

        // The tags point into the RadioText as it is sent. A new item flips the toggle bit.
        std::string title;
        std::string artist;
        rds_encode_text(config.rtplus_title, title);
        rds_encode_text(config.rtplus_artist, artist);
        const std::string item = title + '\n' + artist;
        if (item != item_) {
            if (configured_) toggle_ = !toggle_;
            item_ = item;
        }
        tags_ = rds_tags(text_, title, artist);

        const std::string long_name = rds_long_ps_data(config.long_ps);
        if (long_name != long_ps_) {
            long_ps_ = long_name;
            long_segment_ = 0;
        }

        codes_.clear();
        if (config.ecc >= 0) codes_.emplace_back(0U, static_cast<unsigned>(config.ecc));
        if (config.lic >= 0) codes_.emplace_back(3U, static_cast<unsigned>(config.lic));

        std::string name;
        rds_encode_text(config.scroll ? config.scroll_text : config.ps, name);
        std::vector<std::string> frames = config.scroll ? rds_scroll_frames(name, config.scroll_step)
                                                        : std::vector<std::string>{programme_service(name)};
        std::vector<int> repeats(frames.size(), config.scroll_repeat);
        if (config.framed) {
            frames.clear();
            repeats.clear();
            for (const RdsPsFrame& frame : config.ps_frames) {
                std::string codes;
                rds_encode_text(frame.text, codes);
                frames.push_back(programme_service(codes));
                repeats.push_back(frame.repeat);
            }
        }
        // Compared with what is about to go on air, so that a change taken back before it started is taken back too.
        if (frames != (frames_changed_ ? next_frames_ : frames_) ||
            repeats != (frames_changed_ ? next_repeats_ : repeats_)) {
            next_frames_ = std::move(frames);
            next_repeats_ = std::move(repeats);
            frames_changed_ = true;
        }

        const bool was_warning = config_.ews.warning();
        const RdsAlarm was = config_.ews.alarm;
        if (!(config.tmc == config_.tmc)) {
            // Changed messages start over; the one half sent is dropped.
            tmc_queue_.clear();
            tmc_at_ = 0;
        }
        config_ = config;
        asked_pty_ = config.pty;
        // A warning whose time ran out stays off while the same one is only repeated by the layers over the settings.
        if (config_.ews.alarm != expired_) expired_ = RdsAlarm::kOff;
        if (expired_ != RdsAlarm::kOff) config_.ews.alarm = RdsAlarm::kOff;
        // Free groups that wait and that the new settings keep for themselves are dropped.
        for (auto it = waiting_.begin(); it != waiting_.end();) {
            it = rds_free_type_allowed(config_, it->type, it->version_b) ? it + 1 : waiting_.erase(it);
        }
        // A warning is said by the programme type of every group, over whatever the settings or the inputs ask for.
        if (config_.ews.warning()) {
            config_.pty = config_.ews.alarm == RdsAlarm::kAlarm ? kRdsPtyAlarm : kRdsPtyAlarmTest;
            if (!was_warning || was != config_.ews.alarm) {
                since_ews_ = kRdsEwsEvery;  // at once
                warned_ = 0;
            }
        }
        if (config_.ews.on && config_.ews.id >= 0) codes_.emplace_back(7U, static_cast<unsigned>(config_.ews.id));
        // Without clock time the minute is not followed: an old one would look like a minute that just began.
        if (!config_.clock) minute_.reset();
        eon_.clear();
        for (std::size_t n = 0; n < config_.other_networks.size(); ++n) {
            for (const auto& variant : rds_eon_variants(config_.other_networks[n])) eon_.push_back({n, variant});
        }
        // A rotation goes on where it was, so settings that arrive often do not keep it at its first entry.
        std::vector<std::uint16_t> pairs = rds_af_pairs(config_.af);
        if (pairs != af_) {
            af_ = std::move(pairs);
            af_at_ = 0;
        }
        configured_ = true;
        return errors;
    }

    // To be called before new settings of the station: a warning they ask for starts again, with its whole time, even
    // when the same one had run out. One that is on keeps the time it has used.
    void rearm_warning() { expired_ = RdsAlarm::kOff; }

    // True when the alarm or the test asked for has been switched off because its time ran out.
    bool warning_expired() const { return expired_ != RdsAlarm::kOff; }

    // True while there are groups to send: valid settings have been accepted and the output is not switched off.
    bool configured() const { return configured_ && !muted_; }

    // True once valid settings have been accepted.
    bool has_settings() const { return configured_; }

    // Switches the whole RDS output off and on again; the settings stay.
    void set_muted(bool muted) { muted_ = muted; }
    bool muted() const { return muted_; }

    // A free group sent once, as soon as it can. False when it is not a group a station may fill or too many wait.
    bool send_once(const RdsFreeGroup& group) {
        if (!configured_ || waiting_.size() >= kRdsMaxWaiting || !rds_free_type_allowed(config_, group.type, group.version_b)) {
            return false;
        }
        waiting_.push_back(group);
        return true;
    }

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
        if (!configured()) return std::nullopt;
        if (config_.ews.warning()) {
            const std::uint64_t limit = rds_ews_groups(config_.ews);
            if (limit != 0 && warned_ >= limit) {
                expired_ = config_.ews.alarm;
                config_.ews.alarm = RdsAlarm::kOff;
                config_.pty = asked_pty_;
            } else {
                ++warned_;
            }
        }
        const RdsGroup group = pick(utc_seconds);
        ++since_tmc_;  // left at zero after a turn of TMC
        since_ews_ = (group.info[1] >> 11) == 2U * 9U ? 0 : since_ews_ + 1;  // 2 * type + version
        return group;
    }

private:
    RdsGroup pick(std::optional<std::uint64_t> utc_seconds) {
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

        // While warning, 9A comes at the start and then once in every few groups, ahead of everything else.
        if (config_.ews.warning() && !config_.ews.messages.empty() && profile_sends(profile_, 9) &&
            since_ews_ >= kRdsEwsEvery - 1) {
            const RdsEwsMessage& message = config_.ews.messages[ews_at_++ % config_.ews.messages.size()];
            return rds_make_group({config_.pi,
                                   rds_block_b(9, false, config_.tp, config_.pty, static_cast<unsigned>(message.bits)),
                                   static_cast<std::uint16_t>(message.c), static_cast<std::uint16_t>(message.d)});
        }

        if (!urgent_.empty() && profile_sends(profile_, 14)) {
            const RdsOtherNetwork other = urgent_.front();
            urgent_.pop_front();
            return rds_group_14b(config_, other);
        }

        // Groups given once go before the rotation, never two in a row, so the name keeps its place.
        if (!waiting_.empty() && !last_waiting_ && profile_ == RdsProfile::kFull) {
            const RdsFreeGroup group = waiting_.front();
            waiting_.pop_front();
            last_waiting_ = true;
            return rds_group_free(config_.pi, config_.tp, config_.pty, group);
        }
        last_waiting_ = false;

        // TMC goes between the groups of the rotation, which it does not move: never more often than its gap says.
        if (config_.tmc.on && profile_sends(profile_, kRdsTmcGroup) && since_tmc_ >= config_.tmc.gap) {
            since_tmc_ = -1;
            return tmc_group();
        }

        if (!config_.sequence.empty()) {
            const int type = config_.sequence[sequence_at_ % config_.sequence.size()];
            sequence_at_ = (sequence_at_ + 1) % config_.sequence.size();
            std::optional<RdsGroup> group = type == 0 ? std::nullopt : group_of(type);
            if (type == 3 && !config_.oda.empty()) {  // RadioText Plus and the other applications in turn
                sequence_oda_turn_ = !sequence_oda_turn_;
                if (!group.has_value() || sequence_oda_turn_) group = group_of(kOda);
            }
            if (type != 0 && !group.has_value()) group = free_of(type);
            return group.has_value() ? *group : name_group();
        }

        const int slot = slot_;
        slot_ = (slot_ + 1) & 3;
        std::optional<RdsGroup> group;
        if (slot == 1) {
            group = group_of(2);
        } else if (slot == 3) {
            group = extra_group();
        }
        return group.has_value() ? *group : name_group();
    }

    // The next group of TMC: between two messages, from time to time, the announcement (3A, its two variants in turn) and
    // the name of the provider; otherwise the groups of each message, each message the times the settings say.
    RdsGroup tmc_group() {
        const RdsTmc& tmc = config_.tmc;
        const std::uint16_t pi = config_.pi;
        const bool tp = config_.tp;
        const std::uint8_t pty = config_.pty;
        const auto words_group = [&](const RdsTmcWords& words) {
            return rds_make_group({pi, rds_block_b(kRdsTmcGroup, false, tp, pty, words.low), words.c, words.d});
        };
        const std::size_t turn = tmc_turn_++;
        if (tmc_at_ >= tmc_queue_.size()) {
            tmc_queue_.clear();
            tmc_at_ = 0;
            const std::size_t round = turn / kRdsTmcServiceEvery;
            if (tmc.messages.empty() || round >= tmc_announced_) {
                tmc_announced_ = round + 1;
                const bool second = (tmc_announcements_++ & 1U) != 0;
                const RdsOda oda{kRdsTmcGroup, false, kRdsTmcAid, rds_tmc_announcement(tmc, second ? 1 : 0)};
                if (second) tmc_queue_ = rds_tmc_provider_words(tmc);
                return rds_group_3a(pi, tp, pty, oda);
            }
            const std::size_t index = tmc_message_++ % tmc.messages.size();
            const std::vector<RdsTmcWords> words = rds_tmc_words(tmc.messages[index], static_cast<unsigned>(index % 6 + 1));
            for (int i = 0; i < tmc.repeat; ++i) tmc_queue_.insert(tmc_queue_.end(), words.begin(), words.end());
        }
        return words_group(tmc_queue_[tmc_at_++]);
    }

    // The group of that type (version A), or nothing when the settings or the profile have none to send.
    std::optional<RdsGroup> group_of(int type) {
        const std::uint16_t pi = config_.pi;
        const bool tp = config_.tp;
        const std::uint8_t pty = config_.pty;
        if (type == kOda || type == kFree) {
            // Only the full profile sends what the station writes itself.
            if (profile_ != RdsProfile::kFull) return std::nullopt;
            if (type == kOda && !config_.oda.empty()) return rds_group_3a(pi, tp, pty, config_.oda[oda_at_++ % config_.oda.size()]);
            if (type == kFree && !config_.free_groups.empty()) {
                return rds_group_free(pi, tp, pty, config_.free_groups[free_at_++ % config_.free_groups.size()]);
            }
            return std::nullopt;
        }
        if (!profile_sends(profile_, type)) return std::nullopt;
        if (type == 1 && !codes_.empty()) {
            const auto& code = codes_[code_at_ % codes_.size()];
            code_at_ = (code_at_ + 1) % codes_.size();
            return rds_group_1a(pi, tp, pty, code.first, code.second);
        }
        if (type == 2 && !text_.empty()) {
            const int segments = static_cast<int>(text_.size() / 4);
            const RdsGroup group = rds_group_2a(pi, tp, pty, ab_, text_, text_segment_);
            text_segment_ = (text_segment_ + 1) % segments;
            return group;
        }
        if (type == 3 && tags_.first.type != 0) return rds_group_3a_rtplus(pi, tp, pty);
        if (type == 10 && !ptyn_.empty()) {
            const RdsGroup group = rds_group_10a(pi, tp, pty, ptyn_ab_, ptyn_, ptyn_segment_);
            ptyn_segment_ ^= 1;
            return group;
        }
        if (type == 11 && tags_.first.type != 0) {
            return rds_group_11a_rtplus(pi, tp, pty, toggle_, tags_.first, tags_.second);
        }
        if (type == 14 && !eon_.empty()) {
            const auto& entry = eon_[eon_at_ % eon_.size()];
            eon_at_ = (eon_at_ + 1) % eon_.size();
            return rds_group_14a(config_, config_.other_networks[entry.first], entry.second.first, entry.second.second);
        }
        if (type == 15 && !long_ps_.empty()) {
            const int segments = static_cast<int>(long_ps_.size() / 4);
            const RdsGroup group = rds_group_15a(pi, tp, pty, long_ps_, long_segment_);
            long_segment_ = (long_segment_ + 1) % segments;
            return group;
        }
        return std::nullopt;
    }

    // The next free group of the settings that has that type, version A.
    std::optional<RdsGroup> free_of(int type) {
        if (profile_ != RdsProfile::kFull) return std::nullopt;
        for (std::size_t tried = 0; tried < config_.free_groups.size(); ++tried) {
            const RdsFreeGroup& group = config_.free_groups[free_at_++ % config_.free_groups.size()];
            if (group.type == type && !group.version_b) return rds_group_free(config_.pi, config_.tp, config_.pty, group);
        }
        return std::nullopt;
    }

    // What the fourth slot sends now: each kind that has something to say, in turn.
    std::optional<RdsGroup> extra_group() {
        const bool networks = profile_sends(profile_, 14) && !eon_.empty();
        const int kinds[] = {networks ? 14 : 2, 10, 1, 15, 11, kOda, kFree};
        constexpr int count = 7;
        for (int tried = 0; tried < count; ++tried) {
            int type = kinds[extra_at_];
            extra_at_ = (extra_at_ + 1) % count;
            // Receivers need to know where the tags are: a 3A comes before the first 11A and before every eighth.
            if (type == 11 && tags_.first.type != 0 && profile_sends(profile_, 11) && plus_sent_++ % 8 == 0) type = 3;
            const std::optional<RdsGroup> group = group_of(type);
            if (group.has_value()) return group;
        }
        return std::nullopt;
    }

    // Group 0A. A new name, and the next frame of a scrolling one, begin only with segment 0.
    RdsGroup name_group() {
        if (segment_ == 0) {
            if (frames_changed_) {
                frames_ = next_frames_;
                repeats_ = next_repeats_;
                frames_changed_ = false;
                frame_ = 0;
                sent_ = 0;
            } else if (frames_.size() > 1 && sent_ >= repeats_[frame_]) {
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

    static constexpr int kOda = 16;  // not group types: the turns of the announcements and of the free groups
    static constexpr int kFree = 17;

    RdsProfile profile_;
    RdsConfig config_;
    bool muted_ = false;
    std::deque<RdsFreeGroup> waiting_;
    bool last_waiting_ = false;
    bool sequence_oda_turn_ = false;
    std::size_t free_at_ = 0;
    std::size_t oda_at_ = 0;
    bool configured_ = false;
    bool signal_stereo_ = true;

    std::vector<std::string> frames_;
    std::vector<std::string> next_frames_;
    std::vector<int> repeats_;       // of each frame of frames_
    std::vector<int> next_repeats_;
    bool frames_changed_ = false;
    std::size_t frame_ = 0;
    int sent_ = 0;
    int segment_ = 0;

    std::vector<std::uint16_t> af_;
    std::size_t af_at_ = 0;

    std::string text_;
    int text_segment_ = 0;
    bool ab_ = false;

    std::string ptyn_;
    int ptyn_segment_ = 0;
    bool ptyn_ab_ = false;
    std::string item_;
    std::pair<RdsTag, RdsTag> tags_;
    bool toggle_ = false;
    unsigned plus_sent_ = 0;
    std::string long_ps_;
    int long_segment_ = 0;
    std::vector<std::pair<unsigned, unsigned>> codes_;  // variant and value of the 1A groups
    std::size_t code_at_ = 0;
    std::size_t extra_at_ = 0;
    std::size_t sequence_at_ = 0;

    std::vector<std::pair<std::size_t, std::pair<unsigned, std::uint16_t>>> eon_;
    std::size_t eon_at_ = 0;
    std::deque<RdsOtherNetwork> urgent_;

    std::optional<std::uint64_t> minute_;
    int slot_ = 0;

    std::vector<RdsTmcWords> tmc_queue_;  // what is left of the message being sent
    std::size_t tmc_at_ = 0;
    std::size_t tmc_turn_ = 0;
    std::size_t tmc_announced_ = 0;
    unsigned tmc_announcements_ = 0;
    std::size_t tmc_message_ = 0;
    int since_tmc_ = 0;
    std::size_t ews_at_ = 0;
    int since_ews_ = kRdsEwsEvery;
    std::uint64_t warned_ = 0;  // groups sent since the alarm or the test began
    RdsAlarm expired_ = RdsAlarm::kOff;
    std::uint8_t asked_pty_ = 0;  // the programme type of the settings, under that of a warning
};

}  // namespace nexuswave::dsp
