// NEXUSWAVE-AUDIO-DSP - what is on air: the settings of the station and, over them, the timetable, "now playing" and UECP.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Order of precedence, from the lowest: settings of the station, timetable, now playing, UECP. New settings of the
// station drop what the inputs had given. Each of the three is off unless the settings switch it on. Nothing here opens
// a connection and nothing is locked: the program that uses it from more than one thread has to.

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "rds_config.hpp"
#include "rds_now_playing.hpp"
#include "rds_scheduler.hpp"
#include "rds_uecp.hpp"

namespace nexuswave::dsp {

// What UECP has set; what has no value stays as the station has it.
struct RdsRemote {
    std::optional<std::uint16_t> pi;
    std::optional<std::string> ps;
    std::optional<std::string> radio_text;
    std::optional<std::string> ptyn;
    std::optional<bool> tp;
    std::optional<bool> ta;
    std::optional<bool> music;
    std::optional<std::uint8_t> di;
    std::optional<std::uint8_t> pty;
    std::optional<std::vector<int>> af;
    std::optional<std::vector<int>> sequence;
    std::optional<bool> clock;
    std::optional<int> clock_offset;
    std::optional<int> ecc;
    std::optional<int> lic;
};

struct RdsUecpResult {
    std::uint32_t accepted = 0;  // frames whose elements were taken
    std::uint32_t refused = 0;   // frames whose elements broke a rule: none of them is used
    std::uint32_t ignored = 0;   // elements not used: not supported, another programme or not allowed
};

// The entry of the timetable that holds at a local time: 0 Monday to 6 Sunday and the minute of the day.
inline const RdsSlot* rds_slot_at(const std::vector<RdsSlot>& slots, int day, int minute) {
    for (const RdsSlot& slot : slots) {
        if (!slot.on) continue;
        const auto on_day = [&slot](int d) { return slot.days.find(static_cast<char>('1' + d)) != std::string::npos; };
        bool holds = false;
        if (slot.from == slot.to) {
            holds = on_day(day);
        } else if (slot.from < slot.to) {
            holds = on_day(day) && minute >= slot.from && minute < slot.to;
        } else {  // past midnight: the day is the one it started
            holds = (on_day(day) && minute >= slot.from) || (on_day((day + 6) % 7) && minute < slot.to);
        }
        if (holds) return &slot;
    }
    return nullptr;
}

// Whether an IPv4 address (in host byte order) is of a local network: private (10/8, 172.16/12, 192.168/16), link-local
// (169.254/16) or loopback (127/8). The TCP inputs take no connection from anywhere else.
inline bool rds_local_address(std::uint32_t address) {
    return (address >> 24) == 10 || (address >> 24) == 127 || (address >> 20) == 0xAC1 || (address >> 16) == 0xC0A8 ||
           (address >> 16) == 0xA9FE;
}

class RdsLive {
public:
    explicit RdsLive(RdsScheduler& scheduler) : scheduler_(scheduler) {}

    RdsScheduler& scheduler() { return scheduler_; }
    const RdsConfig& base() const { return base_; }

    // New settings of the station; the same answer as RdsScheduler::set_config.
    std::vector<std::string> apply(const RdsConfig& config) {
        std::vector<std::string> errors = rds_validate(config);
        if (!errors.empty()) return errors;
        base_ = config;
        remote_ = RdsRemote{};
        item_ = RdsNowPlaying{};
        configured_ = true;
        scheduler_.rearm_warning();
        scheduler_.set_muted(false);
        slot_ = slot_now(base_.clock_offset);
        refresh();
        return errors;
    }

    // Follows the timetable and lets an old "now playing" item go. utc_seconds is nothing while the time is not known:
    // then no entry of the timetable holds. seconds is any clock that only goes forward.
    void tick(std::optional<std::uint64_t> utc_seconds, std::uint64_t seconds) {
        utc_ = utc_seconds;
        seconds_ = seconds;
        if (!configured_) return;
        const int hold = base_.inputs.now_playing_hold;
        const bool gone = !item_.empty() && hold > 0 && seconds_ - item_since_ >= static_cast<std::uint64_t>(hold);
        if (gone) item_ = RdsNowPlaying{};
        const RdsSlot* slot = slot_now(remote_.clock_offset.value_or(base_.clock_offset));
        if (gone || slot != slot_) {
            slot_ = slot;
            refresh();
        }
    }

    // A line of the "now playing" input. False when the input is off or the line is too long.
    bool now_playing(const std::string& line) {
        if (!configured_ || !base_.inputs.now_playing || line.size() > kRdsMaxLine) return false;
        item_ = rds_now_playing_line(line);
        item_since_ = seconds_;
        // A newer item takes the place of a RadioText that came by UECP before it.
        remote_.radio_text.reset();
        refresh();
        return true;
    }

