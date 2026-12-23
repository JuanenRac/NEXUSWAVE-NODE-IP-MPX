// NEXUSWAVE-NODE-IP-MPX - simulation of a source and an output with clocks of their own, around the stream buffer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

#include "../core/stream_buffer.hpp"

using nexuswave::Frame;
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

static const double kPi = 3.14159265358979323846;

namespace {

struct Scenario {
    std::uint32_t rate = 48000;
    double drift_ppm = 0.0;  // how much faster than nominal the source clock runs, seen by the output clock
    double jitter_ms = 0.0;  // each packet arrives up to this late
    double seconds = 600.0;
};

struct Result {
    double mean_ppm = 0.0;  // over the last 100 seconds, as the two that follow
    double lowest_ppm = 1.0e9;
    double highest_ppm = -1.0e9;
    double lowest_fill_ms = 1.0e9;  // after the first second
    double highest_fill_ms = -1.0e9;
    double last_fill_ms = 0.0;
};

// Time runs on the clock of the output. The source hands over packets of 10 ms of its own; the output takes 64 frames at a
// time. The jitter comes from a fixed seed, so every run is the same.
Result simulate(StreamBuffer& buffer, const Scenario& scenario) {
    const std::size_t packet = scenario.rate / 100;
    const std::size_t block = 64;
    std::vector<Frame> in(packet, Frame{0.25F, -0.25F});
    std::vector<Frame> out(block);
    std::uint32_t random = 12345;
    double arrival = 0.0;
    std::uint64_t packets = 0;
    std::uint64_t blocks = 0;
    std::uint64_t counted = 0;
    Result result;
    while (true) {
        const double now = static_cast<double>(blocks) * block / scenario.rate;
        if (now >= scenario.seconds) {
            break;
        }
        while (arrival <= now) {
            buffer.push(in.data(), packet);
            ++packets;
            random = random * 1664525U + 1013904223U;
            const double late = scenario.jitter_ms * 1.0e-3 * (static_cast<double>(random >> 8) / 16777216.0);
            const double next = static_cast<double>(packets) * 0.01 / (1.0 + scenario.drift_ppm * 1.0e-6) + late;
            arrival = next > arrival ? next : arrival;
        }
        buffer.pop(out.data(), block);
        ++blocks;
        if (now > 1.0) {
            const double fill = buffer.fill() * 1000.0 / scenario.rate;
            result.lowest_fill_ms = fill < result.lowest_fill_ms ? fill : result.lowest_fill_ms;
            result.highest_fill_ms = fill > result.highest_fill_ms ? fill : result.highest_fill_ms;
            result.last_fill_ms = fill;
        }
        if (now > scenario.seconds - 100.0) {
            const double ppm = buffer.correction_ppm();
            result.mean_ppm += ppm;
            ++counted;
            result.lowest_ppm = ppm < result.lowest_ppm ? ppm : result.lowest_ppm;
            result.highest_ppm = ppm > result.highest_ppm ? ppm : result.highest_ppm;
        }
    }
    result.mean_ppm /= counted > 0 ? static_cast<double>(counted) : 1.0;
    return result;
}

StreamBufferConfig at_rate(std::uint32_t rate) {
    StreamBufferConfig config;
    config.sample_rate = rate;
    return config;
}

}  // namespace

static void test_configuration() {
    StreamBuffer buffer;
    Frame frame{1.0F, 1.0F};
    buffer.push(&frame, 1);
    CHECK(buffer.pop(&frame, 1) == 0 && frame.left == 0.0F);
    CHECK(buffer.configure(StreamBufferConfig{}));
    for (const std::uint32_t rate : {0U, 32000U, 192000U}) {
        CHECK(!buffer.configure(at_rate(rate)));
    }
    StreamBufferConfig config;
    config.capacity_ms = 100;  // less than twice the target
    CHECK(!buffer.configure(config));
    config = StreamBufferConfig{};
    config.max_correction_ppm = -1.0;
    CHECK(!buffer.configure(config));
}

// The correction settles on the drift of the source, the fill stays around its target and nothing is lost.
static void test_it_follows_a_drifting_source() {
    for (const std::uint32_t rate : {44100U, 48000U, 96000U}) {
        for (const double drift : {-200.0, -30.0, 0.0, 100.0, 300.0}) {
            if (rate != 48000 && std::fabs(drift) != 200.0 && drift != 100.0) {
                continue;
            }
            StreamBuffer buffer;
            CHECK(buffer.configure(at_rate(rate)));
            Scenario scenario;
            scenario.rate = rate;
            scenario.drift_ppm = drift;
            scenario.jitter_ms = 5.0;
            const Result result = simulate(buffer, scenario);
            std::printf("MEASURED rate=%u drift=%.0f ppm: correction %.1f ppm (%.1f to %.1f), fill %.1f to %.1f ms\n", rate, drift,
                        result.mean_ppm, result.lowest_ppm, result.highest_ppm, result.lowest_fill_ms, result.highest_fill_ms);
            CHECK(std::fabs(result.mean_ppm - drift) < 10.0);
            CHECK(result.highest_ppm - result.lowest_ppm < 100.0);
            CHECK(result.lowest_fill_ms > 35.0 && result.highest_fill_ms < 80.0);
            CHECK(buffer.counters().underruns == 0);
            CHECK(buffer.counters().dropped == 0);
            CHECK(buffer.playing());
        }
    }
}

static void test_without_correction_the_drift_piles_up() {
    StreamBuffer buffer;
    StreamBufferConfig config;
    config.max_correction_ppm = 0.0;
    CHECK(buffer.configure(config));
    Scenario scenario;
    scenario.drift_ppm = 200.0;
    const Result result = simulate(buffer, scenario);
    // 200 ppm over 600 s are 120 ms of audio.
    CHECK(result.mean_ppm == 0.0);
    CHECK(result.last_fill_ms > 160.0);
}

