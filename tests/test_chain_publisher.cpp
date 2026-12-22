// NEXUSWAVE-NODE-IP-MPX - tests of the publication of the chain status and of its link with the real limiter and the measured level.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// No network: the MQTT client is a double that keeps what it was given. With a folder as the first argument the program also
// writes the payloads it published, one file each, so that tests/test_chain_contract.py can check them against the schema.

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/chain_publisher.hpp"

using namespace nexuswave;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

struct Message {
    std::string topic;
    std::string payload;
    int qos;
    bool retain;
};

class FakeClient : public MqttClient {
public:
    bool accept = true;
    std::vector<Message> sent;
    bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) override {
        if (!accept) {
            return false;
        }
        sent.push_back(Message{topic, payload, qos, retain});
        return true;
    }
};

static void write(const char* folder, const std::string& name, const std::string& text) {
    const std::string path = std::string(folder) + "/" + name + ".json";
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        std::printf("FAIL cannot write %s\n", path.c_str());
        ++failures;
        return;
    }
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
}

static ChainStatus status_of(const std::string& node, std::uint64_t now_ms) {
    RtpCounters rtp;
    rtp.packets = 10;
    return make_chain_status(node, 0.5, rtp, 1.0, true, false, 0xC201, "NEXUS", now_ms);
}

