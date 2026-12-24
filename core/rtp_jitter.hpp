// NEXUSWAVE-NODE-IP-MPX - interarrival jitter of an RTP stream (RFC 3550, section 6.4.1 and appendix A.8).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave {

// The time of arrival is taken as the caller knows it: a program that reads its socket every 10 ms sees up to 10 ms of
// jitter that the network did not add.
class RtpJitter {
public:
    void reset() { *this = RtpJitter{}; }

    void on_packet(std::uint32_t timestamp, std::uint32_t ssrc, std::uint64_t now_us, std::uint32_t sample_rate) {
        // Arrival in units of the clock of the stream; both wrap at 2^32, and only differences are used.
        const auto arrival = static_cast<std::uint32_t>(now_us / 1000000 * sample_rate +
                                                        now_us % 1000000 * sample_rate / 1000000);
        const std::uint32_t transit = arrival - timestamp;
        if (started_ && ssrc == ssrc_) {
            const auto step = static_cast<std::int32_t>(transit - transit_);
            const double size = step < 0 ? -static_cast<double>(step) : static_cast<double>(step);
            if (size < sample_rate) {  // more than a second is a restart of the stream, not jitter
                jitter_ += (size - jitter_) / 16.0;
            }
        }
        started_ = true;
        ssrc_ = ssrc;
        transit_ = transit;
        rate_ = sample_rate;
    }

    double microseconds() const { return rate_ == 0 ? 0.0 : jitter_ * 1.0e6 / rate_; }

private:
    bool started_ = false;
    std::uint32_t ssrc_ = 0;
    std::uint32_t transit_ = 0;
    std::uint32_t rate_ = 0;
    double jitter_ = 0.0;
};

}  // namespace nexuswave
