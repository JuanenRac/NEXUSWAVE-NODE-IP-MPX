// NEXUSWAVE-NODE-IP-MPX - the PTP follower against a made-up grandmaster, RTCP and SAP, a duplicated stream, the settings of
// the node, the link offset and the fades of the buffer. All on synthetic messages and a synthetic clock.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../core/audio_input_config.hpp"
#include "../core/ptp.hpp"
#include "../core/rtcp.hpp"
#include "../core/sap.hpp"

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

using Bytes = std::vector<std::uint8_t>;

// A PTPv2 message of a grandmaster, written field by field.
Bytes ptp_message(int type, std::size_t size, std::uint16_t sequence, std::int64_t time_us, std::uint8_t clock_id = 7) {
    Bytes out(size, 0);
    out[0] = static_cast<std::uint8_t>(type);
    out[1] = 2;
    out[3] = static_cast<std::uint8_t>(size);
    if (type == 0) out[6] = 0x02;  // two steps
    std::memset(out.data() + 20, clock_id, 8);
    out[29] = 1;
    out[30] = static_cast<std::uint8_t>(sequence >> 8);
    out[31] = static_cast<std::uint8_t>(sequence);
    const std::uint64_t seconds = static_cast<std::uint64_t>(time_us / 1000000);
    const std::uint32_t nanos = static_cast<std::uint32_t>(time_us % 1000000 * 1000);
    for (int i = 0; i < 6; ++i) out[34 + i] = static_cast<std::uint8_t>(seconds >> (40 - 8 * i));
    for (int i = 0; i < 4; ++i) out[40 + i] = static_cast<std::uint8_t>(nanos >> (24 - 8 * i));
    if (type == 0xB) {
        out[47] = 128;
        std::memset(out.data() + 53, clock_id, 8);
    }
    return out;
}

void test_the_ptp_follower() {
    constexpr std::int64_t kOffset = 1700000000000000;  // the grandmaster is ahead by this
    constexpr std::int64_t kPath = 300;                 // one way, both directions
    PtpFollower follower;
    follower.configure(0, {1, 2, 3, 4, 5, 6, 7, 8});
    const auto give = [&](const Bytes& message, std::int64_t at) { follower.on_message(message.data(), message.size(), at); };
    std::int64_t now = 1000000;
    for (std::uint16_t i = 0; i < 12; ++i, now += 1100000) {
        give(ptp_message(0xB, 64, i, 0), now);
        const std::int64_t sent = now + kOffset;
        give(ptp_message(0x0, 44, i, 0), now + kPath);
        give(ptp_message(0x8, 44, i, sent), now + kPath + 10);
        CHECK(follower.request_due(now + 1000));
        std::uint8_t request[kPtpDelayReqBytes];
        follower.make_request(request, now + 1000);
        CHECK(request[0] == 1 && request[1] == 2 && request[3] == 44);
        Bytes response = ptp_message(0x9, 54, static_cast<std::uint16_t>(request[30] << 8 | request[31]),
                                     now + 1000 + kPath + kOffset);
        std::memcpy(response.data() + 44, request + 20, 10);
        give(response, now + 2000);
    }
    PtpState state = follower.state(now);
    CHECK(state.locked && state.offset_us == kOffset && state.delay_us == kPath);
    CHECK(state.grandmaster[0] == 7);
    CHECK(!follower.state(now + 10000000).locked);  // silent: lost
    // Other domains, other versions and cut messages change nothing.
    Bytes other = ptp_message(0x0, 44, 99, 0);
    other[4] = 5;
    give(other, now);
    for (std::size_t size = 0; size < 64; ++size) follower.on_message(ptp_message(0xB, 64, 1, 0).data(), size, now);
    CHECK(follower.state(now).offset_us == kOffset);
}

