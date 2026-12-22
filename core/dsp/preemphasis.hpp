// NEXUSWAVE-AUDIO-DSP - FM pre-emphasis (50 or 75 microseconds, ITU-R BS.450).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>

namespace nexuswave::dsp {

// The exact inverse of the usual one-pole de-emphasis of a receiver. A time constant of 0 passes the signal through.
class PreEmphasis {
public:
    void configure(double time_constant_us, double sample_rate) {
        pole_ = time_constant_us > 0.0 ? std::exp(-1.0e6 / (time_constant_us * sample_rate)) : 0.0;
        previous_ = 0.0;
    }

    float process(float input) {
        const double output = (static_cast<double>(input) - pole_ * previous_) / (1.0 - pole_);
        previous_ = static_cast<double>(input);
        return static_cast<float>(output);
    }

private:
    double pole_ = 0.0;
    double previous_ = 0.0;
};

}  // namespace nexuswave::dsp
