// NEXUSWAVE-NODE-IP-MPX - decoder of the RTP packets (RFC 3550) that carry linear audio, L16 and L24 (RFC 3551 and RFC 3190),
// and its connection to the audio input from the network.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "network_input.hpp"

namespace nexuswave {

struct RtpConfig {
    std::uint8_t payload_type = 96;       // the one payload type accepted (L24 and most L16 streams use a dynamic one, 96 to 127)
    std::uint8_t bits = 24;               // 16 (L16) or 24 (L24); samples are two's complement and big-endian
    std::uint8_t channels = 2;            // 1 to 8: one is played on both sides, else the first two are left and right
    bool follow_ssrc_change = false;      // false: the first source is kept and the packets of another one are dropped
    std::uint32_t max_dropout = 3000;     // a sequence number this far ahead is taken as a restart of the numbering
    std::uint32_t max_misorder = 100;     // a sequence number this far behind is taken as a restart of the numbering
    std::size_t max_payload_bytes = 8192; // larger payloads are refused
};

enum class RtpStatus {
    kOk,
    kNotConfigured,
    kTooShort,        // shorter than the fixed header, or than what the header says follows
    kBadVersion,      // the version is not 2
    kBadPadding,      // the padding bit is set and the count of padding bytes is zero or larger than the packet
    kBadExtension,    // the extension bit is set and the extension does not fit in the packet
    kBadPayloadType,
    kBadPayloadLength,// empty, too long, or not a whole number of frames
    kForeignSource,   // another SSRC than the one being followed
    kDuplicate,       // the same sequence number was already received
    kRefused,         // refused by the protection stage in front of this decoder
};

// What the header and the payload of a packet hold, after the checks of the format.
struct RtpPacket {
    bool marker = false;
    std::uint8_t payload_type = 0;
    std::uint16_t sequence = 0;
    std::uint32_t timestamp = 0;  // in frames: the clock of linear audio is its sample rate
    std::uint32_t ssrc = 0;
    const std::uint8_t* payload = nullptr;
    std::size_t payload_bytes = 0;
};

struct RtpCounters {
    std::uint64_t packets = 0;         // packets that were handed to the audio input
    std::uint64_t rejected = 0;        // packets refused because of the format, the payload type or the source
    std::uint64_t duplicates = 0;      // packets whose sequence number had already come
    std::uint64_t reordered = 0;       // packets that came after a later one
    std::uint64_t lost = 0;            // packets missing from the sequence, less the ones that came late
    std::uint64_t sequence_restarts = 0;  // jumps in the numbering too large to be loss or reordering
    std::uint64_t source_changes = 0;  // times the source (SSRC) was replaced
};

class RtpReceiver {
public:
    static constexpr std::size_t kHeaderBytes = 12;

    // Checks the fixed header, the list of sources, the extension and the padding of a datagram, and tells where the payload
    // is. It changes nothing and holds no state.
    static RtpStatus parse(const std::uint8_t* data, std::size_t size, RtpPacket& packet) {
        if (data == nullptr || size < kHeaderBytes) {
            return RtpStatus::kTooShort;
        }
        if ((data[0] >> 6) != 2) {
            return RtpStatus::kBadVersion;
        }
        const bool padding = (data[0] & 0x20) != 0;
        const bool extension = (data[0] & 0x10) != 0;
        const std::size_t csrc_bytes = 4U * (data[0] & 0x0F);
        std::size_t start = kHeaderBytes + csrc_bytes;
        std::size_t end = size;
        if (start > size) {
            return RtpStatus::kTooShort;
        }
        if (extension) {
            if (size - start < 4) {
                return RtpStatus::kBadExtension;
            }
            const std::size_t words = (static_cast<std::size_t>(data[start + 2]) << 8) | data[start + 3];
            if (words > (size - start - 4) / 4) {
                return RtpStatus::kBadExtension;
            }
            start += 4 + 4 * words;
        }
        if (padding) {
            const std::size_t count = data[size - 1];
            if (count == 0 || count > size - start) {
                return RtpStatus::kBadPadding;
            }
            end = size - count;
        }
        packet.marker = (data[1] & 0x80) != 0;
        packet.payload_type = data[1] & 0x7F;
        packet.sequence = static_cast<std::uint16_t>((data[2] << 8) | data[3]);
        packet.timestamp = (static_cast<std::uint32_t>(data[4]) << 24) | (static_cast<std::uint32_t>(data[5]) << 16) |
                           (static_cast<std::uint32_t>(data[6]) << 8) | data[7];
        packet.ssrc = (static_cast<std::uint32_t>(data[8]) << 24) | (static_cast<std::uint32_t>(data[9]) << 16) |
                      (static_cast<std::uint32_t>(data[10]) << 8) | data[11];
        packet.payload = data + start;
        packet.payload_bytes = end - start;
        return RtpStatus::kOk;
    }

