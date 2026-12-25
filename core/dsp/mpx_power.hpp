// NEXUSWAVE-AUDIO-DSP - multiplex power as ITU-R BS.412 defines it: meter and limiter.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// 0 dBr is the power of a sine that moves the carrier by 19 kHz, taken over any 60 s. A composite value of 1.0 stands for
// 75 kHz of deviation. The window moves in steps of 100 ms.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave::dsp {

constexpr double kMpxPowerReference = (19.0 / 75.0) * (19.0 / 75.0) / 2.0;  // mean square of 0 dBr
constexpr std::size_t kMpxPowerBlocks = 600;                               // blocks of 100 ms in the window of 60 s
constexpr double kMpxPowerSilenceDbr = -120.0;

inline double mpx_power_to_dbr(double mean_square) {
    const double ratio = mean_square / kMpxPowerReference;
    return ratio > 1.0e-12 ? 10.0 * std::log10(ratio) : kMpxPowerSilenceDbr;
}

// The energy of the last blocks of 100 ms. Allocates only in configure().
class MpxPowerWindow {
public:
    void configure(std::size_t blocks) {
        energy_.assign(blocks, 0.0);
        next_ = 0;
        filled_ = 0;
        total_ = 0.0;
    }

    void add(double energy) {
        total_ += energy - energy_[next_];
        energy_[next_] = energy;
        next_ = next_ + 1 == energy_.size() ? 0 : next_ + 1;
        filled_ += filled_ < energy_.size() ? 1 : 0;
        if (next_ == 0) {  // once a minute: forget the rounding of the running sum
            total_ = 0.0;
            for (const double value : energy_) {
                total_ += value;
            }
        }
    }

    double total() const { return total_ > 0.0 ? total_ : 0.0; }
    std::size_t filled() const { return filled_; }

private:
    std::vector<double> energy_ = std::vector<double>(1, 0.0);
    std::size_t next_ = 0;
    std::size_t filled_ = 0;
    double total_ = 0.0;
};

// Power of the composite over the last 60 s (over what there is, before the first 60 s).
class MpxPowerMeter {
public:
    void configure(std::uint32_t sample_rate) {
        block_ = sample_rate / 10;
        window_.configure(kMpxPowerBlocks);
        current_ = 0.0;
        count_ = 0;
    }

    void add(float composite) {
        current_ += static_cast<double>(composite) * static_cast<double>(composite);
        if (++count_ == block_) {
            window_.add(current_);
            current_ = 0.0;
            count_ = 0;
        }
    }

    // Seconds the reading covers, up to 60.
    double seconds() const { return static_cast<double>(window_.filled()) / 10.0; }

    // dBr over the finished blocks; before the first one, over the samples there are.
    double dbr() const {
        if (window_.filled() > 0) {
            return mpx_power_to_dbr(window_.total() / (static_cast<double>(window_.filled()) * static_cast<double>(block_)));
        }
        return count_ > 0 ? mpx_power_to_dbr(current_ / static_cast<double>(count_)) : kMpxPowerSilenceDbr;
    }

private:
    std::uint32_t block_ = 19200;
    MpxPowerWindow window_;
    double current_ = 0.0;
    std::uint32_t count_ = 0;
};

struct PowerLimitConfig {
    bool enabled = false;
    float limit_dbr = 0.0F;  // highest power over any 60 s (-3 to 6)
};

inline bool power_limit_config_is_valid(const PowerLimitConfig& config) {
    return config.limit_dbr >= -3.0F && config.limit_dbr <= 6.0F;
}

