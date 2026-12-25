// NEXUSWAVE-NODE-IP-MPX - receivers of one stream on a common clock: what each one plays and when, with and without the
// alignment to the playout time, over one and two simulated paths with loss, reordering and a path that is cut.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Evidence level: simulation. No socket, no real network, no PTP exchange: each receiver is given its clock. The delay of a
// receiver is measured on its composite, from the phase of a 50 Hz tone whose phase at the sender follows the clock, so it
// does not depend on what the receiver says of itself.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <queue>
#include <random>
#include <vector>

#include "../core/audio_chain.hpp"

using namespace nexuswave;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr std::uint32_t kRate = 48000;
constexpr double kToneHz = 50.0;                      // its period, 20 ms, is longer than any difference looked for
constexpr std::int64_t kEpochUs = 1700000000000000;   // the PTP time at the start of a run
constexpr std::uint32_t kBlockUs = 10000;

struct Scenario {
    std::uint32_t packet_frames = 48;
    bool align = true;
    std::uint32_t offset_ms = 40;  // the link offset
    std::uint32_t wait_ms = 30;    // for a missing packet, with two paths or reordering
    double delay_us[2] = {1000.0, 1000.0};
    double jitter_us = 0.0;    // uniform, on every packet of both paths
    double phase_us = 0.0;     // when in the 10 ms the receiver renders
    double drift_ppm = 0.0;    // the output clock against the PTP clock
    double loss = 0.0;         // on each path, independent
    double reorder = 0.0;      // share of packets held back 4 ms more
    bool two_paths = false;
    double cut_a_from_s = -1.0;  // path A gives nothing from here on
    double seconds = 25.0;
    std::uint32_t seed = 7;
};

struct Result {
    double delay_ms = 0.0;      // from the source time of the tone to its place in the composite, over the last 10 s
    double sync_error_us = 0.0;
    double worst_error_us = 0.0;  // the largest reported after the first 5 s
    std::uint64_t underruns = 0;
    std::uint64_t lost_frames = 0;
    ProtectionCounters paths{};
    bool up_a = false, up_b = false;
    bool synchronised = false;
};

struct Arrival {
    double at_us;
    std::uint64_t packet;
    int path;
    bool operator>(const Arrival& other) const { return at_us > other.at_us; }
};

std::vector<std::uint8_t> packet_bytes(std::uint64_t number, std::uint32_t frames) {
    // The first frame of packet n was sampled at the PTP time kEpochUs + n * frames / kRate.
    const std::uint64_t first = static_cast<std::uint64_t>(kEpochUs / 1000000) * kRate + number * frames;
    std::vector<std::uint8_t> out(12 + frames * 6);
    out[0] = 0x80;
    out[1] = 96;
    out[2] = static_cast<std::uint8_t>(number >> 8);
    out[3] = static_cast<std::uint8_t>(number);
    const auto stamp = static_cast<std::uint32_t>(first);
    for (int i = 0; i < 4; ++i) out[4 + i] = static_cast<std::uint8_t>(stamp >> (24 - 8 * i));
    out[11] = 1;
    for (std::uint32_t i = 0; i < frames; ++i) {
        const double time = static_cast<double>(number * frames + i) / kRate;
        const auto value = static_cast<std::int32_t>(std::lround(0.4 * std::sin(2.0 * kPi * kToneHz * time) * 8388607.0));
        for (int channel = 0; channel < 2; ++channel) {
            const std::size_t at = 12 + i * 6 + static_cast<std::size_t>(channel) * 3;
            out[at] = static_cast<std::uint8_t>(value >> 16);
            out[at + 1] = static_cast<std::uint8_t>(value >> 8);
            out[at + 2] = static_cast<std::uint8_t>(value);
        }
    }
    return out;
}

