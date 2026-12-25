// NEXUSWAVE-AUDIO-DSP - UECP (Universal Encoder Communication Protocol, EBU SPB 490): frames and message elements.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Own implementation of a part of the protocol. A frame is FE, address (2), sequence counter, length, message, CRC (2),
// FF; between FE and FF the bytes FD, FE and FF travel as FD 00, FD 01 and FD 02. The CRC is CCITT (x16+x12+x5+1),
// starting at FFFF and sent inverted, over everything from the address to the end of the message. Nothing here opens a
// connection, and nothing has been tried against a UECP source other than the tests.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nexuswave::dsp {

constexpr std::uint8_t kUecpStart = 0xFE;
constexpr std::uint8_t kUecpStop = 0xFF;
constexpr std::uint8_t kUecpEscape = 0xFD;
constexpr std::size_t kUecpMaxFrame = 2 + 1 + 1 + 255 + 2;  // without stuffing, without the delimiters

// The message element codes that are read.
constexpr std::uint8_t kUecpPi = 0x01;
constexpr std::uint8_t kUecpPs = 0x02;
constexpr std::uint8_t kUecpTaTp = 0x03;
constexpr std::uint8_t kUecpDi = 0x04;
constexpr std::uint8_t kUecpMs = 0x05;
constexpr std::uint8_t kUecpPin = 0x06;
constexpr std::uint8_t kUecpPty = 0x07;
constexpr std::uint8_t kUecpRadioText = 0x0A;
constexpr std::uint8_t kUecpClock = 0x0D;
constexpr std::uint8_t kUecpAf = 0x13;
constexpr std::uint8_t kUecpEonAf = 0x14;
constexpr std::uint8_t kUecpSequence = 0x16;
constexpr std::uint8_t kUecpClockOn = 0x19;
constexpr std::uint8_t kUecpSlowLabelling = 0x1A;
constexpr std::uint8_t kUecpDataSet = 0x1C;
constexpr std::uint8_t kUecpRdsOn = 0x1E;
constexpr std::uint8_t kUecpFreeGroup = 0x24;
constexpr std::uint8_t kUecpPtyn = 0x3E;