    // Bytes received from a UECP source; reader keeps what is left of a frame between two calls.
    RdsUecpResult uecp(UecpReader& reader, const std::uint8_t* data, std::size_t size) {
        RdsUecpResult result;
        if (!configured_ || !base_.inputs.uecp) return result;
        UecpFrame frame;
        for (std::size_t i = 0; i < size; ++i) {
            if (reader.push(data[i], frame) && addressed(frame)) use(frame, result);
        }
        return result;
    }

    // What the settings in use now are, after every layer.
    const RdsConfig& effective() const { return scheduler_.config(); }
    bool item_on_air() const { return !item_.empty(); }

private:
    bool addressed(const UecpFrame& frame) const {
        const RdsInputs& in = base_.inputs;
        return (frame.site == 0 || in.uecp_site == 0 || frame.site == static_cast<unsigned>(in.uecp_site)) &&
               (frame.encoder == 0 || in.uecp_encoder == 0 || frame.encoder == static_cast<unsigned>(in.uecp_encoder));
    }

    // The settings with the three layers.
    RdsConfig compose(const RdsRemote& remote) const {
        RdsConfig config = base_;
        {
            const RdsSlot* slot = slot_now(remote.clock_offset.value_or(base_.clock_offset));
            if (slot != nullptr) {
                if (!slot->ps.empty()) set_name(config, slot->ps);
                if (!slot->radio_text.empty()) set_text(config, slot->radio_text);
                if (!slot->ptyn.empty()) config.ptyn = slot->ptyn;
                if (!slot->long_ps.empty()) config.long_ps = slot->long_ps;
                if (slot->pty >= 0) config.pty = static_cast<std::uint8_t>(slot->pty);
                if (slot->tp >= 0) config.tp = slot->tp == 1;
                if (slot->ta >= 0) config.ta = slot->ta == 1;
                if (slot->music >= 0) config.music = slot->music == 1;
            }
        }
        const std::string playing = rds_now_playing_text(base_.inputs.now_playing_format, item_);
        if (base_.inputs.now_playing && !playing.empty()) {
            set_text(config, playing);
            if (base_.inputs.now_playing_rtplus) tag(config);
        }
        if (remote.pi) config.pi = *remote.pi;
        if (remote.ps) set_name(config, *remote.ps);
        if (remote.radio_text) set_text(config, *remote.radio_text);
        if (remote.ptyn) config.ptyn = *remote.ptyn;
        if (remote.tp) config.tp = *remote.tp;
        if (remote.ta) config.ta = *remote.ta;
        if (remote.music) config.music = *remote.music;
        if (remote.di) {
            config.stereo = (*remote.di & 1U) != 0;
            config.artificial_head = (*remote.di & 2U) != 0;
            config.compressed = (*remote.di & 4U) != 0;
            config.dynamic_pty = (*remote.di & 8U) != 0;
        }
        if (remote.pty) config.pty = *remote.pty;
        if (remote.af) config.af = *remote.af;
        if (remote.sequence) config.sequence = *remote.sequence;
        if (remote.clock) config.clock = *remote.clock;
        if (remote.clock_offset) config.clock_offset = *remote.clock_offset;
        if (remote.ecc) config.ecc = *remote.ecc;
        if (remote.lic) config.lic = *remote.lic;
        return config;
    }

    // The entry of the timetable that holds now, with the local offset in half hours.
    const RdsSlot* slot_now(int offset) const {
        if (!base_.schedule || !utc_.has_value()) return nullptr;
        const std::uint64_t local = *utc_ + static_cast<std::uint64_t>(static_cast<std::int64_t>(offset) * 1800);
        const int day = static_cast<int>((local / 86400U + 3U) % 7U);  // 1970-01-01 was a Thursday
        return rds_slot_at(base_.slots, day, static_cast<int>((local / 60U) % 1440U));
    }

    static void set_name(RdsConfig& config, const std::string& name) {
        config.ps = name;
        config.scroll = false;
        config.framed = false;
    }

    // The tags of the old text would point into the new one.
    static void set_text(RdsConfig& config, const std::string& text) {
        config.radio_text = text;
        config.rtplus_title.clear();
        config.rtplus_artist.clear();
    }

    // Only what is whole inside the RadioText can be tagged.
    void tag(RdsConfig& config) const {
        const bool title = !item_.title.empty() && config.radio_text.find(item_.title) != std::string::npos;
        const bool artist = !item_.artist.empty() && config.radio_text.find(item_.artist) != std::string::npos;
        config.rtplus_title = title ? item_.title : "";
        config.rtplus_artist = artist ? item_.artist : "";
        std::string codes;
        if (title && artist && rds_encode_text(item_.artist, codes) && codes.size() > kRdsMaxArtist) config.rtplus_artist.clear();
    }

    void refresh() { scheduler_.set_config(compose(remote_)); }  // refused settings leave the ones on air

