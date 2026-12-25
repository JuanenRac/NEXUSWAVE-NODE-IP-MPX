// NEXUSWAVE-NODE-IP-MPX - what this node adds to the common MQTT link: the order "rds.apply" and the readings of its audio
// chain.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// observe() and report() are for the thread that runs the chain; readings() and chain_status() for the one of the link.
// Only what the chain has counted and computed goes out, and only after report(); the period and the switch are the ones
// of the common link (`mqtt readings`, off by default). The level is the one of the composite, which is computed and
// thrown away: nothing here has an output.

#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "audio_chain.hpp"
#include "base/node_link.hpp"
#include "chain_status.hpp"
#include "rds_inbox.hpp"

namespace nexuswave {

class IpMpxLinkApp : public NodeWithout {
public:
    // keeper keeps the RDS settings of the last order. missing is what the health report says is not there. A program
    // that must not be restarted by an order gives may_restart = false.
    explicit IpMpxLinkApp(dsp::RdsStore* keeper = nullptr, const char* missing = "audio_output_not_there",
                          bool may_restart = true)
        : NodeWithout(missing), rds_(keeper), may_restart_(may_restart) {}

    std::vector<std::string> capabilities() override { return {"rds.apply"}; }

    bool may_restart() override { return may_restart_; }

    bool handle(const NodeOrder& order, std::vector<NodeAnswer>& answers) override {
        if (order.name != "rds.apply") return false;
        const std::string* settings = order.arguments != nullptr ? order.arguments->string_of("settings") : nullptr;
        // The link has already judged the time limit.
        for (const dsp::RdsAnswer& answer : rds_.handle(settings != nullptr ? *settings : "", order.expires_ms)) {
            answers.push_back({answer.result, answer.reason});
        }
        return true;
    }

    // At start: the settings kept by the last order are used again.
    bool restore_rds() { return rds_.restore(); }

    // For the thread of the chain: true once for each new set of RDS settings.
    bool take_rds(dsp::RdsConfig& out) { return rds_.take(out); }

    void observe(const float* composite, std::size_t count) { meter_.observe(composite, count); }

    // The state of the chain at this moment, about once a second. Without RDS settings the status says 0000 and an empty
    // name.
    void report(AudioChain& chain, const AudioChainConfig& config) {
        const RtpCounters rtp = chain.stream_counters();
        std::uint16_t programme_id = 0;
        std::string programme_name;
        if (chain.generator().rds().configured()) {
            programme_id = chain.generator().rds().config().pi;
            // The contract takes up to eight printable ASCII characters: any other one is shown as '?'.
            for (const char c : chain.generator().rds().config().ps) {
                const auto code = static_cast<unsigned char>(c);
                if ((code & 0xC0) == 0x80 || programme_name.size() == 8) continue;
                programme_name += code >= 0x20 && code <= 0x7E ? c : '?';
            }
        }
        ChainStatus status = meter_.snapshot("", chain.generator().counters(), chain.generator().config().limiter, rtp,
                                             chain.buffer().correction_ppm(), programme_id, programme_name, 0);
        const double capacity = static_cast<double>(config.buffer.capacity_ms) * config.buffer.sample_rate / 1000.0;
        const bool playing = chain.buffer().playing() && capacity > 0.0;
        const double fill = playing ? chain.buffer().fill() / capacity : 0.0;
        // What shows that the node plays in step with the others and that both networks still arrive.
        NetworkState network;
        network.synchronised = chain.synchronised();
        network.sync_error_us = chain.sync_error_us();
        if (chain.protector().enabled()) {
            const ProtectionCounters& merged = chain.protector().counters();
            network.two_paths = merged.path[1].received > 0;
            for (std::size_t p = 0; p < kPaths; ++p) {
                network.up[p] = chain.path_up(p);
                network.missed[p] = merged.path[p].missed;
            }
            const std::uint32_t lag = merged.path[0].lag_us > merged.path[1].lag_us ? merged.path[0].lag_us : merged.path[1].lag_us;
            network.lag_ms = lag / 1000.0;
        }
        const std::lock_guard<std::mutex> lock(mutex_);
        network_ = network;
        status_ = status;
        fill_ = fill;
        playing_ = playing;
        fresh_ = true;
    }

    // A state is sent once: a chain that stops reporting stops being published, and the server lets it expire.
    bool readings(NodeReadings& out) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        taken_ = fresh_;
        if (!fresh_) return false;
        fresh_ = false;
        sent_ = status_;
        out = {"audio.mpx.status", {{"level_dbfs", sent_.level_dbfs}, {"clock_drift_ppm", sent_.clock_drift_ppm}}};
        const std::uint64_t received = since(sent_.rtp_received, received_);
        const std::uint64_t lost = since(sent_.rtp_lost, lost_);
        if (received + lost > 0) {
            out.metrics.push_back({"rtp_loss_percent", 100.0 * static_cast<double>(lost) / static_cast<double>(received + lost)});
        }
        if (playing_) out.metrics.push_back({"buffer_fill", fill_});
        if (network_.synchronised) out.metrics.push_back({"sync_error_us", network_.sync_error_us});
        if (network_.two_paths) {
            out.metrics.push_back({"path_a_up", network_.up[0] ? 1.0 : 0.0});
            out.metrics.push_back({"path_b_up", network_.up[1] ? 1.0 : 0.0});
            out.metrics.push_back({"path_a_missed", static_cast<double>(network_.missed[0])});
            out.metrics.push_back({"path_b_missed", static_cast<double>(network_.missed[1])});
            out.metrics.push_back({"path_differential_ms", network_.lag_ms});
        }
        return true;
    }

    // The status that the last readings() took, dated now.
    std::string chain_status(const std::string& node_id, std::uint64_t now_ms) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::string json;
        if (!taken_) return json;
        ChainStatus status = sent_;
        status.node_id = node_id;
        status.updated_ms = now_ms;
        if (!chain_status_to_json(status, json)) json.clear();
        return json;
    }

private:
    struct NetworkState {
        bool synchronised = false;
        double sync_error_us = 0.0;
        bool two_paths = false;  // a second path has brought packets
        bool up[kPaths] = {};
        std::uint64_t missed[kPaths] = {};
        double lag_ms = 0.0;
    };

    // What a counter grew; a counter that went back started again.
    static std::uint64_t since(std::uint64_t value, std::uint64_t& last) {
        const std::uint64_t grown = value >= last ? value - last : value;
        last = value;
        return grown;
    }

    RdsInbox rds_;
    bool may_restart_;
    ChainMeter meter_;
    std::mutex mutex_;
    ChainStatus status_{};
    ChainStatus sent_{};
    double fill_ = 0.0;
    NetworkState network_{};
    bool playing_ = false;
    bool fresh_ = false;
    bool taken_ = false;
    std::uint64_t received_ = 0;
    std::uint64_t lost_ = 0;
};

}  // namespace nexuswave
