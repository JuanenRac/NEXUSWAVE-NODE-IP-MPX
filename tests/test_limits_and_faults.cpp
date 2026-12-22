// NEXUSWAVE-NODE-IP-MPX - the limits of the settings, of the timeout of the source supervisor and of the sizes of an RTP datagram:
// the value on each side of every edge, and what is refused.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#include "../core/rtp_receiver.hpp"
#include "../core/source_supervisor.hpp"

using nexuswave::NetworkInput;
using nexuswave::RtpConfig;
using nexuswave::RtpPacket;
using nexuswave::RtpReceiver;
using nexuswave::RtpStatus;
using nexuswave::Source;
using nexuswave::SourceSupervisor;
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

using Bytes = std::vector<std::uint8_t>;

// A datagram of version 2 with the payload type 96, the sequence number 1 and the given first byte, followed by `tail` bytes.
Bytes datagram(std::uint8_t first, std::size_t tail, std::uint8_t fill = 0) {
    Bytes out = {first, 96, 0, 1, 0, 0, 0, 0, 0x12, 0x34, 0xAB, 0xCD};
    out.insert(out.end(), tail, fill);
    return out;
}

StreamBufferConfig buffer_config(std::uint32_t target_ms, std::uint32_t capacity_ms) {
    StreamBufferConfig config;
    config.target_ms = target_ms;
    config.capacity_ms = capacity_ms;
    return config;
}

}  // namespace

static void test_supervisor_timeout_edge() {
    SourceSupervisor supervisor(100);
    supervisor.primary_data(1000);
    CHECK(supervisor.active(1000) == Source::kPrimary);
    CHECK(supervisor.active(1100) == Source::kPrimary);  // exactly the timeout: still alive
    CHECK(supervisor.active(1101) == Source::kNone);     // one millisecond later: gone
}

static void test_supervisor_zero_timeout() {
    SourceSupervisor supervisor(0);
    supervisor.backup_data(500);
    CHECK(supervisor.active(500) == Source::kBackup);
    CHECK(supervisor.active(501) == Source::kNone);
}

static void test_supervisor_priority_and_recovery() {
    SourceSupervisor supervisor(100);
    supervisor.backup_data(0);
    CHECK(supervisor.active(10) == Source::kBackup);
    supervisor.primary_data(20);
    CHECK(supervisor.active(30) == Source::kPrimary);  // both alive: the primary wins
    supervisor.backup_data(200);
    CHECK(supervisor.active(210) == Source::kBackup);  // the primary went silent, the backup keeps the node on the air
    supervisor.primary_data(250);
    CHECK(supervisor.active(260) == Source::kPrimary);  // and the primary takes over again
    CHECK(supervisor.active(400) == Source::kNone);     // both silent
}

static void test_supervisor_large_times() {
    const std::uint64_t late = 0xFFFFFFFF00ULL;  // far beyond what 32 bits of milliseconds can count
    SourceSupervisor supervisor(std::numeric_limits<std::uint32_t>::max());
    supervisor.primary_data(late);
    CHECK(supervisor.active(late + std::numeric_limits<std::uint32_t>::max()) == Source::kPrimary);
    CHECK(supervisor.active(late + std::numeric_limits<std::uint32_t>::max() + 1ULL) == Source::kNone);
}

static void test_a_source_never_seen_is_none() {
    SourceSupervisor supervisor(std::numeric_limits<std::uint32_t>::max());
    CHECK(supervisor.active(0) == Source::kNone);
    CHECK(supervisor.active(1ULL << 40) == Source::kNone);
}

static void test_stream_buffer_limits() {
    CHECK(StreamBuffer::config_is_valid(StreamBufferConfig{}));
    CHECK(StreamBuffer::config_is_valid(buffer_config(5, 10)));
    CHECK(!StreamBuffer::config_is_valid(buffer_config(4, 10)));      // the target is at least 5 ms
    CHECK(!StreamBuffer::config_is_valid(buffer_config(5, 9)));       // the capacity is at least twice the target
    CHECK(StreamBuffer::config_is_valid(buffer_config(1000, 2000)));  // the largest capacity
    CHECK(!StreamBuffer::config_is_valid(buffer_config(1000, 2001)));
    CHECK(!StreamBuffer::config_is_valid(buffer_config(1001, 2002)));
    CHECK(!StreamBuffer::config_is_valid(buffer_config(0, 0)));
    for (const std::uint32_t rate : {44100U, 48000U, 88200U, 96000U}) {
        StreamBufferConfig config;
        config.sample_rate = rate;
        CHECK(StreamBuffer::config_is_valid(config));
    }
    for (const std::uint32_t rate : {44099U, 44101U, 47999U, 176400U}) {
        StreamBufferConfig config;
        config.sample_rate = rate;
        CHECK(!StreamBuffer::config_is_valid(config));
    }
}

