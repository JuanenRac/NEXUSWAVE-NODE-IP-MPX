// NEXUSWAVE-NODE-IP-MPX - simulation of packets that arrive late, twice, out of order or not at all, between a source with a
// clock of its own and the audio source read by the MPX generator.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "../core/network_input.hpp"

using nexuswave::BufferedAudioSource;
using nexuswave::Frame;
using nexuswave::NetworkInput;
using nexuswave::NetworkInputConfig;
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

// Same shape as the audio source interface of the DSP library, so that the adapter is tried without that library.
struct TestFrame {
    float left = 0.0F;
    float right = 0.0F;
};

class TestSource {
public:
    virtual ~TestSource() = default;
    virtual std::uint32_t sample_rate() const = 0;
    virtual std::size_t read(TestFrame* frames, std::size_t count) = 0;
};

constexpr std::size_t kPacket = 480;  // 10 ms at 48 kHz

struct Rig {
    StreamBuffer buffer;
    NetworkInput input{buffer};
    Rig() {
        CHECK(buffer.configure(StreamBufferConfig{}));
        input.configure(NetworkInputConfig{}, 48000);
    }
    // A packet of constant audio, so that what comes out can be told from silence.
    void send(std::uint32_t position, std::size_t count = kPacket, float value = 0.25F) {
        std::vector<Frame> frames(count, Frame{value, -value});
        input.on_packet(position, frames.data(), count);
    }
    std::size_t silent_frames_played(std::size_t frames) {
        std::vector<Frame> out(frames);
        const std::size_t got = buffer.pop(out.data(), frames);
        std::size_t silent = 0;
        for (std::size_t i = 0; i < got; ++i) {
            if (std::fabs(out[i].left) < 0.01F) {
                ++silent;
            }
        }
        return silent;
    }
};

}  // namespace

static void test_packets_in_order() {
    Rig rig;
    for (std::uint32_t i = 0; i < 20; ++i) {
        rig.send(i * kPacket);
    }
    CHECK(rig.input.counters().packets == 20);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.input.counters().late_packets == 0);
    CHECK(rig.buffer.playing());
    // The filter takes a few frames to settle on the first sample; everything after it is the audio of the source.
    CHECK(rig.silent_frames_played(2000) < 40);
}

static void test_a_missing_packet_becomes_silence() {
    Rig rig;
    for (std::uint32_t i = 0; i < 20; ++i) {
        if (i != 10) {
            rig.send(i * kPacket);
        }
    }
    CHECK(rig.input.counters().packets == 19);
    CHECK(rig.input.counters().lost_frames == kPacket);
    // The silence keeps the place of the packet: as much audio comes out as went in.
    CHECK(rig.buffer.fill() > 20.0 * kPacket - 100.0);
    const std::size_t silent = rig.silent_frames_played(20 * kPacket - 3 * 480);
    CHECK(silent > kPacket - 20 && silent < kPacket + 100);
}

static void test_a_packet_that_comes_late_is_dropped() {
    Rig rig;
    rig.send(0 * kPacket);
    rig.send(1 * kPacket);
    rig.send(3 * kPacket);  // the third is missing...
    rig.send(2 * kPacket);  // ...and shows up after the fourth has been taken
    rig.send(4 * kPacket);
    CHECK(rig.input.counters().late_packets == 1);
    CHECK(rig.input.counters().lost_frames == kPacket);
    CHECK(rig.input.counters().packets == 4);
}

static void test_a_packet_that_comes_twice_is_dropped() {
    Rig rig;
    rig.send(0 * kPacket);
    rig.send(1 * kPacket);
    rig.send(1 * kPacket);
    rig.send(2 * kPacket);
    CHECK(rig.input.counters().late_packets == 1);
    CHECK(rig.input.counters().packets == 3);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.buffer.fill() == 3.0 * kPacket);
}

static void test_a_packet_that_overlaps_adds_only_what_is_new() {
    Rig rig;
    rig.send(0);
    rig.send(kPacket - 100);  // repeats the last 100 frames of the first one
    CHECK(rig.input.counters().overlap_frames == 100);
    CHECK(rig.input.counters().packets == 2);
    CHECK(rig.buffer.fill() == 2.0 * kPacket - 100.0);
    rig.send(2 * kPacket - 100);  // and the stream goes on from where it was
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.buffer.fill() == 3.0 * kPacket - 100.0);
}

static void test_a_long_gap_restarts_the_stream() {
    Rig rig;
    rig.send(0);
    rig.send(kPacket);
    rig.send(100 * kPacket);  // a second of audio later, more than the 200 ms that are filled
    CHECK(rig.input.counters().restarts == 1);
    CHECK(rig.input.counters().lost_frames == 0);
    rig.send(101 * kPacket);
    CHECK(rig.input.counters().restarts == 1);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.input.counters().packets == 4);
}

static void test_the_position_wraps_around() {
    Rig rig;
    const std::uint32_t start = 0xFFFFFFFFU - 5 * static_cast<std::uint32_t>(kPacket) - 100;
    for (std::uint32_t i = 0; i < 12; ++i) {
        rig.send(start + i * static_cast<std::uint32_t>(kPacket));
    }
    CHECK(rig.input.counters().packets == 12);
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.input.counters().late_packets == 0);
    CHECK(rig.input.counters().restarts == 0);
    CHECK(rig.buffer.fill() == 12.0 * kPacket);
}