void test_rtcp_and_sap() {
    Bytes sr(28, 0);
    sr[0] = 0x80;
    sr[1] = 200;
    sr[3] = 6;
    rtcp_put(sr.data() + 4, 0xCAFE0001);
    rtcp_put(sr.data() + 8, 0x11112222);
    rtcp_put(sr.data() + 12, 0x33334444);
    rtcp_put(sr.data() + 20, 500);
    SenderReport report;
    CHECK(parse_sender_report(sr.data(), sr.size(), report));
    CHECK(report.ssrc == 0xCAFE0001 && report.ntp_middle == 0x22223333 && report.packets == 500);
    CHECK(!parse_sender_report(sr.data(), 20, report));
    ReceiverReport out;
    out.source_ssrc = 0xCAFE0001;
    out.lost = 3;
    out.lost_since_last = 1;
    out.expected_since_last = 4;
    out.last_sr = report.ntp_middle;
    std::uint8_t packet[kReceiverReportBytes];
    build_receiver_report(out, packet);
    CHECK(packet[1] == 201 && packet[33] == 202 && rtcp_word(packet + 12) == (64U << 24 | 3U));
    CHECK(rtcp_word(packet + 24) == 0x22223333);

    const std::string sdp = "v=0\ns=x\n";
    Bytes sap{0x20, 0, 0x12, 0x34, 192, 168, 1, 2};
    for (const char c : std::string("application/sdp\0", 16) + sdp) sap.push_back(static_cast<std::uint8_t>(c));
    std::string found;
    CHECK(parse_sap(sap.data(), sap.size(), found) && found == sdp);
    sap[0] = 0x24;  // a deletion
    CHECK(!parse_sap(sap.data(), sap.size(), found));
    sap[0] = 0x21;  // compressed
    CHECK(!parse_sap(sap.data(), sap.size(), found));
}

const char* const kDup =
    "v=0\ns=Dup\nt=0 0\na=group:DUP one two\n"
    "m=audio 5004 RTP/AVP 96\nc=IN IP4 239.1.1.1\na=rtpmap:96 L24/48000/2\na=mid:one\n"
    "m=audio 5004 RTP/AVP 96\nc=IN IP4 239.1.1.2\na=rtpmap:96 L24/48000/2\na=mid:two\n";

void test_a_duplicated_stream_and_the_settings_of_the_node() {
    SdpStream stream;
    CHECK(parse_sdp(kDup, stream));
    CHECK(stream.duplicated && stream.connection == "239.1.1.1" && stream.second_connection == "239.1.1.2" &&
          stream.second_port == 5004);
    UdpInputConfig udp;
    UdpInputConfig second;
    AudioChainConfig chain;
    NetworkOptions network;
    CHECK(apply_node_settings({}, udp, second, chain, network));
    CHECK(!udp.multicast && !network.ptp && !network.rtcp && !network.sap && !second.listen && chain.measure_jitter);
    CHECK(apply_node_settings({{"audio_multicast", "1"}, {"audio_group", "239.1.1.1"}, {"audio_redundancy", "1"},
                               {"audio_group_b", "239.1.1.2"}, {"audio_rtcp", "1"}, {"audio_ptp", "1"},
                               {"audio_link_offset_ms", "20"}, {"audio_sap", "1"}, {"audio_sap_session", "Dup"},
                               {"audio_jitter_stats", "0"}},
                              udp, second, chain, network));
    CHECK(udp.multicast && second.listen && network.ptp && network.rtcp && network.sap && network.sap_session == "Dup");
    CHECK(chain.link_offset_ms == 20 && chain.protection.wait_ms == 20 && !chain.measure_jitter);
    CHECK(apply_sdp(stream, udp, chain, &second));
    CHECK(second.group == "239.1.1.2" && second.port == 5004);
    // Every switch can be turned off again, and a wrong value changes nothing.
    // The alignment with the common clock: switched off and on from the node, else as the image says.
    CHECK(apply_node_settings({{"audio_link_align", "0"}}, udp, second, chain, network) && !chain.link_align);
    CHECK(apply_node_settings({{"audio_link_align", ""}}, udp, second, chain, network) && !chain.link_align);
    CHECK(apply_node_settings({{"audio_link_align", "1"}}, udp, second, chain, network) && chain.link_align);
    CHECK(!apply_node_settings({{"audio_group", "8.8.8.8"}}, udp, second, chain, network));
    CHECK(!apply_node_settings({{"audio_link_offset_ms", "20"}, {"audio_ptp", "0"}}, udp, second, chain, network));
    CHECK(udp.group == "239.1.1.1" && network.ptp);
    CHECK(apply_node_settings({{"audio_sap_session", "a\nudp_listen = on"}}, udp, second, chain, network));
    CHECK(!udp.listen && network.sap_session == "Dup");
}