Result run(const Scenario& scenario) {
    AudioChainConfig config;
    config.link_offset_ms = scenario.offset_ms;
    config.link_align = scenario.align;
    if (scenario.two_paths || scenario.reorder > 0.0) config.protection.wait_ms = scenario.wait_ms;
    AudioChain chain;
    CHECK(chain.configure(config));
    const double mpx_rate = config.mpx.sample_rate;
    const auto block = static_cast<std::size_t>(mpx_rate / 100);
    std::vector<float> composite(block);

    std::mt19937 random(scenario.seed);
    const auto uniform = [&random] { return static_cast<double>(random()) / 4294967296.0; };
    std::priority_queue<Arrival, std::vector<Arrival>, std::greater<Arrival>> waiting;
    const double packet_us = scenario.packet_frames * 1.0e6 / kRate;
    std::uint64_t next_packet = 0;

    Result result;
    double sine = 0.0;
    double cosine = 0.0;
    const double run_us = scenario.seconds * 1.0e6;
    std::uint64_t written = 0;
    // The output clock renders one block after another; in PTP time each lasts 10 ms less its drift.
    for (double now = scenario.phase_us + 100000.0; now < run_us; now += kBlockUs / (1.0 + scenario.drift_ppm * 1.0e-6)) {
        while (next_packet * packet_us + packet_us <= now) {
            const double sent = (next_packet + 1) * packet_us;
            for (int path = 0; path < (scenario.two_paths ? 2 : 1); ++path) {
                const double jitter = uniform() * scenario.jitter_us;
                const bool lost = uniform() < scenario.loss;
                const bool held = uniform() < scenario.reorder;
                if (lost || (path == 0 && scenario.cut_a_from_s >= 0 && sent >= scenario.cut_a_from_s * 1.0e6)) continue;
                waiting.push({sent + scenario.delay_us[path] + jitter + (held ? 4000.0 : 0.0), next_packet, path});
            }
            ++next_packet;
        }
        // The receiver reads its sockets once per block, as the node does, and counts its time from the start of the run.
        const auto local = static_cast<std::uint64_t>(now);
        chain.set_clock(true, kEpochUs);
        while (!waiting.empty() && waiting.top().at_us <= now) {
            const Arrival arrival = waiting.top();
            waiting.pop();
            const std::vector<std::uint8_t> datagram = packet_bytes(arrival.packet, scenario.packet_frames);
            chain.on_datagram(datagram.data(), datagram.size(), static_cast<std::size_t>(arrival.path), local);
        }
        chain.poll(local);
        CHECK(chain.render(composite.data(), composite.size(), local));
        if (now > 5.0e6 && std::fabs(chain.sync_error_us()) > result.worst_error_us) {
            result.worst_error_us = std::fabs(chain.sync_error_us());
        }
        if (now > run_us - 10.0e6) {
            for (std::size_t i = 0; i < block; ++i) {
                const double time = now / 1.0e6 + static_cast<double>(i) / mpx_rate;
                sine += composite[i] * std::sin(2.0 * kPi * kToneHz * time);
                cosine += composite[i] * std::cos(2.0 * kPi * kToneHz * time);
            }
        }
        written += block;
    }
    CHECK(written > 0);
    // composite = sin(w (t - delay)), so the two sums give -w * delay as an angle.
    const double angle = std::atan2(cosine, sine);
    double delay = -angle / (2.0 * kPi * kToneHz) * 1000.0;
    while (delay < scenario.offset_ms - 10.0) delay += 1000.0 / kToneHz;
    while (delay >= scenario.offset_ms + 10.0) delay -= 1000.0 / kToneHz;
    result.delay_ms = delay;
    result.sync_error_us = chain.sync_error_us();
    result.underruns = chain.buffer().counters().underruns;
    result.lost_frames = chain.network_counters().lost_frames;
    result.paths = chain.protector().counters();
    result.up_a = chain.path_up(0);
    result.up_b = chain.path_up(1);
    result.synchronised = chain.synchronised();
    return result;
}

double spread(const std::vector<double>& values) {
    return *std::max_element(values.begin(), values.end()) - *std::min_element(values.begin(), values.end());
}

// Four receivers of one stream: different packet times, delays, jitter and moments of rendering.
void test_receivers_in_step() {
    Scenario near;
    Scenario far = near;
    far.delay_us[0] = 9000.0;
    far.jitter_us = 3000.0;
    far.phase_us = 3700.0;
    Scenario long_packets = near;
    long_packets.packet_frames = 240;
    long_packets.phase_us = 7100.0;
    Scenario long_and_far = far;
    long_and_far.packet_frames = 240;
    long_and_far.delay_us[0] = 5000.0;
    long_and_far.phase_us = 1300.0;
    for (const bool align : {false, true}) {
        std::vector<double> delays;
        for (Scenario scenario : {near, far, long_packets, long_and_far}) {
            scenario.align = align;
            const Result result = run(scenario);
            delays.push_back(result.delay_ms);
            CHECK(result.underruns == 0 && result.synchronised == align);
            std::printf("MEASURE step align=%d packet_ms=%u delay_us=%.0f jitter_us=%.0f phase_us=%.0f: delay_ms=%.3f\n", align ? 1 : 0,
                        scenario.packet_frames / 48, scenario.delay_us[0], scenario.jitter_us, scenario.phase_us, result.delay_ms);
        }
        std::printf("MEASURE step align=%d spread_ms=%.3f\n", align ? 1 : 0, spread(delays));
        if (align) {
            CHECK(spread(delays) < 0.2);
            // The offset, and what the filters of the chain add.
            for (const double delay : delays) CHECK(delay > 39.8 && delay < 41.5);
        } else {
            CHECK(spread(delays) > 1.0);
        }
    }
}

