// NEXUSWAVE-NODE-IP-MPX - the receive side under a simulated network: loss, bursts, reordering, duplicates, a path that dies
// and the drift of the clock of the sender. Everything comes from seeded generators, so each run is the same.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "../core/rtp_receiver.hpp"
#include "../core/stream_protection.hpp"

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

constexpr std::uint32_t kFrames = 240;     // 5 ms of L24 stereo at 48 kHz
constexpr double kPacketUs = 5000.0;
constexpr std::uint32_t kPackets = 60000;  // 300 s
using Bytes = std::vector<std::uint8_t>;

struct Scenario {
    const char* name;
    std::uint32_t seed = 1;
    double drift_ppm = 0;      // how much faster than the output the sender runs
    double loss = 0;           // chance that a packet of a path is lost
    int burst = 1;             // packets lost together each time
    double reorder = 0;        // chance that a packet is held 12 ms more
    double duplicate = 0;      // chance that a packet arrives twice
    double jitter_ms = 2;
    int paths = 1;
    double path_a_dies_s = 0;  // 0: never
    int row = 0;               // packets per parity packet of consecutive ones; 0: none
    int columns = 0;           // step of the column parity; 0: none
    int depth = 0;             // packets per column
    std::uint32_t wait_ms = 0;  // 0: no protection
    std::uint32_t target_ms = 60;
};

struct Result {
    std::uint64_t sent = 0, lost = 0, recovered = 0, underruns = 0, dropped = 0, wrong = 0;
    double ppm = 0, spread = 0;  // mean correction over the last 100 s and its largest distance from that mean
};

void fill(Bytes& payload, std::uint32_t n) {
    payload.resize(kFrames * 6);
    std::uint32_t x = n * 2654435761U + 1;
    for (auto& byte : payload) {
        x = x * 1664525U + 1013904223U;
        byte = static_cast<std::uint8_t>(x >> 24);
    }
}

struct Event {
    double at;
    std::size_t path;
    Bytes datagram;
};

Result run(const Scenario& s) {
    std::mt19937 rng[2] = {std::mt19937(s.seed), std::mt19937(s.seed + 7919)};
    const auto unit = [](std::mt19937& r) { return static_cast<double>(r()) / 4294967296.0; };
    int burst_left[2] = {0, 0};
    std::vector<Event> events;
    const auto carry = [&](const Bytes& datagram, double sent_us) {
        for (std::size_t path = 0; path < static_cast<std::size_t>(s.paths); ++path) {
            std::mt19937& r = rng[path];
            if (burst_left[path] == 0 && unit(r) < s.loss / s.burst) {
                burst_left[path] = s.burst;
            }
            if (burst_left[path] > 0) {
                --burst_left[path];
                continue;
            }
            if (path == 0 && s.path_a_dies_s > 0 && sent_us > s.path_a_dies_s * 1e6) {
                continue;
            }
            const int copies = unit(r) < s.duplicate ? 2 : 1;
            for (int c = 0; c < copies; ++c) {
                const double held = unit(r) < s.reorder ? 12000.0 : 0.0;
                events.push_back({sent_us + 2000.0 + unit(r) * s.jitter_ms * 1000.0 + held, path, datagram});
            }
        }
    };

    Result result;
    FecGroup row;
    std::vector<FecGroup> columns(static_cast<std::size_t>(s.columns));
    std::uint16_t parity_sequence = 0;
    Bytes payload;
    for (std::uint32_t n = 0; n < kPackets; ++n) {
        const double sent_us = n * kPacketUs / (1.0 + s.drift_ppm * 1e-6);
        const auto sequence = static_cast<std::uint16_t>(n);
        Bytes datagram(12);
        put_rtp_header(datagram.data(), 96, sequence, n * kFrames, 7);
        fill(payload, n);
        datagram.insert(datagram.end(), payload.begin(), payload.end());
        carry(datagram, sent_us);
        ++result.sent;
        if (s.row > 0) {
            row.add(sequence, n * kFrames, payload.data(), payload.size());
            if (row.count() == static_cast<std::size_t>(s.row)) {
                carry(row.packet(97, parity_sequence++, 7, 1), sent_us);
                row.reset();
            }
        }
        if (s.columns > 0) {
            FecGroup& column = columns[n % static_cast<std::uint32_t>(s.columns)];
            column.add(sequence, n * kFrames, payload.data(), payload.size());
            if (column.count() == static_cast<std::size_t>(s.depth)) {
                carry(column.packet(97, parity_sequence++, 7, static_cast<std::uint8_t>(s.columns)), sent_us);
                column.reset();
            }
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.at < b.at; });

    StreamBuffer buffer;
    StreamBufferConfig buffer_config;
    buffer_config.target_ms = s.target_ms;
    buffer_config.capacity_ms = 400;
    CHECK(buffer.configure(buffer_config));
    NetworkInput input(buffer);
    input.configure(NetworkInputConfig{}, 48000);
    RtpReceiver rtp(input);
    CHECK(rtp.configure(RtpConfig{}));
    StreamProtector protector;
    ProtectionConfig protection;
    protection.wait_ms = s.wait_ms;
    protection.fec = s.row > 0 || s.columns > 0;
    protection.window_packets = 128;
    CHECK(protector.configure(protection, RtpConfig{}));
    Bytes expected;
    const auto decode = [&](const std::uint8_t* data, std::size_t size) {
        RtpPacket packet;
        if (RtpReceiver::parse(data, size, packet) == RtpStatus::kOk) {
            fill(expected, packet.timestamp / kFrames);
            if (packet.payload_bytes != expected.size() || !std::equal(expected.begin(), expected.end(), packet.payload)) {
                ++result.wrong;
            }
        }
        rtp.on_datagram(data, size);
    };

    std::vector<Frame> out(kFrames);
    std::vector<double> corrections;
    std::size_t next_event = 0;
    const double end_us = (kPackets - 20) * kPacketUs / (1.0 + s.drift_ppm * 1e-6);
    for (double tick = 0; tick < end_us; tick += kPacketUs) {
        while (next_event < events.size() && events[next_event].at <= tick) {
            const Event& e = events[next_event++];
            buffer.begin_batch();
            if (protector.enabled()) {
                protector.on_datagram(e.datagram.data(), e.datagram.size(), e.path, static_cast<std::uint64_t>(e.at), decode);
            } else if (e.datagram[1] == 96) {
                decode(e.datagram.data(), e.datagram.size());
            }
            buffer.end_batch();
        }
        buffer.begin_batch();
        protector.poll(static_cast<std::uint64_t>(tick), decode);
        buffer.end_batch();
        buffer.pop(out.data(), out.size());
        if (tick > end_us - 100e6) {
            corrections.push_back(buffer.correction_ppm());
        }
    }
    for (const double c : corrections) result.ppm += c / static_cast<double>(corrections.size());
    for (const double c : corrections) result.spread = std::max(result.spread, std::fabs(c - result.ppm));
    result.lost = rtp.counters().lost;
    result.recovered = protector.counters().recovered;
    result.underruns = buffer.counters().underruns;
    result.dropped = buffer.counters().dropped;
    std::printf("| %-28s | %8.3f %% | %6llu | %3llu | %3llu | %7.1f | %5.1f |\n", s.name,
                100.0 * static_cast<double>(result.lost) / static_cast<double>(result.sent),
                static_cast<unsigned long long>(result.recovered), static_cast<unsigned long long>(result.underruns),
                static_cast<unsigned long long>(result.dropped), result.ppm, result.spread);
    return result;
}

