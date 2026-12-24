// NEXUSWAVE-AUDIO-DSP - the settings of the RDS of a station: model, strict validation and text form.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The same rules and the same text form are used by the editor of NEXUSWAVE-STUDIO (docs/RDS.md).

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "rds_charset.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kRdsPsLength = 8;
constexpr std::size_t kRdsTextLength = 64;  // RadioText and scrolling text
constexpr std::size_t kRdsMaxAf = 25;
constexpr std::size_t kRdsMaxOtherNetworks = 8;
constexpr std::size_t kRdsMaxMapped = 4;
constexpr std::size_t kRdsMaxFileBytes = 8192;

// Frequencies are whole tenths of MHz: 987 is 98.7 MHz. Alternative frequencies cover 87.6 to 107.9 MHz.
constexpr int kRdsLowestAf = 876;
constexpr int kRdsHighestAf = 1079;

// Clock offsets are half hours from UTC: -12:00 to +14:00.
constexpr int kRdsLowestOffset = -24;
constexpr int kRdsHighestOffset = 28;

// Another network announced by enhanced other networks (group 14). Texts are UTF-8.
struct RdsOtherNetwork {
    std::uint16_t pi = 0;
    std::string ps;
    bool tp = false;
    bool ta = false;
    std::uint8_t pty = 0;
    std::vector<int> af;
    std::vector<std::pair<int, int>> mapped;  // frequency of this station, frequency of the other network
};

struct RdsConfig {
    std::uint16_t pi = 0;
    std::string ps;                 // static name, up to eight characters
    bool scroll = false;            // send scroll_text in eight character frames instead of the static name
    std::string scroll_text;        // up to 64 characters
    int scroll_step = 1;            // characters the window moves each time, 1 to 8
    int scroll_repeat = 2;          // complete transmissions of each frame, 2 to 16
    std::string radio_text;         // up to 64 characters; empty sends no RadioText
    std::uint8_t pty = 0;
    bool tp = false;
    bool ta = false;
    bool music = true;
    bool stereo = true;
    bool artificial_head = false;
    bool compressed = false;
    bool dynamic_pty = false;
    std::vector<int> af;
    bool clock = false;
    int clock_offset = 0;           // half hours
    std::vector<RdsOtherNetwork> other_networks;
};

// The country code, the first of the four hexadecimal digits, is never zero.
inline bool rds_pi_valid(std::uint16_t pi) { return (pi >> 12) != 0; }

namespace rds_detail {

inline bool text_fits(const std::string& text, std::size_t maximum) {
    std::string codes;
    return rds_encode_text(text, codes) && codes.size() <= maximum;
}

inline bool af_list_valid(const std::vector<int>& list) {
    std::set<int> seen;
    for (const int frequency : list) {
        if (frequency < kRdsLowestAf || frequency > kRdsHighestAf || !seen.insert(frequency).second) {
            return false;
        }
    }
    return list.size() <= kRdsMaxAf;
}

}  // namespace rds_detail

