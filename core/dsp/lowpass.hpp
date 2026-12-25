// NEXUSWAVE-AUDIO-DSP - linear-phase low-pass that keeps the audio below the pilot.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

#include "kaiser.hpp"

namespace nexuswave::dsp {

// Passes up to 15 kHz and attenuates from 19 kHz up (windowed sinc with a Kaiser window, about 70 dB).
class AudioLowPass {
public:
    static constexpr double kPassHz = 15000.0;
    static constexpr double kStopHz = 19000.0;
    static constexpr double kAttenuationDb = 70.0;

    void configure(double sample_rate) {
        constexpr double pi = 3.14159265358979323846;
        const double transition = 2.0 * pi * (kStopHz - kPassHz) / sample_rate;
        const double beta = kaiser_beta(kAttenuationDb);
        const std::size_t order = kaiser_order(kAttenuationDb, transition);
        const double cutoff = (kPassHz + kStopHz) / 2.0 / sample_rate;
        const double middle = static_cast<double>(order) / 2.0;
        taps_.assign(order + 1, 0.0F);
        std::vector<double> ideal(order + 1);
        double total = 0.0;
        for (std::size_t n = 0; n <= order; ++n) {
            const double offset = static_cast<double>(n) - middle;
            const double sinc = offset == 0.0 ? 2.0 * cutoff : std::sin(2.0 * pi * cutoff * offset) / (pi * offset);
            ideal[n] = sinc * kaiser_window(offset / middle, beta);
            total += ideal[n];
        }
        for (std::size_t n = 0; n <= order; ++n) {
            taps_[n] = static_cast<float>(ideal[n] / total);
        }
        history_.assign(2 * (order + 1), 0.0F);
        next_ = 0;
    }

    // Delay of the filter, in samples.
    std::size_t delay() const { return taps_.empty() ? 0 : (taps_.size() - 1) / 2; }

    float process(float input) {
        const std::size_t size = taps_.size();
        history_[next_] = input;
        history_[next_ + size] = input;
        next_ = next_ + 1 == size ? 0 : next_ + 1;
        const float* oldest = history_.data() + next_;  // the last size samples in one piece
        double sum = 0.0;
        for (std::size_t j = 0; j < size; ++j) {
            sum += static_cast<double>(taps_[j]) * static_cast<double>(oldest[j]);
        }
        return static_cast<float>(sum);
    }

private:
    std::vector<float> taps_;
    std::vector<float> history_;
    std::size_t next_ = 0;
};

}  // namespace nexuswave::dsp
