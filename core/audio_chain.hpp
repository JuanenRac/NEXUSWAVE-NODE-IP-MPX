// NEXUSWAVE-NODE-IP-MPX - the audio chain of the node: RTP datagrams in, stereo MPX out.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cmath>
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
    // Fixed time from the timestamp of a sample to its play, in ms; 0: off. It needs a PTP clock (set_clock) and a sender
    // whose RTP timestamps are that clock (mediaclk:direct=0). It replaces buffer.target_ms while the clock is locked.
    std::uint32_t link_offset_ms = 0;
    // With a link offset: render() given the playout time steers by it, so that every receiver of the stream plays each
    // sample at the same moment whatever its network delay and packet time. false: the audio held is steered instead.
    bool link_align = true;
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
            (config.link_offset_ms != 0 && (config.link_offset_ms < 5 || config.link_offset_ms > config.buffer.capacity_ms / 2)) ||
            // A packet given up later than the audio held would always run the buffer dry.
            (config.protection.wait_ms > 0 && config.protection.wait_ms >= config.buffer.target_ms) ||
            (config.process && !dsp::processor_settings_are_valid(config.processor)) ||
            !receiver_.configure(config.rtp)) {
            return false;
        }
        protector_.configure(config.protection, config.rtp);
        jitter_.reset();
        payload_type_ = config.rtp.payload_type;
        target_ms_ = config.buffer.target_ms;
        measure_jitter_ = config.measure_jitter;
        sample_rate_ = config.buffer.sample_rate;
        link_offset_ = std::uint64_t{config.link_offset_ms} * config.buffer.sample_rate / 1000;
        link_align_ = config.link_align;
        sync_error_us_ = 0.0;
        last_us_ = 0;
        clock_locked_ = false;
        transit_known_ = false;
        beyond_offset_ = 0;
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
        last_us_ = now_us > last_us_ ? now_us : last_us_;
        const bool timed = link_offset_ != 0 && clock_locked_ && now_us != 0 &&
                           RtpReceiver::parse(data, size, arrived) == RtpStatus::kOk && arrived.payload_type == payload_type_;
        const auto arrival_ptp = static_cast<std::uint64_t>(static_cast<std::int64_t>(now_us) + clock_offset_us_);
        if (!protector_.enabled()) {
            if (timed) follow_link_offset(arrived.timestamp, arrival_ptp);
            return receiver_.on_datagram(data, size);
        }
        const std::uint64_t copies = protector_.counters().duplicates;
        const std::uint64_t refused = protector_.counters().rejected;
        buffer_.begin_batch();
        protector_.on_datagram(data, size, path, now_us, [this](const std::uint8_t* at, std::size_t bytes) {
            receiver_.on_datagram(at, bytes);
        });
        buffer_.end_batch();
        // The later copy of a packet, from the slower path, says nothing about the delay of the audio that is played.
        if (timed && protector_.counters().duplicates == copies) follow_link_offset(arrived.timestamp, arrival_ptp);
        return protector_.counters().rejected == refused ? RtpStatus::kOk : RtpStatus::kRefused;
    }

    // The PTP time is the time of this computer (the now_us of on_datagram) plus offset_us, while locked. Call it from the
    // thread of on_datagram or with that thread stopped.
    void set_clock(bool locked, std::int64_t offset_us) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (clock_locked_ && !locked) {
            transit_known_ = false;
            buffer_.release_alignment();
            buffer_.set_target(std::uint64_t{target_ms_} * sample_rate_ / 1000);
        }
        clock_locked_ = locked;
        clock_offset_us_ = offset_us;
    }
    // The time from the timestamp of the last packets to their arrival, when a link offset is in use.
    double link_transit_us() const { return transit_known_ ? transit_ * 1.0e6 / sample_rate_ : 0.0; }
    // Packets that came too late for the link offset.
    std::uint64_t beyond_link_offset() const { return beyond_offset_; }

    // Gives up the packets that have waited long enough. Call it regularly, also when nothing arrives.
    void poll(std::uint64_t now_us) {
        const std::lock_guard<std::mutex> lock(mutex_);
        last_us_ = now_us > last_us_ ? now_us : last_us_;
        if (converted_ && protector_.enabled()) {
            buffer_.begin_batch();
            protector_.poll(now_us, [this](const std::uint8_t* at, std::size_t bytes) { receiver_.on_datagram(at, bytes); });
            buffer_.end_batch();
        }
    }

    // Writes count composite samples at the rate of the generator. Audio that has not arrived is silence, so the pilot and the
    // RDS stay on air. False, writing nothing, before a successful configure().
    // play_us: the time of this computer at which the first sample written leaves the output; 0: not known.
    bool render(float* composite, std::size_t count, std::uint64_t play_us = 0) {
        if (!converted_) return false;
        if (play_us != 0) align_playout(play_us, count);
        return generator_.render(*converted_, composite, count);
    }

    // How far the audio is from its playout time, in microseconds (positive: late), as last seen by render(). Meaningful
    // while synchronised().
    double sync_error_us() const { return sync_error_us_; }
    bool synchronised() const { return clock_locked_ && buffer_.aligned(); }
    // Two paths: whether each brought a packet within path_timeout_ms of the last time given to the chain.
    bool path_up(std::size_t path) const { return protector_.path_alive(path, last_us_); }

    // Measures the audio as it leaves the stream buffer, before any processing. Null: none. Set it while neither thread runs;
    // the meter is written by the thread that calls render().
    void set_input_meter(StereoMeter* meter) { meter_ = meter; }

    dsp::MpxGenerator& generator() { return generator_; }
    double jitter_us() const { return jitter_.microseconds(); }
    std::uint32_t highest_sequence() const { return receiver_.extended_sequence(); }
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
    void align_playout(std::uint64_t play_us, std::size_t count) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!link_align_ || link_offset_ == 0 || !clock_locked_ || !transit_known_ || !buffer_.playing()) return;
        const auto ptp = static_cast<std::uint64_t>(static_cast<std::int64_t>(play_us) + clock_offset_us_);
        const std::uint64_t part = ptp % 1000000 * sample_rate_;
        const auto clock = static_cast<std::uint32_t>(ptp / 1000000 * sample_rate_ + part / 1000000);
        const double position = buffer_.position();
        const double whole = std::floor(position);
        const std::uint32_t next = input_.anchor() + static_cast<std::uint32_t>(static_cast<std::uint64_t>(whole));
        // The frame read now leaves the rate converter a little later.
        const double delay = converted_->delay() * sample_rate_ / generator_.config().sample_rate;
        const double late = static_cast<double>(static_cast<std::int32_t>(clock - next - static_cast<std::uint32_t>(link_offset_))) +
                            static_cast<double>(part % 1000000) / 1000000.0 - (position - whole) + delay;
        if (late > sample_rate_ || late < -static_cast<double>(sample_rate_)) return;  // timestamps that are not the clock
        sync_error_us_ = late * 1.0e6 / sample_rate_;
        if (!buffer_.align(late, static_cast<double>(count) / generator_.config().sample_rate)) ++beyond_offset_;
    }

    void follow_link_offset(std::uint32_t timestamp, std::uint64_t ptp_us) {
        const auto clock = static_cast<std::uint32_t>(ptp_us / 1000000 * sample_rate_ +
                                                      ptp_us % 1000000 * sample_rate_ / 1000000);
        const auto transit = static_cast<std::int32_t>(clock - timestamp);
        // A sender whose timestamps are not the PTP clock gives nonsense: more than a second either way is ignored.
        if (transit > static_cast<std::int32_t>(sample_rate_) || transit < -static_cast<std::int32_t>(sample_rate_)) {
            return;
        }
        transit_ = transit_known_ ? transit_ + (transit - transit_) / 64.0 : transit;
        transit_known_ = true;
        const double wanted = static_cast<double>(link_offset_) - transit_;
        if (static_cast<double>(link_offset_) - transit < sample_rate_ / 200.0) {
            ++beyond_offset_;
        }
        const double change = wanted - static_cast<double>(buffer_.target());
        if (change > sample_rate_ / 1000.0 || change < -(sample_rate_ / 1000.0)) {
            buffer_.set_target(wanted > 0.0 ? static_cast<std::uint64_t>(wanted) : 0);
        }
    }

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
    std::uint64_t link_offset_ = 0;  // in frames
    std::uint32_t target_ms_ = 60;
    bool clock_locked_ = false;
    std::int64_t clock_offset_us_ = 0;
    bool transit_known_ = false;
    double transit_ = 0.0;
    std::uint64_t beyond_offset_ = 0;
    bool link_align_ = true;
    double sync_error_us_ = 0.0;
    std::uint64_t last_us_ = 0;  // the latest time given to the chain
    std::uint32_t sample_rate_ = 48000;
    dsp::MpxGenerator generator_;
    std::unique_ptr<Locked> source_;
    std::unique_ptr<ProcessedSource> processed_;
    std::unique_ptr<dsp::RateConvertingSource> converted_;
};

}  // namespace nexuswave
