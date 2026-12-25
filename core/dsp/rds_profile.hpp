// NEXUSWAVE-AUDIO-DSP - data profiles and programme name.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

namespace nexuswave::dsp {

enum class RdsProfile { kBasic, kAdvanced, kFull };

// The programme service name has exactly eight characters: longer names are cut, shorter ones padded.
inline std::string programme_service(const std::string& name) {
    std::string result = name.substr(0, 8);
    result.resize(8, ' ');
    return result;
}

// Group types sent by each profile (0: basic tuning, 2: radio text; only the full one: 1: country and language, 3 and 11:
// RadioText Plus, 4: clock time, 10: programme type name, 14: other networks, 15: long programme name, 8: traffic messages, 9: emergency warnings).
inline bool profile_sends(RdsProfile profile, int group_type) {
    if (group_type == 0) {
        return true;
    }
    if (group_type == 2) {
        return profile != RdsProfile::kBasic;
    }
    const bool full = group_type == 1 || group_type == 3 || group_type == 4 || group_type == 10 || group_type == 11 ||
                      group_type == 14 || group_type == 15 || group_type == 8 || group_type == 9;
    return full && profile == RdsProfile::kFull;
}

}  // namespace nexuswave::dsp