// Every rule the settings break, as short codes; empty means they can be sent. Each code appears once.
inline std::vector<std::string> rds_validate(const RdsConfig& config) {
    std::vector<std::string> errors;
    const auto add = [&errors](const char* code) {
        if (std::find(errors.begin(), errors.end(), code) == errors.end()) {
            errors.push_back(code);
        }
    };
    if (!rds_pi_valid(config.pi)) add("pi_invalid");
    if (!rds_detail::text_fits(config.ps, kRdsPsLength)) add("ps_invalid");
    if (!rds_detail::text_fits(config.scroll_text, kRdsTextLength) || (config.scroll && config.scroll_text.empty())) {
        add("scroll_text_invalid");
    }
    if (config.scroll_step < 1 || config.scroll_step > 8) add("scroll_step_invalid");
    if (config.scroll_repeat < 2 || config.scroll_repeat > 16) add("scroll_repeat_invalid");
    if (!rds_detail::text_fits(config.radio_text, kRdsTextLength)) add("radiotext_invalid");
    if (config.pty > 31) add("pty_invalid");
    if (!rds_detail::af_list_valid(config.af)) add("af_invalid");
    if (config.clock_offset < kRdsLowestOffset || config.clock_offset > kRdsHighestOffset) add("clock_offset_invalid");
    if (config.other_networks.size() > kRdsMaxOtherNetworks) add("eon_too_many");
    std::set<std::uint16_t> seen;
    bool other_traffic = false;
    for (const RdsOtherNetwork& other : config.other_networks) {
        if (!rds_pi_valid(other.pi) || other.pi == config.pi || !seen.insert(other.pi).second) add("eon_pi_invalid");
        if (!rds_detail::text_fits(other.ps, kRdsPsLength)) add("eon_ps_invalid");
        if (other.pty > 31) add("eon_pty_invalid");
        if (other.ta && !other.tp) add("eon_ta_without_tp");
        if (!rds_detail::af_list_valid(other.af)) add("eon_af_invalid");
        if (other.mapped.size() > kRdsMaxMapped) add("eon_map_invalid");
        for (const auto& pair : other.mapped) {
            if (pair.first < kRdsLowestAf || pair.first > kRdsHighestAf || pair.second < kRdsLowestAf ||
                pair.second > kRdsHighestAf) {
                add("eon_map_invalid");
            }
        }
        other_traffic = other_traffic || other.tp;
    }
    // TA without TP says "I carry information about a station with traffic announcements": there must be one.
    if (config.ta && !config.tp && !other_traffic) add("ta_without_tp");
    return errors;
}

// The text form: one "key=value" per line, the first line "nexuswave-rds=1". The keys after "eon.pi" that start with
// "eon." belong to that network. An unknown or repeated key, or a value that cannot be read, refuses the whole text.
struct RdsParseResult {
    bool ok = false;
    int line = 0;  // line of the first problem, from 1
    RdsConfig config;
};

namespace rds_detail {

inline bool read_number(const std::string& text, int lowest, int highest, int& value) {
    const bool negative = !text.empty() && text[0] == '-';
    const std::size_t start = negative ? 1 : 0;
    if (text.size() == start || text.size() - start > 4) return false;
    int result = 0;
    for (std::size_t i = start; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        result = result * 10 + (text[i] - '0');
    }
    result = negative ? -result : result;
    if (result < lowest || result > highest) return false;
    value = result;
    return true;
}

inline bool read_flag(const std::string& text, bool& value) {
    if (text != "0" && text != "1") return false;
    value = text == "1";
    return true;
}

inline bool read_pi(const std::string& text, std::uint16_t& value) {
    if (text.size() != 4) return false;
    unsigned result = 0;
    for (const char c : text) {
        unsigned digit = 0;
        if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
        else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
        else return false;
        result = (result << 4) | digit;
    }
    value = static_cast<std::uint16_t>(result);
    return true;
}

// "98.7" is 987: two or three digits, a point and one decimal.
inline bool read_frequency(const std::string& text, int& value) {
    const std::size_t point = text.size() >= 2 ? text.size() - 2 : 0;
    if (text.size() < 4 || text.size() > 5 || text[point] != '.') return false;
    return read_number(text.substr(0, point) + text.substr(point + 1), 0, 9999, value) && text[0] != '-';
}

inline std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (std::size_t at = text.find(separator); at != std::string::npos; at = text.find(separator, start)) {
        parts.push_back(text.substr(start, at - start));
        start = at + 1;
    }
    parts.push_back(text.substr(start));
    return parts;
}

inline bool read_frequencies(const std::string& text, std::vector<int>& list) {
    list.clear();
    if (text.empty()) return true;
    for (const std::string& part : split(text, ',')) {
        int frequency = 0;
        if (!read_frequency(part, frequency) || list.size() > kRdsMaxAf) return false;
        list.push_back(frequency);
    }
    return true;
}

