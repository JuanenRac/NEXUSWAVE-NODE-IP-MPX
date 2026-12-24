// NEXUSWAVE-NODE-IP-MPX - the readings of the audio chain over the MQTT link, on a PC with synthetic packets and a double
// of the client. Simulated: no node, no broker.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "ip_mpx_link_app.hpp"
#include "rtp_tone.hpp"

using namespace nexuswave;

namespace {

int failures = 0;
#define CHECK(x)                                             \
    do {                                                     \
        if (!(x)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #x); \
            ++failures;                                      \
        }                                                    \
    } while (false)

struct Sent {
    std::string topic;
    std::string payload;
};

struct Recorder : LinkClient {
    std::vector<Sent> sent;
    bool publish(const std::string& topic, const std::string& payload, int, bool) override {
        if (topic.find("/audio/") != std::string::npos || topic.find("/chain") != std::string::npos) sent.push_back({topic, payload});
        return true;
    }
};

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

}  // namespace

int main(int argc, char** argv) {
    constexpr std::uint64_t kNow = 1800000000000ULL;
    const AudioChainConfig config;
    AudioChain chain;
    CHECK(chain.configure(config));
    IpMpxLinkApp app;
    Recorder client;
    NodeLink link("ip-mpx-1", client, app);
    CHECK(link.set_readings_period(1000));
    link.tick(1000, kNow);
    CHECK(client.sent.empty());  // the chain has not reported: nothing to say

    std::vector<float> block(1920);
    for (std::uint32_t n = 0; n < 100; ++n) {
        const auto packet = tone_packet(n);
        chain.on_datagram(packet.data(), packet.size());
        CHECK(chain.render(block.data(), block.size()));
        app.observe(block.data(), block.size());
    }
    app.report(chain, config);
    link.tick(2000, kNow);
    CHECK(client.sent.size() == 2);
    if (client.sent.size() == 2) {
        CHECK(client.sent[0].topic == "nexuswave/ip-mpx-1/audio/mpx/status");
        for (const char* name : {"\"level_dbfs\":-", "\"clock_drift_ppm\":", "\"rtp_loss_percent\":0", "\"buffer_fill\":0."}) {
            CHECK(has(client.sent[0].payload, name));
        }
        CHECK(!has(client.sent[0].payload, "simulated"));
        CHECK(client.sent[1].topic == "nexuswave/ip-mpx-1/chain");
        CHECK(has(client.sent[1].payload, "\"received\":100,") && has(client.sent[1].payload, "\"pi\":\"0000\""));
        CHECK(has(client.sent[1].payload, "\"updated_ms\":1800000000000"));
        if (argc > 1) std::ofstream(std::string(argv[1]) + "/chain.json", std::ios::binary) << client.sent[1].payload;
    }

    // The same state is not sent again.
    client.sent.clear();
    link.tick(3000, kNow);
    CHECK(client.sent.empty());

    if (failures == 0) std::printf("link app tests passed\n");
    return failures == 0 ? 0 : 1;
}