static void test_stream_buffer_loop_limits() {
    StreamBufferConfig config;
    config.max_correction_ppm = 0.0;
    CHECK(StreamBuffer::config_is_valid(config));  // 0 turns the correction off
    config.max_correction_ppm = 5000.0;
    CHECK(StreamBuffer::config_is_valid(config));
    config.max_correction_ppm = 5000.5;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.loop_rate = 0.0;
    CHECK(!StreamBuffer::config_is_valid(config));
    config.loop_rate = 1.0;
    CHECK(StreamBuffer::config_is_valid(config));
    config.loop_rate = 1.01;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.smoothing_s = 0.0;
    CHECK(StreamBuffer::config_is_valid(config));
    config.smoothing_s = 60.0;
    CHECK(StreamBuffer::config_is_valid(config));
    config.smoothing_s = 60.5;
    CHECK(!StreamBuffer::config_is_valid(config));
    config.smoothing_s = -0.5;
    CHECK(!StreamBuffer::config_is_valid(config));
}

static void test_stream_buffer_refuses_not_a_number_settings() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    StreamBufferConfig config;
    config.max_correction_ppm = nan;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.loop_rate = nan;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.smoothing_s = nan;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.max_correction_ppm = inf;
    CHECK(!StreamBuffer::config_is_valid(config));
    config = StreamBufferConfig{};
    config.smoothing_s = inf;
    CHECK(!StreamBuffer::config_is_valid(config));
}

static void test_rtp_configuration_limits() {
    StreamBuffer buffer;
    NetworkInput input(buffer);
    RtpReceiver rtp(input);
    RtpConfig config;
    config.payload_type = 127;
    CHECK(rtp.configure(config));
    config.payload_type = 128;
    CHECK(!rtp.configure(config));
    config = RtpConfig{};
    config.max_dropout = 0x7FFF;
    CHECK(rtp.configure(config));
    config.max_dropout = 0x8000;
    CHECK(!rtp.configure(config));
    config = RtpConfig{};
    config.max_misorder = 0x7FFF;
    CHECK(rtp.configure(config));
    config.max_misorder = 0;
    CHECK(!rtp.configure(config));
    config.max_misorder = 0x8000;
    CHECK(!rtp.configure(config));
    config = RtpConfig{};
    config.max_payload_bytes = 65000;
    CHECK(rtp.configure(config));
    config.max_payload_bytes = 65001;
    CHECK(!rtp.configure(config));
    config.max_payload_bytes = 0;
    CHECK(!rtp.configure(config));
    config = RtpConfig{};
    config.bits = 0;
    CHECK(!rtp.configure(config));
    config = RtpConfig{};
    config.channels = 0;
    CHECK(!rtp.configure(config));
}

// A refused configuration changes nothing: the previous one keeps working.
static void test_a_refused_configuration_keeps_the_previous_one() {
    StreamBuffer buffer;
    NetworkInput input(buffer);
    RtpReceiver rtp(input);
    CHECK(rtp.configure(RtpConfig{}));
    RtpConfig bad;
    bad.bits = 12;
    CHECK(!rtp.configure(bad));
    const Bytes good = datagram(0x80, 6, 0);  // one stereo L24 frame
    CHECK(rtp.on_datagram(good.data(), good.size()) == RtpStatus::kOk);
    CHECK(rtp.counters().packets == 1);
}

// A limit smaller than one frame accepts nothing, and nothing is written beyond the buffer that holds no frame.
static void test_a_payload_limit_smaller_than_a_frame_refuses_everything() {
    StreamBuffer buffer;
    NetworkInput input(buffer);
    RtpReceiver rtp(input);
    RtpConfig config;
    config.max_payload_bytes = 1;
    CHECK(rtp.configure(config));
    for (const std::size_t tail : {std::size_t{1}, std::size_t{6}, std::size_t{12}}) {
        const Bytes bytes = datagram(0x80, tail, 1);
        CHECK(rtp.on_datagram(bytes.data(), bytes.size()) == RtpStatus::kBadPayloadLength);
    }
    CHECK(rtp.counters().packets == 0);
    CHECK(rtp.counters().rejected == 3);
}