int main(int argc, char** argv) {
    // The configuration file.
    ChainPublishConfig config;
    CHECK(!config.enabled && config.node_id == "ip-mpx-1" && config.period_ms == 1000);
    std::string error;
    CHECK(parse_chain_publish_config("# comment\nchain_publish = on\r\nnode_id = ip-mpx-7  # inline\n\nchain_period_ms=2500\n", config, &error));
    CHECK(config.enabled && config.node_id == "ip-mpx-7" && config.period_ms == 2500);
    CHECK(parse_chain_publish_config("", config));  // everything has its default
    CHECK(!config.enabled && config.node_id == "ip-mpx-1" && config.period_ms == 1000);
    const char* refused[] = {
        "chain_publish = yes", "chain_publish on", "node_id = Bad Node", "node_id = -a", "chain_period_ms = 249",
        "chain_period_ms = 60001", "chain_period_ms = 1e3", "chain_period_ms = -5", "chain_period_ms =", "chain_period_ms = 9999999",
        "unknown = 1", "chain_period_ms = 500\nchain_period_ms = 600", "chain_publish = on\nchain_publish = off",
    };
    ChainPublishConfig kept;
    kept.period_ms = 4321;
    for (const char* text : refused) {
        ChainPublishConfig copy = kept;
        std::string why;
        CHECK(!parse_chain_publish_config(text, copy, &why));
        CHECK(copy.period_ms == 4321 && !why.empty());
    }
    std::string why;
    ChainPublishConfig copy;
    CHECK(!parse_chain_publish_config("chain_publish = on\nnode_id = !", copy, &why) && why.rfind("line 2:", 0) == 0);
    CHECK(parse_chain_publish_config("chain_period_ms = 250", copy) && copy.period_ms == 250);
    CHECK(parse_chain_publish_config("chain_period_ms = 60000", copy) && copy.period_ms == 60000);

    // Topic, QoS and retention are the ones of the contract.
    CHECK(chain_topic("ip-mpx-1") == "nexuswave/ip-mpx-1/chain");
    CHECK(chain_topic("a/b").empty() && chain_topic("").empty() && chain_topic("+").empty());
    CHECK(kChainQos == 1 && kChainRetain);

    // Nothing is published while it is off, and an invalid configuration is refused.
    FakeClient client;
    ChainPublisher publisher;
    CHECK(publisher.configure(ChainPublishConfig{}));
    CHECK(!publisher.due(0));
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 0), 0) == ChainPublishResult::kIdle);
    CHECK(client.sent.empty());
    ChainPublishConfig bad;
    bad.period_ms = 10;
    CHECK(!publisher.configure(bad));
    bad = ChainPublishConfig{};
    bad.node_id = "Upper";
    CHECK(!publisher.configure(bad));

    // On: the first status goes out at once, then one every period.
    ChainPublishConfig on;
    on.enabled = true;
    on.node_id = "ip-mpx-1";
    on.period_ms = 1000;
    CHECK(publisher.configure(on));
    CHECK(publisher.due(5000));
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 5000), 5000) == ChainPublishResult::kPublished);
    CHECK(client.sent.size() == 1);
    CHECK(client.sent[0].topic == "nexuswave/ip-mpx-1/chain" && client.sent[0].qos == 1 && client.sent[0].retain);
    std::string expected;
    CHECK(chain_status_to_json(status_of("ip-mpx-1", 5000), expected) && client.sent[0].payload == expected);
    CHECK(!publisher.due(5999));
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 5999), 5999) == ChainPublishResult::kIdle);
    CHECK(publisher.due(6000));
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 6000), 6000) == ChainPublishResult::kPublished);
    CHECK(client.sent.size() == 2 && publisher.published() == 2);

    // A status of another node, or one the contract would refuse, is not sent; it is not repeated before the next period.
    CHECK(publisher.publish(client, status_of("other-node", 7000), 7000) == ChainPublishResult::kRefused);
    ChainStatus broken = status_of("ip-mpx-1", 8000);
    broken.rds_pi = "zz";
    CHECK(publisher.publish(client, broken, 8000) == ChainPublishResult::kRefused);
    CHECK(client.sent.size() == 2 && publisher.refused() == 2);
    CHECK(!publisher.due(8500));

    // A client that does not take the message: counted, and tried again at the next period.
    client.accept = false;
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 9000), 9000) == ChainPublishResult::kFailed);
    CHECK(publisher.failed() == 1 && client.sent.size() == 2);
    client.accept = true;
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 9500), 9500) == ChainPublishResult::kIdle);
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 10000), 10000) == ChainPublishResult::kPublished);

    // A clock that went back starts again at once.
    CHECK(publisher.due(100));
    CHECK(publisher.publish(client, status_of("ip-mpx-1", 100), 100) == ChainPublishResult::kPublished);

    // The status of the chain follows the real limiter and the level measured on the composite.
    dsp::MpxConfig mpx;
    mpx.limiter.enabled = true;
    mpx.pre_emphasis_us = 50.0F;
    dsp::MpxGenerator generator;
    CHECK(generator.configure(mpx));
    ChainMeter meter;
    RtpCounters rtp;
    rtp.packets = 77;
    rtp.lost = 2;
    std::vector<float> composite(4800);
    const double two_pi = 6.283185307179586;
    // A quiet tone: the limiter is on but does not act, and the level is the measured one.
    for (std::size_t i = 0; i < composite.size(); ++i) {
        const float tone = 0.1F * static_cast<float>(std::sin(two_pi * 1000.0 * static_cast<double>(i) / mpx.sample_rate));
        composite[i] = generator.sample(tone, tone);
    }
    meter.observe(composite.data(), composite.size());
    ChainStatus quiet = meter.snapshot("ip-mpx-1", generator.counters(), mpx.limiter, rtp, 0.5, 0xC201, "NEXUS", 1000);
    CHECK(chain_status_is_valid(quiet));
    CHECK(quiet.limiter_enabled && !quiet.limiter_active);
    CHECK(quiet.level_dbfs > -30.0 && quiet.level_dbfs < -5.0);
    CHECK(quiet.rtp_received == 77 && quiet.rtp_lost == 2 && quiet.rds_pi == "C201");
    // Loud audio at full scale on both channels (15 kHz and 400 Hz in opposite phase): the pre-emphasis lifts the peaks and the
    // real limiter has to act, and the status says so.
    composite.resize(60000);  // as long as the run of the library tests that needs the limiter to act
    for (std::size_t i = 0; i < composite.size(); ++i) {
        const double t = static_cast<double>(i) / mpx.sample_rate;
        composite[i] = generator.sample(static_cast<float>(std::sin(two_pi * 15000.0 * t)), static_cast<float>(-std::sin(two_pi * 400.0 * t)));
    }
    meter.observe(composite.data(), composite.size());
    ChainStatus loud = meter.snapshot("ip-mpx-1", generator.counters(), mpx.limiter, rtp, 0.5, 0xC201, "NEXUS", 2000);
    CHECK(generator.counters().limiter_reduced > 0);
    CHECK(loud.limiter_enabled && loud.limiter_active);
    CHECK(loud.level_dbfs > quiet.level_dbfs && loud.level_dbfs <= 0.0);
    // Nothing happened since the last status: the limiter is no longer active and the level is silence.
    ChainStatus after = meter.snapshot("ip-mpx-1", generator.counters(), mpx.limiter, rtp, 0.5, 0xC201, "NEXUS", 3000);
    CHECK(after.limiter_enabled && !after.limiter_active && after.level_dbfs == kSilenceDbfs);
    // With the limiter off (the default) it is never active, whatever the counters say.
    dsp::LimiterConfig off;
    ChainMeter other;
    ChainStatus never = other.snapshot("ip-mpx-1", generator.counters(), off, rtp, 0.0, 0x0001, "", 4000);
    CHECK(!never.limiter_enabled && !never.limiter_active && chain_status_is_valid(never));
    // Input that is not a number leaves the level alone.
    const float junk[3] = {std::nanf(""), 0.0F, 0.0F};
    other.observe(junk, 3);
    CHECK(other.snapshot("ip-mpx-1", generator.counters(), off, rtp, 0.0, 0x0001, "", 5000).level_dbfs == kSilenceDbfs);

    // What the publisher sends from the meter is what the server contract describes.
    FakeClient last;
    ChainPublisher sender;
    CHECK(sender.configure(on));
    CHECK(sender.publish(last, quiet, 1000) == ChainPublishResult::kPublished);
    CHECK(sender.publish(last, loud, 2000) == ChainPublishResult::kPublished);
    CHECK(last.sent.size() == 2 && last.sent[1].payload.find("\"peak_limiter\":{\"enabled\":true,\"active\":true}") != std::string::npos);
    if (argc > 1) {
        write(argv[1], "published_quiet", last.sent[0].payload);
        write(argv[1], "published_loud", last.sent[1].payload);
    }

    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
