// NEXUSWAVE-AUDIO-DSP - named profiles of the audio processor, as text.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
//     NXPROC 1
//     name = evening
//     agc = on
//     ...
//     end
//
// A setting that is not written keeps its safe default. Anything else (an unknown or repeated key, a value out of range or not a
// number, no "end" line) refuses the whole text, so a damaged profile is never half applied. The numbers are read and written
// without the locale of the program.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstring>
#include <set>
#include <string>

#include "audio_processor.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kMaxProfileBytes = 4096;

// Lower case letters, digits, hyphen and underscore, 1 to 32: safe as a file name.
inline bool profile_name_is_valid(const std::string& name) {
    if (name.empty() || name.size() > 32) {
        return false;
    }
    for (const char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
            return false;
        }
    }
    return true;
}

struct ProcessorProfile {
    std::string name = "safe";
    ProcessorSettings settings;
};

constexpr const char* kBuiltInProfiles[] = {"safe", "speech", "music"};

// The profiles that come with the library. false for any other name. They are starting points, not tuned on real programmes.
inline bool built_in_profile(const std::string& name, ProcessorProfile& out) {
    ProcessorProfile profile;
    profile.name = name;
    ProcessorSettings& s = profile.settings;
    if (name == "speech") {
        s.agc.enabled = true;
        s.multiband_enabled = true;
        s.bands[0] = BandSettings{-20.0F, 3.0F, 20.0F, 200.0F, 0.0F};
        s.bands[1] = BandSettings{-18.0F, 2.5F, 8.0F, 120.0F, 2.0F};
        s.bands[2] = BandSettings{-22.0F, 3.0F, 3.0F, 80.0F, 1.0F};
    } else if (name == "music") {
        s.agc.enabled = true;
        s.agc.max_boost_db = 6.0F;
        s.agc.release_ms = 6000.0F;
        s.multiband_enabled = true;
        s.bands[0] = BandSettings{-16.0F, 2.0F, 30.0F, 250.0F, 1.0F};
        s.bands[1] = BandSettings{-18.0F, 1.5F, 20.0F, 200.0F, 1.0F};
        s.bands[2] = BandSettings{-20.0F, 2.0F, 5.0F, 100.0F, 1.0F};
    } else if (name != "safe") {
        return false;
    }
    out = profile;
    return true;
}

namespace detail {

// A plain decimal number: sign, digits, and a point with more digits. No exponent, no spaces, at most 15 characters.
inline bool parse_decimal(const std::string& text, float& out) {
    if (text.empty() || text.size() > 15) {
        return false;
    }
    std::size_t at = text[0] == '-' || text[0] == '+' ? 1 : 0;
    double value = 0.0;
    double place = 1.0;
    bool digits = false;
    bool point = false;
    for (; at < text.size(); ++at) {
        const char c = text[at];
        if (c >= '0' && c <= '9') {
            value = value * 10.0 + (c - '0');
            place = point ? place * 10.0 : place;
            digits = true;
        } else if (c == '.' && !point) {
            point = true;
        } else {
            return false;
        }
    }
    if (!digits) {
        return false;
    }
    value /= place;
    out = static_cast<float>(text[0] == '-' ? -value : value);
    return true;
}

struct ProfileWriter {
    std::string& out;
    void operator()(const char* name, const bool& value) { out += std::string(name) + " = " + (value ? "on" : "off") + "\n"; }
    void operator()(const char* name, const float& value, float, float) {
        out += std::string(name) + " = ";
        append_fixed2(out, value);
        out += '\n';
    }
};

struct ProfileReader {
    const std::string& key;
    const std::string& value;
    bool found = false;
    bool ok = false;
    void operator()(const char* name, bool& target) {
        if (key != name) {
            return;
        }
        found = true;
        ok = value == "on" || value == "off";
        if (ok) {
            target = value == "on";
        }
    }
    void operator()(const char* name, float& target, float lowest, float highest) {
        if (key != name) {
            return;
        }
        found = true;
        float number = 0.0F;
        ok = parse_decimal(value, number) && number >= lowest && number <= highest;
        if (ok) {
            target = number;
        }
    }
};

inline std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r");
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

}  // namespace detail

// Writes the profile with two decimals per number. false, leaving out untouched, when the name or a setting is not valid.
inline bool profile_to_text(const ProcessorProfile& profile, std::string& out) {
    if (!profile_name_is_valid(profile.name) || !processor_settings_are_valid(profile.settings)) {
        return false;
    }
    std::string text = "NXPROC 1\nname = " + profile.name + "\n";
    visit_settings(profile.settings, detail::ProfileWriter{text});
    out = text + "end\n";
    return true;
}

// false, leaving out untouched, when the text is refused; error then says why.
inline bool profile_from_text(const std::string& text, ProcessorProfile& out, std::string* error = nullptr) {
    const auto refuse = [error](const std::string& why) {
        if (error != nullptr) {
            *error = why;
        }
        return false;
    };
    if (text.size() > kMaxProfileBytes) {
        return refuse("too long");
    }
    ProcessorProfile profile;
    profile.name.clear();
    std::set<std::string> seen;
    bool header = false;
    bool ended = false;
    for (std::size_t at = 0; at < text.size();) {
        std::size_t end = text.find('\n', at);
        end = end == std::string::npos ? text.size() : end;
        const std::string line = detail::trimmed(text.substr(at, end - at));
        at = end + 1;
        if (line.empty() || line[0] == '#') {
            continue;
        }
        if (ended) {
            return refuse("text after end");
        }
        if (!header) {
            if (line != "NXPROC 1") {
                return refuse("not a processor profile");
            }
            header = true;
            continue;
        }
        if (line == "end") {
            ended = true;
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            return refuse("line without =");
        }
        const std::string key = detail::trimmed(line.substr(0, equals));
        const std::string value = detail::trimmed(line.substr(equals + 1));
        if (!seen.insert(key).second) {
            return refuse("repeated key: " + key);
        }
        if (key == "name") {
            if (!profile_name_is_valid(value)) {
                return refuse("name not allowed");
            }
            profile.name = value;
            continue;
        }
        detail::ProfileReader reader{key, value};
        visit_settings(profile.settings, reader);
        if (!reader.found) {
            return refuse("unknown key: " + key);
        }
        if (!reader.ok) {
            return refuse("value not allowed: " + key);
        }
    }
    if (!ended) {
        return refuse("no end line");
    }
    if (profile.name.empty()) {
        return refuse("no name");
    }
    out = profile;
    return true;
}

}  // namespace nexuswave::dsp
