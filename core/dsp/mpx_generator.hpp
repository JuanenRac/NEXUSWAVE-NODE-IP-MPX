// NEXUSWAVE-AUDIO-DSP - stereo FM composite with pilot and basic RDS. An output of 1.0 stands for 75 kHz of deviation.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "audio_source.hpp"
#include "composite_clipper.hpp"
#include "hf_limiter.hpp"
#include "lowpass.hpp"
#include "mpx.hpp"
#include "mpx_power.hpp"
#include "peak_limiter.hpp"
#include "pilot_clock.hpp"
#include "preemphasis.hpp"
#include "rds_modulator.hpp"
#include "rds_scheduler.hpp"

namespace nexuswave::dsp {

struct MpxConfig {
    std::uint32_t sample_rate = 192000;
    double pre_emphasis_us = 50.0;      // ITU-R BS.450: 50 or 75; 0 turns it off for measurements
    float pilot_level = 0.09F;          // ITU-R BS.450: 8 to 10 % of the maximum deviation
    float rds_level = 2.0F / 75.0F;     // IEC 62106: 1 to 7.5 kHz of the 75 kHz; 2 kHz is its recommendation
    bool stereo = true;
    bool rds = true;
    bool rds_quadrature = true;         // IEC 62106: in quadrature with, or in phase with, the third harmonic of the pilot
    LimiterConfig limiter{};            // peak limiter of the audio part; off by default
    HfLimiterConfig hf_limiter{};       // treble limiter that knows the pre-emphasis; off by default
    ClipperConfig clipper{};            // clipper of the audio part that spares the pilot and the RDS; off by default
    PowerLimitConfig power_limit{};     // ITU-R BS.412 multiplex power limiter; off by default
};

// Lowest rate that holds the whole composite (57 kHz plus 2.4 kHz of RDS) with room for the output filter.
constexpr std::uint32_t kMpxMinimumRate = 128000;
constexpr std::uint32_t kMpxMaximumRate = 768000;

inline bool mpx_config_is_valid(const MpxConfig& config) {
    const bool rate = config.sample_rate >= kMpxMinimumRate && config.sample_rate <= kMpxMaximumRate;
    const bool emphasis = config.pre_emphasis_us == 0.0 || config.pre_emphasis_us == 50.0 || config.pre_emphasis_us == 75.0;
    const bool pilot = config.pilot_level >= 0.08F && config.pilot_level <= 0.10F;
    const bool data = config.rds_level >= 1.0F / 75.0F && config.rds_level <= 7.5F / 75.0F;
    return rate && emphasis && pilot && data && limiter_config_is_valid(config.limiter) && hf_limiter_config_is_valid(config.hf_limiter) &&
           clipper_config_is_valid(config.clipper) && power_limit_config_is_valid(config.power_limit);
}

struct MpxCounters {
    std::uint64_t samples = 0;
    std::uint64_t audio_clipped = 0;      // a channel reached full scale after the pre-emphasis
    std::uint64_t audio_limited = 0;      // the audio part of the composite went over its share (overshoot of the filter)
    std::uint64_t invalid_input = 0;      // samples that were not finite numbers, taken as silence
    std::uint64_t underrun = 0;           // frames that the source did not deliver, taken as silence
    std::uint64_t limiter_reduced = 0;    // samples for which the peak limiter lowered the gain
    std::uint64_t limiter_clipped = 0;    // samples the limiter could not bring under its ceiling (should stay at zero)
    float limiter_lowest_gain = 1.0F;     // lowest gain the limiter applied
    float peak = 0.0F;                    // highest composite value there would have been without that limit
    std::uint64_t hf_reduced = 0;         // samples that got less than the whole pre-emphasis from the treble limiter
    float hf_lowest_share = 1.0F;         // lowest share of the pre-emphasis it left
    std::uint64_t clipper_clipped = 0;    // samples that went over the ceiling into the composite clipper
    float power_lowest_gain = 1.0F;       // lowest gain the multiplex power limiter applied
};

class MpxGenerator {
public:
    MpxGenerator() : clock_(MpxConfig{}.sample_rate) { configure(MpxConfig{}); }

