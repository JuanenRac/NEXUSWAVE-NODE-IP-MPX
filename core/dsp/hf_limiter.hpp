// NEXUSWAVE-AUDIO-DSP - high frequency limiter that knows about the pre-emphasis.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The pre-emphasis raises the treble by up to 17 dB, and a channel that passes full scale after it would be clipped. Instead,
// this takes away as much of the pre-emphasis as needed: the output is the input plus a share (0 to 1) of what the
// pre-emphasis added. The share comes down ahead of a peak (look-ahead), is the same for both channels, and comes back with a
// release. What the pre-emphasis does not raise is not touched, so a treble peak does not pump the bass.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "gain_window.hpp"

namespace nexuswave::dsp {

struct HfLimiterConfig {
    bool enabled = false;      // off: a channel over full scale after the pre-emphasis is clipped, as before
    float attack_ms = 2.0F;    // look-ahead and fall time of the share (0.2 to 5); 2 ms covers the peaks of a 400 Hz tone
    float release_ms = 20.0F;  // time the pre-emphasis takes to come back (5 to 500)
};

inline bool hf_limiter_config_is_valid(const HfLimiterConfig& config) {
    return config.attack_ms >= 0.2F && config.attack_ms <= 5.0F && config.release_ms >= 5.0F && config.release_ms <= 500.0F;
}

// Allocates only in configure(); process() never does.
class HfLimiter {
public:
    void configure(const HfLimiterConfig& config, double sample_rate) {
        const double wanted = static_cast<double>(config.attack_ms) * 1.0e-3 * sample_rate;
        std::size_t look = static_cast<std::size_t>(wanted + 0.5);
        look = look < 1 ? 1 : look;
        delay_.assign(look, Held{});
        position_ = 0;
        share_.configure(look, 1.0 - std::exp(-1.0 / (static_cast<double>(config.release_ms) * 1.0e-3 * sample_rate)));
        lowest_share_ = 1.0F;
        reduced_ = 0;
    }

    std::size_t delay() const { return delay_.size(); }
    std::uint64_t reduced_samples() const { return reduced_; }
    float lowest_share() const { return lowest_share_; }

    // left and right are the channels before the pre-emphasis, within full scale; the emphasised ones are the same channels after
    // it. Returns, delay() samples later, the channels with the pre-emphasis they have room for.
    void process(float left, float right, float left_emphasised, float right_emphasised, float& left_out, float& right_out) {
        const float wanted_left = room(left, left_emphasised);
        const float wanted_right = room(right, right_emphasised);
        const float share = static_cast<float>(share_.process(wanted_left < wanted_right ? wanted_left : wanted_right));
        const Held held = delay_[position_];
        delay_[position_] = Held{left, right, left_emphasised - left, right_emphasised - right};
        position_ = position_ + 1 == delay_.size() ? 0 : position_ + 1;
        left_out = held.left + share * held.left_added;
        right_out = held.right + share * held.right_added;
        if (share < 0.999999F) {
            ++reduced_;
        }
        if (share < lowest_share_) {
            lowest_share_ = share;
        }
    }

private:
    struct Held {
        float left = 0.0F;
        float right = 0.0F;
        float left_added = 0.0F;
        float right_added = 0.0F;
    };

    // Largest share of the pre-emphasis that keeps the channel within full scale.
    static float room(float input, float emphasised) {
        if (emphasised <= 1.0F && emphasised >= -1.0F) {
            return 1.0F;
        }
        const float edge = emphasised > 0.0F ? 1.0F : -1.0F;
        const float share = (edge - input) / (emphasised - input);
        return share < 0.0F ? 0.0F : share > 1.0F ? 1.0F : share;
    }

    std::vector<Held> delay_ = std::vector<Held>(1);
    std::size_t position_ = 0;
    LookaheadGain share_;
    float lowest_share_ = 1.0F;
    std::uint64_t reduced_ = 0;
};

}  // namespace nexuswave::dsp
