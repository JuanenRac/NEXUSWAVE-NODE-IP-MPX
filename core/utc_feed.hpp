// NEXUSWAVE-NODE-IP-MPX - gives the modulator the time, only from a clock that is synchronised.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The RDS clock time (group 4A) is sent only while a time was given: a station never announces a time it cannot trust.

#pragma once

#include <cstdint>

#include "dsp/mpx_generator.hpp"

namespace nexuswave {

class UtcFeed {
public:
    // To be called before every block. The time is given when its second changes, so it is right to within one block.
    void update(dsp::MpxGenerator& generator, bool synchronised, std::uint64_t utc_seconds) {
        if (!synchronised) {
            if (given_) generator.clear_utc_time();
            given_ = false;
            seen_ = false;
            return;
        }
        // The first second seen is not given: how much of it has passed is not known.
        if (seen_ && utc_seconds != last_) {
            generator.set_utc_time(utc_seconds);
            given_ = true;
        }
        last_ = utc_seconds;
        seen_ = true;
    }

    bool given() const { return given_; }

private:
    std::uint64_t last_ = 0;
    bool seen_ = false;
    bool given_ = false;
};

}  // namespace nexuswave