// Holds the multiplex power under its limit by lowering the audio part only; the pilot and the RDS keep their level. It works
// one block of 100 ms ahead: that block is delayed, measured and then given its gain. The gain follows a slow reading of the
// audio power (down in about 2 s, up in about 8 s), and a block that would still take the last 60 s over the limit is turned
// down as far as it takes, so the limit holds for every window of 600 blocks. Allocates only in configure().
class MpxPowerLimiter {
public:
    void configure(const PowerLimitConfig& config, std::uint32_t sample_rate) {
        block_ = sample_rate / 10;
        limit_ = kMpxPowerReference * std::pow(10.0, static_cast<double>(config.limit_dbr) / 10.0);
        in_audio_.assign(block_, 0.0F);
        in_side_.assign(block_, 0.0F);
        out_audio_.assign(block_, 0.0F);
        out_side_.assign(block_, 0.0F);
        window_.configure(kMpxPowerBlocks - 1);  // the blocks before the one being decided
        at_ = 0;
        slow_ = -1.0;
        gain_ = 1.0;
        lowest_gain_ = 1.0F;
    }

    std::size_t delay() const { return block_; }
    float lowest_gain() const { return lowest_gain_; }

    float process(float audio, float side, float& side_delayed) {
        const float out = out_audio_[at_];
        side_delayed = out_side_[at_];
        in_audio_[at_] = audio;
        in_side_[at_] = side;
        if (++at_ == block_) {
            decide();
            at_ = 0;
        }
        return out;
    }

private:
    // Controlled a little under the limit, so that the hard step below is rarely needed.
    static constexpr double kMargin = 0.977;  // -0.1 dB

    void decide() {
        double audio = 0.0;
        double cross = 0.0;
        double side = 0.0;
        for (std::size_t i = 0; i < block_; ++i) {
            const double a = in_audio_[i];
            const double s = in_side_[i];
            audio += a * a;
            cross += 2.0 * a * s;
            side += s * s;
        }
        const double size = static_cast<double>(block_);
        const double power = audio / size;
        if (slow_ < 0.0) {
            slow_ = power;
        } else {
            slow_ += (power - slow_) * (power > slow_ ? 0.05 : 0.0125);
        }
        const double room = limit_ * kMargin - side / size;
        double wanted = slow_ > 0.0 && room < slow_ ? std::sqrt(room > 0.0 ? room / slow_ : 0.0) : 1.0;
        // What this block may carry so that it and the 599 before it stay under the limit.
        const double allowed = limit_ * size * static_cast<double>(kMpxPowerBlocks) - window_.total();
        const double step = (wanted - gain_) / size;
        double energy = 0.0;
        for (std::size_t i = 0; i < block_; ++i) {
            const double value = static_cast<double>(in_audio_[i]) * (gain_ + step * static_cast<double>(i + 1)) + in_side_[i];
            energy += value * value;
        }
        double from = gain_;
        double slope = step;
        if (energy > allowed && audio > 0.0) {
            const double under = cross * cross + 4.0 * audio * (allowed - side);
            double hard = under > 0.0 ? (-cross + std::sqrt(under)) / (2.0 * audio) : 0.0;
            hard = hard < 0.0 ? 0.0 : hard > wanted ? wanted : hard;
            wanted = hard;
            from = hard;
            slope = 0.0;
        }
        energy = 0.0;
        for (std::size_t i = 0; i < block_; ++i) {
            const float gain = static_cast<float>(from + slope * static_cast<double>(i + 1));
            out_audio_[i] = in_audio_[i] * gain;
            out_side_[i] = in_side_[i];
            const double value = static_cast<double>(out_audio_[i]) + out_side_[i];
            energy += value * value;
            lowest_gain_ = gain < lowest_gain_ ? gain : lowest_gain_;
        }
        gain_ = wanted;
        window_.add(energy);
    }

    std::uint32_t block_ = 19200;
    double limit_ = kMpxPowerReference;
    std::vector<float> in_audio_ = std::vector<float>(19200);
    std::vector<float> in_side_ = std::vector<float>(19200);
    std::vector<float> out_audio_ = std::vector<float>(19200);
    std::vector<float> out_side_ = std::vector<float>(19200);
    MpxPowerWindow window_;
    std::uint32_t at_ = 0;
    double slow_ = -1.0;
    double gain_ = 1.0;
    float lowest_gain_ = 1.0F;
};

}  // namespace nexuswave::dsp
