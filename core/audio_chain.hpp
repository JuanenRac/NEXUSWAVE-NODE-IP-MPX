// NEXUSWAVE-NODE-IP-MPX - the audio chain of the node: RTP datagrams in, stereo MPX out.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

#include "dsp/mpx_generator.hpp"
#include "dsp/rate_converter.hpp"
#include "chain_meters.hpp"
#include "processed_source.hpp"
#include "rtp_jitter.hpp"
#include "rtp_receiver.hpp"
#include "stream_protection.hpp"

namespace nexuswave {

struct AudioChainConfig {
    StreamBufferConfig buffer{};
    NetworkInputConfig network{};
    RtpConfig rtp{};
    dsp::MpxConfig mpx{};
    ProtectionConfig protection{};  // off unless wait_ms is set
    bool measure_jitter = true;      // count the jitter of the arrivals; it changes nothing of the audio
    bool process = false;            // the audio processor before the pre-emphasis; off by default
    dsp::ProcessorSettings processor{};
};

// StreamProtector (when on) -> RtpReceiver -> NetworkInput -> StreamBuffer -> AudioProcessor (when on) ->
// RateConvertingSource -> MpxGenerator.
// One thread may call on_datagram() while another calls render(): the buffer is locked only while it is written or read, never
// while the composite is computed. configure(), generator() and the counters are for when neither of the two is running.
class AudioChain {
public:
    // False, and nothing changes, when a part of the configuration is not valid. It allocates memory.
    bool configure(const AudioChainConfig& config) {
        if (!StreamBuffer::config_is_valid(config.buffer) || !dsp::mpx_config_is_valid(config.mpx) ||
            !dsp::RateConverter::rates_are_supported(config.buffer.sample_rate, config.mpx.sample_rate) ||
            !StreamProtector::config_is_valid(config.protection, config.rtp) ||
            // A packet given up later than the audio held would always run the buffer dry.
            (config.protection.wait_ms > 0 && config.protection.wait_ms >= config.buffer.target_ms) ||
            (config.process && !dsp::processor_settings_are_valid(config.processor)) ||
            !receiver_.configure(config.rtp)) {
            return false;
        }
        protector_.configure(config.protection, config.rtp);
        jitter_.reset();
        payload_type_ = config.rtp.payload_type;
        measure_jitter_ = config.measure_jitter;
        sample_rate_ = config.buffer.sample_rate;
        converted_.reset();
        processed_.reset();
        source_.reset();
        buffer_.configure(config.buffer);
        input_.configure(config.network, config.buffer.sample_rate);
        generator_.configure(config.mpx);
        source_ = std::make_unique<Locked>(mutex_, buffer_, config.buffer.sample_rate, meter_);
        dsp::AudioSource* audio = source_.get();
        if (config.process) {
            processed_ = std::make_unique<ProcessedSource>(*source_, config.processor);
            audio = processed_.get();
        }
        converted_ = std::make_unique<dsp::RateConvertingSource>(*audio, config.mpx.sample_rate);
        return true;
    }

    // path is 0 or 1 and matters only when the protection is on. now_us is the time of arrival, used by the protection and,
    // when it is not 0, to measure the jitter of the first path.
    RtpStatus on_datagram(const std::uint8_t* data, std::size_t size, std::size_t path = 0, std::uint64_t now_us = 0) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!converted_) {
            return RtpStatus::kNotConfigured;
        }
        RtpPacket arrived;
        if (measure_jitter_ && now_us != 0 && path == 0 && RtpReceiver::parse(data, size, arrived) == RtpStatus::kOk &&
            arrived.payload_type == payload_type_) {
            jitter_.on_packet(arrived.timestamp, arrived.ssrc, now_us, sample_rate_);
        }
        if (!protector_.enabled()) {
            return receiver_.on_datagram(data, size);
        }
        const std::uint64_t refused = protector_.counters().rejected;
        buffer_.begin_batch();
        protector_.on_datagram(data, size, path, now_us, [this](const std::uint8_t* at, std::size_t bytes) {
            receiver_.on_datagram(at, bytes);
        });
        buffer_.end_batch();
        return protector_.counters().rejected == refused ? RtpStatus::kOk : RtpStatus::kRefused;
    }

    // Gives up the packets that have waited long enough. Call it regularly, also when nothing arrives.
    void poll(std::uint64_t now_us) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (converted_ && protector_.enabled()) {
            buffer_.begin_batch();
            protector_.poll(now_us, [this](const std::uint8_t* at, std::size_t bytes) { receiver_.on_datagram(at, bytes); });
            buffer_.end_batch();
        }
    }

    // Writes count composite samples at the rate of the generator. Audio that has not arrived is silence, so the pilot and the
    // RDS stay on air. False, writing nothing, before a successful configure().
    bool render(float* composite, std::size_t count) { return converted_ && generator_.render(*converted_, composite, count); }

    // Measures the audio as it leaves the stream buffer, before any processing. Null: none. Set it while neither thread runs;
    // the meter is written by the thread that calls render().
    void set_input_meter(StereoMeter* meter) { meter_ = meter; }

    dsp::MpxGenerator& generator() { return generator_; }
    double jitter_us() const { return jitter_.microseconds(); }
    const RtpCounters& rtp_counters() const { return receiver_.counters(); }
    const StreamProtector& protector() const { return protector_; }

    // The counters of the stream as it came from the network: with the protection on, loss is what was left after it, and
    // reordering and duplicates are those it saw, which the decoder behind it no longer does.
    RtpCounters stream_counters() const {
        RtpCounters counters = receiver_.counters();
        if (protector_.enabled()) {
            counters.reordered = protector_.counters().reordered;
            counters.duplicates = protector_.counters().duplicates;
        }
        return counters;
    }
    const NetworkInputCounters& network_counters() const { return input_.counters(); }
    const StreamBuffer& buffer() const { return buffer_; }

private:
    class Locked final : public dsp::AudioSource {
    public:
        Locked(std::mutex& mutex, StreamBuffer& buffer, std::uint32_t rate, StereoMeter* const& meter)
            : mutex_(mutex), source_(buffer, rate), meter_(meter) {}

        std::uint32_t sample_rate() const override { return source_.sample_rate(); }

        std::size_t read(dsp::StereoFrame* frames, std::size_t count) override {
            const std::lock_guard<std::mutex> lock(mutex_);
            const std::size_t got = source_.read(frames, count);
            if (meter_ != nullptr) {
                meter_->add(frames, got < count ? got : count);
            }
            return got;
        }

    private:
        std::mutex& mutex_;
        BufferedAudioSource<dsp::AudioSource, dsp::StereoFrame> source_;
        StereoMeter* const& meter_;
    };

    std::mutex mutex_;
    StereoMeter* meter_ = nullptr;
    StreamBuffer buffer_;
    NetworkInput input_{buffer_};
    RtpReceiver receiver_{input_};
    StreamProtector protector_;
    RtpJitter jitter_;
    std::uint8_t payload_type_ = 96;
    bool measure_jitter_ = true;
    std::uint32_t sample_rate_ = 48000;
    dsp::MpxGenerator generator_;
    std::unique_ptr<Locked> source_;
    std::unique_ptr<ProcessedSource> processed_;
    std::unique_ptr<dsp::RateConvertingSource> converted_;
};

}  // namespace nexuswave