Bytes tone(std::uint32_t number, std::uint32_t timestamp, std::size_t frames) {
    Bytes out{0x80, 96, static_cast<std::uint8_t>(number >> 8), static_cast<std::uint8_t>(number)};
    for (const std::uint32_t word : {timestamp, 7U}) {
        for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>(word >> shift));
    }
    for (std::size_t i = 0; i < frames * 2; ++i) out.insert(out.end(), {0x20, 0x00, 0x00});  // a steady quarter
    return out;
}

// Packets of 1 ms on a clock that is the PTP clock of the sender, 3 ms on the way: the buffer must hold what is left of a
// link offset of 40 ms.
void test_the_link_offset() {
    AudioChain chain;
    AudioChainConfig config;
    config.link_offset_ms = 40;
    CHECK(chain.configure(config));
    constexpr std::int64_t kOffset = 1700000000000000;
    chain.set_clock(true, kOffset);
    std::vector<float> composite(1920);
    for (std::uint32_t n = 0; n < 4000; ++n) {
        const std::int64_t arrival = 1000000 + n * 1000 + 3000;
        const std::uint64_t ptp = static_cast<std::uint64_t>(1000000 + n * 1000 + kOffset);
        const auto stamp = static_cast<std::uint32_t>(ptp / 1000000 * 48000 + ptp % 1000000 * 48000 / 1000000);
        const Bytes packet = tone(n, stamp, 48);
        chain.on_datagram(packet.data(), packet.size(), 0, static_cast<std::uint64_t>(arrival));
        if (n % 10 == 9) chain.render(composite.data(), composite.size());
    }
    CHECK(std::abs(chain.link_transit_us() - 3000.0) < 50.0);
    CHECK(chain.buffer().target() > 1750 && chain.buffer().target() < 1800);  // 37 ms at 48 kHz
    CHECK(chain.beyond_link_offset() == 0 && chain.buffer().counters().underruns == 0);
    AudioChainConfig bad = config;
    bad.link_offset_ms = 500;
    CHECK(!chain.configure(bad));
}

// Where the audio starts and where it runs out there is no step.
void test_the_fades_of_the_buffer() {
    StreamBuffer buffer;
    CHECK(buffer.configure(StreamBufferConfig{}));
    std::vector<Frame> in(4800, Frame{0.5F, 0.5F});
    buffer.push(in.data(), in.size());
    std::vector<Frame> out(9600);
    buffer.pop(out.data(), out.size());
    float step = 0.0F;
    float last = 0.0F;
    float top = 0.0F;
    for (const Frame& frame : out) {
        step = std::fabs(frame.left - last) > step ? std::fabs(frame.left - last) : step;
        top = frame.left > top ? frame.left : top;
        last = frame.left;
    }
    CHECK(top > 0.49F && step < 0.02F && buffer.counters().underruns == 1);
}

}  // namespace

int main() {
    test_the_ptp_follower();
    test_rtcp_and_sap();
    test_a_duplicated_stream_and_the_settings_of_the_node();
    test_the_link_offset();
    test_the_fades_of_the_buffer();
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
