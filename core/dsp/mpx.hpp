// NEXUSWAVE-AUDIO-DSP - stereo composite sample (no pre-emphasis, no filtering).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>

namespace nexuswave::dsp {

struct MpxGains {
    float sum = 0.9F;
    float difference = 0.9F;
    float pilot = 0.1F;
};

// pilot_phase is the phase of the 19 kHz pilot in radians; the difference signal uses twice that phase (38 kHz).
inline float mpx_sample(float left, float right, float pilot_phase, const MpxGains& gains = MpxGains{}) {
    const float sum = 0.5F * (left + right);
    const float difference = 0.5F * (left - right);
    return gains.sum * sum + gains.difference * difference * std::sin(2.0F * pilot_phase) + gains.pilot * std::sin(pilot_phase);
}

}  // namespace nexuswave::dsp
