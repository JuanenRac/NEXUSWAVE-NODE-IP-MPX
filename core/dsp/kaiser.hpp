// NEXUSWAVE-AUDIO-DSP - the Kaiser window used to design the filters.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>

namespace nexuswave::dsp {

// Modified Bessel function of the first kind, order zero.
inline double bessel_i0(double x) {
    double term = 1.0;
    double sum = 1.0;
    for (int k = 1; k < 40; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

// Shape of the window for a stop-band attenuation above 50 dB.
inline double kaiser_beta(double attenuation_db) { return 0.1102 * (attenuation_db - 8.7); }

// Even filter order that reaches the attenuation with that transition width, in radians per sample.
inline std::size_t kaiser_order(double attenuation_db, double transition) {
    const std::size_t order = static_cast<std::size_t>(std::ceil((attenuation_db - 7.95) / (2.285 * transition)));
    return order + order % 2;
}

// Window at position -1 to 1.
inline double kaiser_window(double position, double beta) {
    const double inside = 1.0 - position * position;
    return bessel_i0(beta * std::sqrt(inside > 0.0 ? inside : 0.0)) / bessel_i0(beta);
}

}  // namespace nexuswave::dsp
