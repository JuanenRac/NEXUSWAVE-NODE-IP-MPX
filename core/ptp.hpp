// NEXUSWAVE-NODE-IP-MPX - follower of a PTPv2 clock (IEEE 1588-2008) over UDP, with software timestamps.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Portable C++17, no sockets: the caller gives the messages with the time of its own clock at which they came, and sends
// the delay requests it builds. Two-step and one-step Sync, end-to-end delay. The grandmaster is chosen by the fields of its
// Announce messages (a simplified form of the best master clock algorithm). This is not a certified profile: the accuracy is
// that of timestamps taken by a program, from tens of microseconds to milliseconds, never that of hardware timestamping.
// The messages come from the network and are not trusted.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nexuswave {

constexpr std::size_t kPtpDelayReqBytes = 44;

struct PtpState {
    bool locked = false;                        // enough exchanges with the grandmaster, and it is still heard
    std::int64_t offset_us = 0;                 // PTP time = local time + offset
    std::int64_t delay_us = 0;                  // mean path delay of the exchange used
    std::array<std::uint8_t, 8> grandmaster{};
    std::uint32_t exchanges = 0;
};

class PtpFollower {
public:
    void configure(std::uint8_t domain, const std::array<std::uint8_t, 8>& own_identity) {
        *this = PtpFollower{};
        domain_ = domain;
        identity_ = own_identity;
    }

    void on_message(const std::uint8_t* data, std::size_t size, std::int64_t arrival_us) {
        if (data == nullptr || size < 34 || (data[1] & 0x0F) != 2 || data[4] != domain_ ||
            (std::size_t{data[2]} << 8 | data[3]) > size) {
            return;
        }
        const int type = data[0] & 0x0F;
        const std::uint16_t sequence = static_cast<std::uint16_t>(data[30] << 8 | data[31]);
        if (type == 0xB && size >= 64) {
            announce(data, arrival_us);
            return;
        }
        if (!have_master_ || std::memcmp(data + 20, port_.data(), port_.size()) != 0 || size < 44) {
            return;
        }
        if (type == 0x0) {  // Sync
            sync_sequence_ = sequence;
            t2_ = arrival_us;
            sync_correction_ = correction_us(data);
            waiting_follow_up_ = (data[6] & 0x02) != 0;
            if (!waiting_follow_up_) {
                t1_ = timestamp_us(data + 34) + sync_correction_;
                have_sync_ = true;
            } else {
                have_sync_ = false;
            }
        } else if (type == 0x8 && waiting_follow_up_ && sequence == sync_sequence_) {
            t1_ = timestamp_us(data + 34) + sync_correction_ + correction_us(data);
            waiting_follow_up_ = false;
            have_sync_ = true;
        } else if (type == 0x9 && size >= 54 && request_sent_ && sequence == request_sequence_ &&
                   std::memcmp(data + 44, identity_.data(), identity_.size()) == 0 && data[52] == 0 && data[53] == 1) {
            request_sent_ = false;
            exchange(timestamp_us(data + 34) - correction_us(data));
        }
    }

    // True when a delay request should go out now: a Sync has come and the last one is a second old.
    bool request_due(std::int64_t now_us) const {
        return have_sync_ && (last_request_us_ == 0 || now_us - last_request_us_ >= (state_.exchanges < 4 ? 100000 : 1000000));
    }

    // Writes a Delay_Req of kPtpDelayReqBytes; sent_us is the time of this computer when it leaves.
    void make_request(std::uint8_t* out, std::int64_t sent_us) {
        std::memset(out, 0, kPtpDelayReqBytes);
        out[0] = 0x1;
        out[1] = 2;
        out[3] = kPtpDelayReqBytes;
        out[4] = domain_;
        std::memcpy(out + 20, identity_.data(), identity_.size());
        out[29] = 1;
        ++request_sequence_;
        out[30] = static_cast<std::uint8_t>(request_sequence_ >> 8);
        out[31] = static_cast<std::uint8_t>(request_sequence_);
        out[32] = 1;
        out[33] = 0x7F;
        request_sent_ = true;
        last_request_us_ = sent_us;
        t3_ = sent_us;
        request_t1_ = t1_;
        request_t2_ = t2_;
    }

