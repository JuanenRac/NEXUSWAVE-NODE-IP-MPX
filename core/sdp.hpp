// NEXUSWAVE-NODE-IP-MPX - reads the description (SDP, RFC 8866) of an RTP stream of linear audio, as AES67 senders give it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Portable C++17 with no dependencies: it builds on a computer and on the ESP32-P4. The text comes from the network or from a
// file and is not trusted: its size and the size of its lines are bounded, and nothing of it is accepted out of range. Only
// the first audio section with L16 or L24 is used. The clock reference (ts-refclk) and the media clock (mediaclk) are read
// and reported, never followed: this receiver has no PTP.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace nexuswave {

struct SdpStream {
    std::string name;             // s=, printable ASCII, at most 80 characters
    std::string connection;       // IPv4 address of c=, without the TTL
    std::uint16_t port = 0;       // of m=audio
    std::uint8_t payload_type = 0;
    std::uint8_t bits = 0;        // 16 or 24
    std::uint32_t sample_rate = 0;
    std::uint8_t channels = 0;    // 1 to 8
    std::uint32_t ptime_us = 0;   // 0: not given
    std::string ts_refclk;        // as written, at most 80 characters
    std::string mediaclk;
    // The second path of a duplicated stream (a=group:DUP, RFC 7104, as ST 2022-7 is described): same format.
    bool duplicated = false;
    std::string second_connection;
    std::uint16_t second_port = 0;
};

constexpr std::size_t kSdpMaxBytes = 8192;
constexpr std::size_t kSdpMaxLine = 512;

namespace sdp_detail {

// Takes the digits at `at`; false when there are none or the number is above `most`.
inline bool number(const std::string& text, std::size_t& at, std::uint32_t most, std::uint32_t& out) {
    std::uint64_t value = 0;
    const std::size_t start = at;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        value = value * 10 + static_cast<std::uint64_t>(text[at] - '0');
        if (value > most) {
            return false;
        }
        ++at;
    }
    out = static_cast<std::uint32_t>(value);
    return at > start;
}

inline bool starts_with(const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; }

inline std::string printable(const std::string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size() && out.size() < 80; ++i) {
        const char letter = text[i];
        out += letter >= 0x20 && letter <= 0x7E ? letter : '?';
    }
    return out;
}

// "1" or "0.125" milliseconds to microseconds; false outside 1 us to 1 s.
inline bool packet_time(const std::string& text, std::uint32_t& out) {
    std::size_t at = 0;
    std::uint32_t whole = 0;
    if (!number(text, at, 1000, whole)) {
        return false;
    }
    std::uint32_t micros = whole * 1000;
    if (at < text.size() && text[at] == '.') {
        ++at;
        for (std::uint32_t scale = 100; at < text.size() && text[at] >= '0' && text[at] <= '9'; ++at, scale /= 10) {
            micros += static_cast<std::uint32_t>(text[at] - '0') * scale;
        }
    }
    out = micros;
    return at == text.size() && micros >= 1 && micros <= 1000000;
}

}  // namespace sdp_detail

