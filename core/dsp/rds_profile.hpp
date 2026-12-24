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

// Group types sent by each profile (0: basic tuning, 2: radio text, 4: clock time, 14: other networks).
inline bool profile_sends(RdsProfile profile, int group_type) {
    if (group_type == 0) {
        return true;
    }
    if (group_type == 2) {
        return profile != RdsProfile::kBasic;
    }
    return (group_type == 4 || group_type == 14) && profile == RdsProfile::kFull;
}

}  // namespace nexuswave::dsp