    // Applies a configuration and restarts the signal. An invalid one is refused and nothing changes.
    bool configure(const MpxConfig& config) {
        if (!mpx_config_is_valid(config)) {
            return false;
        }
        if (utc_at_.has_value()) {  // the time goes on at the new rate
            utc_at_ = now_utc();
            utc_samples_ = 0;
        }
        config_ = config;
        clock_ = PilotClock(config.sample_rate);
        const double rate = static_cast<double>(config.sample_rate);
        left_emphasis_.configure(config.pre_emphasis_us, rate);
        right_emphasis_.configure(config.pre_emphasis_us, rate);
        left_filter_.configure(rate);
        right_filter_.configure(rate);
        modulator_ = RdsModulator();
        limiter_.configure(config.limiter, audio_gain(), rate);
        if (config.hf_limiter.enabled) {
            hf_limiter_.configure(config.hf_limiter, rate);
        }
        if (config.clipper.enabled) {
            clipper_.configure(config.clipper, audio_gain(), rate);
        }
        if (config.power_limit.enabled) {
            power_limiter_.configure(config.power_limit, config.sample_rate);
        }
        meter_.configure(config.sample_rate);
        rds_.set_signal_stereo(config.stereo);
        counters_ = MpxCounters{};
        rds_on_air_ = false;
        return true;
    }

    const MpxConfig& config() const { return config_; }
    const MpxCounters& counters() const { return counters_; }
    // The RDS engine: give it the settings of the station with set_config(). Changes take effect from the next group. No RDS
    // is sent until valid settings are accepted; the first group starts at the first sample generated after that.
    RdsScheduler& rds() { return rds_; }

    // The time of the next sample, in seconds since 1970-01-01 UTC. The samples generated after it move it on. Without it
    // no clock time group is sent. Give it again now and then: the sample clock drifts.
    void set_utc_time(std::uint64_t utc_seconds) {
        utc_at_ = utc_seconds;
        utc_samples_ = 0;
    }

    // Takes the time away, for a clock that can no longer be trusted: no more groups 4A until it is given again.
    void clear_utc_time() { utc_at_.reset(); }

    // Share of the full deviation left to the audio after the pilot and the RDS. The share of the RDS stays reserved while it
    // waits for a programme identification, so that the audio level does not jump when it starts.
    float audio_gain() const {
        return 1.0F - (config_.stereo ? config_.pilot_level : 0.0F) - (config_.rds ? config_.rds_level : 0.0F);
    }

    // Samples by which the audio comes out behind the input.
    // The clipper, the peak limiter and the power limiter put the whole composite (audio, pilot and RDS) that much later, so
    // they stay aligned.
    std::size_t audio_delay() const {
        return left_filter_.delay() + (config_.hf_limiter.enabled ? hf_limiter_.delay() : 0) +
               (config_.clipper.enabled ? clipper_.delay() : 0) + (config_.limiter.enabled ? limiter_.delay() : 0) +
               (config_.power_limit.enabled ? power_limiter_.delay() : 0);
    }

    // Multiplex power of what has come out, as ITU-R BS.412 measures it (mpx_power.hpp).
    const MpxPowerMeter& power() const { return meter_; }

