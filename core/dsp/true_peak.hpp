// NEXUSWAVE-AUDIO-DSP - the peak between two samples, by interpolation.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The signal between the samples is worked out at eight points per sample with a windowed sinc (32 samples). The method is the
// one ITU-R BS.1770 describes for true peak (over-sampling); no meter has been compared with it.

#pragma once

#include <cmath>
#include <cstddef>

#include "kaiser.hpp"

namespace nexuswave::dsp {

class TruePeakDetector {
public:
    static constexpr std::size_t kTaps = 32;
    static constexpr std::size_t kPoints = 8;
    static constexpr std::size_t kDelay = kTaps / 2;

    TruePeakDetector() {
        constexpr double pi = 3.14159265358979323846;
        const double beta = kaiser_beta(70.0);
        for (std::size_t point = 0; point < kPoints; ++point) {
            const double part = static_cast<double>(point) / kPoints;
            double total = 0.0;
            double taps[kTaps];
            for (std::size_t k = 0; k < kTaps; ++k) {
                const double offset = static_cast<double>(k) - static_cast<double>(kDelay) + part;
                const double sinc = offset == 0.0 ? 1.0 : std::sin(pi * offset) / (pi * offset);
                taps[k] = sinc * kaiser_window(offset / static_cast<double>(kDelay), beta);
                total += taps[k];
            }
            for (std::size_t k = 0; k < kTaps; ++k) {
                taps_[point][k] = static_cast<float>(taps[k] / total);
            }
        }
        reset();
    }

    void reset() {
        for (float& value : history_) {
            value = 0.0F;
        }
        next_ = 0;
    }

    // Takes a sample and returns the highest magnitude from the sample that came kDelay calls ago up to the one after it.
    float process(float input) {
        history_[next_] = input;
        history_[next_ + kTaps] = input;
        next_ = next_ + 1 == kTaps ? 0 : next_ + 1;
        const float* oldest = history_ + next_;  // kTaps samples in order, the newest last
        float highest = 0.0F;
        for (std::size_t point = 0; point < kPoints; ++point) {
            float sum = 0.0F;
            for (std::size_t k = 0; k < kTaps; ++k) {
                sum += taps_[point][k] * oldest[kTaps - 1 - k];
            }
            highest = std::fabs(sum) > highest ? std::fabs(sum) : highest;
        }
        return highest;
    }

private:
    float taps_[kPoints][kTaps] = {};
    float history_[2 * kTaps] = {};
    std::size_t next_ = 0;
};

}  // namespace nexuswave::dsp