static void test_the_payload_limit_is_inclusive() {
    StreamBuffer buffer;
    NetworkInput input(buffer);
    RtpReceiver rtp(input);
    RtpConfig config;
    config.max_payload_bytes = 12;  // two stereo L24 frames
    CHECK(rtp.configure(config));
    Bytes bytes = datagram(0x80, 12, 0);
    CHECK(rtp.on_datagram(bytes.data(), bytes.size()) == RtpStatus::kOk);
    bytes = datagram(0x80, 18, 0);
    bytes[3] = 2;  // the next sequence number
    CHECK(rtp.on_datagram(bytes.data(), bytes.size()) == RtpStatus::kBadPayloadLength);
}

static void test_edges_of_the_datagram_size() {
    RtpPacket packet;
    CHECK(RtpReceiver::parse(nullptr, 100, packet) == RtpStatus::kTooShort);
    const Bytes header = datagram(0x80, 0);
    CHECK(RtpReceiver::parse(header.data(), header.size() - 1, packet) == RtpStatus::kTooShort);
    CHECK(RtpReceiver::parse(header.data(), 0, packet) == RtpStatus::kTooShort);
    CHECK(RtpReceiver::parse(header.data(), header.size(), packet) == RtpStatus::kOk);  // a header alone: an empty payload
    CHECK(packet.payload_bytes == 0);
    // Fifteen contributing sources: the list ends exactly at the end of the datagram, or one byte beyond it.
    const Bytes full = datagram(0x8F, 60);
    CHECK(RtpReceiver::parse(full.data(), full.size(), packet) == RtpStatus::kOk && packet.payload_bytes == 0);
    CHECK(RtpReceiver::parse(full.data(), full.size() - 1, packet) == RtpStatus::kTooShort);
}

static void test_edges_of_padding_and_extension() {
    RtpPacket packet;
    // Padding that takes the whole payload leaves it empty; one more byte of padding than there is room for is refused.
    Bytes padded = datagram(0xA0, 4, 0);
    padded.back() = 4;
    CHECK(RtpReceiver::parse(padded.data(), padded.size(), packet) == RtpStatus::kOk && packet.payload_bytes == 0);
    padded.back() = 5;
    CHECK(RtpReceiver::parse(padded.data(), padded.size(), packet) == RtpStatus::kBadPadding);
    padded.back() = 0;
    CHECK(RtpReceiver::parse(padded.data(), padded.size(), packet) == RtpStatus::kBadPadding);
    // An extension with no words is the four bytes of its header; one that announces a word more than there is room for is refused.
    Bytes extended = datagram(0x90, 4, 0);
    CHECK(RtpReceiver::parse(extended.data(), extended.size(), packet) == RtpStatus::kOk && packet.payload_bytes == 0);
    extended[12 + 3] = 1;
    CHECK(RtpReceiver::parse(extended.data(), extended.size(), packet) == RtpStatus::kBadExtension);
    extended.resize(12 + 3);
    CHECK(RtpReceiver::parse(extended.data(), extended.size(), packet) == RtpStatus::kBadExtension);
    // The extension length is a 16-bit count of words: the largest value must not overflow the check.
    extended = datagram(0x90, 4, 0);
    extended[12 + 2] = 0xFF;
    extended[12 + 3] = 0xFF;
    CHECK(RtpReceiver::parse(extended.data(), extended.size(), packet) == RtpStatus::kBadExtension);
}

int main() {
    test_supervisor_timeout_edge();
    test_supervisor_zero_timeout();
    test_supervisor_priority_and_recovery();
    test_supervisor_large_times();
    test_a_source_never_seen_is_none();
    test_stream_buffer_limits();
    test_stream_buffer_loop_limits();
    test_stream_buffer_refuses_not_a_number_settings();
    test_rtp_configuration_limits();
    test_a_refused_configuration_keeps_the_previous_one();
    test_a_payload_limit_smaller_than_a_frame_refuses_everything();
    test_the_payload_limit_is_inclusive();
    test_edges_of_the_datagram_size();
    test_edges_of_padding_and_extension();
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
