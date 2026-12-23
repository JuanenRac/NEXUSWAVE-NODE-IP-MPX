// NEXUSWAVE-AUDIO-DSP - the gain of a look-ahead limiter, shared by the peak limiter and the audio processor.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave::dsp {

// Each call takes the gain that the newest sample needs (1 or less) and returns the gain for the sample that is look samples
// older: the smallest gain wanted in the window of the look-ahead, then a moving average of that over the same window (so the
// gain falls in a smooth ramp), then a one-pole release. That gain is never above the one the older sample needs.
// Allocates only in configure(); process() never does.
class LookaheadGain {
public:
    void configure(std::size_t look, double release_step) {
        look_ = look < 1 ? 1 : look;
        release_step_ = release_step;
        window_values_.assign(look_ + 2, 1.0F);
        window_index_.assign(look_ + 2, 0);
        front_ = 0;
        count_ = 0;
        total_ = 0;
        averages_.assign(look_ + 1, 1.0F);
        average_at_ = 0;
        sum_ = static_cast<double>(look_ + 1);
        release_gain_ = 1.0;
    }

    std::size_t look() const { return look_; }

    double process(float needed) {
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
        return release_gain_;
    }

private:
    std::size_t look_ = 1;
    double release_step_ = 1.0;
    std::vector<float> window_values_ = std::vector<float>(3, 1.0F);
    std::vector<std::uint64_t> window_index_ = std::vector<std::uint64_t>(3, 0);
    std::size_t front_ = 0;
    std::size_t count_ = 0;
    std::uint64_t total_ = 0;
    std::vector<float> averages_ = std::vector<float>(2, 1.0F);
    std::size_t average_at_ = 0;
    double sum_ = 2.0;
    double release_gain_ = 1.0;
};

}  // namespace nexuswave::dsp
