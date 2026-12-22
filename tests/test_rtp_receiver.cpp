// NEXUSWAVE-NODE-IP-MPX - RTP packets with linear audio: the checks of the format, the conversion of L16 and L24, and the
// connection to the audio input with synthetic packets that are lost, reordered, repeated and that wrap around.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "../core/rtp_receiver.hpp"

using nexuswave::Frame;
using nexuswave::NetworkInput;
using nexuswave::NetworkInputConfig;
using nexuswave::RtpConfig;
using nexuswave::RtpPacket;
using nexuswave::RtpReceiver;
using nexuswave::RtpStatus;
using nexuswave::StreamBuffer;
using nexuswave::StreamBufferConfig;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

constexpr std::size_t kFrames = 480;  // 10 ms at 48 kHz

using Bytes = std::vector<std::uint8_t>;

// One datagram. `samples` holds the signed sample values of every channel in turn, as integers of `bits` bits.
struct Make {
    std::uint16_t sequence = 0;
    std::uint32_t timestamp = 0;
    std::uint32_t ssrc = 0x1234ABCD;
    std::uint8_t payload_type = 96;
    std::uint8_t bits = 24;
    std::uint8_t channels = 2;
    std::size_t frames = kFrames;
    std::int32_t left = 2048;   // 0.25 of full scale for 24 bits is 2097152: see level()
    std::int32_t right = -2048;
    std::uint8_t version = 2;
    bool padding = false;
    std::uint8_t padding_bytes = 4;
    bool extension = false;
    std::uint8_t extension_words = 2;
    std::uint8_t csrc = 0;
    bool marker = false;
};

void put(Bytes& out, std::int32_t value, std::uint8_t bits) {
    for (int shift = bits - 8; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
    }
}

Bytes make(const Make& m) {
    Bytes out;
    out.push_back(static_cast<std::uint8_t>((m.version << 6) | (m.padding ? 0x20 : 0) | (m.extension ? 0x10 : 0) | m.csrc));
    out.push_back(static_cast<std::uint8_t>((m.marker ? 0x80 : 0) | m.payload_type));
    out.push_back(static_cast<std::uint8_t>(m.sequence >> 8));
    out.push_back(static_cast<std::uint8_t>(m.sequence & 0xFF));
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((m.timestamp >> shift) & 0xFF));
    }
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((m.ssrc >> shift) & 0xFF));
    }
    for (int i = 0; i < m.csrc; ++i) {
        for (int k = 0; k < 4; ++k) {
            out.push_back(0xEE);
        }
    }
    if (m.extension) {
        out.insert(out.end(), {0xBE, 0xDE, 0x00, m.extension_words});
        for (int i = 0; i < 4 * m.extension_words; ++i) {
            out.push_back(0x55);
        }
    }
    for (std::size_t i = 0; i < m.frames; ++i) {
        put(out, m.left, m.bits);
        if (m.channels == 2) {
            put(out, m.right, m.bits);
        }
    }
    if (m.padding) {
        for (int i = 1; i < m.padding_bytes; ++i) {
            out.push_back(0);
        }
        out.push_back(m.padding_bytes);
    }
    return out;
}

// A packet that carries 0.25 on the left and -0.25 on the right, in L24.
Make level(std::uint16_t sequence, std::uint32_t timestamp) {
    Make m;
    m.sequence = sequence;
    m.timestamp = timestamp;
    m.left = 2097152;
    m.right = -2097152;
    return m;
}

struct Rig {
    StreamBuffer buffer;
    NetworkInput input{buffer};
    RtpReceiver rtp{input};
    explicit Rig(RtpConfig config = RtpConfig{}) {
        CHECK(buffer.configure(StreamBufferConfig{}));
        input.configure(NetworkInputConfig{}, 48000);
        CHECK(rtp.configure(config));
    }
    RtpStatus send(const Make& m) {
        const Bytes bytes = make(m);
        return rtp.on_datagram(bytes.data(), bytes.size());
    }
    RtpStatus send_bytes(const Bytes& bytes) { return rtp.on_datagram(bytes.data(), bytes.size()); }
};

