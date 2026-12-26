// NEXUSWAVE-NODE-IP-MPX - what this node adds to the common MQTT link: the order "rds.apply" and the readings of its audio
// chain.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// observe() and report() are for the thread that runs the chain; readings(), chain_status() and alarms() for the one of the
// link; the panel and the serial port ask from their own.
// Only what the chain has counted and computed goes out, and only after report(); the period and the switch are the ones
// of the common link (`mqtt readings`, off by default). The level is the one of the composite, which is computed and
// thrown away: nothing here has an output.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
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

    std::vector<std::string> health_messages() override {
        std::vector<std::string> out = NodeWithout::health_messages();
        const std::lock_guard<std::mutex> lock(mutex_);
        if (sim_ != Sim::kOff) out.push_back("simulated_readings");
        return out;
    }

    // A made-up audio state, to try the panel, the server and the alarms with no network audio. Off at every start; the
    // chain and the settings of the node are not touched.
    std::vector<std::string> sim_modes() override { return {"off", "normal", "path_down", "silence"}; }

    std::string sim_mode() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return sim_ == Sim::kOff ? "off" : sim_ == Sim::kNormal ? "normal" : sim_ == Sim::kPathDown ? "path_down" : "silence";
    }

    bool set_sim(const std::string& mode) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (mode == "off") sim_ = Sim::kOff;
        else if (mode == "normal") sim_ = Sim::kNormal;
        else if (mode == "path_down") sim_ = Sim::kPathDown;
        else if (mode == "silence") sim_ = Sim::kSilence;
        else return false;
        return true;
    }

    // What the chain has counted and computed since it began to report; nothing before that. The level is the one of the
    // composite, which has no output.
    bool panel_view(PanelView& out) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        State state;
        if (!current(state)) return false;
        out.simulated = sim_ != Sim::kOff;
        const auto yes_no = [](bool on) { return std::string(on ? "yes" : "no"); };
        out.readings = {{"audio_stream", yes_no(state.playing), state.playing ? "ok" : state.heard ? "alarm" : "unknown"},
                        {"level_dbfs", number(state.status.level_dbfs), ""},
                        {"clock_drift_ppm", number(state.status.clock_drift_ppm), ""},
                        {"rtp_received", std::to_string(state.status.rtp_received), ""},
                        {"rtp_lost", std::to_string(state.status.rtp_lost), ""}};
        if (state.playing) out.readings.push_back({"buffer_fill_percent", number(100.0 * state.fill), ""});
        if (state.network.synchronised) out.readings.push_back({"sync_error_us", number(state.network.sync_error_us), ""});
        if (state.network.two_paths) {
            static const char* const kNames[kPaths] = {"path_a", "path_b"};
            for (std::size_t p = 0; p < kPaths; ++p) {
                out.readings.push_back({kNames[p], state.network.up[p] ? "up" : "down", state.network.up[p] ? "ok" : "alarm"});
            }
            out.readings.push_back({"path_differential_ms", number(state.network.lag_ms), ""});
        }
        if (state.status.rds_pi != "0000") {
            out.readings.push_back({"pi", state.status.rds_pi, ""});
            out.readings.push_back({"ps", state.status.rds_ps, ""});
        }
        return true;
    }

    // The stream that was being played has stopped, or one of two paths has. Each is cleared when it comes back.
    std::vector<NodeAlarm> alarms() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        State state;
        const bool known = current(state);
        const std::string mark = sim_ != Sim::kOff ? "Simulated: " : "";
        const auto alarm = [&mark](const char* code, const char* message, bool active) {
            NodeAlarm out;
            out.code = code;
            out.severity = "warning";
            out.message = mark + message;
            out.active = active;
            return out;
        };
        const bool two = known && state.network.two_paths;
        return {alarm("audio_stream_lost", "the network audio stopped arriving", known && state.heard && !state.playing),
                alarm("audio_path_a_down", "no packets on network path A", two && !state.network.up[0]),
                alarm("audio_path_b_down", "no packets on network path B", two && !state.network.up[1])};
    }

    // "audio" and "sim off|normal|path_down|silence" on the serial port.
    bool command(const std::string& line, std::string& answer) {
        if (line == "audio") {
            PanelView view;
            if (!panel_view(view)) {
                answer = "no audio status yet: the chain reports once its port is open (audio_listen)";
                return true;
            }
            answer = view.simulated ? "SIMULATED\n" : "";
            for (const PanelReading& reading : view.readings) answer += reading.name + "=" + reading.value + "\n";
            return true;
        }
        if (line != "sim" && line.rfind("sim ", 0) != 0) return false;
        const std::string word = line.size() > 4 ? line.substr(4) : std::string();
        if (set_sim(word)) {
            answer = word == "off" ? "simulation off" : "SIMULATED audio state: nothing is measured";
        } else {
            answer = "sim off | normal | path_down | silence (a made-up audio state, not kept after a restart)";
        }
        return true;
    }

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
        heard_ = heard_ || playing;
        reported_ = true;
        fresh_ = true;
    }

    // A state is sent once: a chain that stops reporting stops being published, and the server lets it expire.
    bool readings(NodeReadings& out) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (sim_ != Sim::kOff) {
            // Made-up values, said so in the message; no chain status goes with them, which has no such mark.
            State state;
            current(state);
            taken_ = false;
            out = {"audio.mpx.status",
                   {{"level_dbfs", state.status.level_dbfs}, {"clock_drift_ppm", state.status.clock_drift_ppm}},
                   true};
            return true;
        }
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

    enum class Sim { kOff, kNormal, kPathDown, kSilence };

    struct State {
        ChainStatus status{};
        NetworkState network{};
        double fill = 0.0;
        bool playing = false;
        bool heard = false;  // audio has been played since the start
    };

    // The state to show, with the lock held: the made-up one of a simulation, else the last report. False before it.
    bool current(State& out) const {
        if (sim_ == Sim::kOff) {
            if (!reported_) return false;
            out = {status_, network_, fill_, playing_, heard_};
            return true;
        }
        const bool silent = sim_ == Sim::kSilence;
        out.status.level_dbfs = silent ? kSilenceDbfs : -6.0;
        out.status.clock_drift_ppm = silent ? 0.0 : 1.5;
        out.status.rtp_received = 1000;
        out.status.rtp_lost = 0;
        out.status.rds_pi = "C000";
        out.status.rds_ps = "SIMULATE";
        out.network.synchronised = !silent;
        out.network.sync_error_us = 12.0;
        out.network.two_paths = true;
        out.network.up[0] = !silent;
        out.network.up[1] = sim_ == Sim::kNormal;
        out.network.lag_ms = 0.8;
        out.fill = 0.5;
        out.playing = !silent;
        out.heard = true;
        return true;
    }

    // One decimal, without the locale.
    static std::string number(double value) {
        char text[32];
        std::snprintf(text, sizeof text, "%.1f", value);
        return text;
    }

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
    bool reported_ = false;
    bool heard_ = false;
    Sim sim_ = Sim::kOff;
};

}  // namespace nexuswave
