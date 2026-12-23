// NEXUSWAVE-NODE-IP-MPX - merge of two paths, reordering and parity repair, packet by packet.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/net_policy.hpp"
#include "../core/stream_protection.hpp"

using nexuswave::FecGroup;
using nexuswave::Ipv4Kind;
using nexuswave::ProtectionConfig;
using nexuswave::RtpConfig;
using nexuswave::RtpPacket;
using nexuswave::RtpReceiver;
using nexuswave::StreamProtector;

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
constexpr std::uint32_t kSsrc = 0x11223344;

// The payload of packet n: its own bytes, and not always the same length.
Bytes payload(std::uint16_t n) {
    Bytes out(12 + 6 * (n % 3));
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<std::uint8_t>(n * 31 + i * 7 + 1);
    }
    return out;
}

Bytes media(std::uint16_t n, std::uint32_t ssrc = kSsrc, std::uint8_t type = 96) {
    Bytes out(12);
    nexuswave::put_rtp_header(out.data(), type, n, n * 240U, ssrc);
    const Bytes body = payload(n);
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

Bytes parity(std::uint16_t base, std::uint8_t step, std::uint8_t count) {
    FecGroup group;
    for (int i = 0; i < count; ++i) {
        const auto n = static_cast<std::uint16_t>(base + i * step);
        const Bytes body = payload(n);
        group.add(n, n * 240U, body.data(), body.size());
    }
    return group.packet(97, base, kSsrc, step);
}

struct Rig {
    StreamProtector protector;
    std::vector<std::uint16_t> out;
    int wrong = 0;  // packets that came out with other bytes than were sent
    std::uint64_t now = 1000;

    explicit Rig(std::uint32_t wait_ms = 20, bool fec = false, std::uint32_t window = 64, bool follow = false) {
        ProtectionConfig config;
        config.wait_ms = wait_ms;
        config.fec = fec;
        config.window_packets = window;
        RtpConfig rtp;
        rtp.follow_ssrc_change = follow;
        CHECK(protector.configure(config, rtp));
    }
    auto sink() {
        return [this](const std::uint8_t* data, std::size_t size) {
            RtpPacket packet;
            CHECK(RtpReceiver::parse(data, size, packet) == nexuswave::RtpStatus::kOk);
            out.push_back(packet.sequence);
            const Bytes want = payload(packet.sequence);
            if (Bytes(packet.payload, packet.payload + packet.payload_bytes) != want ||
                packet.timestamp != packet.sequence * 240U) {
                ++wrong;
            }
        };
    }
    void send(const Bytes& datagram, std::size_t path = 0) {
        protector.on_datagram(datagram.data(), datagram.size(), path, now, sink());
    }
    void wait(std::uint64_t us) {
        now += us;
        protector.poll(now, sink());
    }
};

std::vector<std::uint16_t> range(std::uint16_t first, int count) {
    std::vector<std::uint16_t> out;
    for (int i = 0; i < count; ++i) {
        out.push_back(static_cast<std::uint16_t>(first + i));
    }
    return out;
}

void test_order_loss_and_duplicates() {
    Rig rig;
    for (int n : {0, 2, 1, 1, 3}) {
        rig.send(media(static_cast<std::uint16_t>(n)));
    }
    CHECK(rig.out == range(0, 4));
    CHECK(rig.protector.counters().reordered == 1 && rig.protector.counters().duplicates == 1);
    rig.send(media(5));
    CHECK(rig.out.size() == 4);  // 4 is awaited
    rig.wait(19999);
    CHECK(rig.out.size() == 4);
    rig.wait(1);
    CHECK(rig.out.back() == 5 && rig.protector.counters().lost == 1);
    rig.send(media(4));
    CHECK(rig.protector.counters().late == 1 && rig.out.size() == 5);
    CHECK(rig.wrong == 0);
}

void test_the_numbering_wraps_around() {
    Rig rig;
    for (int i : {0, 1, 3, 2, 4, 5}) {
        rig.send(media(static_cast<std::uint16_t>(65533 + i)));
    }
    CHECK(rig.out == range(65533, 6));
    CHECK(rig.protector.counters().restarts == 0 && rig.wrong == 0);
}

void test_two_paths() {
    Rig rig;
    for (std::uint16_t n = 0; n < 30; ++n) {
        if (n % 3 != 1) {
            rig.send(media(n), 0);
        }
        if (n % 3 != 2) {
            rig.send(media(n), 1);
        }
        rig.wait(5000);
    }
    CHECK(rig.out == range(0, 30) && rig.protector.counters().lost == 0 && rig.wrong == 0);
    CHECK(rig.protector.counters().path[0].received == 20 && rig.protector.counters().path[1].received == 20);
    CHECK(rig.protector.counters().duplicates == 10);
    CHECK(rig.protector.path_alive(0, rig.now) && rig.protector.path_alive(1, rig.now));
    for (std::uint16_t n = 30; n < 200; ++n) {  // path 1 dies
        rig.send(media(n), 0);
        rig.wait(5000);
    }
    CHECK(rig.protector.path_alive(0, rig.now) && !rig.protector.path_alive(1, rig.now));
    CHECK(rig.out == range(0, 200));
}

void test_parity_rebuilds_one_packet() {
    for (int lost = 0; lost < 5; ++lost) {
        Rig rig(20, true);
        rig.send(media(0));
        for (int n = 1; n <= 5; ++n) {
            if (n - 1 != lost) {
                rig.send(media(static_cast<std::uint16_t>(n)));
            }
        }
        rig.send(parity(1, 1, 5));
        rig.send(media(6));  // the last of the group is awaited only once a later packet has come
        CHECK(rig.out == range(0, 7) && rig.wrong == 0);
        CHECK(rig.protector.counters().recovered == 1 && rig.protector.counters().lost == 0);
    }
}

void test_parity_cannot_rebuild_two() {
    Rig rig(20, true);
    for (int n : {0, 1, 4, 5}) {
        rig.send(media(static_cast<std::uint16_t>(n)));
    }
    rig.send(parity(1, 1, 4));  // 2 and 3 are both missing
    rig.wait(30000);
    CHECK(rig.protector.counters().recovered == 0 && rig.protector.counters().lost == 2 && rig.wrong == 0);
}

void test_columns_rebuild_a_burst_and_rows_and_columns_together_more() {
    Rig burst(50, true);
    for (int n = 0; n < 16; ++n) {
        if (n < 5 || n > 8) {  // four in a row
            burst.send(media(static_cast<std::uint16_t>(n)));
        }
    }
    for (std::uint8_t column = 0; column < 4; ++column) {
        burst.send(parity(column, 4, 4));
    }
    CHECK(burst.out == range(0, 16) && burst.protector.counters().recovered == 4 && burst.wrong == 0);

    // A block of 3 by 3 with packets 1, 2 and 4 lost: no parity alone rebuilds 1 and 2, together they do.
    Rig block(50, true);
    for (int n = 0; n < 10; ++n) {
        if (n != 1 && n != 2 && n != 4) {
            block.send(media(static_cast<std::uint16_t>(n)));
        }
    }
    block.send(parity(0, 1, 3));
    block.send(parity(3, 1, 3));
    block.send(parity(1, 3, 3));
    block.send(parity(2, 3, 3));
    CHECK(block.out == range(0, 10) && block.protector.counters().recovered == 3 && block.wrong == 0);
}

void test_the_format_of_the_parity_is_fixed() {
    // The same bytes are checked by the sender of NEXUSWAVE-NETWORK.
    FecGroup group;
    const Bytes first{0x01, 0x02, 0x03, 0x04};
    const Bytes second{0x10, 0x20};
    group.add(100, 1000, first.data(), first.size());
    group.add(101, 1240, second.data(), second.size());
    const Bytes want{0x80, 0x61, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x00, 0x64,
                     0x01, 0x02, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x07, 0x30, 0x11, 0x22, 0x03, 0x04};
    CHECK(group.packet(97, 7, kSsrc, 1) == want);
}

void test_bad_datagrams_and_sources() {
    Rig rig(20, true);
    rig.send(media(0));
    rig.send(Bytes{1, 2, 3});
    rig.send(media(1, kSsrc, 98));  // another payload type
    rig.send(media(1, 0xDEAD));     // another source
    rig.send(media(1), 2);          // there is no third path
    Bytes short_parity = parity(0, 1, 2);
    short_parity.resize(20);
    rig.send(short_parity);
    Bytes one = parity(0, 1, 2);
    one[15] = 1;  // a group of one
    rig.send(one);
    Bytes wide = parity(0, 1, 2);
    wide[14] = 200;  // wider than the window
    rig.send(wide);
    CHECK(rig.protector.counters().rejected == 7 && rig.out == range(0, 1));

    // A parity packet whose lengths do not fit its group builds nothing.
    Bytes forged = parity(1, 1, 3);
    forged[16] ^= 0xFF;
    rig.send(media(1));
    rig.send(media(3));
    rig.send(forged);
    CHECK(rig.protector.counters().recovered == 0);

    Rig follow(20, false, 64, true);
    follow.send(media(0));
    follow.send(media(500, 0xDEAD));
    CHECK(follow.out.size() == 2 && follow.protector.counters().restarts == 1);
}

void test_a_jump_restarts_only_when_it_is_confirmed() {
    Rig rig;
    rig.send(media(1000));
    rig.send(media(1001));
    rig.send(media(9000));  // one stray packet changes nothing
    rig.send(media(1002));
    CHECK(rig.out == range(1000, 3) && rig.protector.counters().restarts == 0);
    rig.send(media(20));  // the sender starts again
    rig.send(media(21));
    rig.send(media(22));
    CHECK(rig.protector.counters().restarts == 1);
    CHECK(rig.out.back() == 22 && rig.out.size() == 5 && rig.wrong == 0);
}

void test_the_window_is_never_overrun() {
    Rig rig(1000, false, 16);
    rig.send(media(0));
    for (std::uint16_t n = 2; n < 40; ++n) {  // 1 is lost and the wait is long: the full window gives it up
        rig.send(media(n));
    }
    CHECK(rig.protector.counters().lost == 1 && rig.out.size() == 39 && rig.wrong == 0);
}

void test_refused_settings_and_addresses() {
    const RtpConfig rtp;
    ProtectionConfig config;
    CHECK(StreamProtector::config_is_valid(config, rtp));
    for (int which = 0; which < 6; ++which) {
        ProtectionConfig bad;
        bad.wait_ms = 20;
        if (which == 0) bad.wait_ms = 1001;
        if (which == 1) bad.window_packets = 15;
        if (which == 2) bad.window_packets = 513;
        if (which == 3) bad.path_timeout_ms = 0;
        if (which == 4) { bad.fec = true; bad.wait_ms = 0; }
        if (which == 5) { bad.fec = true; bad.fec_payload_type = 33; }
        CHECK(!StreamProtector::config_is_valid(bad, rtp));
    }
    using nexuswave::ipv4_kind;
    CHECK(ipv4_kind(0) == Ipv4Kind::kUnspecified && ipv4_kind(0xFFFFFFFF) == Ipv4Kind::kBroadcast);
    CHECK(ipv4_kind(0x7F000001) == Ipv4Kind::kLoopback && ipv4_kind(0x0A000001) == Ipv4Kind::kPrivate);
    CHECK(ipv4_kind(0xAC100001) == Ipv4Kind::kPrivate && ipv4_kind(0xAC1F0001) == Ipv4Kind::kPrivate);
    CHECK(ipv4_kind(0xAC200001) == Ipv4Kind::kOther && ipv4_kind(0xAC0F0001) == Ipv4Kind::kOther);
    CHECK(ipv4_kind(0xC0A80101) == Ipv4Kind::kPrivate && ipv4_kind(0xA9FE0001) == Ipv4Kind::kLinkLocal);
    CHECK(ipv4_kind(0xEF000001) == Ipv4Kind::kMulticast && ipv4_kind(0x08080808) == Ipv4Kind::kOther);
    CHECK(!nexuswave::ipv4_is_local_host(0) && !nexuswave::ipv4_is_local_host(0x64400001));
}

}  // namespace

int main() {
    test_order_loss_and_duplicates();
    test_the_numbering_wraps_around();
    test_two_paths();
    test_parity_rebuilds_one_packet();
    test_parity_cannot_rebuild_two();
    test_columns_rebuild_a_burst_and_rows_and_columns_together_more();
    test_the_format_of_the_parity_is_fixed();
    test_bad_datagrams_and_sources();
    test_a_jump_restarts_only_when_it_is_confirmed();
    test_the_window_is_never_overrun();
    test_refused_settings_and_addresses();
    std::printf(failures == 0 ? "OK\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
