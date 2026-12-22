// NEXUSWAVE-AUDIO-DSP - where the generator takes its audio from. A network receiver is one of the future sources.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>

namespace nexuswave::dsp {

struct StereoFrame {
    float left = 0.0F;
    float right = 0.0F;
};

// A source delivers frames at its sample rate, full scale -1 to 1. Decoding and buffering are its job; rate_converter.hpp puts 44.1, 48, 88.2 and 96 kHz at the composite rate.
class AudioSource {
public:
    virtual ~AudioSource() = default;

    virtual std::uint32_t sample_rate() const = 0;

    // Writes up to count frames and returns how many it wrote. Fewer than count means it has no more for now; it must not block.
    virtual std::size_t read(StereoFrame* frames, std::size_t count) = 0;
};

}  // namespace nexuswave::dsp