    float sample(float left, float right) {
        float emphasised_left = 0.0F;
        float emphasised_right = 0.0F;
        if (config_.hf_limiter.enabled) {
            const float in_left = limit(finite(left));
            const float in_right = limit(finite(right));
            hf_limiter_.process(in_left, in_right, left_emphasis_.process(in_left), right_emphasis_.process(in_right), emphasised_left,
                                emphasised_right);
            counters_.hf_reduced = hf_limiter_.reduced_samples();
            counters_.hf_lowest_share = hf_limiter_.lowest_share();
        } else {
            emphasised_left = left_emphasis_.process(finite(left));
            emphasised_right = right_emphasis_.process(finite(right));
        }
        const float filtered_left = left_filter_.process(limit(emphasised_left));
        const float filtered_right = right_filter_.process(limit(emphasised_right));
        const double phase = clock_.phase();
        const float gain = audio_gain();
        float audio = 0.0F;
        float added = 0.0F;  // pilot and RDS, which the limit below never touches
        if (config_.stereo) {
            audio = mpx_sample(filtered_left, filtered_right, static_cast<float>(phase), MpxGains{gain, gain, 0.0F});
            added = config_.pilot_level * static_cast<float>(std::sin(phase));
        } else {
            audio = gain * 0.5F * (filtered_left + filtered_right);
        }
        if (config_.rds && !rds_on_air_ && rds_.configured()) {
            modulator_.next_bit(rds_, now_utc());
            rds_on_air_ = true;
        }
        if (config_.rds) {
            const double carrier = config_.rds_quadrature ? std::cos(3.0 * phase) : std::sin(3.0 * phase);
            added += config_.rds_level * static_cast<float>(modulator_.value(clock_.bit_position()) * carrier);
        }
        if (clock_.advance() && config_.rds) {
            // Settings taken away (clear) stops the RDS at the next bit period.
            rds_on_air_ = rds_on_air_ && rds_.configured();
            if (rds_on_air_) {
                modulator_.next_bit(rds_, now_utc());
            } else {
                modulator_.next_idle();
            }
        }
        ++counters_.samples;
        ++utc_samples_;
        if (std::fabs(audio + added) > counters_.peak) {
            counters_.peak = std::fabs(audio + added);
        }
        if (config_.clipper.enabled) {
            audio = clipper_.process(audio, added, added);
            counters_.clipper_clipped = clipper_.clipped_samples();
        }
        if (config_.limiter.enabled) {
            audio = limiter_.process(audio, added, added);
            counters_.limiter_reduced = limiter_.reduced_samples();
            counters_.limiter_clipped = limiter_.clipped_samples();
            counters_.limiter_lowest_gain = limiter_.lowest_gain();
        }
        if (audio > gain || audio < -gain) {
            ++counters_.audio_limited;
            audio = audio > 0.0F ? gain : -gain;
        }
        if (config_.power_limit.enabled) {
            audio = power_limiter_.process(audio, added, added);
            counters_.power_lowest_gain = power_limiter_.lowest_gain();
        }
        meter_.add(audio + added);
        return audio + added;
    }

    void process(const StereoFrame* frames, float* composite, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            composite[i] = sample(frames[i].left, frames[i].right);
        }
    }

    // Fills count composite samples from a source. Missing frames are silence, so the pilot and the RDS stay on air.
    // Returns false, writing nothing, when the source does not run at the rate of the generator.
    bool render(AudioSource& source, float* composite, std::size_t count) {
        if (source.sample_rate() != config_.sample_rate) {
            return false;
        }
        StereoFrame block[64];
        std::size_t done = 0;
        while (done < count) {
            const std::size_t wanted = count - done < 64 ? count - done : 64;
            std::size_t got = source.read(block, wanted);
            got = got > wanted ? wanted : got;
            for (std::size_t i = got; i < wanted; ++i) {
                block[i] = StereoFrame{};
            }
            counters_.underrun += wanted - got;
            process(block, composite + done, wanted);
            done += wanted;
        }
        return true;
    }

private:
    std::optional<std::uint64_t> now_utc() const {
        if (!utc_at_.has_value()) return std::nullopt;
        return *utc_at_ + utc_samples_ / config_.sample_rate;
    }

    float finite(float value) {
        if (std::isfinite(value)) {
            return value;
        }
        ++counters_.invalid_input;
        return 0.0F;
    }

    float limit(float value) {
        if (value <= 1.0F && value >= -1.0F) {
            return value;
        }
        ++counters_.audio_clipped;
        return value > 0.0F ? 1.0F : -1.0F;
    }

    MpxConfig config_{};
    PilotClock clock_;
    PreEmphasis left_emphasis_;
    PreEmphasis right_emphasis_;
    AudioLowPass left_filter_;
    AudioLowPass right_filter_;
    RdsScheduler rds_{RdsProfile::kFull};
    std::optional<std::uint64_t> utc_at_;
    std::uint64_t utc_samples_ = 0;
    RdsModulator modulator_;
    PeakLimiter limiter_;
    HfLimiter hf_limiter_;
    CompositeClipper clipper_;
    MpxPowerLimiter power_limiter_;
    MpxPowerMeter meter_;
    MpxCounters counters_{};
    bool rds_on_air_ = false;
};

}  // namespace nexuswave::dsp
