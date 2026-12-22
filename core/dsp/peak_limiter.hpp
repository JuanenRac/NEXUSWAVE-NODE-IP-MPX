// NEXUSWAVE-AUDIO-DSP - look-ahead peak limiter for the audio part of the composite.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave::dsp {

struct LimiterConfig {
    bool enabled = false;       // off: the audio part is only clipped to its share, as before
    float ceiling = 1.0F;       // highest audio peak, as a fraction of the share left to the audio (0.5 to 1)
    float attack_ms = 1.0F;     // look-ahead and fall time of the gain (0.2 to 5)
    float release_ms = 50.0F;   // time the gain takes to come back (10 to 1000)
};

inline bool limiter_config_is_valid(const LimiterConfig& config) {
    return config.ceiling >= 0.5F && config.ceiling <= 1.0F && config.attack_ms >= 0.2F && config.attack_ms <= 5.0F &&
           config.release_ms >= 10.0F && config.release_ms <= 1000.0F;
}

// The gain that keeps a peak under the ceiling is worked out one look-ahead early: the smallest gain wanted in the window of the
// look-ahead, then a moving average of that over the same window (so the gain falls in a smooth ramp, which adds few products),
// then a one-pole release. Every sample of the delayed audio is multiplied by a gain that is at most the one it needs.
// Side signals (the pilot and the RDS) go through the same delay without touching the gain, so they stay aligned with the audio.
// Allocates only in configure(); process() never does.
class PeakLimiter {
public:
    // ceiling is the absolute value of the highest peak allowed.
    void configure(const LimiterConfig& config, float ceiling, double sample_rate) {
        ceiling_ = ceiling * config.ceiling;
        const double wanted = static_cast<double>(config.attack_ms) * 1.0e-3 * sample_rate;
        look_ = static_cast<std::size_t>(wanted + 0.5);
        look_ = look_ < 1 ? 1 : look_;
        audio_delay_.assign(look_, 0.0F);
        side_delay_.assign(look_, 0.0F);
        position_ = 0;
        window_values_.assign(look_ + 2, 1.0F);
        window_index_.assign(look_ + 2, 0);
        front_ = 0;
        count_ = 0;
        total_ = 0;
        averages_.assign(look_ + 1, 1.0F);
        average_at_ = 0;
        sum_ = static_cast<double>(look_ + 1);
        release_gain_ = 1.0;
        release_step_ = 1.0 - std::exp(-1.0 / (static_cast<double>(config.release_ms) * 1.0e-3 * sample_rate));
        lowest_gain_ = 1.0F;
        reduced_ = 0;
        beyond_ = 0;
    }

    // Samples of delay that the limiter puts on the audio and on the side signal.
    std::size_t delay() const { return look_; }
    std::uint64_t reduced_samples() const { return reduced_; }
    // Samples that were still over the ceiling after the gain, and had to be clipped: it should stay at zero.
    std::uint64_t clipped_samples() const { return beyond_; }
    float lowest_gain() const { return lowest_gain_; }

    float process(float audio, float side, float& side_delayed) {
        const double magnitude = std::fabs(static_cast<double>(audio));
        const float needed = magnitude > static_cast<double>(ceiling_) ? static_cast<float>(static_cast<double>(ceiling_) / magnitude) : 1.0F;
        // Smallest gain wanted in the last look + 1 samples (monotonic queue in a ring).
        const std::size_t capacity = window_values_.size();
        while (count_ > 0 && window_values_[(front_ + count_ - 1) % capacity] >= needed) {
            --count_;
        }
        const std::size_t slot = (front_ + count_) % capacity;
        window_values_[slot] = needed;
        window_index_[slot] = total_;
        ++count_;
        while (window_index_[front_] + look_ < total_) {
            front_ = (front_ + 1) % capacity;
            --count_;
        }
        const float smallest = window_values_[front_];
        ++total_;
        // Moving average of that over the same window.
        sum_ += static_cast<double>(smallest) - static_cast<double>(averages_[average_at_]);
        averages_[average_at_] = smallest;
        average_at_ = average_at_ + 1 == averages_.size() ? 0 : average_at_ + 1;
        double gain = sum_ / static_cast<double>(look_ + 1);
        gain = gain > 1.0 ? 1.0 : gain;
        // Release: the gain may come back only slowly.
        const double slow = release_gain_ + (1.0 - release_gain_) * release_step_;
        release_gain_ = gain < slow ? gain : slow;
        const float delayed = audio_delay_[position_];
        side_delayed = side_delay_[position_];
        audio_delay_[position_] = audio;
        side_delay_[position_] = side;
        position_ = position_ + 1 == look_ ? 0 : position_ + 1;
        float result = static_cast<float>(static_cast<double>(delayed) * release_gain_);
        if (release_gain_ < 0.999999) {
            ++reduced_;
        }
        if (static_cast<float>(release_gain_) < lowest_gain_) {
            lowest_gain_ = static_cast<float>(release_gain_);
        }
        if (result > ceiling_ || result < -ceiling_) {
            // Only rounding, but the ceiling is a promise.
            if (std::fabs(result) > ceiling_ * 1.00001F) {
                ++beyond_;
            }
            result = result > 0.0F ? ceiling_ : -ceiling_;
        }
        return result;
    }

private:
    float ceiling_ = 1.0F;
    std::size_t look_ = 1;
    std::vector<float> audio_delay_;
    std::vector<float> side_delay_;
    std::size_t position_ = 0;
    std::vector<float> window_values_;
    std::vector<std::uint64_t> window_index_;
    std::size_t front_ = 0;
    std::size_t count_ = 0;
    std::uint64_t total_ = 0;
    std::vector<float> averages_;
    std::size_t average_at_ = 0;
    double sum_ = 0.0;
    double release_gain_ = 1.0;
    double release_step_ = 1.0;
    float lowest_gain_ = 1.0F;
    std::uint64_t reduced_ = 0;
    std::uint64_t beyond_ = 0;
};

}  // namespace nexuswave::dsp