static void test_empty_packets_are_ignored() {
    Rig rig;
    rig.input.on_packet(0, nullptr, 10);
    Frame frame{};
    rig.input.on_packet(0, &frame, 0);
    CHECK(rig.input.counters().packets == 0);
    rig.send(0);
    rig.input.reset();
    CHECK(rig.input.counters().packets == 0);
    rig.send(5000);  // after a reset, whatever position comes first is where the stream starts
    CHECK(rig.input.counters().lost_frames == 0);
    CHECK(rig.input.counters().restarts == 0);
}

static void test_the_audio_source() {
    StreamBuffer buffer;
    CHECK(buffer.configure(StreamBufferConfig{}));
    NetworkInput input(buffer);
    input.configure(NetworkInputConfig{}, 48000);
    BufferedAudioSource<TestSource, TestFrame> source(buffer, 48000);
    CHECK(source.sample_rate() == 48000);
    std::vector<TestFrame> out(1000);
    CHECK(source.read(out.data(), out.size()) == 0);  // nothing has arrived: nothing to give, and it does not wait

    std::vector<Frame> frames(kPacket, Frame{0.5F, -0.5F});
    for (std::uint32_t i = 0; i < 8; ++i) {
        input.on_packet(i * static_cast<std::uint32_t>(kPacket), frames.data(), kPacket);
    }
    const std::size_t got = source.read(out.data(), out.size());
    CHECK(got == out.size());
    CHECK(out[500].left > 0.499F && out[500].left < 0.501F);
    CHECK(out[500].right < -0.499F && out[500].right > -0.501F);

    // The rest of what was held, then less than asked for.
    std::vector<TestFrame> rest(4000);
    const std::size_t left_over = source.read(rest.data(), rest.size());
    CHECK(left_over > 2000 && left_over < 2900);
    CHECK(source.read(rest.data(), rest.size()) == 0);
    CHECK(buffer.counters().underruns == 1);
}

// A source whose clock runs 200 ppm fast, packets with up to 5 ms of jitter, one in fifty never arriving, read through the audio
// source in blocks of 64 frames. The buffer follows the drift, and what is lost is replaced by as much silence.
static void test_drift_and_loss_together() {
    StreamBuffer buffer;
    CHECK(buffer.configure(StreamBufferConfig{}));
    NetworkInput input(buffer);
    input.configure(NetworkInputConfig{}, 48000);
    BufferedAudioSource<TestSource, TestFrame> source(buffer, 48000);
    const double drift = 200.0;
    const double seconds = 400.0;
    std::vector<Frame> frames(kPacket, Frame{0.25F, -0.25F});
    std::vector<TestFrame> out(64);
    std::uint32_t random = 777;
    double arrival = 0.0;
    std::uint64_t sent = 0;
    std::uint64_t missing = 0;
    std::uint64_t blocks = 0;
    std::uint64_t counted = 0;
    double mean_ppm = 0.0;
    double lowest_fill = 1.0e9;
    while (static_cast<double>(blocks) * 64.0 / 48000.0 < seconds) {
        const double now = static_cast<double>(blocks) * 64.0 / 48000.0;
        while (arrival <= now) {
            // Every fiftieth packet is lost, except the first ones and the very last, so that every gap is seen by a later packet.
            const bool lost = sent % 50 == 25;
            if (lost) {
                ++missing;
            } else {
                input.on_packet(static_cast<std::uint32_t>(sent * kPacket), frames.data(), kPacket);
            }
            ++sent;
            random = random * 1664525U + 1013904223U;
            const double late = 5.0e-3 * (static_cast<double>(random >> 8) / 16777216.0);
            const double next = static_cast<double>(sent) * 0.01 / (1.0 + drift * 1.0e-6) + late;
            arrival = next > arrival ? next : arrival;
        }
        source.read(out.data(), out.size());
        ++blocks;
        if (now > 1.0) {
            const double fill = buffer.fill() * 1000.0 / 48000.0;
            lowest_fill = fill < lowest_fill ? fill : lowest_fill;
        }
        if (now > seconds - 100.0) {
            mean_ppm += buffer.correction_ppm();
            ++counted;
        }
    }
    mean_ppm /= static_cast<double>(counted);
    std::printf("MEASURED loss and drift: correction %.1f ppm for %.0f ppm, lowest fill %.1f ms, %llu packets lost, %llu frames concealed\n",
                mean_ppm, drift, lowest_fill, static_cast<unsigned long long>(missing),
                static_cast<unsigned long long>(input.counters().lost_frames));
    CHECK(std::fabs(mean_ppm - drift) < 20.0);
    CHECK(lowest_fill > 25.0);
    CHECK(buffer.counters().underruns == 0);
    CHECK(buffer.counters().dropped == 0);
    CHECK(missing > 100);
    // The last packet sent may be one of the lost ones, whose gap no later packet has shown yet.
    CHECK(input.counters().lost_frames == (missing - (sent % 50 == 26 ? 1 : 0)) * kPacket);
    CHECK(input.counters().restarts == 0);
}

int main() {
    test_packets_in_order();
    test_a_missing_packet_becomes_silence();
    test_a_packet_that_comes_late_is_dropped();
    test_a_packet_that_comes_twice_is_dropped();
    test_a_packet_that_overlaps_adds_only_what_is_new();
    test_a_long_gap_restarts_the_stream();
    test_the_position_wraps_around();
    test_empty_packets_are_ignored();
    test_the_audio_source();
    test_drift_and_loss_together();
    if (failures != 0) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("network input: all checks passed\n");
    return 0;
}
