// NEXUSWAVE-NODE-IP-MPX - status of the audio chain that the node would publish, as JSON.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The fields are the ones of ChainNode in the server contract (GET /api/v1/chain). This is a model only: nothing here opens a
// socket or publishes a message. The text is built without the locale of the program, so the decimal point is always a point.
// The model and its text are the same as in NEXUSWAVE-AUDIO-DSP (core/chain_status.hpp); when that header reaches the copy of
// the library in core/dsp, this file keeps only make_chain_status.

#pragma once

#include <cmath>
#include <cstdint>
#include <string>

#include "rtp_receiver.hpp"

namespace nexuswave {

// Largest counter that a JSON reader that keeps numbers as doubles still reads exactly.
constexpr std::uint64_t kChainCounterMax = 9007199254740991ULL;
// Level reported for silence, in dB relative to full scale.
constexpr double kSilenceDbfs = -120.0;

struct ChainStatus {
    std::string node_id;               // lower case letters, digits and hyphens, up to 63 characters
    double level_dbfs = kSilenceDbfs;  // audio level in dB relative to full scale, never above zero
    double clock_drift_ppm = 0.0;      // drift between the clock of the source and the clock of the output
    std::uint64_t rtp_received = 0;
    std::uint64_t rtp_lost = 0;
    std::uint64_t rtp_reordered = 0;
    bool limiter_enabled = false;      // the limiter is off by default
    bool limiter_active = false;       // reducing the peaks right now; never true when it is not enabled
    std::string rds_pi;                // four hexadecimal digits in upper case
    std::string rds_ps;                // up to eight printable ASCII characters; empty when there is none
    std::uint64_t updated_ms = 0;      // milliseconds since the Unix epoch
};

// Level of a linear peak or RMS value (1.0 is full scale) in dB relative to full scale; silence and anything that is not a
// positive finite number give kSilenceDbfs, and a value above full scale is reported as 0.
inline double level_to_dbfs(double linear) {
    if (!(linear > 0.0) || !std::isfinite(linear)) {
        return kSilenceDbfs;
    }
    const double db = 20.0 * std::log10(linear);
    return db > 0.0 ? 0.0 : (db < kSilenceDbfs ? kSilenceDbfs : db);
}

inline bool chain_node_id_is_valid(const std::string& id) {
    if (id.empty() || id.size() > 63) {
        return false;
    }
    for (std::size_t i = 0; i < id.size(); ++i) {
        const char c = id[i];
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!(alnum || (c == '-' && i > 0))) {
            return false;
        }
    }
    return true;
}

// True when the status can be written as the contract says.
inline bool chain_status_is_valid(const ChainStatus& status) {
    if (!chain_node_id_is_valid(status.node_id)) {
        return false;
    }
    if (!std::isfinite(status.level_dbfs) || status.level_dbfs > 0.0 || status.level_dbfs < -1.0e6) {
        return false;
    }
    if (!std::isfinite(status.clock_drift_ppm) || std::fabs(status.clock_drift_ppm) > 1.0e6) {
        return false;
    }
    if (status.rtp_received > kChainCounterMax || status.rtp_lost > kChainCounterMax || status.rtp_reordered > kChainCounterMax ||
        status.updated_ms > kChainCounterMax) {
        return false;
    }
    if (status.limiter_active && !status.limiter_enabled) {
        return false;
    }
    if (status.rds_pi.size() != 4) {
        return false;
    }
    for (const char c : status.rds_pi) {
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }
    if (status.rds_ps.size() > 8) {
        return false;
    }
    for (const char c : status.rds_ps) {
        if (c < 0x20 || c > 0x7E) {
            return false;
        }
    }
    return true;
}

namespace detail {

// A number with two decimals, written without the locale.
inline void append_fixed2(std::string& out, double value) {
    const double scaled = std::round(std::fabs(value) * 100.0);
    const std::uint64_t hundredths = static_cast<std::uint64_t>(scaled);
    if (value < 0.0 && hundredths != 0) {
        out += '-';
    }
    out += std::to_string(hundredths / 100);
    out += '.';
    const std::uint64_t cents = hundredths % 100;
    out += static_cast<char>('0' + cents / 10);
    out += static_cast<char>('0' + cents % 10);
}

inline void append_text(std::string& out, const std::string& text) {
    out += '"';
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    out += '"';
}

}  // namespace detail

// Writes the status as one JSON object. Returns false, and leaves out untouched, when the status is not valid.
inline bool chain_status_to_json(const ChainStatus& status, std::string& out) {
    if (!chain_status_is_valid(status)) {
        return false;
    }
    std::string text = "{\"node_id\":";
    detail::append_text(text, status.node_id);
    text += ",\"level_dbfs\":";
    detail::append_fixed2(text, status.level_dbfs);
    text += ",\"clock_drift_ppm\":";
    detail::append_fixed2(text, status.clock_drift_ppm);
    text += ",\"rtp\":{\"received\":" + std::to_string(status.rtp_received) + ",\"lost\":" + std::to_string(status.rtp_lost) +
            ",\"reordered\":" + std::to_string(status.rtp_reordered) + "}";
    text += std::string(",\"peak_limiter\":{\"enabled\":") + (status.limiter_enabled ? "true" : "false") +
            ",\"active\":" + (status.limiter_active ? "true" : "false") + "}";
    text += ",\"rds\":{\"pi\":";
    detail::append_text(text, status.rds_pi);
    text += ",\"ps\":";
    detail::append_text(text, status.rds_ps);
    text += "},\"updated_ms\":" + std::to_string(status.updated_ms) + "}";
    out = text;
    return true;
}

// The status of the node from what it counts: the packets handed to the audio input, those that were lost and those that came
// late (RtpCounters), the speed correction of the stream buffer as the clock drift, and the state of the limiter. The level is a
// linear peak or RMS value, 1.0 being full scale. The limiter cannot be active when it is off.
inline ChainStatus make_chain_status(const std::string& node_id, double level, const RtpCounters& rtp, double clock_drift_ppm,
                                     bool limiter_enabled, bool limiter_active, std::uint16_t programme_id,
                                     const std::string& programme_name, std::uint64_t now_ms) {
    static const char kDigits[] = "0123456789ABCDEF";
    ChainStatus status;
    status.node_id = node_id;
    status.level_dbfs = level_to_dbfs(level);
    status.clock_drift_ppm = clock_drift_ppm;
    status.rtp_received = rtp.packets;
    status.rtp_lost = rtp.lost;
    status.rtp_reordered = rtp.reordered;
    status.limiter_enabled = limiter_enabled;
    status.limiter_active = limiter_enabled && limiter_active;
    status.rds_pi = {kDigits[(programme_id >> 12) & 0xF], kDigits[(programme_id >> 8) & 0xF], kDigits[(programme_id >> 4) & 0xF],
                     kDigits[programme_id & 0xF]};
    status.rds_ps = programme_name;
    status.updated_ms = now_ms;
    return status;
}

}  // namespace nexuswave
