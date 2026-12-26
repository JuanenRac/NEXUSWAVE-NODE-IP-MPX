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
    std::vector<std::string> alarms;
    bool publish(const std::string& topic, const std::string& payload, int, bool) override {
        if (payload.find("node.alarm.event") != std::string::npos) alarms.push_back(payload);
        if (topic.find("/audio/") != std::string::npos || topic.find("/chain") != std::string::npos) sent.push_back({topic, payload});
        return true;
    }
};

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string reading(IpMpxLinkApp& app, const std::string& name) {
    PanelView view;
    if (app.panel_view(view)) {
        for (const PanelReading& one : view.readings) {
            if (one.name == name) return one.value;
        }
    }
    return "?";
}

// The panel and the serial port of a chain that plays, then stops.
void panel_and_alarms() {
    const AudioChainConfig config;
    AudioChain chain;
    CHECK(chain.configure(config));
    IpMpxLinkApp app;
    Recorder client;
    NodeLink link("ip-mpx-1", client, app);
    PanelView view;
    CHECK(!app.panel_view(view));
    std::string answer;
    CHECK(app.command("audio", answer) && has(answer, "no audio status yet"));
    CHECK(!app.command("status", answer) && !app.command("audiox", answer));

    std::vector<float> block(1920);
    for (std::uint32_t n = 0; n < 100; ++n) {
        const auto packet = tone_packet(n);
        chain.on_datagram(packet.data(), packet.size());
        chain.render(block.data(), block.size());
        app.observe(block.data(), block.size());
    }
    app.report(chain, config);
    CHECK(app.panel_view(view) && !view.simulated);
    CHECK(reading(app, "audio_stream") == "yes" && reading(app, "rtp_received") == "100" && reading(app, "rtp_lost") == "0");
    CHECK(has(reading(app, "level_dbfs"), "-") && reading(app, "buffer_fill_percent") != "?");
    CHECK(reading(app, "path_a") == "?" && reading(app, "pi") == "?");
    CHECK(app.command("audio", answer) && has(answer, "rtp_received=100\n") && !has(answer, "SIMULATED"));
    link.tick(1000, 1000);
    CHECK(client.alarms.empty());

    for (int n = 0; n < 200; ++n) chain.render(block.data(), block.size());  // nothing more arrives
    app.report(chain, config);
    CHECK(reading(app, "audio_stream") == "no" && reading(app, "buffer_fill_percent") == "?");
    link.tick(2000, 2000);
    CHECK(client.alarms.size() == 1 && has(client.alarms[0], "audio_stream_lost") && has(client.alarms[0], "\"active\":true") &&
          !has(client.alarms[0], "Simulated"));
    client.alarms.clear();
    link.tick(3000, 3000);
    CHECK(client.alarms.empty());  // said once
    for (std::uint32_t n = 100; n < 200; ++n) {
        const auto packet = tone_packet(n);
        chain.on_datagram(packet.data(), packet.size());
        chain.render(block.data(), block.size());
    }
    app.report(chain, config);
    link.tick(4000, 4000);
    CHECK(client.alarms.size() == 1 && has(client.alarms[0], "\"active\":false"));
}

// The made-up states: marked, never kept, and the alarms they raise say so.
void simulation() {
    IpMpxLinkApp app;
    Recorder client;
    NodeLink link("ip-mpx-1", client, app);
    CHECK(link.set_readings_period(1000));
    CHECK(app.sim_mode() == "off" && app.sim_modes().size() == 4 && !app.set_sim("other"));
    const std::size_t healthy = app.health_messages().size();
    std::string answer;
    CHECK(app.command("sim normal", answer) && has(answer, "SIMULATED") && app.sim_mode() == "normal");
    CHECK(app.health_messages().size() == healthy + 1);
    PanelView view;
    CHECK(app.panel_view(view) && view.simulated && reading(app, "path_a") == "up" && reading(app, "path_b") == "up");
    link.tick(1000, 1000);
    CHECK(client.sent.size() == 1 && has(client.sent[0].payload, "simulated") && has(client.sent[0].topic, "/audio/mpx/status"));
    CHECK(client.alarms.empty());
    CHECK(app.set_sim("path_down") && reading(app, "path_b") == "down" && reading(app, "audio_stream") == "yes");
    link.tick(2000, 2000);
    CHECK(client.alarms.size() == 1 && has(client.alarms[0], "audio_path_b_down") && has(client.alarms[0], "Simulated: "));
    client.alarms.clear();
    CHECK(app.command("sim silence", answer) && reading(app, "audio_stream") == "no");
    link.tick(3000, 3000);
    CHECK(client.alarms.size() == 2);  // the stream and path A; path B was already down
    client.alarms.clear();
    CHECK(app.command("sim off", answer) && answer == "simulation off");
    link.tick(4000, 4000);
    CHECK(client.alarms.size() == 3 && !app.panel_view(view) && app.health_messages().size() == healthy);
    CHECK(app.command("sim", answer) && has(answer, "sim off | normal"));
}

}  // namespace

int main(int argc, char** argv) {
    panel_and_alarms();
    simulation();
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
