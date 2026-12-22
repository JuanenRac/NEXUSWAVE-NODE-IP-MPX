// NEXUSWAVE-AUDIO-DSP - peak and RMS level.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>

namespace nexuswave::dsp {

inline float peak(const float* samples, std::size_t count) {
    float result = 0.0F;
    for (std::size_t i = 0; i < count; ++i) {
        const float value = std::fabs(samples[i]);
        if (value > result) {
            result = value;
        }
    }
    return result;
}

inline float rms(const float* samples, std::size_t count) {
    if (count == 0) {
        return 0.0F;
    }
    double sum = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        sum += static_cast<double>(samples[i]) * static_cast<double>(samples[i]);
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(count)));
}

}  // namespace nexuswave::dsp
