// NEXUSWAVE-AUDIO-DSP - broadcast audio processor: input gain, AGC, three-band compressor, output gain, look-ahead limiter.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Audio in and audio out, both stereo, full scale -1 to 1. It comes before pre-emphasis and the composite generator, which keep
// their own limits. The limiter looks at sample values unless true_peak is on. Tried only in simulation.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "audio_source.hpp"
#include "chain_status.hpp"
#include "crossover.hpp"
#include "dynamics.hpp"
#include "gain_window.hpp"
#include "true_peak.hpp"

namespace nexuswave::dsp {

// What a profile holds. The defaults are the safe ones: nothing changes the sound except the limiter, which only acts on peaks
// above its ceiling.
struct ProcessorSettings {
    float input_gain_db = 0.0F;
    AgcSettings agc;
    bool multiband_enabled = false;
    float crossover_low_hz = 150.0F;
    float crossover_high_hz = 4000.0F;
    BandSettings bands[kBands];
    float output_gain_db = 0.0F;  // drive into the limiter
    bool limiter_enabled = true;  // off: the output is only clipped to full scale
    float ceiling_db = -1.0F;     // highest sample value that leaves the limiter, dB relative to full scale
    float limiter_attack_ms = 1.5F;
    float limiter_release_ms = 100.0F;
    bool true_peak = false;       // the limiter looks between the samples too (16 samples more of delay)
};

// Every setting with its name and its range: validation and profile files are both made from this list.
// visit(name, value) is called for the switches and visit(name, value, lowest, highest) for the numbers.
template <typename Settings, typename Visitor>
void visit_settings(Settings& s, Visitor&& visit) {
    visit("input_gain_db", s.input_gain_db, -24.0F, 24.0F);
    visit("agc", s.agc.enabled);
    visit("agc_target_db", s.agc.target_db, -36.0F, -6.0F);
    visit("agc_max_boost_db", s.agc.max_boost_db, 0.0F, 18.0F);
    visit("agc_max_cut_db", s.agc.max_cut_db, 0.0F, 24.0F);
    visit("agc_gate_db", s.agc.gate_db, -70.0F, -30.0F);
    visit("agc_attack_ms", s.agc.attack_ms, 50.0F, 5000.0F);
    visit("agc_release_ms", s.agc.release_ms, 200.0F, 20000.0F);
    visit("multiband", s.multiband_enabled);
    visit("crossover_low_hz", s.crossover_low_hz, 60.0F, 500.0F);
    visit("crossover_high_hz", s.crossover_high_hz, 1500.0F, 8000.0F);
    static const char* const names[kBands][5] = {
        {"low_threshold_db", "low_ratio", "low_attack_ms", "low_release_ms", "low_makeup_db"},
        {"mid_threshold_db", "mid_ratio", "mid_attack_ms", "mid_release_ms", "mid_makeup_db"},
        {"high_threshold_db", "high_ratio", "high_attack_ms", "high_release_ms", "high_makeup_db"}};
    for (int band = 0; band < kBands; ++band) {
        visit(names[band][0], s.bands[band].threshold_db, -48.0F, 0.0F);
        visit(names[band][1], s.bands[band].ratio, 1.0F, 10.0F);
        visit(names[band][2], s.bands[band].attack_ms, 0.5F, 200.0F);
        visit(names[band][3], s.bands[band].release_ms, 10.0F, 2000.0F);
        visit(names[band][4], s.bands[band].makeup_db, 0.0F, 12.0F);
    }
    visit("output_gain_db", s.output_gain_db, -24.0F, 12.0F);
    visit("limiter", s.limiter_enabled);
    visit("ceiling_db", s.ceiling_db, -12.0F, 0.0F);
    visit("limiter_attack_ms", s.limiter_attack_ms, 0.2F, 5.0F);
    visit("limiter_release_ms", s.limiter_release_ms, 10.0F, 1000.0F);
    visit("true_peak", s.true_peak);
}

namespace detail {
struct RangeCheck {
    bool ok = true;
    void operator()(const char*, const bool&) {}
    void operator()(const char*, const float& value, float lowest, float highest) {
        ok = ok && value >= lowest && value <= highest;  // false for a value that is not a number
    }
};
}  // namespace detail

inline bool processor_settings_are_valid(const ProcessorSettings& settings) {
    detail::RangeCheck check;
    visit_settings(settings, check);
    return check.ok;
}

constexpr std::uint32_t kProcessorMinimumRate = 32000;
constexpr std::uint32_t kProcessorMaximumRate = 192000;
// An input beyond this (18 dB over full scale) is taken as a fault of the source and held here.
constexpr float kProcessorInputLimit = 8.0F;

// Levels and gains since the previous call of take_meters().
struct ProcessorMeters {
    std::uint64_t frames = 0;
    double input_peak_dbfs = kSilenceDbfs;
    double input_rms_dbfs = kSilenceDbfs;
    double output_peak_dbfs = kSilenceDbfs;
    double output_rms_dbfs = kSilenceDbfs;
    double agc_gain_db = 0.0;                          // gain of the AGC now
    double band_reduction_db[kBands] = {0.0, 0.0, 0.0};  // most taken away by each band
    double limiter_reduction_db = 0.0;                 // most taken away by the limiter
    std::uint64_t invalid_input = 0;                   // samples that were not finite numbers, taken as silence
    std::uint64_t input_held = 0;                      // samples beyond kProcessorInputLimit
    std::uint64_t output_clipped = 0;                  // samples cut at the ceiling (limiter off: at full scale)
};

inline std::string processor_meters_to_json(const ProcessorMeters& meters) {
    const auto number = [](std::string& out, const char* name, double value) {
        out += name;
        detail::append_fixed2(out, std::isfinite(value) ? value : 0.0);
    };
    std::string out = "{\"frames\":" + std::to_string(meters.frames);
    number(out, ",\"input_peak_dbfs\":", meters.input_peak_dbfs);
    number(out, ",\"input_rms_dbfs\":", meters.input_rms_dbfs);
    number(out, ",\"output_peak_dbfs\":", meters.output_peak_dbfs);
    number(out, ",\"output_rms_dbfs\":", meters.output_rms_dbfs);
    number(out, ",\"agc_gain_db\":", meters.agc_gain_db);
    number(out, ",\"band_reduction_db\":[", meters.band_reduction_db[0]);
    number(out, ",", meters.band_reduction_db[1]);
    number(out, ",", meters.band_reduction_db[2]);
    number(out, "],\"limiter_reduction_db\":", meters.limiter_reduction_db);
    out += ",\"invalid_input\":" + std::to_string(meters.invalid_input) + ",\"input_held\":" + std::to_string(meters.input_held) +
           ",\"output_clipped\":" + std::to_string(meters.output_clipped) + "}";
    return out;
}

// Allocates only in configure(); process() never does. Not thread safe.
class AudioProcessor {
public:
    AudioProcessor() { configure(ProcessorSettings{}, 48000); }