// The stream buffer interpolates, so a value is compared with a tolerance far smaller than the steps between the cases.
bool near(float a, float b) { return std::fabs(a - b) < 0.01F; }

}  // namespace

static void test_header_checks() {
    RtpPacket packet;
    Bytes ok = make(level(7, 1000));
    CHECK(RtpReceiver::parse(ok.data(), ok.size(), packet) == RtpStatus::kOk);
    CHECK(packet.sequence == 7 && packet.timestamp == 1000 && packet.ssrc == 0x1234ABCD && packet.payload_type == 96);
    CHECK(packet.payload_bytes == kFrames * 6);
    CHECK(!packet.marker);

    CHECK(RtpReceiver::parse(ok.data(), 11, packet) == RtpStatus::kTooShort);
    CHECK(RtpReceiver::parse(nullptr, 20, packet) == RtpStatus::kTooShort);

    Make bad = level(1, 1);
    bad.version = 1;
    Bytes bytes = make(bad);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kBadVersion);
    bad.version = 0;
    bytes = make(bad);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kBadVersion);
    bad.version = 3;
    bytes = make(bad);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kBadVersion);

    Make marked = level(1, 1);
    marked.marker = true;
    bytes = make(marked);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kOk && packet.marker);

    // The list of contributing sources does not fit.
    Make csrc = level(1, 1);
    csrc.csrc = 15;
    bytes = make(csrc);
    bytes.resize(12 + 4 * 14);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kTooShort);
}

static void test_padding() {
    RtpPacket packet;
    Make padded = level(1, 1);
    padded.padding = true;
    padded.padding_bytes = 4;
    Bytes bytes = make(padded);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kOk);
    CHECK(packet.payload_bytes == kFrames * 6);  // the padding is not part of the payload

    bytes.back() = 0;  // a count of zero cannot be right: it includes itself
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kBadPadding);
    bytes.back() = 255;  // more than the packet holds
    bytes.resize(20);
    bytes.back() = 255;
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kBadPadding);

    // The padding bit with nothing after the header.
    Bytes bare = {0xA0, 96, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1};
    CHECK(RtpReceiver::parse(bare.data(), bare.size(), packet) == RtpStatus::kBadPadding);
}

static void test_extension_and_sources() {
    RtpPacket packet;
    Make extended = level(1, 1);
    extended.extension = true;
    extended.csrc = 2;
    Bytes bytes = make(extended);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kOk);
    CHECK(packet.payload_bytes == kFrames * 6);  // the list of sources and the extension are skipped

    // The extension says it is longer than what is left.
    Bytes lying = make(extended);
    lying[12 + 8 + 2] = 0xFF;
    lying[12 + 8 + 3] = 0xFF;  // 65535 words are far more than the datagram holds
    CHECK(RtpReceiver::parse(lying.data(), lying.size(), packet) == RtpStatus::kBadExtension);

    // The extension bit with no room for its header.
    Bytes tiny = {0x90, 96, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0xBE, 0xDE};
    CHECK(RtpReceiver::parse(tiny.data(), tiny.size(), packet) == RtpStatus::kBadExtension);

    // Padding and extension together.
    extended.padding = true;
    bytes = make(extended);
    CHECK(RtpReceiver::parse(bytes.data(), bytes.size(), packet) == RtpStatus::kOk);
    CHECK(packet.payload_bytes == kFrames * 6);
}

static void test_payload_checks() {
    Rig rig;
    Make wrong_type = level(1, 0);
    wrong_type.payload_type = 97;
    CHECK(rig.send(wrong_type) == RtpStatus::kBadPayloadType);
    Make partial = level(1, 0);
    partial.frames = 3;
    Bytes bytes = make(partial);
    bytes.pop_back();  // 17 bytes: not a whole number of frames
    CHECK(rig.send_bytes(bytes) == RtpStatus::kBadPayloadLength);
    Make empty = level(1, 0);
    empty.frames = 0;
    CHECK(rig.send(empty) == RtpStatus::kBadPayloadLength);
    Make huge = level(1, 0);
    huge.frames = 2000;  // 12000 bytes: more than the 8192 allowed
    CHECK(rig.send(huge) == RtpStatus::kBadPayloadLength);
    Make bad_version = level(1, 0);
    bad_version.version = 1;
    CHECK(rig.send(bad_version) == RtpStatus::kBadVersion);
    CHECK(rig.rtp.counters().rejected == 5);
    CHECK(rig.rtp.counters().packets == 0);
    CHECK(rig.input.counters().packets == 0);
}

