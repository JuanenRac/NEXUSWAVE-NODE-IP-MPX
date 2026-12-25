// NEXUSWAVE-NODE-IP-MPX - audio that arrives in packets, put in order and handed to the stream buffer, and the audio source the
// MPX generator reads it from.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>

#include "stream_buffer.hpp"

namespace nexuswave {

struct NetworkInputConfig {
    std::uint32_t max_gap_ms = 200;  // a gap up to this long is filled with silence; a longer one is taken as a restart of the stream
};

struct NetworkInputCounters {
    std::uint64_t packets = 0;         // packets that carried new audio
    std::uint64_t lost_frames = 0;     // frames missing between packets, replaced by silence
    std::uint64_t late_packets = 0;    // packets that arrived after their place had passed, or twice, and were dropped
    std::uint64_t overlap_frames = 0;  // frames of a packet that were already there, skipped
    std::uint64_t restarts = 0;        // gaps too long to fill: the stream is followed from the new position
};

// What the decoding of the wire format hands over: where the first frame sits in the stream, counted in frames at the nominal
// rate of the source (the position of the packet, as a timestamp would give it), and the frames themselves. The wire format (RTP)
// is decoded by RtpReceiver, which is not part of this class. Not thread safe: the caller protects it, and the buffer behind it, against pop().
class NetworkInput {
public:
    explicit NetworkInput(StreamBuffer& buffer) : buffer_(buffer) {}

    // Applies a configuration; the sample rate is taken from the buffer, whose configuration must be applied first.
    void configure(const NetworkInputConfig& config, std::uint32_t sample_rate) {
        max_gap_ = static_cast<std::uint64_t>(sample_rate) * config.max_gap_ms / 1000;
        reset();
    }

    void reset() {
        started_ = false;
        expected_ = 0;
        counters_ = NetworkInputCounters{};
    }

    // The next packet starts the stream again, wherever it is; the counters are kept. For a new source.
    void resync() { started_ = false; }

    void on_packet(std::uint32_t position, const Frame* frames, std::size_t count) {
        if (frames == nullptr || count == 0) {
            return;
        }
        if (!started_) {
            started_ = true;
            expected_ = position;
        }
        const std::uint32_t end = position + static_cast<std::uint32_t>(count);
        // Distances in the stream wrap around at 2^32 frames, as the position does.
        const std::int32_t ahead = static_cast<std::int32_t>(position - expected_);
        if (ahead > 0) {
            if (static_cast<std::uint64_t>(ahead) > max_gap_) {
                ++counters_.restarts;
            } else {
                fill_silence(static_cast<std::uint32_t>(ahead));
                counters_.lost_frames += static_cast<std::uint64_t>(ahead);
            }
        } else if (ahead < 0) {
            const std::uint64_t behind = static_cast<std::uint64_t>(-static_cast<std::int64_t>(ahead));
            if (behind >= count) {
                ++counters_.late_packets;
                return;
            }
            counters_.overlap_frames += behind;
            frames += behind;
            count -= static_cast<std::size_t>(behind);
        }
        // The position of the first frame pushed, less its place in the buffer: it stays the same while gaps are filled.
        anchor_ = end - static_cast<std::uint32_t>(count) - static_cast<std::uint32_t>(buffer_.pushed());
        buffer_.push(frames, count);
        expected_ = end;
        ++counters_.packets;
    }

    const NetworkInputCounters& counters() const { return counters_; }

    // The stream position of the frame at buffer position p is anchor() + p. Meaningful once a packet has come.
    std::uint32_t anchor() const { return anchor_; }

private:
    void fill_silence(std::uint32_t count) {
        constexpr std::size_t kChunk = 256;
        const Frame silence[kChunk] = {};
        while (count > 0) {
            const std::size_t now = count < kChunk ? count : kChunk;
            buffer_.push(silence, now);
            count -= static_cast<std::uint32_t>(now);
        }
    }

    StreamBuffer& buffer_;
    std::uint64_t max_gap_ = 0;
    bool started_ = false;
    std::uint32_t expected_ = 0;
    std::uint32_t anchor_ = 0;
    NetworkInputCounters counters_{};
};

// The audio source of the MPX generator, backed by the stream buffer. It is written against the interface of the DSP library
// (Source with sample_rate() and read(), Stereo as its frame type) so that the node does not depend on that library to build its
// own tests; the firmware instantiates it with AudioSource and StereoFrame. read() does not block: it gives the audio of the
// source that is ready and returns how many frames that is, and the generator takes the rest as silence.
template <class Source, class Stereo>
class BufferedAudioSource final : public Source {
public:
    BufferedAudioSource(StreamBuffer& buffer, std::uint32_t sample_rate) : buffer_(buffer), sample_rate_(sample_rate) {}

    std::uint32_t sample_rate() const override { return sample_rate_; }

    std::size_t read(Stereo* frames, std::size_t count) override {
        std::size_t done = 0;
        Frame block[kBlock];
        while (done < count) {
            const std::size_t now = count - done < kBlock ? count - done : kBlock;
            const std::size_t got = buffer_.pop(block, now);
            for (std::size_t i = 0; i < got; ++i) {
                frames[done + i].left = block[i].left;
                frames[done + i].right = block[i].right;
            }
            done += got;
            if (got < now) {
                break;
            }
        }
        return done;
    }

private:
    static constexpr std::size_t kBlock = 64;

    StreamBuffer& buffer_;
    std::uint32_t sample_rate_;
};

}  // namespace nexuswave
