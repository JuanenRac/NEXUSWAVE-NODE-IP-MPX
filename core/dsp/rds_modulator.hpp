// NEXUSWAVE-AUDIO-DSP - RDS baseband: differential coding and shaped biphase symbols (IEC 62106).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "rds_scheduler.hpp"

namespace nexuswave::dsp {

// Impulse response of the shaping filter cos(pi * f * td / 4), |f| <= 2 / td, with the time in bit periods and a peak of 1.
inline double rds_shaping_impulse(double time) {
    constexpr double pi = 3.14159265358979323846;
    const double denominator = 1.0 - 64.0 * time * time;
    if (std::fabs(denominator) < 1.0e-9) {
        return pi / 4.0;
    }
    return std::cos(4.0 * pi * time) / denominator;
}

// One biphase symbol, centred on 0: the impulse pair of the standard, a quarter of a bit on each side.
inline double rds_symbol(double time) {
    return rds_shaping_impulse(time + 0.25) - rds_shaping_impulse(time - 0.25);
}

// Turns the groups of the engine into the baseband signal that modulates the 57 kHz subcarrier, scaled so that it never
// goes beyond -1 and 1. The signal is kSpanBits behind the bits that are being taken from the encoder.
class RdsModulator {
public:
    static constexpr int kSpanBits = 4;

    RdsModulator() {
        const std::size_t size = static_cast<std::size_t>((2 * kSpanBits + 1) * kStepsPerBit) + 1;
        table_.resize(size);
        for (std::size_t i = 0; i < size; ++i) {
            table_[i] = rds_symbol(static_cast<double>(i) / kStepsPerBit - (kSpanBits + 0.5));
        }
        double peak = 0.0;
        for (int step = 0; step <= kStepsPerBit; ++step) {
            double sum = 0.0;
            for (int offset = -kSpanBits; offset <= kSpanBits; ++offset) {
                sum += std::fabs(lookup(static_cast<double>(step) / kStepsPerBit - 0.5 - offset));
            }
            if (sum > peak) {
                peak = sum;
            }
        }
        scale_ = 1.0 / peak;
    }

    // Takes the next bit of the engine; call once at the start of every bit period. utc_seconds is the time now when it
    // is known, for the clock time group. An engine without settings gives an empty period.
    void next_bit(RdsScheduler& engine, std::optional<std::uint64_t> utc_seconds = std::nullopt) {
        if (at_ == kRdsBitsPerGroup) {
            const std::optional<RdsGroup> group = engine.next(utc_seconds);
            if (!group.has_value()) {
                next_idle();
                return;
            }
            bits_ = rds_group_bits(*group);
            at_ = 0;
        }
        differential_ = static_cast<std::uint8_t>(differential_ ^ bits_[at_++]);
        shift(differential_ != 0 ? 1 : -1);
    }

    // Takes an empty bit period instead: the group in progress is dropped and the signal dies away within 2 * kSpanBits + 1
    // periods. The next call to next_bit() starts with a new group.
    void next_idle() {
        at_ = kRdsBitsPerGroup;
        shift(0);
    }

    // Value at a position inside the current bit period, from 0 to 1.
    double value(double position) const {
        double sum = 0.0;
        for (int offset = -kSpanBits; offset <= kSpanBits; ++offset) {
            const int symbol = symbols_[static_cast<std::size_t>(offset + kSpanBits)];
            if (symbol != 0) {
                sum += symbol * lookup(position - 0.5 - offset);
            }
        }
        return sum * scale_;
    }

private:
    static constexpr int kStepsPerBit = 512;

    void shift(int symbol) {
        for (std::size_t i = 0; i + 1 < symbols_.size(); ++i) {
            symbols_[i] = symbols_[i + 1];
        }
        symbols_.back() = symbol;
    }

    double lookup(double time) const {
        const double at = (time + kSpanBits + 0.5) * kStepsPerBit;
        if (at < 0.0 || at >= static_cast<double>(table_.size() - 1)) {
            return 0.0;
        }
        const std::size_t index = static_cast<std::size_t>(at);
        const double fraction = at - static_cast<double>(index);
        return table_[index] + (table_[index + 1] - table_[index]) * fraction;
    }

    std::vector<double> table_;
    std::array<int, 2 * kSpanBits + 1> symbols_{};
    RdsBits bits_{};
    std::size_t at_ = kRdsBitsPerGroup;
    std::uint8_t differential_ = 0;
    double scale_ = 1.0;
};

}  // namespace nexuswave::dsp