inline bool read_mapped(const std::string& text, std::vector<std::pair<int, int>>& list) {
    list.clear();
    if (text.empty()) return true;
    for (const std::string& part : split(text, ',')) {
        const std::vector<std::string> sides = split(part, '>');
        int tuned = 0;
        int other = 0;
        if (sides.size() != 2 || !read_frequency(sides[0], tuned) || !read_frequency(sides[1], other) ||
            list.size() > kRdsMaxMapped) {
            return false;
        }
        list.emplace_back(tuned, other);
    }
    return true;
}

inline bool apply_key(RdsConfig& config, const std::string& key, const std::string& value) {
    int number = 0;
    if (key == "pi") return read_pi(value, config.pi);
    if (key == "ps") { config.ps = value; return true; }
    if (key == "ps_mode") { config.scroll = value == "scroll"; return value == "scroll" || value == "static"; }
    if (key == "scroll_text") { config.scroll_text = value; return true; }
    if (key == "scroll_step") return read_number(value, -999, 999, config.scroll_step);
    if (key == "scroll_repeat") return read_number(value, -999, 999, config.scroll_repeat);
    if (key == "radiotext") { config.radio_text = value; return true; }
    if (key == "pty") {
        if (!read_number(value, 0, 255, number)) return false;
        config.pty = static_cast<std::uint8_t>(number);
        return true;
    }
    if (key == "tp") return read_flag(value, config.tp);
    if (key == "ta") return read_flag(value, config.ta);
    if (key == "music") return read_flag(value, config.music);
    if (key == "stereo") return read_flag(value, config.stereo);
    if (key == "artificial_head") return read_flag(value, config.artificial_head);
    if (key == "compressed") return read_flag(value, config.compressed);
    if (key == "dynamic_pty") return read_flag(value, config.dynamic_pty);
    if (key == "af") return read_frequencies(value, config.af);
    if (key == "clock") return read_flag(value, config.clock);
    if (key == "clock_offset") return read_number(value, -999, 999, config.clock_offset);
    return false;
}

inline bool apply_other_key(RdsOtherNetwork& other, const std::string& key, const std::string& value) {
    int number = 0;
    if (key == "eon.ps") { other.ps = value; return true; }
    if (key == "eon.tp") return read_flag(value, other.tp);
    if (key == "eon.ta") return read_flag(value, other.ta);
    if (key == "eon.pty") {
        if (!read_number(value, 0, 255, number)) return false;
        other.pty = static_cast<std::uint8_t>(number);
        return true;
    }
    if (key == "eon.af") return read_frequencies(value, other.af);
    if (key == "eon.map") return read_mapped(value, other.mapped);
    return false;
}

}  // namespace rds_detail

// Reads the text form. It does not validate: call rds_validate on the result.
inline RdsParseResult rds_parse(const std::string& text) {
    RdsParseResult result;
    if (text.size() > kRdsMaxFileBytes) return result;
    std::set<std::string> seen;
    std::set<std::string> seen_in_network;
    const std::vector<std::string> lines = rds_detail::split(text, '\n');
    bool header = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string line = lines[i];
        if (!line.empty() && line.back() == '\r') line.pop_back();
        result.line = static_cast<int>(i) + 1;
        if (line.empty()) continue;
        if (!header) {
            if (line != "nexuswave-rds=1") return result;
            header = true;
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) return result;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        auto& networks = result.config.other_networks;
        if (key == "eon.pi") {
            RdsOtherNetwork other;
            if (networks.size() >= kRdsMaxOtherNetworks || !rds_detail::read_pi(value, other.pi)) return result;
            networks.push_back(other);
            seen_in_network.clear();
        } else if (key.rfind("eon.", 0) == 0) {
            if (networks.empty() || !seen_in_network.insert(key).second ||
                !rds_detail::apply_other_key(networks.back(), key, value)) {
                return result;
            }
        } else if (!seen.insert(key).second || !rds_detail::apply_key(result.config, key, value)) {
            return result;
        }
    }
    result.ok = header;
    result.line = header ? 0 : 1;
    return result;
}

}  // namespace nexuswave::dsp
