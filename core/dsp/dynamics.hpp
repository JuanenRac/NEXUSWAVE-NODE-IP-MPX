// NEXUSWAVE-AUDIO-DSP - automatic gain control and compressor, both linked in stereo.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>

namespace nexuswave::dsp {

inline double db_to_gain(double db) { return std::pow(10.0, db / 20.0); }

// Share of the way to the target that a one-pole filter covers in one sample, for a time constant in milliseconds.
inline double one_pole_step(double time_ms, double sample_rate) { return 1.0 - std::exp(-1.0 / (time_ms * 1.0e-3 * sample_rate)); }

struct AgcSettings {
    bool enabled = false;
    float target_db = -18.0F;    // RMS level it aims at, dB relative to full scale
    float max_boost_db = 9.0F;   // most gain it adds
    float max_cut_db = 12.0F;    // most gain it takes away
    float gate_db = -45.0F;      // under this level the gain is held, so that pauses and noise are not raised
    float attack_ms = 500.0F;    // time constant of the gain going down
    float release_ms = 3000.0F;  // time constant of the gain coming up
};

// Slow level control. The level is the mean square of both channels, integrated over about 100 ms; a second, quick one (10 ms)
// notices a pause before the first one has fallen.
class Agc {
public:
    void configure(const AgcSettings& settings, double sample_rate) {
        settings_ = settings;
        level_step_ = one_pole_step(100.0, sample_rate);
        quick_step_ = one_pole_step(10.0, sample_rate);
        attack_step_ = one_pole_step(settings.attack_ms, sample_rate);
        release_step_ = one_pole_step(settings.release_ms, sample_rate);
        square_ = 0.0;
        quick_ = 0.0;
        gain_db_ = 0.0;
        gain_ = 1.0;
    }

    double process(float left, float right) {
        const double now = (static_cast<double>(left) * left + static_cast<double>(right) * right) / 2.0;
        square_ += (now - square_) * level_step_;
        quick_ += (now - quick_) * quick_step_;
        if (square_ > 1.0e-12) {
            const double level = 10.0 * std::log10(square_);
            if (level >= settings_.gate_db && 10.0 * std::log10(quick_ + 1.0e-12) >= settings_.gate_db) {
                double wanted = static_cast<double>(settings_.target_db) - level;
                wanted = wanted > settings_.max_boost_db ? settings_.max_boost_db : wanted;
                wanted = wanted < -settings_.max_cut_db ? -settings_.max_cut_db : wanted;
                gain_db_ += (wanted - gain_db_) * (wanted < gain_db_ ? attack_step_ : release_step_);
                gain_ = db_to_gain(gain_db_);
            }
        }
        return gain_;
    }

    double gain_db() const { return gain_db_; }

private:
    AgcSettings settings_;
    double level_step_ = 1.0;
    double quick_step_ = 1.0;
    double attack_step_ = 1.0;
    double release_step_ = 1.0;
    double square_ = 0.0;
    double quick_ = 0.0;
    double gain_db_ = 0.0;
    double gain_ = 1.0;
};

struct BandSettings {
    float threshold_db = -18.0F;  // peak level over which the band is turned down, dB relative to full scale
    float ratio = 2.0F;           // dB in for each dB out above the threshold
    float attack_ms = 10.0F;
    float release_ms = 150.0F;
    float makeup_db = 0.0F;       // fixed gain after the compression
};

// Feed-forward peak compressor. One envelope for both channels, so the stereo image does not move.
class Compressor {
public:
    void configure(const BandSettings& settings, double sample_rate) {
        settings_ = settings;
        attack_step_ = one_pole_step(settings.attack_ms, sample_rate);
        release_step_ = one_pole_step(settings.release_ms, sample_rate);
        makeup_ = db_to_gain(settings.makeup_db);
        envelope_ = 0.0;
        reduction_db_ = 0.0;
    }

    // Gain for both channels of the newest frame, makeup included.
    double process(float left, float right) {
        const double a = std::fabs(static_cast<double>(left));
        const double b = std::fabs(static_cast<double>(right));
        const double peak = a > b ? a : b;
        envelope_ += (peak - envelope_) * (peak > envelope_ ? attack_step_ : release_step_);
        reduction_db_ = 0.0;
        if (envelope_ > 1.0e-6) {
            const double over = 20.0 * std::log10(envelope_) - static_cast<double>(settings_.threshold_db);
            if (over > 0.0) {
                reduction_db_ = over * (1.0 - 1.0 / static_cast<double>(settings_.ratio));
            }
        }
        return reduction_db_ > 0.0 ? makeup_ * db_to_gain(-reduction_db_) : makeup_;
    }

    // Gain taken away on the newest frame, in dB (0 or more).
    double reduction_db() const { return reduction_db_; }

private:
    BandSettings settings_;
    double attack_step_ = 1.0;
    double release_step_ = 1.0;
    double makeup_ = 1.0;
    double envelope_ = 0.0;
    double reduction_db_ = 0.0;
};

}  // namespace nexuswave::dsp
