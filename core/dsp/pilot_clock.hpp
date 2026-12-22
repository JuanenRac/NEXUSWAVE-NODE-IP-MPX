// NEXUSWAVE-AUDIO-DSP - the one clock behind the 19 kHz pilot, the 38 and 57 kHz carriers and the RDS bit clock.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave::dsp {

constexpr std::uint32_t kPilotHz = 19000;
// One RDS bit lasts 48 cycles of 57 kHz, which is 16 cycles of the pilot (1187.5 bit/s).
constexpr std::uint32_t kPilotCyclesPerRdsBit = 16;

// Counts pilot cycles with integers only, so there is no drift however long it runs.
class PilotClock {
public:
    // sample_rate must be above twice the pilot frequency; the generator checks its own, stricter, limit.
    explicit PilotClock(std::uint32_t sample_rate) : rate_(sample_rate) {}

    // Pilot phase of the current sample, in radians, from 0 to 2*pi.
    double phase() const { return kTwoPi * static_cast<double>(remainder_) / static_cast<double>(rate_); }

    // Position inside the current RDS bit, from 0 to 1.
    double bit_position() const {
        const double cycle = static_cast<double>(cycle_) + static_cast<double>(remainder_) / static_cast<double>(rate_);
        return cycle / static_cast<double>(kPilotCyclesPerRdsBit);
    }

    // Moves one sample forward. Returns true when the new sample starts a new RDS bit.
    bool advance() {
        remainder_ += kPilotHz;
        if (remainder_ < rate_) {
            return false;
        }
        remainder_ -= rate_;
        cycle_ = (cycle_ + 1) % kPilotCyclesPerRdsBit;
        return cycle_ == 0;
    }

private:
    static constexpr double kTwoPi = 6.283185307179586476925286766559;

    std::uint32_t rate_;
    std::uint32_t remainder_ = 0;
    std::uint32_t cycle_ = 0;
};

}  // namespace nexuswave::dsp