// An output clock that is not the PTP clock.
void test_drift() {
    for (const double drift : {-150.0, 150.0}) {
        Scenario scenario;
        scenario.drift_ppm = drift;
        scenario.jitter_us = 2000.0;
        scenario.seconds = 120.0;
        const Result result = run(scenario);
        std::printf("MEASURE drift_ppm=%+.0f delay_ms=%.3f sync_error_us=%.0f worst_error_us=%.0f underruns=%llu\n", drift,
                    result.delay_ms, result.sync_error_us, result.worst_error_us, static_cast<unsigned long long>(result.underruns));
        CHECK(result.underruns == 0 && result.synchronised);
        CHECK(std::fabs(result.sync_error_us) < 500.0 && result.worst_error_us < 5000.0);
        CHECK(result.delay_ms > 39.5 && result.delay_ms < 42.0);
    }
}

// Two paths with 25 ms between them, loss and reordering on both; path A, the faster one, is cut halfway. The link offset
// covers the slower path, the wait for a missing packet, a packet and a block. The wait covers the difference between the
// paths and the block in which the sockets are read.
void test_two_paths_and_a_cut() {
    Scenario scenario;
    scenario.two_paths = true;
    scenario.offset_ms = 80;
    scenario.wait_ms = 40;
    scenario.delay_us[1] = 26000.0;
    scenario.jitter_us = 500.0;
    scenario.loss = 0.01;
    scenario.reorder = 0.02;
    scenario.seconds = 60.0;
    const Result whole = run(scenario);
    scenario.cut_a_from_s = 30.0;
    const Result cut = run(scenario);
    bool second = false;
    for (const Result& result : {whole, cut}) {
        std::printf("MEASURE paths cut=%d delay_ms=%.3f sync_error_us=%.0f underruns=%llu lost_packets=%llu worst_differential_ms=%.1f "
                    "missed_a=%llu missed_b=%llu up_a=%d up_b=%d\n",
                    second ? 1 : 0, result.delay_ms, result.sync_error_us, static_cast<unsigned long long>(result.underruns),
                    static_cast<unsigned long long>(result.paths.lost), result.paths.path[1].worst_lag_us / 1000.0,
                    static_cast<unsigned long long>(result.paths.path[0].missed),
                    static_cast<unsigned long long>(result.paths.path[1].missed), result.up_a, result.up_b);
        second = true;
    }
    CHECK(whole.underruns == 0 && whole.up_a && whole.up_b && whole.synchronised);
    // The sockets are read once per block, so the differential is known to within one.
    CHECK(whole.paths.path[1].worst_lag_us >= 20000 && whole.paths.path[1].worst_lag_us <= 40000);
    // Each path loses about one packet in a hundred: the other one covers it.
    CHECK(whole.paths.path[0].missed > 300 && whole.paths.path[0].missed < 900);
    CHECK(whole.paths.lost < 30);
    CHECK(cut.underruns == 0 && !cut.up_a && cut.up_b && cut.synchronised);
    // After the cut only path B is left, with its own loss of one in a hundred: about 300 of 30000 packets.
    CHECK(cut.paths.lost < 450);
    CHECK(cut.paths.path[0].missed > 29000);
    CHECK(std::fabs(cut.delay_ms - whole.delay_ms) < 0.2);
}

// The switch, and a clock that is lost.
void test_switch_and_clock_lost() {
    AudioChainConfig config;
    config.link_offset_ms = 40;
    AudioChain chain;
    CHECK(chain.configure(config));
    std::vector<float> composite(config.mpx.sample_rate / 100);
    std::uint64_t packet = 0;
    const auto feed = [&](std::uint64_t until_us) {
        for (; (packet + 1) * 1000 <= until_us; ++packet) {
            const std::vector<std::uint8_t> datagram = packet_bytes(packet, 48);
            chain.on_datagram(datagram.data(), datagram.size(), 0, until_us);
        }
    };
    chain.set_clock(true, kEpochUs);
    for (std::uint64_t now = 10000; now <= 1000000; now += 10000) {
        feed(now);
        CHECK(chain.render(composite.data(), composite.size(), now));
    }
    CHECK(chain.synchronised());
    chain.set_clock(false, 0);
    CHECK(!chain.synchronised() && !chain.buffer().aligned());
    for (std::uint64_t now = 1010000; now <= 2000000; now += 10000) {
        feed(now);
        CHECK(chain.render(composite.data(), composite.size(), now));
    }
    CHECK(!chain.synchronised() && chain.buffer().counters().underruns == 0);
}

}  // namespace

int main() {
    test_receivers_in_step();
    test_drift();
    test_two_paths_and_a_cut();
    test_switch_and_clock_lost();
    if (failures != 0) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("sync: all checks passed\n");
    return 0;
}