inline std::uint16_t uecp_crc(const std::uint8_t* data, std::size_t size) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < size; ++i) {
        crc = static_cast<std::uint16_t>(crc ^ (data[i] << 8));
        for (int bit = 0; bit < 8; ++bit) {
            crc = static_cast<std::uint16_t>((crc & 0x8000U) != 0 ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return static_cast<std::uint16_t>(~crc);
}

// One frame ready to be sent, with the message elements given. Site 0 and encoder 0 address every encoder.
inline std::vector<std::uint8_t> uecp_frame(const std::vector<std::uint8_t>& message, unsigned site = 0, unsigned encoder = 0,
                                            std::uint8_t counter = 0) {
    const unsigned address = ((site & 0x3FFU) << 6) | (encoder & 0x3FU);
    std::vector<std::uint8_t> body = {static_cast<std::uint8_t>(address >> 8), static_cast<std::uint8_t>(address), counter,
                                      static_cast<std::uint8_t>(message.size())};
    body.insert(body.end(), message.begin(), message.end());
    const std::uint16_t crc = uecp_crc(body.data(), body.size());
    body.push_back(static_cast<std::uint8_t>(crc >> 8));
    body.push_back(static_cast<std::uint8_t>(crc));
    std::vector<std::uint8_t> frame = {kUecpStart};
    for (const std::uint8_t byte : body) {
        if (byte >= kUecpEscape) {
            frame.push_back(kUecpEscape);
            frame.push_back(static_cast<std::uint8_t>(byte - kUecpEscape));
        } else {
            frame.push_back(byte);
        }
    }
    frame.push_back(kUecpStop);
    return frame;
}

// What arrived well: the two addresses and the message elements.
struct UecpFrame {
    unsigned site = 0;
    unsigned encoder = 0;
    std::vector<std::uint8_t> message;
};

struct UecpCounters {
    std::uint32_t frames = 0;    // accepted
    std::uint32_t bad_crc = 0;
    std::uint32_t bad_frame = 0;  // cut, too long, bad escape or a length that is not the one of the message
};

// Finds the frames in a stream of bytes; one for each connection.
class UecpReader {
public:
    // Adds a byte; true when it completes a good frame, then in frame.
    bool push(std::uint8_t byte, UecpFrame& frame) {
        if (byte == kUecpStart) {
            if (inside_) ++counters_.bad_frame;
            inside_ = true;
            escaped_ = false;
            body_.clear();
            return false;
        }
        if (!inside_) return false;
        if (byte == kUecpStop) {
            inside_ = false;
            return finish(frame);
        }
        if (escaped_) {
            escaped_ = false;
            if (byte > 2) return drop();
            byte = static_cast<std::uint8_t>(kUecpEscape + byte);
        } else if (byte == kUecpEscape) {
            escaped_ = true;
            return false;
        }
        if (body_.size() >= kUecpMaxFrame) return drop();
        body_.push_back(byte);
        return false;
    }

    const UecpCounters& counters() const { return counters_; }

private:
    bool drop() {
        inside_ = false;
        ++counters_.bad_frame;
        return false;
    }

    bool finish(UecpFrame& frame) {
        if (escaped_ || body_.size() < 6 || body_.size() != 6U + body_[3]) {
            ++counters_.bad_frame;
            return false;
        }
        const std::size_t end = body_.size() - 2;
        if (uecp_crc(body_.data(), end) != static_cast<std::uint16_t>((body_[end] << 8) | body_[end + 1])) {
            ++counters_.bad_crc;
            return false;
        }
        const unsigned address = static_cast<unsigned>((body_[0] << 8) | body_[1]);
        frame.site = address >> 6;
        frame.encoder = address & 0x3FU;
        frame.message.assign(body_.begin() + 4, body_.begin() + static_cast<std::ptrdiff_t>(end));
        ++counters_.frames;
        return true;
    }

    std::vector<std::uint8_t> body_;
    bool inside_ = false;
    bool escaped_ = false;
    UecpCounters counters_;
};

// One message element: its code, the data set and programme service it names (-1 when its kind has none) and its data.
struct UecpElement {
    std::uint8_t code = 0;
    int dsn = -1;
    int psn = -1;
    std::string data;
};

// Splits a message. An element whose code is not known has no known length, so it ends the reading: the ones before it
// are returned and complete is false.
struct UecpElements {
    std::vector<UecpElement> list;
    bool complete = true;
};

inline UecpElements uecp_elements(const std::vector<std::uint8_t>& message) {
    UecpElements result;
    std::size_t at = 0;
    const auto take = [&message, &at](std::size_t count, std::string& out) {
        if (message.size() - at < count) return false;
        out.assign(message.begin() + static_cast<std::ptrdiff_t>(at), message.begin() + static_cast<std::ptrdiff_t>(at + count));
        at += count;
        return true;
    };
    while (at < message.size()) {
        UecpElement element;
        element.code = message[at++];
        int fixed = -1;  // bytes of data; -1: a length byte says how many
        bool dsn = true;
        bool psn = true;
        switch (element.code) {
            case kUecpPi: case kUecpPin: fixed = 2; break;
            case kUecpPs: case kUecpPtyn: fixed = 8; break;
            case kUecpTaTp: case kUecpDi: case kUecpMs: case kUecpPty: fixed = 1; break;
            case kUecpRadioText: case kUecpAf: case kUecpEonAf: break;
            case kUecpSequence: psn = false; break;
            case kUecpSlowLabelling: fixed = 2; psn = false; break;
            case kUecpRdsOn: case kUecpClockOn: case kUecpDataSet: fixed = 1; dsn = psn = false; break;
            case kUecpClock: fixed = 8; dsn = psn = false; break;
            case kUecpFreeGroup: fixed = 7; dsn = psn = false; break;
            default: result.complete = false; return result;
        }
        std::string one;
        bool ok = true;
        if (dsn) {
            ok = take(1, one);
            if (ok) element.dsn = static_cast<unsigned char>(one[0]);
        }
        if (ok && psn) {
            ok = take(1, one);
            if (ok) element.psn = static_cast<unsigned char>(one[0]);
        }
        if (ok && fixed < 0) {
            ok = take(1, one);
            if (ok) fixed = static_cast<unsigned char>(one[0]);
        }
        if (!ok || !take(static_cast<std::size_t>(fixed), element.data)) {
            result.complete = false;
            return result;
        }
        result.list.push_back(element);
    }
    return result;
}

}  // namespace nexuswave::dsp