    // Applies the settings and restarts the signal. Invalid settings or rate are refused and nothing changes.
    bool configure(const ProcessorSettings& settings, std::uint32_t sample_rate) {
        if (!processor_settings_are_valid(settings) || sample_rate < kProcessorMinimumRate || sample_rate > kProcessorMaximumRate) {
            return false;
        }
        settings_ = settings;
        rate_ = sample_rate;
        const double rate = static_cast<double>(sample_rate);
        input_gain_ = static_cast<float>(db_to_gain(settings.input_gain_db));
        output_gain_ = static_cast<float>(db_to_gain(settings.output_gain_db));
        ceiling_ = settings.limiter_enabled ? static_cast<float>(db_to_gain(settings.ceiling_db)) : 1.0F;
        agc_.configure(settings.agc, rate);
        for (int channel = 0; channel < 2; ++channel) {
            splitter_[channel].configure(settings.crossover_low_hz, settings.crossover_high_hz, rate);
        }
        for (int band = 0; band < kBands; ++band) {
            compressor_[band].configure(settings.bands[band], rate);
        }
        const std::size_t look = static_cast<std::size_t>(static_cast<double>(settings.limiter_attack_ms) * 1.0e-3 * rate + 0.5);
        limiter_.configure(look, one_pole_step(settings.limiter_release_ms, rate));
        const bool between = settings.limiter_enabled && settings.true_peak;
        delay_.assign(settings.limiter_enabled ? limiter_.look() + (between ? TruePeakDetector::kDelay : 0) : 0, StereoFrame{});
        for (TruePeakDetector& detector : detector_) {
            detector.reset();
        }
        last_peak_ = 0.0F;
        position_ = 0;
        take_meters();
        return true;
    }

    const ProcessorSettings& settings() const { return settings_; }
    std::uint32_t sample_rate() const { return rate_; }
    // Frames by which the output is behind the input.
    std::size_t delay() const { return delay_.size(); }

