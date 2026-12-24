// NEXUSWAVE-NODE-IP-MPX - RTCP (RFC 3550, section 6): reads the sender report of a source and builds the report of this
// receiver with its name. Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nexuswave {

struct SenderReport {
    std::uint32_t ssrc = 0;
    std::uint32_t ntp_middle = 0;  // the middle 32 bits of its NTP time, echoed back as LSR
    std::uint32_t packets = 0;
};

struct ReceiverReport {
    std::uint32_t own_ssrc = 0;
    std::uint32_t source_ssrc = 0;
    std::uint64_t received = 0;
    std::uint64_t lost = 0;
    std::uint64_t lost_since_last = 0;
    std::uint64_t expected_since_last = 0;
    std::uint32_t highest_sequence = 0;  // extended
    std::uint32_t jitter = 0;            // in units of the RTP clock
    std::uint32_t last_sr = 0;
    std::uint32_t delay_since_sr = 0;    // in 1/65536 s
};

inline std::uint32_t rtcp_word(const std::uint8_t* at) {
    return std::uint32_t{at[0]} << 24 | std::uint32_t{at[1]} << 16 | std::uint32_t{at[2]} << 8 | at[3];
}

inline void rtcp_put(std::uint8_t* at, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) at[i] = static_cast<std::uint8_t>(value >> (24 - 8 * i));
}

// The first sender report of a compound packet; false when there is none or the packet is malformed.
inline bool parse_sender_report(const std::uint8_t* data, std::size_t size, SenderReport& out) {
    for (std::size_t at = 0; data != nullptr && at + 4 <= size;) {
        const std::size_t bytes = 4 * ((std::size_t{data[at + 2]} << 8 | data[at + 3]) + 1);
        if ((data[at] >> 6) != 2 || bytes > size - at) return false;
        if (data[at + 1] == 200 && bytes >= 28) {
            out.ssrc = rtcp_word(data + at + 4);
            out.ntp_middle = rtcp_word(data + at + 8) << 16 | rtcp_word(data + at + 12) >> 16;
            out.packets = rtcp_word(data + at + 20);
            return true;
        }
        at += bytes;
    }
    return false;
}

constexpr std::size_t kReceiverReportBytes = 32 + 28;

// A receiver report with one block, followed by the description with the CNAME "nexuswave-node". Writes
// kReceiverReportBytes.
inline void build_receiver_report(const ReceiverReport& report, std::uint8_t* out) {
    std::memset(out, 0, kReceiverReportBytes);
    out[0] = 0x81;
    out[1] = 201;
    out[3] = 7;
    rtcp_put(out + 4, report.own_ssrc);
    rtcp_put(out + 8, report.source_ssrc);
    const std::uint64_t fraction = report.expected_since_last == 0
                                       ? 0
                                       : report.lost_since_last * 256 / report.expected_since_last;
    const std::uint32_t total = report.lost > 0x7FFFFF ? 0x7FFFFF : static_cast<std::uint32_t>(report.lost);
    rtcp_put(out + 12, static_cast<std::uint32_t>(fraction > 255 ? 255 : fraction) << 24 | total);
    rtcp_put(out + 16, report.highest_sequence);
    rtcp_put(out + 20, report.jitter);
    rtcp_put(out + 24, report.last_sr);
    rtcp_put(out + 28, report.delay_since_sr);
    std::uint8_t* sdes = out + 32;
    sdes[0] = 0x81;
    sdes[1] = 202;
    sdes[3] = 6;
    rtcp_put(sdes + 4, report.own_ssrc);
    sdes[8] = 1;  // CNAME
    sdes[9] = 14;
    std::memcpy(sdes + 10, "nexuswave-node", 14);
}

}  // namespace nexuswave