static void test_configuration() {
    StreamBuffer buffer;
    NetworkInput input(buffer);
    RtpReceiver rtp(input);
    Bytes bytes = make(level(1, 0));
    CHECK(rtp.on_datagram(bytes.data(), bytes.size()) == RtpStatus::kNotConfigured);
    RtpConfig bad;
    bad.bits = 20;
    CHECK(!rtp.configure(bad));
    bad = RtpConfig{};
    bad.channels = 6;
    CHECK(!rtp.configure(bad));
    bad = RtpConfig{};
    bad.payload_type = 200;
    CHECK(!rtp.configure(bad));
    bad = RtpConfig{};
    bad.max_dropout = 0;
    CHECK(!rtp.configure(bad));
    CHECK(rtp.on_datagram(bytes.data(), bytes.size()) == RtpStatus::kNotConfigured);
    CHECK(rtp.configure(RtpConfig{}));
}

static void test_sample_conversion() {
    // L24 stereo: the extremes and the sign.
    {
        Rig rig;
        Make m = level(1, 0);
        m.frames = 2;
        m.left = -8388608;
        m.right = 8388607;
        CHECK(rig.send(m) == RtpStatus::kOk);
        std::vector<Frame> out(400);
        // The stream buffer holds the audio until its target is reached: fill it with more of the same.
        for (std::uint16_t i = 1; i < 2000; ++i) {
            m.sequence = static_cast<std::uint16_t>(i + 1);
            m.timestamp = i * 2U;
            rig.send(m);
        }
        CHECK(rig.buffer.pop(out.data(), out.size()) == 400);
        CHECK(near(out[200].left, -1.0F));
        CHECK(near(out[200].right, 1.0F));
    }
    // L16 stereo.
    {
        RtpConfig config;
        config.bits = 16;
        Rig rig(config);
        Make m = level(1, 0);
        m.bits = 16;
        m.frames = 240;
        m.left = 16384;
        m.right = -32768;
        for (std::uint16_t i = 0; i < 40; ++i) {
            m.sequence = static_cast<std::uint16_t>(i + 1);
            m.timestamp = i * 240U;
            CHECK(rig.send(m) == RtpStatus::kOk);
        }
        std::vector<Frame> out(400);
        CHECK(rig.buffer.pop(out.data(), out.size()) == 400);
        CHECK(near(out[200].left, 0.5F));
        CHECK(near(out[200].right, -1.0F));
    }
    // L16 mono is played on both sides.
    {
        RtpConfig config;
        config.bits = 16;
        config.channels = 1;
        Rig rig(config);
        Make m = level(1, 0);
        m.bits = 16;
        m.channels = 1;
        m.frames = 240;
        m.left = -8192;
        for (std::uint16_t i = 0; i < 40; ++i) {
            m.sequence = static_cast<std::uint16_t>(i + 1);
            m.timestamp = i * 240U;
            CHECK(rig.send(m) == RtpStatus::kOk);
        }
        std::vector<Frame> out(400);
        CHECK(rig.buffer.pop(out.data(), out.size()) == 400);
        CHECK(near(out[200].left, -0.25F) && near(out[200].right, -0.25F));
        // The format does not say how many channels a payload has: a stereo payload of 3 frames (12 bytes) is 6 mono frames.
        Make stereo = m;
        stereo.channels = 2;
        stereo.frames = 3;
        stereo.sequence = 41;
        stereo.timestamp = 40U * 240U;
        CHECK(rig.send(stereo) == RtpStatus::kOk);
        stereo.sequence = 42;
        stereo.frames = 1;  // 4 bytes = 2 mono frames
        stereo.timestamp += 6;
        CHECK(rig.send(stereo) == RtpStatus::kOk);
    }
}

