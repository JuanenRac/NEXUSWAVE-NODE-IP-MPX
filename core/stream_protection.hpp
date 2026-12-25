// NEXUSWAVE-NODE-IP-MPX - what stands between the sockets and the RTP decoder: the merge of two network paths that carry the
// same stream, the reordering of the packets and the repair of the lost ones with the parity packets.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Packets come in from one or two paths and go out once each, in the order of their sequence numbers, as plain RTP
// datagrams. A packet that is in order goes out at once. When one is missing, the ones after it wait at most `wait_ms` for
// it to arrive late, to come by the other path or to be rebuilt; then it is given up as lost. Time is given by the caller, in
// microseconds, and nothing else of the clock is read. Not thread safe.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "fec.hpp"
#include "rtp_receiver.hpp"

namespace nexuswave {

constexpr std::size_t kPaths = 2;

struct ProtectionConfig {
    std::uint32_t wait_ms = 0;            // longest wait for a missing packet; 0: the protection is off
    std::uint32_t window_packets = 64;    // packets kept, waiting or already sent on, for the repair; 16 to 512
    bool fec = false;                     // use the parity packets
    std::uint8_t fec_payload_type = 97;   // their payload type, 96 to 127 and not the one of the audio
    std::uint32_t path_timeout_ms = 500;  // a path silent for longer is reported as down
};

struct PathCounters {
    std::uint64_t received = 0;  // media packets that came by this path
    std::uint64_t first = 0;     // of those, the ones that came by this path before the other
    std::uint64_t missed = 0;    // packets of the stream that this path never brought (counted as they leave the window)
    std::uint32_t lag_us = 0;    // how long after the other path the last copy came by this one (the path differential)
    std::uint32_t worst_lag_us = 0;
};

struct ProtectionCounters {
    std::array<PathCounters, kPaths> path{};
    std::uint64_t delivered = 0;    // packets sent on to the decoder
    std::uint64_t lost = 0;         // packets given up: they never came and could not be rebuilt
    std::uint64_t recovered = 0;    // packets rebuilt from the parity packets
    std::uint64_t reordered = 0;    // packets that came after a later one and were still in time
    std::uint64_t duplicates = 0;   // copies of a packet already there, the second path included
    std::uint64_t late = 0;         // packets that came after they had been given up
    std::uint64_t rejected = 0;     // datagrams refused: format, payload type, size or source
    std::uint64_t fec_packets = 0;  // parity packets accepted
    std::uint64_t restarts = 0;     // jumps of the numbering or of the source that started the stream again
};

class StreamProtector {
public:
    static constexpr std::size_t kParity = 32;  // parity packets kept

    static bool config_is_valid(const ProtectionConfig& config, const RtpConfig& rtp) {
        const bool sizes = config.wait_ms <= 1000 && config.window_packets >= 16 && config.window_packets <= 512 &&
                           config.path_timeout_ms >= 1 && config.path_timeout_ms <= 60000;
        const bool parity = !config.fec || (config.wait_ms > 0 && config.fec_payload_type >= 96 &&
                                            config.fec_payload_type <= 127 && config.fec_payload_type != rtp.payload_type);
        return sizes && parity;
    }

    // An invalid configuration is refused and nothing changes.
    bool configure(const ProtectionConfig& config, const RtpConfig& rtp) {
        if (!config_is_valid(config, rtp)) {
            return false;
        }
        config_ = config;
        payload_type_ = rtp.payload_type;
        max_payload_ = rtp.max_payload_bytes;
        follow_ssrc_ = rtp.follow_ssrc_change;
        slots_.assign(config.window_packets, Slot{});
        parity_.assign(config.fec ? kParity : 0, Parity{});
        reset();
        return true;
    }

    bool enabled() const { return config_.wait_ms > 0; }

    void reset() {
        forget();
        have_source_ = false;
        counters_ = ProtectionCounters{};
        path_seen_.fill(0);
    }

    // True when the path brought a media packet within the last path_timeout_ms.
    bool path_alive(std::size_t path, std::uint64_t now_us) const {
        return path < kPaths && path_seen_[path] != 0 &&
               now_us + 1 - path_seen_[path] <= std::uint64_t{config_.path_timeout_ms} * 1000;
    }

    const ProtectionCounters& counters() const { return counters_; }

