// NEXUSWAVE-NODE-MONITOR - alarm thresholds read from a configuration file and the chain status they feed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>

#include "reading.hpp"

namespace nexuswave {

// Order matters: a higher value is a worse status, and "unknown" (no usable reading) counts as worse than a warning
// because a value nobody can see must not look healthy.
enum class Status { kOk = 0, kWarn = 1, kUnknown = 2, kAlarm = 3 };

inline const char* status_name(Status status) {
    switch (status) {
        case Status::kOk:
            return "ok";
        case Status::kWarn:
            return "warn";
        case Status::kUnknown:
            return "unknown";
        case Status::kAlarm:
            return "alarm";
    }
    return "unknown";
}

// Inside [warn_low, warn_high] the value is fine; outside it but inside [alarm_low, alarm_high] it is a warning;
// beyond the alarm limits it is an alarm. The limits themselves belong to the milder status.
struct Band {
    float alarm_low = 0.0F;
    float warn_low = 0.0F;
    float warn_high = 0.0F;
    float alarm_high = 0.0F;

    bool ordered() const {
        return alarm_low <= warn_low && warn_low <= warn_high && warn_high <= alarm_high;
    }
};

struct Thresholds {
    Band level_dbfs;      // audio level, dB relative to full scale
    Band pilot_percent;   // stereo pilot injection, percent of total deviation
    Band rds_percent;     // RDS subcarrier injection, percent of total deviation
};

// An estimated value is never trusted enough to raise an alarm on its own: it is capped at a warning.
inline Status evaluate(const Reading& reading, const Band& band) {
    if (std::isnan(reading.value)) {
        return Status::kUnknown;
    }
    Status status = Status::kOk;
    if (reading.value < band.alarm_low || reading.value > band.alarm_high) {
        status = Status::kAlarm;
    } else if (reading.value < band.warn_low || reading.value > band.warn_high) {
        status = Status::kWarn;
    }
    if (status == Status::kAlarm && reading.origin == Origin::kEstimated) {
        status = Status::kWarn;
    }
    return status;
}

// What the chain status of the monitor is made of: one status per measurement and the worst of them.
struct ChainStatus {
    Status level = Status::kUnknown;
    Status pilot = Status::kUnknown;
    Status rds = Status::kUnknown;
    Status overall = Status::kUnknown;
};

inline Status worst(Status a, Status b) {
    return static_cast<int>(a) >= static_cast<int>(b) ? a : b;
}

// A missing reading is "unknown", never "ok".
inline ChainStatus evaluate_chain(const Thresholds& thresholds, const std::optional<Reading>& level,
                                  const std::optional<Reading>& pilot, const std::optional<Reading>& rds) {
    ChainStatus chain;
    chain.level = level ? evaluate(*level, thresholds.level_dbfs) : Status::kUnknown;
    chain.pilot = pilot ? evaluate(*pilot, thresholds.pilot_percent) : Status::kUnknown;
    chain.rds = rds ? evaluate(*rds, thresholds.rds_percent) : Status::kUnknown;
    chain.overall = worst(worst(chain.level, chain.pilot), chain.rds);
    return chain;
}

namespace detail {

inline std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return text.substr(begin, end - begin);
}

inline bool parse_float(const std::string& text, float& out) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    if (end == nullptr || *end != '\0' || !std::isfinite(value)) {
        return false;
    }
    out = value;
    return true;
}

}  // namespace detail

// Reads the "key = value" lines of the thresholds file. There are no hidden defaults: every key must be present, an
// unknown key is an error, and every band must be ordered. On failure `error` says why and `out` is left unchanged.
inline bool parse_thresholds(const std::string& text, Thresholds& out, std::string& error) {
    static const char* const kKeys[] = {
        "level_dbfs.alarm_low",    "level_dbfs.warn_low",    "level_dbfs.warn_high",    "level_dbfs.alarm_high",
        "pilot_percent.alarm_low", "pilot_percent.warn_low", "pilot_percent.warn_high", "pilot_percent.alarm_high",
        "rds_percent.alarm_low",   "rds_percent.warn_low",   "rds_percent.warn_high",   "rds_percent.alarm_high",
    };
    constexpr int kCount = 12;
    float values[kCount] = {};
    bool seen[kCount] = {};

    std::size_t position = 0;
    int line_number = 0;
    while (position <= text.size()) {
        std::size_t newline = text.find('\n', position);
        if (newline == std::string::npos) {
            newline = text.size();
        }
        const std::string line = detail::trim(text.substr(position, newline - position));
        position = newline + 1;
        ++line_number;
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            error = "line " + std::to_string(line_number) + ": expected key = value";
            return false;
        }
        const std::string key = detail::trim(line.substr(0, equals));
        const std::string value_text = detail::trim(line.substr(equals + 1));
        int index = -1;
        for (int i = 0; i < kCount; ++i) {
            if (key == kKeys[i]) {
                index = i;
            }
        }
        if (index < 0) {
            error = "line " + std::to_string(line_number) + ": unknown key " + key;
            return false;
        }
        if (seen[index]) {
            error = "line " + std::to_string(line_number) + ": repeated key " + key;
            return false;
        }
        if (!detail::parse_float(value_text, values[index])) {
            error = "line " + std::to_string(line_number) + ": " + key + " is not a number";
            return false;
        }
        seen[index] = true;
    }
    for (int i = 0; i < kCount; ++i) {
        if (!seen[i]) {
            error = std::string("missing key ") + kKeys[i];
            return false;
        }
    }
    Thresholds parsed;
    parsed.level_dbfs = Band{values[0], values[1], values[2], values[3]};
    parsed.pilot_percent = Band{values[4], values[5], values[6], values[7]};
    parsed.rds_percent = Band{values[8], values[9], values[10], values[11]};
    if (!parsed.level_dbfs.ordered()) {
        error = "level_dbfs: limits are not ordered alarm_low <= warn_low <= warn_high <= alarm_high";
        return false;
    }
    if (!parsed.pilot_percent.ordered()) {
        error = "pilot_percent: limits are not ordered alarm_low <= warn_low <= warn_high <= alarm_high";
        return false;
    }
    if (!parsed.rds_percent.ordered()) {
        error = "rds_percent: limits are not ordered alarm_low <= warn_low <= warn_high <= alarm_high";
        return false;
    }
    out = parsed;
    error.clear();
    return true;
}

}  // namespace nexuswave
