// NEXUSWAVE-NODE-MONITOR - measures an MPX composite from its samples and demodulates the RDS.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// An amplitude of 1.0 stands for 75 kHz of deviation: whatever delivers the samples (a converter after an FM
// demodulator, or a generator in simulation) has to be scaled to that. It only reads a signal; it transmits nothing.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "broadcast.hpp"
#include "dsp/kaiser.hpp"
#include "dsp/lowpass.hpp"
#include "dsp/rds_modulator.hpp"
#include "rds_decoder.hpp"

namespace nexuswave {

constexpr std::uint32_t kAnalyzerMinimumRate = 128000;
constexpr std::uint32_t kAnalyzerMaximumRate = 768000;

// What was found in one window. A value that could not be obtained is empty, never zero.
struct MpxReport {
    std::optional<float> deviation_khz;  // highest excursion from the mean
    std::optional<float> pilot_percent;  // mean amplitude at 19 kHz
    std::optional<float> rds_percent;    // highest amplitude of the 57 kHz subcarrier
    std::optional<float> level_dbfs;     // the louder channel; the mono sum when there is no pilot
    std::optional<float> left_dbfs;      // only with the pilot locked
    std::optional<float> right_dbfs;
    std::optional<float> pilot_hz;       // only with the pilot locked
    bool pilot_locked = false;
    std::size_t samples = 0;
    std::size_t invalid = 0;             // samples that were not finite numbers
};

// The values of a report as readings: they are calculated from samples, not read from an instrument.
inline Measurements measurements_of(const MpxReport& report) {
    const auto reading = [](const char* name, const std::optional<float>& value) -> std::optional<Reading> {
        if (!value) {
            return std::nullopt;
        }
        return Reading{name, *value, Origin::kCalculated};
    };
    Measurements m;
    m.level_dbfs = reading("level_dbfs", report.level_dbfs);
    m.deviation_khz = reading("deviation_khz", report.deviation_khz);
    m.pilot_percent = reading("pilot_percent", report.pilot_percent);
    m.rds_percent = reading("rds_percent", report.rds_percent);
    return m;
}

class MpxAnalyzer {
public:
    // Restarts everything. A rate outside 128 to 768 kHz is refused and nothing changes.
    bool configure(std::uint32_t sample_rate) {
        if (sample_rate < kAnalyzerMinimumRate || sample_rate > kAnalyzerMaximumRate) {
            return false;
        }
        *this = MpxAnalyzer();
        rate_ = sample_rate;
        const double rate = static_cast<double>(sample_rate);
        nominal_step_ = kTwoPi * 19000.0 / rate;
        const double natural = kTwoPi * kLoopHz / rate;
        loop_phase_gain_ = 1.414 * natural;
        loop_step_gain_ = natural * natural;
        arm_gain_ = 1.0 - std::exp(-kTwoPi * kArmHz / rate);
        for (dsp::AudioLowPass& filter : mono_filter_) {
            filter.configure(rate);
        }
        for (dsp::AudioLowPass& filter : side_filter_) {
            filter.configure(rate);
        }
        design_rds_filter(rate);
        for (int k = -kSamplesPerBit; k <= kSamplesPerBit; ++k) {
            matched_[static_cast<std::size_t>(k + kSamplesPerBit)] =
                dsp::rds_symbol(static_cast<double>(k) / kSamplesPerBit);
        }
        return true;
    }

    void process(const float* samples, std::size_t count) {
        if (rate_ == 0 || samples == nullptr) {
            return;
        }
        for (std::size_t i = 0; i < count; ++i) {
            push(samples[i]);
        }
    }

    // Report of the samples since the previous call. The demodulators go on without a cut.
    MpxReport finish_window() {
        MpxReport report;
        report.samples = window_.count;
        report.invalid = window_.invalid;
        report.pilot_locked = locked();
        // With more than 1 % of unusable samples nothing is reported: unknown must not look healthy.
        if (window_.count > 0 && window_.invalid * 100 <= window_.count) {
            const double count = static_cast<double>(window_.count);
            const double mean = window_.sum / count;
            const double excursion = std::max(window_.highest - mean, mean - window_.lowest);
            report.deviation_khz = static_cast<float>(excursion * 75.0);
            report.pilot_percent = static_cast<float>(window_.pilot_sum / count * 100.0);
            if (window_.rds_points > 0) {
                report.rds_percent = static_cast<float>(window_.rds_peak * 100.0);
            }
            if (report.pilot_locked) {
                report.left_dbfs = window_.left.dbfs(count);
                report.right_dbfs = window_.right.dbfs(count);
                report.level_dbfs = std::max(*report.left_dbfs, *report.right_dbfs);
                report.pilot_hz = static_cast<float>(window_.step_sum / count * rate_ / kTwoPi);
            } else {
                report.level_dbfs = window_.mono.dbfs(count);
            }
        }
        window_ = Window{};
        return report;
    }

