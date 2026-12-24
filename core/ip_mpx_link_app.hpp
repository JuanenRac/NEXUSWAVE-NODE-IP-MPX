// NEXUSWAVE-NODE-IP-MPX - what this node adds to the common MQTT link: the readings of its audio chain.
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

#include "audio_chain.hpp"
#include "base/node_link.hpp"
#include "chain_status.hpp"

namespace nexuswave {

class IpMpxLinkApp : public NodeWithout {
public:
    IpMpxLinkApp() : NodeWithout("audio_output_not_there") {}

    void observe(const float* composite, std::size_t count) { meter_.observe(composite, count); }

    // The state of the chain at this moment, about once a second. No RDS identification is set on the chip yet: the
    // status says 0000 and an empty name.
    void report(AudioChain& chain, const AudioChainConfig& config) {
        const RtpCounters rtp = chain.stream_counters();
        ChainStatus status = meter_.snapshot("", chain.generator().counters(), chain.generator().config().limiter, rtp,
                                             chain.buffer().correction_ppm(), 0, "", 0);
        const double capacity = static_cast<double>(config.buffer.capacity_ms) * config.buffer.sample_rate / 1000.0;
        const bool playing = chain.buffer().playing() && capacity > 0.0;
        const double fill = playing ? chain.buffer().fill() / capacity : 0.0;
        const std::lock_guard<std::mutex> lock(mutex_);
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
    // What a counter grew; a counter that went back started again.
    static std::uint64_t since(std::uint64_t value, std::uint64_t& last) {
        const std::uint64_t grown = value >= last ? value - last : value;
        last = value;
        return grown;
    }

    ChainMeter meter_;
    std::mutex mutex_;
    ChainStatus status_{};
    ChainStatus sent_{};
    double fill_ = 0.0;
    bool playing_ = false;
    bool fresh_ = false;
    bool taken_ = false;
    std::uint64_t received_ = 0;
    std::uint64_t lost_ = 0;
};

}  // namespace nexuswave