    StereoFrame process(StereoFrame input) {
        float left = clean(input.left);
        float right = clean(input.right);
        note(left, right, input_peak_, input_square_);
        left *= input_gain_;
        right *= input_gain_;
        if (settings_.agc.enabled) {
            const double gain = agc_.process(left, right);
            left = static_cast<float>(left * gain);
            right = static_cast<float>(right * gain);
        }
        if (settings_.multiband_enabled) {
            float lefts[kBands];
            float rights[kBands];
            splitter_[0].process(left, lefts);
            splitter_[1].process(right, rights);
            left = 0.0F;
            right = 0.0F;
            for (int band = 0; band < kBands; ++band) {
                const double gain = compressor_[band].process(lefts[band], rights[band]);
                left += static_cast<float>(lefts[band] * gain);
                right += static_cast<float>(rights[band] * gain);
                if (compressor_[band].reduction_db() > band_reduction_[band]) {
                    band_reduction_[band] = compressor_[band].reduction_db();
                }
            }
        }
        StereoFrame out{left * output_gain_, right * output_gain_};
        if (settings_.limiter_enabled) {
            const float a = std::fabs(out.left);
            const float b = std::fabs(out.right);
            const float loudest = a > b ? a : b;
            float peak = loudest;
            if (settings_.true_peak) {
                // The detectors answer for a sample kDelay frames old: the interval after it and the one before it.
                const float left_peak = detector_[0].process(out.left);
                const float right_peak = detector_[1].process(out.right);
                const float after = left_peak > right_peak ? left_peak : right_peak;
                peak = after > last_peak_ ? after : last_peak_;
                last_peak_ = after;
            }
            const double gain = limiter_.process(peak > ceiling_ ? ceiling_ / peak : 1.0F);
            const StereoFrame delayed = delay_[position_];
            delay_[position_] = out;
            position_ = position_ + 1 == delay_.size() ? 0 : position_ + 1;
            out.left = static_cast<float>(delayed.left * gain);
            out.right = static_cast<float>(delayed.right * gain);
            if (gain < lowest_gain_) {
                lowest_gain_ = gain;
            }
        }
        out.left = cut(out.left);
        out.right = cut(out.right);
        note(out.left, out.right, output_peak_, output_square_);
        ++frames_;
        return out;
    }

    // out may be the same array as in.
    void process(const StereoFrame* in, StereoFrame* out, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            out[i] = process(in[i]);
        }
    }

    // The meters since the previous call; the levels, the reductions and the counters then start again.
    ProcessorMeters take_meters() {
        ProcessorMeters meters;
        meters.frames = frames_;
        meters.input_peak_dbfs = level_to_dbfs(input_peak_);
        meters.output_peak_dbfs = level_to_dbfs(output_peak_);
        if (frames_ > 0) {
            meters.input_rms_dbfs = level_to_dbfs(std::sqrt(input_square_ / (2.0 * static_cast<double>(frames_))));
            meters.output_rms_dbfs = level_to_dbfs(std::sqrt(output_square_ / (2.0 * static_cast<double>(frames_))));
        }
        meters.agc_gain_db = settings_.agc.enabled ? agc_.gain_db() : 0.0;
        for (int band = 0; band < kBands; ++band) {
            meters.band_reduction_db[band] = band_reduction_[band];
            band_reduction_[band] = 0.0;
        }
        meters.limiter_reduction_db = lowest_gain_ < 1.0 ? -20.0 * std::log10(lowest_gain_ > 1.0e-6 ? lowest_gain_ : 1.0e-6) : 0.0;
        meters.invalid_input = invalid_;
        meters.input_held = held_;
        meters.output_clipped = clipped_;
        frames_ = 0;
        input_peak_ = output_peak_ = 0.0;
        input_square_ = output_square_ = 0.0;
        lowest_gain_ = 1.0;
        invalid_ = held_ = clipped_ = 0;
        return meters;
    }

private:
    float clean(float value) {
        if (!std::isfinite(value)) {
            ++invalid_;
            return 0.0F;
        }
        if (value > kProcessorInputLimit || value < -kProcessorInputLimit) {
            ++held_;
            return value > 0.0F ? kProcessorInputLimit : -kProcessorInputLimit;
        }
        return value;
    }

    // The ceiling is a promise: whatever rounding leaves above it is cut. Only more than rounding is counted.
    float cut(float value) {
        if (value <= ceiling_ && value >= -ceiling_) {
            return value;
        }
        if (std::fabs(value) > ceiling_ * 1.00001F) {
            ++clipped_;
        }
        return value > 0.0F ? ceiling_ : -ceiling_;
    }

    static void note(float left, float right, double& peak, double& square) {
        const double a = std::fabs(static_cast<double>(left));
        const double b = std::fabs(static_cast<double>(right));
        peak = a > peak ? a : peak;
        peak = b > peak ? b : peak;
        square += a * a + b * b;
    }

    ProcessorSettings settings_;
    std::uint32_t rate_ = 48000;
    float input_gain_ = 1.0F;
    float output_gain_ = 1.0F;
    float ceiling_ = 1.0F;
    Agc agc_;
    ThreeBandSplitter splitter_[2];
    Compressor compressor_[kBands];
    LookaheadGain limiter_;
    std::vector<StereoFrame> delay_;
    TruePeakDetector detector_[2];
    float last_peak_ = 0.0F;
    std::size_t position_ = 0;
    std::uint64_t frames_ = 0;
    double input_peak_ = 0.0;
    double output_peak_ = 0.0;
    double input_square_ = 0.0;
    double output_square_ = 0.0;
    double band_reduction_[kBands] = {0.0, 0.0, 0.0};
    double lowest_gain_ = 1.0;
    std::uint64_t invalid_ = 0;
    std::uint64_t held_ = 0;
    std::uint64_t clipped_ = 0;
};

}  // namespace nexuswave::dsp
