// NEXUSWAVE-NODE-IP-MPX - the reading of SDP descriptions: examples written by hand after RFC 8866, RFC 3190, RFC 7273 and the
// form of an AES67 stream, and texts that must be refused.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <string>

#include "../core/rtp_jitter.hpp"
#include "../core/sdp.hpp"

using nexuswave::parse_sdp;
using nexuswave::SdpStream;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

const char* const kAes67 =
    "v=0\r\n"
    "o=- 1311738121 1311738121 IN IP4 192.168.1.20\r\n"
    "s=Studio one\r\n"
    "c=IN IP4 239.69.11.44/32\r\n"
    "t=0 0\r\n"
    "a=clock-domain:PTPv2 0\r\n"
    "m=audio 5004 RTP/AVP 98\r\n"
    "i=left and right\r\n"
    "a=rtpmap:98 L24/48000/8\r\n"
    "a=ptime:1\r\n"
    "a=ts-refclk:ptp=IEEE1588-2008:00-11-22-FF-FE-33-44-55:0\r\n"
    "a=mediaclk:direct=0\r\n"
    "a=sendonly\r\n";

void test_an_aes67_description() {
    SdpStream stream;
    CHECK(parse_sdp(kAes67, stream));
    CHECK(stream.name == "Studio one" && stream.connection == "239.69.11.44" && stream.port == 5004);
    CHECK(stream.payload_type == 98 && stream.bits == 24 && stream.sample_rate == 48000 && stream.channels == 8);
    CHECK(stream.ptime_us == 1000 && stream.mediaclk == "direct=0");
    CHECK(stream.ts_refclk == "ptp=IEEE1588-2008:00-11-22-FF-FE-33-44-55:0");
}

void test_other_forms() {
    SdpStream stream;
    // Line feeds only, one channel by default, the address in the media section, a short packet time and a video section
    // before the audio one.
    CHECK(parse_sdp("v=0\ns=x\nc=IN IP4 10.0.0.1\nm=video 5000 RTP/AVP 96\na=rtpmap:96 raw/90000\n"
                    "m=audio 6000 RTP/AVP 97 96\nc=IN IP4 239.1.2.3/16\na=rtpmap:97 opus/48000/2\na=rtpmap:96 L16/44100\n"
                    "a=ptime:0.125\nm=audio 7000 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",
                    stream));
    CHECK(stream.connection == "239.1.2.3" && stream.port == 6000 && stream.payload_type == 96 && stream.bits == 16);
    CHECK(stream.sample_rate == 44100 && stream.channels == 1 && stream.ptime_us == 125);
}

void test_what_is_refused() {
    const std::string head = "v=0\nc=IN IP4 239.1.2.3\nm=audio 5004 RTP/AVP 96\n";
    const std::string bad[] = {
        "",
        "v=1\n" + head,
        head,  // no format at all
        "v=0\nm=audio 5004 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",  // no address
        head + "a=rtpmap:97 L24/48000/2\n",                          // a type the m= line does not offer
        head + "a=rtpmap:96 L24/48000/9\n",
        head + "a=rtpmap:96 L24/48000/0\n",
        head + "a=rtpmap:96 L24/999999999999\n",
        head + "a=rtpmap:96 L24/48000/2x\n",
        head + "a=rtpmap:96 L24/48000/2\na=ptime:0\n",
        head + "a=rtpmap:96 L24/48000/2\na=ptime:5000\n",
        head + "a=rtpmap:96 L24/48000/2\nnot a line\n",
        "v=0\nc=IN IP6 ::1\nm=audio 5004 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",
        "v=0\nc=IN IP4 host.example\nm=audio 5004 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",
        "v=0\nc=IN IP4 239.1.2.3\nm=audio 70000 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",
        "v=0\nc=IN IP4 239.1.2.3\nm=audio 0 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n",
        "v=0\nc=IN IP4 239.1.2.3\nm=audio 5004 RTP/SAVP 96\na=rtpmap:96 L24/48000/2\n",
        "v=0\ns=" + std::string(600, 'x') + "\n",
        std::string(kAes67) + std::string(9000, '\n'),
        std::string("v=0\n\0c=x\n", 9),
    };
    for (const std::string& text : bad) {
        SdpStream stream;
        stream.port = 1234;
        CHECK(!parse_sdp(text, stream));
        CHECK(stream.port == 1234);
    }
    // Every cut of a good description is read or refused without harm.
    const std::string whole = kAes67;
    for (std::size_t size = 0; size < whole.size(); ++size) {
        SdpStream stream;
        parse_sdp(whole.substr(0, size), stream);
    }
}

void test_the_jitter_of_the_arrivals() {
    nexuswave::RtpJitter jitter;
    // Packets of 1 ms that arrive exactly on time: no jitter, also across the wrap of the timestamp.
    for (std::uint32_t i = 0; i < 200; ++i) {
        jitter.on_packet(0xFFFFF000U + i * 48, 1, 5000000 + i * 1000, 48000);
    }
    CHECK(jitter.microseconds() < 1.0);
    // Every other packet 2 ms late: each step is 2 ms, which the filter converges to.
    jitter.reset();
    for (std::uint32_t i = 0; i < 500; ++i) {
        jitter.on_packet(i * 48, 1, 5000000 + i * 1000 + (i % 2) * 2000, 48000);
    }
    CHECK(jitter.microseconds() > 1900.0 && jitter.microseconds() < 2100.0);
}

}  // namespace

int main() {
    test_an_aes67_description();
    test_other_forms();
    test_what_is_refused();
    test_the_jitter_of_the_arrivals();
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
