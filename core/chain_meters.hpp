// NEXUSWAVE-NODE-IP-MPX - readings for level meters: the audio as it enters the chain and the composite, and their JSON text.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The fields are the ones of ChainMeters in the server contract. A part or a value that could not be obtained is left out,
// never written as zero. Nothing here opens a socket. One thread only: the one that reads the audio and renders.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "dsp/audio_source.hpp"
#include "dsp/chain_status.hpp"

namespace nexuswave {

constexpr float kClipLevel = 0.999F;  // a sample at or above this is at full scale

struct ChannelLevel {
    double peak_dbfs = dsp::kSilenceDbfs;
    double rms_dbfs = dsp::kSilenceDbfs;
};

struct InputLevels {
    ChannelLevel left;
    ChannelLevel right;
    bool silence = true;
    std::uint64_t clipped_samples = 0;
};

// Peak and RMS of each channel of what goes through it, since the previous take().
class StereoMeter {
public:
    void add(const dsp::StereoFrame* frames, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            take_sample(frames[i].left, peak_[0], squares_[0]);
            take_sample(frames[i].right, peak_[1], squares_[1]);
        }
        frames_ += count;
    }

    // Nothing when no audio went through: that is not the same as silence. silence_dbfs: both peaks under it.
    std::optional<InputLevels> take(double silence_dbfs) {
        if (frames_ == 0) {
            return std::nullopt;
        }
        InputLevels levels;
        ChannelLevel* const channel[2] = {&levels.left, &levels.right};
        for (int i = 0; i < 2; ++i) {
            channel[i]->peak_dbfs = dsp::level_to_dbfs(peak_[i]);
            channel[i]->rms_dbfs = dsp::level_to_dbfs(std::sqrt(squares_[i] / static_cast<double>(frames_)));
        }
        levels.silence = levels.left.peak_dbfs < silence_dbfs && levels.right.peak_dbfs < silence_dbfs;
        levels.clipped_samples = clipped_;
        *this = StereoMeter();
        return levels;
    }

private:
    void take_sample(float value, double& peak, double& squares) {
        if (!std::isfinite(value)) {
            return;
        }
        const double size = std::fabs(static_cast<double>(value));
        peak = size > peak ? size : peak;
        squares += size * size;
        clipped_ += size >= static_cast<double>(kClipLevel) ? 1U : 0U;
    }

    double peak_[2] = {0.0, 0.0};
    double squares_[2] = {0.0, 0.0};
    std::uint64_t clipped_ = 0;
    std::uint64_t frames_ = 0;
};

// Hands the audio of a source on untouched and measures it.
class MeteredSource final : public dsp::AudioSource {
public:
    MeteredSource(dsp::AudioSource& source, StereoMeter& meter) : source_(source), meter_(meter) {}

    std::uint32_t sample_rate() const override { return source_.sample_rate(); }

    std::size_t read(dsp::StereoFrame* frames, std::size_t count) override {
        const std::size_t got = source_.read(frames, count);
        meter_.add(frames, got < count ? got : count);
        return got;
    }

private:
    dsp::AudioSource& source_;
    StereoMeter& meter_;
};

struct MpxLevels {
    std::optional<float> deviation_khz;
    std::optional<float> pilot_percent;
    std::optional<float> rds_percent;
    std::uint64_t clipped_samples = 0;
};

struct ChainMeterReadings {
    std::uint32_t window_ms = 500;
    std::optional<InputLevels> input;
    std::optional<MpxLevels> mpx;
};

namespace detail {

inline void append_level(std::string& out, const char* name, const ChannelLevel& level) {
    out += std::string("\"") + name + "\":{\"peak_dbfs\":";
    dsp::detail::append_fixed2(out, level.peak_dbfs);
    out += ",\"rms_dbfs\":";
    dsp::detail::append_fixed2(out, level.rms_dbfs);
    out += '}';
}

inline void append_reading(std::string& out, const char* name, const std::optional<float>& value) {
    if (!value || !std::isfinite(*value) || *value < 0.0F || *value > 1.0e6F) {
        return;
    }
    out += std::string("\"") + name + "\":";
    dsp::detail::append_fixed2(out, *value);
    out += ',';
}

}  // namespace detail

// Adds "simulated" and "meters" to the text of a chain status (the one of chain_status_to_json). False, and out untouched,
// when the status is not a JSON object or the window is out of range.
inline bool chain_status_with_meters(const std::string& status, bool simulated, const ChainMeterReadings& meters,
                                     std::string& out) {
    if (status.size() < 2 || status.front() != '{' || status.back() != '}' || meters.window_ms < 1 || meters.window_ms > 60000) {
        return false;
    }
    std::string text = status.substr(0, status.size() - 1);
    text += std::string(",\"simulated\":") + (simulated ? "true" : "false");
    text += ",\"meters\":{\"window_ms\":" + std::to_string(meters.window_ms);
    if (meters.input) {
        text += ",\"input\":{";
        detail::append_level(text, "left", meters.input->left);
        text += ',';
        detail::append_level(text, "right", meters.input->right);
        text += std::string(",\"silence\":") + (meters.input->silence ? "true" : "false");
        text += ",\"clipped_samples\":" + std::to_string(meters.input->clipped_samples) + '}';
    }
    if (meters.mpx) {
        text += ",\"mpx\":{";
        detail::append_reading(text, "deviation_khz", meters.mpx->deviation_khz);
        detail::append_reading(text, "pilot_percent", meters.mpx->pilot_percent);
        detail::append_reading(text, "rds_percent", meters.mpx->rds_percent);
        text += "\"clipped_samples\":" + std::to_string(meters.mpx->clipped_samples) + '}';
    }
    text += "}}";
    out = text;
    return true;
}

}  // namespace nexuswave