    const RdsDecoder& rds() const { return decoder_; }

private:
    static constexpr double kTwoPi = 6.28318530717958647692;
    static constexpr double kLoopHz = 5.0;    // natural frequency of the pilot loop
    static constexpr double kArmHz = 100.0;   // the two low-pass filters in front of the phase detector
    static constexpr int kSamplesPerBit = 16; // one baseband sample per pilot cycle
    static constexpr float kFloorDbfs = -120.0F;

    struct Power {
        double sum = 0.0;
        double squares = 0.0;
        void add(double value) {
            sum += value;
            squares += value * value;
        }
        // 0 dBFS is a sine whose peak is full scale. The mean is taken out.
        float dbfs(double count) const {
            const double mean = sum / count;
            const double variance = squares / count - mean * mean;
            if (variance <= 0.0) {
                return kFloorDbfs;
            }
            return std::max(kFloorDbfs, static_cast<float>(10.0 * std::log10(2.0 * variance)));
        }
    };

    struct Window {
        std::size_t count = 0;
        std::size_t invalid = 0;
        double sum = 0.0;
        double lowest = 0.0;
        double highest = 0.0;
        double pilot_sum = 0.0;
        double step_sum = 0.0;
        double rds_peak = 0.0;
        std::size_t rds_points = 0;
        Power mono;
        Power left;
        Power right;
    };

    // A pilot of at least 2 % of the deviation, followed with a small phase error.
    bool locked() const { return amplitude_ > 0.02 && phase_error_ < 0.2; }

    void design_rds_filter(double rate) {
        // Passes the +-2.4 kHz of the RDS and stops from 4 kHz, where the stereo sidebands begin.
        constexpr double pi = kTwoPi / 2.0;
        constexpr double attenuation = 60.0;
        const std::size_t order = dsp::kaiser_order(attenuation, kTwoPi * 1600.0 / rate);
        const double beta = dsp::kaiser_beta(attenuation);
        const double cutoff = 3200.0 / rate;
        const double middle = static_cast<double>(order) / 2.0;
        taps_.assign(order + 1, 0.0);
        double total = 0.0;
        for (std::size_t n = 0; n <= order; ++n) {
            const double offset = static_cast<double>(n) - middle;
            const double sinc = offset == 0.0 ? 2.0 * cutoff : std::sin(kTwoPi * cutoff * offset) / (pi * offset);
            taps_[n] = sinc * dsp::kaiser_window(offset / middle, beta);
            total += taps_[n];
        }
        for (double& tap : taps_) {
            tap /= total;
        }
        history_.assign(order + 1, std::complex<double>{});
    }

    void push(float sample) {
        const bool usable = std::isfinite(sample);
        const double x = usable ? static_cast<double>(sample) : 0.0;
        window_.invalid += usable ? 0 : 1;

        const double sine = std::sin(phase_);
        const double cosine = std::cos(phase_);

        // Pilot: amplitude and phase against the own oscillator.
        arm_i_[0] += arm_gain_ * (x * sine - arm_i_[0]);
        arm_q_[0] += arm_gain_ * (x * cosine - arm_q_[0]);
        arm_i_[1] += arm_gain_ * (arm_i_[0] - arm_i_[1]);
        arm_q_[1] += arm_gain_ * (arm_q_[0] - arm_q_[1]);
        amplitude_ = 2.0 * std::hypot(arm_i_[1], arm_q_[1]);
        const double error = amplitude_ > 0.01 ? std::atan2(arm_q_[1], arm_i_[1]) : 0.0;
        phase_error_ += arm_gain_ * (std::fabs(error) - phase_error_);

        // Audio: the sum is at baseband, the difference around twice the pilot. Filtered twice, because the RDS lands
        // just above the audio when the difference is brought down.
        const double mono = mono_filter_[1].process(mono_filter_[0].process(static_cast<float>(x)));
        const double side =
            side_filter_[1].process(side_filter_[0].process(static_cast<float>(4.0 * x * sine * cosine)));

        // RDS: brought to baseband with three times the pilot.
        history_[next_] = x * std::complex<double>(std::cos(3.0 * phase_), -std::sin(3.0 * phase_));
        next_ = next_ + 1 == history_.size() ? 0 : next_ + 1;

        window_.lowest = window_.count == 0 ? x : std::min(window_.lowest, x);
        window_.highest = window_.count == 0 ? x : std::max(window_.highest, x);
        window_.sum += x;
        window_.pilot_sum += amplitude_;
        window_.mono.add(mono);
        window_.left.add(mono + side);
        window_.right.add(mono - side);
        ++window_.count;

        step_offset_ += loop_step_gain_ * error;
        const double limit = kTwoPi * 10.0 / static_cast<double>(rate_);  // the pilot is 19 kHz +- 2 Hz
        step_offset_ = std::max(-limit, std::min(limit, step_offset_));
        window_.step_sum += nominal_step_ + step_offset_;
        phase_ += nominal_step_ + step_offset_ + loop_phase_gain_ * error;
        if (phase_ >= kTwoPi) {
            phase_ -= kTwoPi;
            take_baseband();
        }
    }