    // The state at a given time: a grandmaster silent for four seconds is lost.
    PtpState state(std::int64_t now_us) const {
        PtpState out = state_;
        out.locked = have_master_ && state_.exchanges >= 4 && now_us - announced_us_ < kSilenceUs;
        return out;
    }

private:
    static constexpr std::int64_t kSilenceUs = 4000000;
    static constexpr std::size_t kWindow = 8;

    static std::int64_t timestamp_us(const std::uint8_t* at) {
        std::uint64_t seconds = 0;
        for (int i = 0; i < 6; ++i) seconds = seconds << 8 | at[i];
        std::uint32_t nanos = 0;
        for (int i = 6; i < 10; ++i) nanos = nanos << 8 | at[i];
        // Times of more than about 8900 years would not fit; they are refused as zero.
        return seconds < (std::uint64_t{1} << 38) ? static_cast<std::int64_t>(seconds * 1000000 + nanos / 1000) : 0;
    }

    static std::int64_t correction_us(const std::uint8_t* data) {
        std::uint64_t raw = 0;
        for (int i = 8; i < 16; ++i) raw = raw << 8 | data[i];
        const auto scaled = static_cast<std::int64_t>(raw);
        return scaled / (65536 * 1000);
    }

    void announce(const std::uint8_t* data, std::int64_t arrival_us) {
        // priority1, class, accuracy, variance, priority2, identity: the smaller, the better.
        std::array<std::uint8_t, 14> rank{};
        rank[0] = data[47];
        std::memcpy(rank.data() + 1, data + 48, 4);
        rank[5] = data[52];
        std::memcpy(rank.data() + 6, data + 53, 8);
        const bool same = have_master_ && std::memcmp(data + 20, port_.data(), port_.size()) == 0;
        if (have_master_ && !same && rank >= rank_ && arrival_us - announced_us_ < kSilenceUs) {
            return;
        }
        if (!same) {
            std::memcpy(port_.data(), data + 20, port_.size());
            forget();
        }
        have_master_ = true;
        rank_ = rank;
        std::memcpy(state_.grandmaster.data(), data + 53, 8);
        announced_us_ = arrival_us;
    }

    void forget() {
        have_sync_ = waiting_follow_up_ = request_sent_ = false;
        last_request_us_ = 0;
        filled_ = next_ = 0;
        state_.exchanges = 0;
    }

    // Of the last exchanges, the one with the shortest delay waited least in queues: its offset is used.
    void exchange(std::int64_t t4) {
        const std::int64_t offset = -((request_t2_ - request_t1_) - (t4 - t3_)) / 2;  // PTP time - local time
        const std::int64_t delay = ((request_t2_ - request_t1_) + (t4 - t3_)) / 2;
        offsets_[next_] = offset;
        delays_[next_] = delay;
        next_ = (next_ + 1) % kWindow;
        filled_ = filled_ < kWindow ? filled_ + 1 : kWindow;
        std::size_t best = 0;
        for (std::size_t i = 1; i < filled_; ++i) {
            if (delays_[i] < delays_[best]) best = i;
        }
        state_.offset_us = offsets_[best];
        state_.delay_us = delays_[best];
        ++state_.exchanges;
    }

    std::uint8_t domain_ = 0;
    std::array<std::uint8_t, 8> identity_{};
    bool have_master_ = false;
    std::array<std::uint8_t, 10> port_{};
    std::array<std::uint8_t, 14> rank_{};
    std::int64_t announced_us_ = 0;
    bool have_sync_ = false;
    bool waiting_follow_up_ = false;
    bool request_sent_ = false;
    std::uint16_t sync_sequence_ = 0;
    std::uint16_t request_sequence_ = 0;
    std::int64_t t1_ = 0, t2_ = 0, t3_ = 0, request_t1_ = 0, request_t2_ = 0;
    std::int64_t sync_correction_ = 0;
    std::int64_t last_request_us_ = 0;
    std::array<std::int64_t, kWindow> offsets_{}, delays_{};
    std::size_t filled_ = 0, next_ = 0;
    PtpState state_{};
};

}  // namespace nexuswave
