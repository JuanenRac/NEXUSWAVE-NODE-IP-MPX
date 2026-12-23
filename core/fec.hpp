// NEXUSWAVE-NODE-IP-MPX - forward error correction of the RTP audio: XOR parity over packets of the stream.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A parity packet protects `count` media packets, `step` sequence numbers apart, starting at `base`: step 1 protects a row
// of consecutive packets, step L protects a column of a block, which recovers a burst of up to L packets. One missing
// packet of a group can be rebuilt. The format is of this project; it is not RFC 5109 nor SMPTE 2022-1.
//
// RTP header (payload type of its own, its own sequence numbers, the SSRC of the media), then, all big-endian:
//   u16 base, u8 step, u8 count, u16 XOR of the payload lengths, u16 zero, u32 XOR of the timestamps,
//   XOR of the payloads, as long as the longest one.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave {

constexpr std::size_t kRtpHeaderBytes = 12;
constexpr std::size_t kFecHeaderBytes = 12;

struct FecHeader {
    std::uint16_t base = 0;
    std::uint8_t step = 0;
    std::uint8_t count = 0;
    std::uint16_t length_recovery = 0;
    std::uint32_t timestamp_recovery = 0;
};

inline void put_be16(std::uint8_t* at, std::uint16_t value) {
    at[0] = static_cast<std::uint8_t>(value >> 8);
    at[1] = static_cast<std::uint8_t>(value & 0xFF);
}

inline void put_be32(std::uint8_t* at, std::uint32_t value) {
    put_be16(at, static_cast<std::uint16_t>(value >> 16));
    put_be16(at + 2, static_cast<std::uint16_t>(value & 0xFFFF));
}

// The fixed RTP header of 12 bytes, without padding, extension or list of sources.
inline void put_rtp_header(std::uint8_t* at, std::uint8_t payload_type, std::uint16_t sequence, std::uint32_t timestamp,
                           std::uint32_t ssrc) {
    at[0] = 0x80;
    at[1] = payload_type & 0x7F;
    put_be16(at + 2, sequence);
    put_be32(at + 4, timestamp);
    put_be32(at + 8, ssrc);
}

// False when the payload of a parity packet is too short or names an impossible group.
inline bool parse_fec_header(const std::uint8_t* data, std::size_t size, FecHeader& header) {
    if (data == nullptr || size <= kFecHeaderBytes || data[6] != 0 || data[7] != 0) {
        return false;
    }
    header.base = static_cast<std::uint16_t>((data[0] << 8) | data[1]);
    header.step = data[2];
    header.count = data[3];
    header.length_recovery = static_cast<std::uint16_t>((data[4] << 8) | data[5]);
    header.timestamp_recovery = (static_cast<std::uint32_t>(data[8]) << 24) | (static_cast<std::uint32_t>(data[9]) << 16) |
                                (static_cast<std::uint32_t>(data[10]) << 8) | data[11];
    return header.step >= 1 && header.count >= 2;
}

// Builds the parity packet of one group. The sender side of the format; the node only receives.
class FecGroup {
public:
    void reset() {
        payload_.clear();
        length_ = 0;
        timestamp_ = 0;
        count_ = 0;
    }

    void add(std::uint16_t sequence, std::uint32_t timestamp, const std::uint8_t* payload, std::size_t bytes) {
        if (count_ == 0) {
            base_ = sequence;
        }
        ++count_;
        timestamp_ ^= timestamp;
        length_ = static_cast<std::uint16_t>(length_ ^ bytes);
        if (payload_.size() < bytes) {
            payload_.resize(bytes, 0);
        }
        for (std::size_t i = 0; i < bytes; ++i) {
            payload_[i] ^= payload[i];
        }
    }

    std::size_t count() const { return count_; }

    std::vector<std::uint8_t> packet(std::uint8_t payload_type, std::uint16_t sequence, std::uint32_t ssrc,
                                     std::uint8_t step) const {
        std::vector<std::uint8_t> out(kRtpHeaderBytes + kFecHeaderBytes, 0);
        put_rtp_header(out.data(), payload_type, sequence, 0, ssrc);
        std::uint8_t* header = out.data() + kRtpHeaderBytes;
        put_be16(header, base_);
        header[2] = step;
        header[3] = static_cast<std::uint8_t>(count_);
        put_be16(header + 4, length_);
        put_be32(header + 8, timestamp_);
        out.insert(out.end(), payload_.begin(), payload_.end());
        return out;
    }

private:
    std::vector<std::uint8_t> payload_;
    std::uint16_t base_ = 0;
    std::uint16_t length_ = 0;
    std::uint32_t timestamp_ = 0;
    std::size_t count_ = 0;
};

}  // namespace nexuswave
