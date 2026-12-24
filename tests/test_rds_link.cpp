// NEXUSWAVE-NODE-IP-MPX - the order rds.apply through the link of the common base into a modulator, and the time it is
// given. A double of the client; simulated: no node, no broker, nothing on air.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <string>
#include <vector>

#include "ip_mpx_link_app.hpp"
#include "utc_feed.hpp"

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

struct Recorder : LinkClient {
    std::vector<std::string> sent;
    bool publish(const std::string&, const std::string& payload, int, bool) override {
        sent.push_back(payload);
        return true;
    }
    bool said(const std::string& part) const {
        for (const std::string& text : sent) {
            if (text.find(part) != std::string::npos) return true;
        }
        return false;
    }
};

struct Memory : dsp::RdsStore {
    std::string kept;
    bool works = true;
    bool load(std::string& out) override {
        out = kept;
        return !kept.empty();
    }
    bool save(const std::string& text) override {
        if (works) kept = text;
        return works;
    }
};

constexpr std::uint64_t kNow = 1800000000000ULL;

std::string order(const std::string& id, const std::string& settings, std::uint64_t expires = kNow + 30000) {
    return std::string("{\"schema_version\":\"0.0.1\",\"msg_type\":\"node.command\",\"msg_id\":\"") + id +
           "\",\"timestamp_ms\":1800000000000,\"source\":\"nexuswave-server\",\"destination\":\"ip-mpx-1\",\"payload\":{" +
           "\"request_id\":\"" + id + "\",\"name\":\"rds.apply\",\"expires_ms\":" + std::to_string(expires) +
           ",\"arguments\":{\"settings\":" + json_string(settings) + "}}}";
}

const char* kSettings = "nexuswave-rds=1\npi=C201\nps=EDITADA\nradiotext=Texto editado en Studio\nclock=1\n";

}  // namespace

int main() {
    Memory store;
    IpMpxLinkApp app(&store);
    Recorder client;
    NodeLink link("ip-mpx-1", client, app);
    const std::string topic = "nexuswave/ip-mpx-1/node/command";
    dsp::RdsConfig config;
    CHECK(!app.restore_rds() && !app.take_rds(config));

    link.on_connected(1000, kNow);
    CHECK(client.said("\"capabilities\":[\"identify\",\"restart\",\"rds.apply\"]"));

    CHECK(link.on_message(topic, order("a1", kSettings), false, 2000, kNow) == OrderOutcome::kHandled);
    CHECK(client.said("\"result\":\"done\""));
    CHECK(app.take_rds(config) && config.pi == 0xC201 && config.ps == "EDITADA" && config.clock);
    CHECK(config.radio_text == "Texto editado en Studio" && !app.take_rds(config));
    CHECK(store.kept == kSettings);

    // Refused, expired or not kept: nothing to take.
    client.sent.clear();
    CHECK(link.on_message(topic, order("a2", "nexuswave-rds=1\npi=0000\n"), false, 3000, kNow) == OrderOutcome::kRefused);
    CHECK(client.said("pi_invalid") && !app.take_rds(config));
    CHECK(link.on_message(topic, order("a3", kSettings, kNow - 1), false, 4000, kNow) == OrderOutcome::kRefused);
    store.works = false;
    link.on_message(topic, order("a4", kSettings), false, 5000, kNow);
    CHECK(client.said("not_saved") && !app.take_rds(config));

    // A new start takes what was kept.
    IpMpxLinkApp again(&store);
    CHECK(again.restore_rds() && again.take_rds(config) && config.ps == "EDITADA");

    // The time: only from a synchronised clock, and from the first change of second.
    dsp::MpxGenerator generator;
    CHECK(generator.rds().set_config(config).empty());
    UtcFeed feed;
    feed.update(generator, false, 100);
    feed.update(generator, false, 101);
    CHECK(!feed.given());
    feed.update(generator, true, 101);
    feed.update(generator, true, 101);
    CHECK(!feed.given());
    feed.update(generator, true, 102);
    CHECK(feed.given());
    feed.update(generator, false, 103);
    CHECK(!feed.given());

    if (failures == 0) std::printf("test_rds_link: all passed (simulated)\n");
    return failures == 0 ? 0 : 1;
}