    // Takes one datagram of a path. sink(const std::uint8_t*, std::size_t) receives the packets that are ready, in order.
    template <class Sink>
    void on_datagram(const std::uint8_t* data, std::size_t size, std::size_t path, std::uint64_t now_us, Sink&& sink) {
        RtpPacket packet;
        if (slots_.empty() || path >= kPaths || RtpReceiver::parse(data, size, packet) != RtpStatus::kOk) {
            ++counters_.rejected;
            return;
        }
        const bool parity = config_.fec && packet.payload_type == config_.fec_payload_type;
        const std::size_t limit = parity ? max_payload_ + kFecHeaderBytes : max_payload_;
        if ((!parity && packet.payload_type != payload_type_) || packet.payload_bytes == 0 || packet.payload_bytes > limit) {
            ++counters_.rejected;
            return;
        }
        if (have_source_ && packet.ssrc != ssrc_) {
            if (!follow_ssrc_ || parity) {
                ++counters_.rejected;
                return;
            }
            flush(sink);
            forget();
            have_source_ = false;
            ++counters_.restarts;
        }
        if (parity) {
            if (have_source_) {
                store_parity(packet);
                repair();
                release(now_us, sink);
            }
            return;
        }
        ++counters_.path[path].received;
        path_seen_[path] = now_us + 1;
        if (!have_source_) {
            have_source_ = true;
            ssrc_ = packet.ssrc;
            next_ = kStart + packet.sequence;
            highest_ = next_ - 1;
        }
        std::int64_t at = extend(packet.sequence);
        const std::int64_t window = static_cast<std::int64_t>(slots_.size());
        if (at > highest_ + window || at < next_ - window) {
            // Far from where the stream is: it is taken as a restart only when a second packet follows it.
            if (packet.sequence != probe_) {
                probe_ = static_cast<std::uint16_t>(packet.sequence + 1);
                ++counters_.rejected;
                return;
            }
            flush(sink);
            forget();
            next_ = kStart + packet.sequence;
            highest_ = next_ - 1;
            at = next_;
            ++counters_.restarts;
        }
        probe_ = -1;
        Slot& slot = slot_of(at);
        const auto bit = static_cast<std::uint8_t>(1U << path);
        if (slot.number == at) {
            if (slot.present && slot.paths != 0 && (slot.paths & bit) == 0 && now_us >= slot.arrived_us) {
                const std::uint64_t lag = now_us - slot.arrived_us;
                counters_.path[path].lag_us = static_cast<std::uint32_t>(lag > 60000000 ? 60000000 : lag);
                if (counters_.path[path].lag_us > counters_.path[path].worst_lag_us) {
                    counters_.path[path].worst_lag_us = counters_.path[path].lag_us;
                }
            }
            slot.paths |= bit;
        }
        if (slot.number == at && slot.present) {
            ++counters_.duplicates;
            return;
        }
        if (at < next_) {
            ++counters_.late;
            return;
        }
        if (at < highest_) {
            ++counters_.reordered;
        }
        ++counters_.path[path].first;
        advance(at, now_us, sink);
        store(at, packet.timestamp, packet.payload, packet.payload_bytes);
        slot_of(at).paths = bit;
        slot_of(at).arrived_us = now_us;
        repair();
        release(now_us, sink);
    }

    // Gives up the missing packets whose wait has run out. To be called from time to time, also when nothing arrives.
    template <class Sink>
    void poll(std::uint64_t now_us, Sink&& sink) {
        release(now_us, sink);
    }

private:
    static constexpr std::int64_t kStart = std::int64_t{1} << 32;  // so that a number before the first one stays positive

    struct Slot {
        std::int64_t number = -1;
        bool present = false;
        std::uint64_t missing_since = 0;
        std::uint32_t timestamp = 0;
        std::uint64_t arrived_us = 0;  // of the first copy
        std::uint8_t paths = 0;        // bit n: a copy came by path n
        std::vector<std::uint8_t> datagram;  // header of 12 bytes and payload
    };

    struct Parity {
        bool used = false;
        std::int64_t base = 0;
        FecHeader header;
        std::vector<std::uint8_t> payload;
    };

    void forget() {
        for (Slot& slot : slots_) {
            slot.number = -1;
            slot.present = false;
        }
        for (Parity& record : parity_) {
            record.used = false;
        }
        next_ = 0;
        highest_ = -1;
        probe_ = -1;
        parity_at_ = 0;
    }

    std::int64_t extend(std::uint16_t sequence) const {
        const auto delta = static_cast<std::int16_t>(static_cast<std::uint16_t>(sequence - static_cast<std::uint16_t>(highest_)));
        return highest_ + delta;
    }

    Slot& slot_of(std::int64_t number) { return slots_[static_cast<std::size_t>(number % static_cast<std::int64_t>(slots_.size()))]; }

    bool present(std::int64_t number) {
        const Slot& slot = slot_of(number);
        return slot.present && slot.number == number;
    }

    // The numbers up to `number` are now expected. Those that would fall out of the window are dealt with first.
    template <class Sink>
    void advance(std::int64_t number, std::uint64_t now_us, Sink&& sink) {
        if (number <= highest_) {
            return;
        }
        const std::int64_t oldest = number - static_cast<std::int64_t>(slots_.size()) + 1;
        while (next_ < oldest) {
            step(sink);
        }
        for (std::int64_t n = highest_ + 1; n <= number; ++n) {
            if (n < next_) {
                continue;
            }
            Slot& slot = slot_of(n);
            if (slot.number >= 0) {  // what leaves the window: which path did not bring it
                for (std::size_t p = 0; p < kPaths; ++p) {
                    if ((slot.paths & (1U << p)) == 0) ++counters_.path[p].missed;
                }
            }
            slot.paths = 0;
            slot.number = n;
            slot.present = false;
            slot.missing_since = now_us;
        }
        highest_ = number;
    }

