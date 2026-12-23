// NEXUSWAVE-AUDIO-DSP - three-band Linkwitz-Riley crossover of fourth order.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>

namespace nexuswave::dsp {

// One second-order section (transposed direct form II, double precision).
class Biquad {
public:
    enum class Kind { kLowPass, kHighPass, kAllPass };

    // Butterworth response (Q = 1/sqrt(2)); clears the state.
    void configure(Kind kind, double frequency_hz, double sample_rate) {
        constexpr double pi = 3.14159265358979323846;
        const double omega = 2.0 * pi * frequency_hz / sample_rate;
        const double cosine = std::cos(omega);
        const double alpha = std::sin(omega) / std::sqrt(2.0);
        const double a0 = 1.0 + alpha;
        if (kind == Kind::kLowPass) {
            b0_ = (1.0 - cosine) / 2.0 / a0;
            b1_ = (1.0 - cosine) / a0;
            b2_ = b0_;
        } else if (kind == Kind::kHighPass) {
            b0_ = (1.0 + cosine) / 2.0 / a0;
            b1_ = -(1.0 + cosine) / a0;
            b2_ = b0_;
        } else {
            b0_ = (1.0 - alpha) / a0;
            b1_ = -2.0 * cosine / a0;
            b2_ = 1.0;
        }
        a1_ = -2.0 * cosine / a0;
        a2_ = (1.0 - alpha) / a0;
        z1_ = 0.0;
        z2_ = 0.0;
    }

    double process(double input) {
        const double output = b0_ * input + z1_;
        z1_ = b1_ * input - a1_ * output + z2_;
        z2_ = b2_ * input - a2_ * output;
        return output;
    }

private:
    double b0_ = 1.0;
    double b1_ = 0.0;
    double b2_ = 0.0;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double z1_ = 0.0;
    double z2_ = 0.0;
};

constexpr int kBands = 3;

// Splits one channel into low, middle and high. The three added together have the same level as the input at every
// frequency (an all-pass), so the crossover by itself does not colour the sound; its phase does change.
class ThreeBandSplitter {
public:
    void configure(double low_hz, double high_hz, double sample_rate) {
        for (int i = 0; i < 2; ++i) {
            low_[i].configure(Biquad::Kind::kLowPass, low_hz, sample_rate);
            rest_[i].configure(Biquad::Kind::kHighPass, low_hz, sample_rate);
            middle_[i].configure(Biquad::Kind::kLowPass, high_hz, sample_rate);
            high_[i].configure(Biquad::Kind::kHighPass, high_hz, sample_rate);
        }
        // The low band goes through the same phase as the upper split, so that the sum stays flat.
        aligned_.configure(Biquad::Kind::kAllPass, high_hz, sample_rate);
    }

    void process(float input, float (&bands)[kBands]) {
        const double value = static_cast<double>(input);
        const double low = aligned_.process(low_[1].process(low_[0].process(value)));
        const double rest = rest_[1].process(rest_[0].process(value));
        bands[0] = static_cast<float>(low);
        bands[1] = static_cast<float>(middle_[1].process(middle_[0].process(rest)));
        bands[2] = static_cast<float>(high_[1].process(high_[0].process(rest)));
    }

private:
    Biquad low_[2];
    Biquad rest_[2];
    Biquad middle_[2];
    Biquad high_[2];
    Biquad aligned_;
};

}  // namespace nexuswave::dsp