    void use(const UecpFrame& frame, RdsUecpResult& result) {
        const UecpElements elements = uecp_elements(frame.message);
        if (!elements.complete) ++result.ignored;
        RdsRemote remote = remote_;
        std::optional<bool> output;
        std::vector<RdsFreeGroup> once;
        for (const UecpElement& element : elements.list) {
            const bool mine = (element.dsn <= 1) && (element.psn <= 0 || element.psn == base_.inputs.uecp_psn);
            if (!mine || !take_element(element, remote, output, once)) ++result.ignored;
        }
        const RdsConfig config = compose(remote);
        if (!rds_validate(config).empty()) {
            ++result.refused;
            return;
        }
        remote_ = remote;
        scheduler_.set_config(config);
        if (output) scheduler_.set_muted(!*output);
        for (const RdsFreeGroup& group : once) {
            if (!scheduler_.send_once(group)) ++result.ignored;
        }
        ++result.accepted;
    }

    // Puts one element into the layer. False when it is not used.
    bool take_element(const UecpElement& element, RdsRemote& remote, std::optional<bool>& output, std::vector<RdsFreeGroup>& once) const {
        const std::string& data = element.data;
        const auto byte = [&data](std::size_t i) { return static_cast<unsigned>(static_cast<unsigned char>(data[i])); };
        const auto trimmed = [](std::string codes) {
            while (!codes.empty() && codes.back() == ' ') codes.pop_back();
            return rds_decode_text(codes);
        };
        switch (element.code) {
            case kUecpPi:
                if (!base_.inputs.uecp_pi) return false;
                remote.pi = static_cast<std::uint16_t>((byte(0) << 8) | byte(1));
                return true;
            case kUecpPs:
                remote.ps = trimmed(data);
                return true;
            case kUecpPtyn:
                remote.ptyn = trimmed(data);
                return true;
            case kUecpTaTp:
                remote.ta = (byte(0) & 1U) != 0;
                remote.tp = (byte(0) & 2U) != 0;
                return true;
            case kUecpDi:
                remote.di = static_cast<std::uint8_t>(byte(0) & 0x0FU);
                return true;
            case kUecpMs:
                remote.music = (byte(0) & 1U) != 0;
                return true;
            case kUecpPty:
                if (byte(0) > 31) return false;
                remote.pty = static_cast<std::uint8_t>(byte(0));
                return true;
            case kUecpRadioText: {
                // No data empties the buffer. The first byte holds the A/B flag and repetitions, which the engine decides.
                std::string text = data.empty() ? "" : data.substr(1, kRdsTextLength);
                text = text.substr(0, text.find('\r'));
                remote.radio_text = trimmed(text);
                return true;
            }
            case kUecpAf: {
                // Start address (2), then the codes of one list sent with method A, ended by 0.
                if (data.size() < 2 || byte(0) != 0 || byte(1) != 0) return false;
                std::vector<int> list;
                for (std::size_t i = 2; i < data.size() && byte(i) != 0; ++i) {
                    if (byte(i) >= 1 && byte(i) <= 204) list.push_back(875 + static_cast<int>(byte(i)));
                }
                remote.af = list;
                return true;
            }
            case kUecpSequence: {
                std::vector<int> list;
                for (std::size_t i = 0; i < data.size(); ++i) {
                    if ((byte(i) & 1U) == 0 && byte(i) <= 30) list.push_back(static_cast<int>(byte(i) >> 1));
                }
                remote.sequence = list;
                return true;
            }
            case kUecpSlowLabelling: {
                const unsigned variant = (byte(0) >> 4) & 7U;
                if (variant == 0) remote.ecc = static_cast<int>(byte(1));
                else if (variant == 3) remote.lic = static_cast<int>(byte(1) & 0x7FU);
                else return false;
                return true;
            }
            case kUecpClockOn:
                remote.clock = byte(0) != 0;
                return true;
            case kUecpClock: {
                // Date and time are not taken: the node keeps its own. Only the local offset is, sign and half hours.
                const int half_hours = static_cast<int>(byte(7) & 0x1FU);
                remote.clock_offset = (byte(7) & 0x20U) != 0 ? -half_hours : half_hours;
                return true;
            }
            case kUecpRdsOn:
                output = byte(0) != 0;
                return true;
            case kUecpFreeGroup: {
                // Group type code, buffer configuration (not used: sent once), five bits of block B, blocks C and D.
                RdsFreeGroup group;
                group.type = static_cast<int>((byte(0) >> 1) & 0x0FU);
                group.version_b = (byte(0) & 1U) != 0;
                group.low = static_cast<int>(byte(2) & 0x1FU);
                group.c = static_cast<int>((byte(3) << 8) | byte(4));
                group.d = static_cast<int>((byte(5) << 8) | byte(6));
                once.push_back(group);
                return true;
            }
            default:
                return false;
        }
    }

    RdsScheduler& scheduler_;
    RdsConfig base_;
    RdsRemote remote_;
    RdsNowPlaying item_;
    std::uint64_t item_since_ = 0;
    std::uint64_t seconds_ = 0;
    std::optional<std::uint64_t> utc_;
    const RdsSlot* slot_ = nullptr;  // of base_.slots, the one on air
    bool configured_ = false;
};

}  // namespace nexuswave::dsp
