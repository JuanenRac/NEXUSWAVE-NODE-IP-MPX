// NEXUSWAVE-NODE-IP-MPX - the audio processor of NEXUSWAVE-AUDIO-DSP put between a source and what reads it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>

#include "dsp/audio_processor.hpp"
#include "dsp/audio_source.hpp"

namespace nexuswave {

// Reads from the source and hands the frames on processed. It comes before the rate converter, the pre-emphasis and the
// generator. The limiter of the processor delays the audio; its delay() says by how many frames.
class ProcessedSource final : public dsp::AudioSource {
public:
    // The source must outlive this object. False from valid() when the settings or the rate of the source are not accepted;
    // sample_rate() is then 0, so a generator refuses this source. The constructor allocates memory; read() does not.
    ProcessedSource(dsp::AudioSource& source, const dsp::ProcessorSettings& settings)
        : source_(source), valid_(processor_.configure(settings, source.sample_rate())) {}

    bool valid() const { return valid_; }
    std::uint32_t sample_rate() const override { return valid_ ? source_.sample_rate() : 0; }

    std::size_t read(dsp::StereoFrame* frames, std::size_t count) override {
        if (!valid_) {
            return 0;
        }
        const std::size_t got = source_.read(frames, count);
        processor_.process(frames, frames, got);
        return got;
    }

    dsp::AudioProcessor& processor() { return processor_; }

private:
    dsp::AudioSource& source_;
    dsp::AudioProcessor processor_;
    bool valid_;
};

}  // namespace nexuswave