// False, leaving `out` untouched, when the text is too long or is not a description of a stream this receiver can take.
inline bool parse_sdp(const std::string& text, SdpStream& out) {
    using namespace sdp_detail;
    if (text.size() > kSdpMaxBytes || text.find('\0') != std::string::npos) {
        return false;
    }
    SdpStream stream;
    std::string session_connection;
    std::string media_connection;
    bool versioned = false;
    bool in_media = false;    // past the first m= line
    bool in_audio = false;    // inside the section that is used
    bool have_audio = false;
    std::uint32_t offered[8] = {};  // payload types of the m= line
    bool grouped = false;     // the session says a=group:DUP
    bool in_second = false;   // inside the second audio section of a duplicated stream
    std::uint32_t second_port = 0;
    std::string second_address;
    std::size_t offers = 0;
    for (std::size_t start = 0; start < text.size();) {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end;
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.size() > kSdpMaxLine || (!line.empty() && (line.size() < 2 || line[1] != '='))) {
            return false;
        }
        if (line.empty()) {
            continue;
        }
        const char kind = line[0];
        const std::string value = line.substr(2);
        if (!versioned) {
            if (line != "v=0") {
                return false;
            }
            versioned = true;
            continue;
        }
        if (kind == 'm') {
            in_media = true;
            in_audio = false;
            in_second = false;
            if (have_audio && grouped && second_port == 0 && starts_with(value, "audio ")) {
                std::size_t at = 6;
                if (!number(value, at, 65535, second_port) || second_port == 0) {
                    return false;
                }
                in_second = true;
                continue;
            }
            if (have_audio || !starts_with(value, "audio ")) {
                continue;
            }
            std::size_t at = 6;
            std::uint32_t port = 0;
            if (!number(value, at, 65535, port) || port == 0 || value.compare(at, 9, " RTP/AVP ") != 0) {
                return false;
            }
            at += 9;
            while (offers < 8) {
                std::uint32_t type = 0;
                if (!number(value, at, 127, type)) {
                    return false;
                }
                offered[offers++] = type;
                if (at >= value.size() || value[at] != ' ') {
                    break;
                }
                ++at;
            }
            stream.port = static_cast<std::uint16_t>(port);
            in_audio = have_audio = true;
        } else if (kind == 's' && !in_media) {
            stream.name = printable(value);
        } else if (kind == 'c' && (!in_media || in_audio || in_second)) {
            if (!starts_with(value, "IN IP4 ")) {
                return false;
            }
            const std::string address = value.substr(7, value.find('/', 7) == std::string::npos ? std::string::npos
                                                                                               : value.find('/', 7) - 7);
            if (address.empty() || address.size() > 15 || address.find_first_not_of("0123456789.") != std::string::npos) {
                return false;
            }
            (in_audio ? media_connection : in_second ? second_address : session_connection) = address;
        } else if (kind == 'a' && (!in_media || in_audio)) {
            if (!in_media && starts_with(value, "group:DUP ")) {
                grouped = true;
            } else if (starts_with(value, "ts-refclk:")) {
                stream.ts_refclk = printable(value.substr(10));
            } else if (starts_with(value, "mediaclk:")) {
                stream.mediaclk = printable(value.substr(9));
            } else if (in_audio && starts_with(value, "ptime:")) {
                if (!packet_time(value.substr(6), stream.ptime_us)) {
                    return false;
                }
            } else if (in_audio && starts_with(value, "rtpmap:") && stream.bits == 0) {
                std::size_t at = 7;
                std::uint32_t type = 0;
                if (!number(value, at, 127, type) || at >= value.size() || value[at] != ' ') {
                    return false;
                }
                ++at;
                bool listed = false;
                for (std::size_t i = 0; i < offers; ++i) {
                    listed = listed || offered[i] == type;
                }
                const bool l16 = value.compare(at, 4, "L16/") == 0;
                if (!listed || (!l16 && value.compare(at, 4, "L24/") != 0)) {
                    continue;  // another format of the same section
                }
                at += 4;
                std::uint32_t rate = 0;
                std::uint32_t channels = 1;
                if (!number(value, at, 384000, rate) || rate < 8000) {
                    return false;
                }
                if (at < value.size() && value[at] == '/') {
                    ++at;
                    if (!number(value, at, 8, channels) || channels == 0) {
                        return false;
                    }
                }
                if (at != value.size()) {
                    return false;
                }
                stream.payload_type = static_cast<std::uint8_t>(type);
                stream.bits = l16 ? 16 : 24;
                stream.sample_rate = rate;
                stream.channels = static_cast<std::uint8_t>(channels);
            }
        }
    }
    stream.connection = media_connection.empty() ? session_connection : media_connection;
    if (!have_audio || stream.bits == 0 || stream.connection.empty()) {
        return false;
    }
    if (second_port != 0) {
        stream.duplicated = true;
        stream.second_port = static_cast<std::uint16_t>(second_port);
        stream.second_connection = second_address.empty() ? session_connection : second_address;
    }
    out = stream;
    return true;
}

}  // namespace nexuswave