    void store(std::int64_t number, std::uint32_t timestamp, const std::uint8_t* payload, std::size_t bytes) {
        Slot& slot = slot_of(number);
        slot.number = number;
        slot.present = true;
        slot.timestamp = timestamp;
        slot.datagram.resize(kRtpHeaderBytes + bytes);
        put_rtp_header(slot.datagram.data(), payload_type_, static_cast<std::uint16_t>(number), timestamp, ssrc_);
        for (std::size_t i = 0; i < bytes; ++i) {
            slot.datagram[kRtpHeaderBytes + i] = payload[i];
        }
    }

    // Sends on the next packet, or gives it up.
    template <class Sink>
    void step(Sink&& sink) {
        if (present(next_)) {
            const Slot& slot = slot_of(next_);
            ++counters_.delivered;
            sink(slot.datagram.data(), slot.datagram.size());
        } else {
            ++counters_.lost;
        }
        ++next_;
    }

    template <class Sink>
    void release(std::uint64_t now_us, Sink&& sink) {
        const std::uint64_t wait = std::uint64_t{config_.wait_ms} * 1000;
        while (next_ <= highest_) {
            if (!present(next_) && now_us < slot_of(next_).missing_since + wait) {
                break;
            }
            step(sink);
        }
    }

    template <class Sink>
    void flush(Sink&& sink) {
        while (next_ <= highest_) {
            step(sink);
        }
    }

    void store_parity(const RtpPacket& packet) {
        FecHeader header;
        if (!parse_fec_header(packet.payload, packet.payload_bytes, header) ||
            std::size_t{header.step} * (header.count - 1U) >= slots_.size()) {
            ++counters_.rejected;
            return;
        }
        Parity& record = parity_[parity_at_];
        parity_at_ = (parity_at_ + 1) % parity_.size();
        record.used = true;
        record.header = header;
        record.base = extend(header.base);
        record.payload.assign(packet.payload + kFecHeaderBytes, packet.payload + packet.payload_bytes);
        ++counters_.fec_packets;
    }

    // Rebuilds what the parity packets allow. A packet rebuilt for one group may complete another one.
    void repair() {
        bool progress = true;
        while (progress) {
            progress = false;
            for (Parity& record : parity_) {
                if (record.used && repair_one(record)) {
                    progress = true;
                }
            }
        }
    }

    bool repair_one(Parity& record) {
        std::int64_t missing = -1;
        for (std::uint32_t i = 0; i < record.header.count; ++i) {
            const std::int64_t number = record.base + std::int64_t{i} * record.header.step;
            if (present(number)) {
                continue;
            }
            if (missing >= 0) {
                return false;  // two or more are missing: maybe later
            }
            missing = number;
        }
        record.used = false;  // the group is complete, or this is its only chance
        // Only a packet that is still awaited is rebuilt: the window must already reach it.
        if (missing < next_ || missing > highest_) {
            record.used = missing > highest_;
            return false;
        }
        std::uint16_t length = record.header.length_recovery;
        std::uint32_t timestamp = record.header.timestamp_recovery;
        rebuilt_.assign(record.payload.begin(), record.payload.end());
        for (std::uint32_t i = 0; i < record.header.count; ++i) {
            const std::int64_t number = record.base + std::int64_t{i} * record.header.step;
            if (number == missing) {
                continue;
            }
            const Slot& slot = slot_of(number);
            const std::size_t bytes = slot.datagram.size() - kRtpHeaderBytes;
            if (bytes > rebuilt_.size()) {
                return false;  // the parity packet does not belong to these packets
            }
            length = static_cast<std::uint16_t>(length ^ bytes);
            timestamp ^= slot.timestamp;
            for (std::size_t k = 0; k < bytes; ++k) {
                rebuilt_[k] ^= slot.datagram[kRtpHeaderBytes + k];
            }
        }
        if (length == 0 || length > rebuilt_.size() || length > max_payload_) {
            return false;
        }
        store(missing, timestamp, rebuilt_.data(), length);
        ++counters_.recovered;
        return true;
    }

    ProtectionConfig config_{};
    std::uint8_t payload_type_ = 96;
    std::size_t max_payload_ = 8192;
    bool follow_ssrc_ = false;
    std::vector<Slot> slots_;
    std::vector<Parity> parity_;
    std::vector<std::uint8_t> rebuilt_;
    std::size_t parity_at_ = 0;
    bool have_source_ = false;
    std::uint32_t ssrc_ = 0;
    std::int64_t next_ = 0;      // the next number to send on
    std::int64_t highest_ = -1;  // the highest number seen
    std::int32_t probe_ = -1;    // the number that would confirm a restart
    std::array<std::uint64_t, kPaths> path_seen_{};
    ProtectionCounters counters_{};
};

}  // namespace nexuswave