static void test_packets_in_order() {
    Rig rig;
    for (std::uint16_t i = 0; i < 20; ++i) {
        CHECK(rig.send(level(i, i * kFrames)) == RtpStatus::kOk);
    }
    CHECK(rig.rtp.counters().packets == 20);
    CHECK(rig.rtp.counters().lost == 0 && rig.rtp.counters().duplicates == 0 && rig.rtp.counters().reordered == 0);
    CHECK(rig.input.counters().packets == 20);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.rtp.extended_sequence() == 19);
    std::vector<Frame> out(100);
    CHECK(rig.buffer.pop(out.data(), out.size()) == 100);
    CHECK(near(out[50].left, 0.25F) && near(out[50].right, -0.25F));
}

static void test_a_lost_packet() {
    Rig rig;
    rig.send(level(0, 0));
    rig.send(level(1, kFrames));
    rig.send(level(3, 3 * kFrames));  // number 2 never comes
    rig.send(level(4, 4 * kFrames));
    CHECK(rig.rtp.counters().lost == 1);
    CHECK(rig.input.counters().lost_frames == kFrames);
    CHECK(rig.input.counters().packets == 4);
    CHECK(rig.rtp.extended_sequence() == 4);
}

static void test_a_packet_out_of_order() {
    Rig rig;
    rig.send(level(0, 0));
    rig.send(level(1, kFrames));
    rig.send(level(3, 3 * kFrames));
    CHECK(rig.rtp.counters().lost == 1);
    CHECK(rig.send(level(2, 2 * kFrames)) == RtpStatus::kOk);  // arrives after 3
    CHECK(rig.rtp.counters().reordered == 1);
    CHECK(rig.rtp.counters().lost == 0);  // it was not lost after all
    CHECK(rig.rtp.extended_sequence() == 2);
    // The stream is played in the order it arrived: the late packet is dropped by the audio input and its place stays silence.
    CHECK(rig.input.counters().late_packets == 1);
    CHECK(rig.input.counters().lost_frames == kFrames);
    rig.send(level(4, 4 * kFrames));
    CHECK(rig.rtp.extended_sequence() == 4);
    CHECK(rig.input.counters().packets == 4);
}

static void test_a_packet_twice() {
    Rig rig;
    rig.send(level(0, 0));
    rig.send(level(1, kFrames));
    CHECK(rig.send(level(1, kFrames)) == RtpStatus::kDuplicate);
    CHECK(rig.send(level(0, 0)) == RtpStatus::kDuplicate);
    CHECK(rig.rtp.counters().duplicates == 2);
    CHECK(rig.rtp.counters().packets == 2);
    CHECK(rig.input.counters().packets == 2);
    CHECK(rig.input.counters().late_packets == 0);  // they never reached the audio input
    rig.send(level(2, 2 * kFrames));
    CHECK(rig.rtp.counters().lost == 0);
    // A late packet that came already, then again.
    rig.send(level(5, 5 * kFrames));
    rig.send(level(4, 4 * kFrames));
    CHECK(rig.send(level(4, 4 * kFrames)) == RtpStatus::kDuplicate);
    CHECK(rig.rtp.counters().reordered == 1);
}

static void test_the_sequence_wraps_around() {
    Rig rig;
    std::uint32_t timestamp = 0;
    std::uint16_t sequence = 65530;
    for (int i = 0; i < 20; ++i) {
        CHECK(rig.send(level(sequence, timestamp)) == RtpStatus::kOk);
        ++sequence;
        timestamp += kFrames;
    }
    CHECK(rig.rtp.counters().lost == 0 && rig.rtp.counters().sequence_restarts == 0);
    CHECK(rig.rtp.extended_sequence() == 65530U + 19U);  // 65549: the second cycle
    CHECK(rig.input.counters().lost_frames == 0 && rig.input.counters().packets == 20);

    // A loss and a late packet across the wrap-around.
    Rig other;
    other.send(level(65534, 0));
    other.send(level(65535, kFrames));
    other.send(level(1, 3 * kFrames));  // 0 is missing
    CHECK(other.rtp.counters().lost == 1);
    CHECK(other.rtp.extended_sequence() == 65537U);
    other.send(level(0, 2 * kFrames));
    CHECK(other.rtp.counters().reordered == 1 && other.rtp.counters().lost == 0);
    CHECK(other.rtp.extended_sequence() == 65536U);
    CHECK(other.send(level(65535, kFrames)) == RtpStatus::kDuplicate);
}

