// NEXUSWAVE-NODE-IP-MPX - the audio chain of the node: RTP datagrams in, stereo MPX out.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

#include "dsp/mpx_generator.hpp"
#include "dsp/rate_converter.hpp"
#include "rtp_receiver.hpp"

namespace nexuswave {

struct AudioChainConfig {
    StreamBufferConfig buffer{};
    NetworkInputConfig network{};
    RtpConfig rtp{};
    dsp::MpxConfig mpx{};
};

// RtpReceiver -> NetworkInput -> StreamBuffer -> RateConvertingSource -> MpxGenerator.
// One thread may call on_datagram() while another calls render(): the buffer is locked only while it is written or read, never
// while the composite is computed. configure(), generator() and the counters are for when neither of the two is running.
class AudioChain {
public:
    // False, and nothing changes, when a part of the configuration is not valid. It allocates memory.
    bool configure(const AudioChainConfig& config) {
        if (!StreamBuffer::config_is_valid(config.buffer) || !dsp::mpx_config_is_valid(config.mpx) ||
            !dsp::RateConverter::rates_are_supported(config.buffer.sample_rate, config.mpx.sample_rate) ||
            !receiver_.configure(config.rtp)) {
            return false;
        }
        converted_.reset();
        source_.reset();
        buffer_.configure(config.buffer);
        input_.configure(config.network, config.buffer.sample_rate);
        generator_.configure(config.mpx);
        source_ = std::make_unique<Locked>(mutex_, buffer_, config.buffer.sample_rate);
        converted_ = std::make_unique<dsp::RateConvertingSource>(*source_, config.mpx.sample_rate);
        return true;
    }

    RtpStatus on_datagram(const std::uint8_t* data, std::size_t size) {
        const std::lock_guard<std::mutex> lock(mutex_);
        return converted_ ? receiver_.on_datagram(data, size) : RtpStatus::kNotConfigured;
    }

    // Writes count composite samples at the rate of the generator. Audio that has not arrived is silence, so the pilot and the
    // RDS stay on air. False, writing nothing, before a successful configure().
    bool render(float* composite, std::size_t count) { return converted_ && generator_.render(*converted_, composite, count); }

    dsp::MpxGenerator& generator() { return generator_; }
    const RtpCounters& rtp_counters() const { return receiver_.counters(); }
    const NetworkInputCounters& network_counters() const { return input_.counters(); }
    const StreamBuffer& buffer() const { return buffer_; }

private:
    class Locked final : public dsp::AudioSource {
    public:
        Locked(std::mutex& mutex, StreamBuffer& buffer, std::uint32_t rate) : mutex_(mutex), source_(buffer, rate) {}

        std::uint32_t sample_rate() const override { return source_.sample_rate(); }

        std::size_t read(dsp::StereoFrame* frames, std::size_t count) override {
            const std::lock_guard<std::mutex> lock(mutex_);
            return source_.read(frames, count);
        }

    private:
        std::mutex& mutex_;
        BufferedAudioSource<dsp::AudioSource, dsp::StereoFrame> source_;
    };

    std::mutex mutex_;
    StreamBuffer buffer_;
    NetworkInput input_{buffer_};
    RtpReceiver receiver_{input_};
    dsp::MpxGenerator generator_;
    std::unique_ptr<Locked> source_;
    std::unique_ptr<dsp::RateConvertingSource> converted_;
};

}  // namespace nexuswave