    explicit RtpReceiver(NetworkInput& input) : input_(input) {}

    // An invalid configuration is refused and nothing changes. It allocates memory; on_datagram() does not.
    bool configure(const RtpConfig& config) {
        const bool valid = (config.bits == 16 || config.bits == 24) && config.channels >= 1 && config.channels <= 8 &&
                           config.payload_type <= 127 && config.max_dropout >= 1 && config.max_dropout < 0x8000 &&
                           config.max_misorder >= 1 && config.max_misorder < 0x8000 && config.max_payload_bytes >= 1 &&
                           config.max_payload_bytes <= 65000;
        if (!valid) {
            return false;
        }
        config_ = config;
        frame_bytes_ = static_cast<std::size_t>(config.bits / 8) * config.channels;
        scratch_.assign(config.max_payload_bytes / frame_bytes_, Frame{});
        configured_ = true;
        reset();
        return true;
    }

    // Forgets the source and the numbering: the next packet starts the stream again.
    void reset() {
        have_source_ = false;
        ssrc_ = 0;
        have_sequence_ = false;
        extended_max_ = 0;
        seen_ = 0;
        counters_ = RtpCounters{};
        input_.resync();
    }

    // The sequence number of the last packet accepted, extended with the number of times the 16 bits wrapped around.
    std::uint32_t extended_sequence() const { return extended_last_; }

    RtpStatus on_datagram(const std::uint8_t* data, std::size_t size) {
        if (!configured_) {
            return RtpStatus::kNotConfigured;
        }
        RtpPacket packet;
        RtpStatus status = parse(data, size, packet);
        if (status == RtpStatus::kOk) {
            status = check_payload(packet);
        }
        if (status == RtpStatus::kOk) {
            status = follow_source(packet.ssrc);
        }
        if (status != RtpStatus::kOk) {
            ++counters_.rejected;
            return status;
        }
        if (!follow_sequence(packet.sequence)) {
            ++counters_.duplicates;
            return RtpStatus::kDuplicate;
        }
        const std::size_t count = decode(packet.payload, packet.payload_bytes);
        // The timestamp counts frames at the sample rate and wraps around at 2^32, as the position of the audio input does.
        input_.on_packet(packet.timestamp, scratch_.data(), count);
        ++counters_.packets;
        return RtpStatus::kOk;
    }

    const RtpCounters& counters() const { return counters_; }

private:
    RtpStatus check_payload(const RtpPacket& packet) const {
        if (packet.payload_type != config_.payload_type) {
            return RtpStatus::kBadPayloadType;
        }
        if (packet.payload_bytes == 0 || packet.payload_bytes > config_.max_payload_bytes ||
            packet.payload_bytes % frame_bytes_ != 0) {
            return RtpStatus::kBadPayloadLength;
        }
        return RtpStatus::kOk;
    }