static void test_the_timestamp_wraps_around() {
    Rig rig;
    std::uint32_t timestamp = 0xFFFFFFFFU - 5 * kFrames + 1;  // the stream crosses 2^32 frames after five packets
    for (std::uint16_t i = 0; i < 12; ++i) {
        CHECK(rig.send(level(i, timestamp)) == RtpStatus::kOk);
        timestamp += kFrames;
    }
    CHECK(rig.input.counters().packets == 12);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.input.counters().late_packets == 0 && rig.input.counters().restarts == 0);
}

static void test_a_jump_in_the_numbering() {
    Rig rig;
    rig.send(level(10, 0));
    rig.send(level(11, kFrames));
    CHECK(rig.send(level(20000, 2 * kFrames)) == RtpStatus::kOk);  // too far ahead to be loss
    CHECK(rig.rtp.counters().sequence_restarts == 1 && rig.rtp.counters().lost == 0);
    CHECK(rig.send(level(20001, 3 * kFrames)) == RtpStatus::kOk);
    CHECK(rig.rtp.counters().lost == 0);
    CHECK(rig.send(level(100, 4 * kFrames)) == RtpStatus::kOk);  // and a long way behind
    CHECK(rig.rtp.counters().sequence_restarts == 2);
    CHECK(rig.rtp.counters().packets == 5);
}

static void test_another_source() {
    Rig rig;
    rig.send(level(0, 0));
    Make other = level(1, kFrames);
    other.ssrc = 77;
    CHECK(rig.send(other) == RtpStatus::kForeignSource);
    CHECK(rig.rtp.counters().rejected == 1 && rig.rtp.counters().packets == 1);
    CHECK(rig.send(level(1, kFrames)) == RtpStatus::kOk);

    RtpConfig follow;
    follow.follow_ssrc_change = true;
    Rig moving(follow);
    moving.send(level(0, 0));
    moving.send(level(1, kFrames));
    Make next = level(900, 5000000);  // another sender: its own numbering and its own clock
    next.ssrc = 77;
    CHECK(moving.send(next) == RtpStatus::kOk);
    CHECK(moving.rtp.counters().source_changes == 1);
    CHECK(moving.rtp.counters().lost == 0);
    next.sequence = 901;
    next.timestamp += kFrames;
    CHECK(moving.send(next) == RtpStatus::kOk);
    CHECK(moving.input.counters().packets == 4);
    CHECK(moving.input.counters().restarts == 0);  // the audio input followed the new position without counting a gap
    CHECK(moving.rtp.extended_sequence() == 901);
}

static void test_reset() {
    Rig rig;
    rig.send(level(0, 0));
    rig.send(level(1, kFrames));
    rig.rtp.reset();
    CHECK(rig.rtp.counters().packets == 0);
    Make fresh = level(500, 90000);
    fresh.ssrc = 5;
    CHECK(rig.send(fresh) == RtpStatus::kOk);
    CHECK(rig.rtp.extended_sequence() == 500);
}

int main() {
    test_header_checks();
    test_padding();
    test_extension_and_sources();
    test_payload_checks();
    test_configuration();
    test_sample_conversion();
    test_packets_in_order();
    test_a_lost_packet();
    test_a_packet_out_of_order();
    test_a_packet_twice();
    test_the_sequence_wraps_around();
    test_the_timestamp_wraps_around();
    test_a_jump_in_the_numbering();
    test_another_source();
    test_reset();
    if (failures != 0) {
        std::printf("test_rtp_receiver: %d check(s) failed\n", failures);
        return 1;
    }
    std::printf("test_rtp_receiver: all checks passed\n");
    return 0;
}