void check(const Result& r, double drift, double most_lost_percent) {
    CHECK(r.wrong == 0);
    CHECK(r.underruns == 0);
    CHECK(r.dropped == 0);
    CHECK(100.0 * static_cast<double>(r.lost) / static_cast<double>(r.sent) <= most_lost_percent);
    CHECK(std::fabs(r.ppm - drift) < 5.0);
}

}  // namespace

int main() {
    std::printf("| scenario                     | lost after | rebuilt | dry | cut | mean ppm | spread |\n");
    Scenario s{"clean, sender +100 ppm"};
    s.drift_ppm = 100;
    check(run(s), 100, 0.0);

    s = Scenario{"reorder and duplicates, -100"};
    s.drift_ppm = -100;
    s.reorder = 0.02;
    s.duplicate = 0.02;
    s.wait_ms = 30;
    check(run(s), -100, 0.0);

    s = Scenario{"loss 1 %, no protection"};
    s.drift_ppm = 100;
    s.loss = 0.01;
    const Result plain = run(s);
    check(plain, 100, 1.2);
    CHECK(plain.lost > 450);

    s.name = "loss 1 %, row parity of 5";
    s.row = 5;
    s.wait_ms = 40;
    const Result rows = run(s);
    check(rows, 100, 0.08);
    CHECK(rows.lost * 10 < plain.lost && rows.recovered > 400);

    s = Scenario{"bursts of 4, column 5 x 5"};
    s.drift_ppm = 100;
    s.loss = 0.01;
    s.burst = 4;
    s.columns = 5;
    s.depth = 5;
    s.wait_ms = 150;
    s.target_ms = 180;
    check(run(s), 100, 0.2);

    s = Scenario{"two paths, 2 % loss each"};
    s.drift_ppm = -50;
    s.loss = 0.02;
    s.paths = 2;
    s.wait_ms = 30;
    check(run(s), -50, 0.08);

    s = Scenario{"two paths, one dies at 100 s"};
    s.drift_ppm = 50;
    s.paths = 2;
    s.path_a_dies_s = 100;
    s.wait_ms = 30;
    check(run(s), 50, 0.0);

    s = Scenario{"all at once, two paths"};
    s.drift_ppm = 200;
    s.loss = 0.02;
    s.reorder = 0.02;
    s.duplicate = 0.01;
    s.jitter_ms = 8;
    s.paths = 2;
    s.row = 5;
    s.wait_ms = 45;
    s.target_ms = 80;
    check(run(s), 200, 0.01);

    std::printf(failures == 0 ? "OK\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