static void test_a_drift_beyond_the_limit_is_counted() {
    StreamBuffer fast;
    CHECK(fast.configure(StreamBufferConfig{}));
    Scenario scenario;
    scenario.drift_ppm = 3000.0;
    scenario.seconds = 200.0;
    Result result = simulate(fast, scenario);
    CHECK(result.highest_ppm <= 500.0 + 1.0e-6);
    CHECK(fast.counters().dropped > 0);

    StreamBuffer slow;
    CHECK(slow.configure(StreamBufferConfig{}));
    scenario.drift_ppm = -3000.0;
    result = simulate(slow, scenario);
    CHECK(result.lowest_ppm >= -500.0 - 1.0e-6);
    CHECK(slow.counters().underruns > 0);
}

static void test_it_fills_again_after_the_stream_stops() {
    StreamBuffer buffer;
    CHECK(buffer.configure(StreamBufferConfig{}));
    std::vector<Frame> in(480, Frame{0.5F, 0.5F});
    std::vector<Frame> out(4800);
    for (int i = 0; i < 5; ++i) {
        buffer.push(in.data(), in.size());
        CHECK(!buffer.playing());  // 60 ms are needed, these are 50
    }
    CHECK(buffer.pop(out.data(), out.size()) == 0);
    buffer.push(in.data(), in.size());
    CHECK(buffer.playing());
    const std::size_t played = buffer.pop(out.data(), out.size());
    CHECK(played > 2800 && played < 2880);
    CHECK(out[1000].left > 0.499F && out[1000].left < 0.501F);
    CHECK(out[played].left == 0.0F);
    CHECK(!buffer.playing());
    CHECK(buffer.counters().underruns == 1);
    for (int i = 0; i < 6; ++i) {
        buffer.push(in.data(), in.size());
    }
    CHECK(buffer.playing());
    CHECK(buffer.pop(out.data(), 480) == 480);
}

// While the correction is at work, what comes out is the source read at the position the buffer reports.
static void test_the_interpolation_is_accurate() {
    for (const std::uint32_t rate : {44100U, 48000U, 88200U, 96000U}) {
        double worst = 0.0;
        for (const double frequency : {100.0, 1000.0, 10000.0, 15000.0}) {
            StreamBuffer buffer;
            CHECK(buffer.configure(at_rate(rate)));
            const std::size_t packet = rate / 100;
            std::vector<Frame> in(packet);
            unsigned long long at = 0;
            unsigned long long taken = 0;
            unsigned long long arrived = 0;
            // 20 s of a source 300 ppm fast; the last two are compared.
            while (taken < 20ULL * rate) {
                while (static_cast<double>(arrived) * 0.01 / 1.0003 <= static_cast<double>(taken) / rate) {
                    for (std::size_t i = 0; i < packet; ++i, ++at) {
                        const double value = 0.5 * std::sin(2.0 * kPi * frequency * static_cast<double>(at % rate) / rate);
                        in[i] = Frame{static_cast<float>(value), static_cast<float>(-value)};
                    }
                    buffer.push(in.data(), packet);
                    ++arrived;
                }
                const double position = buffer.position();
                Frame out;
                const std::size_t got = buffer.pop(&out, 1);
                ++taken;
                if (got == 1 && taken > 18ULL * rate) {
                    const double ideal = 0.5 * std::sin(2.0 * kPi * frequency * std::fmod(position, rate) / rate);
                    const double left = std::fabs(out.left - ideal);
                    const double right = std::fabs(out.right + ideal);
                    worst = left > worst ? left : worst;
                    worst = right > worst ? right : worst;
                }
            }
            CHECK(buffer.counters().underruns == 0);
            CHECK(buffer.correction_ppm() > 100.0);
        }
        std::printf("MEASURED interpolation_error_%u = %.1f dB of the tone\n", rate, 20.0 * std::log10(worst / 0.5));
        CHECK(worst < 0.5 * 5.0e-5);
    }
}

static void test_invalid_samples_are_silence() {
    StreamBuffer buffer;
    CHECK(buffer.configure(StreamBufferConfig{}));
    std::vector<Frame> in(2880, Frame{std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()});
    buffer.push(in.data(), in.size());
    std::vector<Frame> out(1000);
    CHECK(buffer.pop(out.data(), out.size()) == out.size());
    for (const Frame& frame : out) {
        CHECK(frame.left == 0.0F && frame.right == 0.0F);
    }
    CHECK(buffer.counters().invalid_input == 5760);
}

// A batch is one arrival: the speed is steered only when it ends.
static void test_a_batch_is_measured_once_at_its_end() {
    nexuswave::StreamBuffer buffer;
    CHECK(buffer.configure(nexuswave::StreamBufferConfig{}));
    std::vector<nexuswave::Frame> frames(2880);
    buffer.push(frames.data(), frames.size());  // the target: 60 ms
    buffer.begin_batch();
    for (int i = 0; i < 5; ++i) {
        buffer.push(frames.data(), 240);
    }
    CHECK(buffer.correction_ppm() == 0.0);
    buffer.end_batch();
    CHECK(buffer.correction_ppm() > 0.0);
}

int main() {
    test_a_batch_is_measured_once_at_its_end();
    test_configuration();
    test_it_follows_a_drifting_source();
    test_without_correction_the_drift_piles_up();
    test_a_drift_beyond_the_limit_is_counted();
    test_it_fills_again_after_the_stream_stops();
    test_the_interpolation_is_accurate();
    test_invalid_samples_are_silence();
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