    RtpStatus follow_source(std::uint32_t ssrc) {
        if (!have_source_) {
            have_source_ = true;
            ssrc_ = ssrc;
        } else if (ssrc != ssrc_) {
            if (!config_.follow_ssrc_change) {
                return RtpStatus::kForeignSource;
            }
            ssrc_ = ssrc;
            have_sequence_ = false;
            ++counters_.source_changes;
            input_.resync();
        }
        return RtpStatus::kOk;
    }

    // Extends the sequence number to 32 bits (RFC 3550, appendix A.1) and keeps the books of loss, reordering and duplicates.
    // Returns false for a packet that had already come.
    bool follow_sequence(std::uint16_t sequence) {
        if (!have_sequence_) {
            have_sequence_ = true;
            extended_max_ = sequence;
            extended_last_ = sequence;
            seen_ = 1;
            return true;
        }
        const std::int32_t delta = static_cast<std::int16_t>(static_cast<std::uint16_t>(sequence - static_cast<std::uint16_t>(extended_max_)));
        if (delta > 0) {
            if (static_cast<std::uint32_t>(delta) > config_.max_dropout) {
                restart_sequence(sequence);
                return true;
            }
            counters_.lost += static_cast<std::uint64_t>(delta - 1);
            extended_max_ += static_cast<std::uint32_t>(delta);
            seen_ = delta >= 64 ? 1 : ((seen_ << delta) | 1);
            extended_last_ = extended_max_;
            return true;
        }
        const std::uint32_t back = static_cast<std::uint32_t>(-delta);
        if (back > config_.max_misorder) {
            restart_sequence(sequence);
            return true;
        }
        if (back < 64) {
            const std::uint64_t bit = std::uint64_t{1} << back;
            if ((seen_ & bit) != 0) {
                return false;
            }
            seen_ |= bit;
        }
        ++counters_.reordered;
        if (counters_.lost > 0) {
            --counters_.lost;
        }
        extended_last_ = extended_max_ - back;
        return true;
    }

    void restart_sequence(std::uint16_t sequence) {
        ++counters_.sequence_restarts;
        extended_max_ = (extended_max_ & 0xFFFF0000U) | sequence;
        extended_last_ = extended_max_;
        seen_ = 1;
    }

    // Converts the payload to float frames in scratch_ and returns how many there are. The size was checked by check_payload().
    std::size_t decode(const std::uint8_t* payload, std::size_t bytes) {
        const std::size_t count = bytes / frame_bytes_;
        const std::size_t sample_bytes = config_.bits / 8;
        const float scale = config_.bits == 16 ? 1.0F / 32768.0F : 1.0F / 8388608.0F;
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t* at = payload + i * frame_bytes_;
            const float left = sample(at, sample_bytes) * scale;
            const float right = config_.channels >= 2 ? sample(at + sample_bytes, sample_bytes) * scale : left;
            scratch_[i].left = left;
            scratch_[i].right = right;
        }
        return count;
    }

    // One two's complement big-endian sample of two or three bytes.
    static float sample(const std::uint8_t* at, std::size_t bytes) {
        std::int32_t value = 0;
        if (bytes == 2) {
            value = static_cast<std::int16_t>(static_cast<std::uint16_t>((at[0] << 8) | at[1]));
        } else {
            value = (at[0] << 16) | (at[1] << 8) | at[2];
            if ((value & 0x800000) != 0) {
                value -= 0x1000000;
            }
        }
        return static_cast<float>(value);
    }

    NetworkInput& input_;
    RtpConfig config_{};
    bool configured_ = false;
    std::size_t frame_bytes_ = 6;
    std::vector<Frame> scratch_;
    bool have_source_ = false;
    std::uint32_t ssrc_ = 0;
    bool have_sequence_ = false;
    std::uint32_t extended_max_ = 0;
    std::uint32_t extended_last_ = 0;
    std::uint64_t seen_ = 0;  // bit n set: the packet n numbers behind the highest one has come
    RtpCounters counters_{};
};

}  // namespace nexuswave
