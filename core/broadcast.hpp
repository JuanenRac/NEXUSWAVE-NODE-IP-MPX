// NEXUSWAVE-NODE-MONITOR - frequency deviation, silence, the report of a period and the telemetry message.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstdio>
#include <optional>
#include <string>

#include "thresholds.hpp"

namespace nexuswave {

// The settings of config/broadcast.conf. Every key is required.
struct BroadcastSettings {
    float deviation_warn_khz = 0.0F;
    float deviation_alarm_khz = 0.0F;
    float silence_threshold_dbfs = 0.0F;
    float silence_after_s = 0.0F;
};

// Same strictness as the thresholds file. On failure `error` says why and `out` is left unchanged.
inline bool parse_broadcast_settings(const std::string& text, BroadcastSettings& out, std::string& error) {
    static const char* const kKeys[] = {"deviation_khz.warn_high", "deviation_khz.alarm_high", "silence.threshold_dbfs",
                                        "silence.after_s"};
    constexpr int kCount = 4;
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
        const std::string key = equals == std::string::npos ? line : detail::trim(line.substr(0, equals));
        int index = -1;
        for (int i = 0; i < kCount; ++i) {
            if (key == kKeys[i]) {
                index = i;
            }
        }
        if (equals == std::string::npos || index < 0 || seen[index] ||
            !detail::parse_float(detail::trim(line.substr(equals + 1)), values[index])) {
            error = "line " + std::to_string(line_number) + ": not a setting, repeated or not a number";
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
    if (values[0] < 0.0F || values[1] < values[0] || values[3] < 0.0F) {
        error = "limits out of order or negative";
        return false;
    }
    out = BroadcastSettings{values[0], values[1], values[2], values[3]};
    error.clear();
    return true;
}

// Peak deviation of the carrier: only too much of it is a fault here (silence covers too little).
inline Status evaluate_deviation(const Reading& reading, const BroadcastSettings& settings) {
    return evaluate(reading, Band{0.0F, 0.0F, settings.deviation_warn_khz, settings.deviation_alarm_khz});
}

// Silence is a level under the threshold that lasts. The caller is the clock. A missing or unusable level is not
// silence: it is unknown, and it starts the wait again.
class SilenceDetector {
public:
    explicit SilenceDetector(const BroadcastSettings& settings)
        : threshold_(settings.silence_threshold_dbfs), after_s_(settings.silence_after_s) {}

    Status update(const std::optional<Reading>& level, double now_s) {
        if (!level || std::isnan(level->value)) {
            since_.reset();
            return Status::kUnknown;
        }
        if (level->value >= threshold_) {
            since_.reset();
            return Status::kOk;
        }
        if (!since_) {
            since_ = now_s;
        }
        return now_s - *since_ >= static_cast<double>(after_s_) ? Status::kAlarm : Status::kOk;
    }

private:
    float threshold_;
    float after_s_;
    std::optional<double> since_;
};

// Range and mean of one measurement over a period. Values that are not finite are not counted.
struct Statistics {
    unsigned long count = 0;
    float minimum = 0.0F;
    float maximum = 0.0F;
    double sum = 0.0;

    void add(float value) {
        if (!std::isfinite(value)) {
            return;
        }
        minimum = count == 0 || value < minimum ? value : minimum;
        maximum = count == 0 || value > maximum ? value : maximum;
        sum += static_cast<double>(value);
        ++count;
    }

    double mean() const { return count == 0 ? 0.0 : sum / static_cast<double>(count); }
};

struct Measurements {
    std::optional<Reading> level_dbfs;
    std::optional<Reading> deviation_khz;
    std::optional<Reading> pilot_percent;
    std::optional<Reading> rds_percent;
};

namespace detail {

inline void add_metric(std::string& metrics, const char* name, const std::optional<Reading>& reading) {
    if (!reading || !std::isfinite(reading->value)) {
        return;  // what cannot be measured is left out, never sent as zero
    }
    char text[96];
    std::snprintf(text, sizeof(text), "%s\"%s\":%.3f", metrics.empty() ? "" : ",", name,
                  static_cast<double>(reading->value));
    metrics += text;
}

}  // namespace detail

// The audio.mpx.status message of the contract, with a telemetry payload. `node_id` follows the contract (lower case
// letters, digits and hyphens), so nothing in it has to be escaped.
inline std::string telemetry_message(const std::string& node_id, unsigned long long sequence,
                                     unsigned long long timestamp_ms, const Measurements& measurements) {
    std::string metrics;
    detail::add_metric(metrics, "level_dbfs", measurements.level_dbfs);
    detail::add_metric(metrics, "deviation_khz", measurements.deviation_khz);
    detail::add_metric(metrics, "pilot_percent", measurements.pilot_percent);
    detail::add_metric(metrics, "rds_percent", measurements.rds_percent);
    return "{\"schema_version\":\"0.0.1\",\"msg_type\":\"audio.mpx.status\",\"msg_id\":\"" + node_id + "-" +
           std::to_string(sequence) + "\",\"timestamp_ms\":" + std::to_string(timestamp_ms) + ",\"source\":\"" + node_id +
           "\",\"payload\":{\"node_id\":\"" + node_id + "\",\"metrics\":{" + metrics + "}}}";
}

}  // namespace nexuswave