    // Once per pilot cycle: the filtered subcarrier, the matched filter of the symbol and the bit decision.
    void take_baseband() {
        std::complex<double> value{};
        std::size_t at = next_;
        for (const double tap : taps_) {
            value += tap * history_[at];
            at = at + 1 == history_.size() ? 0 : at + 1;
        }
        value *= 2.0;
        window_.rds_peak = std::max(window_.rds_peak, std::abs(value));
        ++window_.rds_points;

        for (std::size_t i = 0; i + 1 < symbol_.size(); ++i) {
            symbol_[i] = symbol_[i + 1];
        }
        symbol_.back() = value;
        std::complex<double> matched{};
        for (std::size_t i = 0; i < symbol_.size(); ++i) {
            matched += matched_[i] * symbol_[i];
        }

        // The start of the bits is not known: it is where the matched filter is strongest on average.
        slot_ = (slot_ + 1) % kSamplesPerBit;
        double& energy = energy_[static_cast<std::size_t>(slot_)];
        energy += 0.02 * (std::norm(matched) - energy);
        if (slot_ == kSamplesPerBit - 1) {
            const auto strongest = std::max_element(energy_.begin(), energy_.end()) - energy_.begin();
            if (energy_[static_cast<std::size_t>(strongest)] > 1.1 * energy_[static_cast<std::size_t>(best_)]) {
                best_ = static_cast<int>(strongest);
            }
        }
        if (slot_ != best_) {
            return;
        }
        // The phase of the subcarrier (in phase or in quadrature) comes from the square of the symbols, kept
        // continuous so that it never turns the bits over.
        axis_ += 0.02 * (matched * matched - axis_);
        double angle = 0.5 * std::arg(axis_);
        while (angle - angle_ > kTwoPi / 4.0) {
            angle -= kTwoPi / 2.0;
        }
        while (angle - angle_ < -kTwoPi / 4.0) {
            angle += kTwoPi / 2.0;
        }
        angle_ = angle;
        const std::uint8_t received = matched.real() * std::cos(angle) + matched.imag() * std::sin(angle) > 0.0 ? 1 : 0;
        decoder_.push_bit(static_cast<std::uint8_t>(received ^ previous_));
        previous_ = received;
    }

    std::uint32_t rate_ = 0;
    double phase_ = 0.0;
    double nominal_step_ = 0.0;
    double step_offset_ = 0.0;
    double loop_phase_gain_ = 0.0;
    double loop_step_gain_ = 0.0;
    double arm_gain_ = 0.0;
    double arm_i_[2] = {0.0, 0.0};
    double arm_q_[2] = {0.0, 0.0};
    double amplitude_ = 0.0;
    double phase_error_ = 1.0;
    std::array<dsp::AudioLowPass, 2> mono_filter_;
    std::array<dsp::AudioLowPass, 2> side_filter_;
    std::vector<double> taps_;
    std::vector<std::complex<double>> history_;
    std::size_t next_ = 0;
    std::array<double, 2 * kSamplesPerBit + 1> matched_{};
    std::array<std::complex<double>, 2 * kSamplesPerBit + 1> symbol_{};
    std::array<double, kSamplesPerBit> energy_{};
    int slot_ = 0;
    int best_ = 0;
    std::complex<double> axis_{};
    double angle_ = 0.0;
    std::uint8_t previous_ = 0;
    RdsDecoder decoder_;
    Window window_{};
};

}  // namespace nexuswave
