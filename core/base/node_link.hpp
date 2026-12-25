// NEXUSWAVE-FIRMWARE - what a node says over MQTT and how it takes the orders of the server.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Nothing here opens a connection: the platform gives a LinkClient, hands over what arrives and calls tick().
// An order is carried out only when its topic, its envelope, its destination, its time limit and its name pass, and
// only once. No order of this file switches RF on; a node that cannot carry one out refuses it.
// The readings of a node (telemetry and the status of its chain) go out only when a period is set; off by default.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "health.hpp"
#include "identity.hpp"
#include "json.hpp"
#include "node_config.hpp"
#include "topic.hpp"

namespace nexuswave {

constexpr const char* kServerSource = "nexuswave-server";
constexpr const char* kSchemaVersion = "0.0.1";
constexpr std::size_t kMaxOrderBytes = 20 * 1024;
constexpr std::uint64_t kHeartbeatMs = 10000;
constexpr std::uint64_t kHealthMs = 30000;
// The node is asked for its readings about once a second, so a shorter period would not be kept.
constexpr std::uint32_t kReadingsMinMs = 1000;
constexpr std::uint32_t kReadingsMaxMs = 60000;
constexpr std::size_t kMaxMetrics = 32;
constexpr std::size_t kMaxChainBytes = 4096;

// The MQTT client of the platform. True when the message was handed to it.
class LinkClient {
public:
    virtual ~LinkClient() = default;
    virtual bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) = 0;
};

struct NodeOrder {
    std::string request_id;
    std::string name;
    std::uint64_t expires_ms = 0;  // milliseconds since 1970
    const Json* arguments = nullptr;  // an object, or nullptr
};

struct NodeAnswer {
    std::string result;  // "ack", "nack", "done" or "failed"
    std::string reason;  // empty: none
};

// What a node measures, for one telemetry message of the contract.
struct NodeReadings {
    // "audio.mpx.status", "audio.source.status", "audio.processing.status" or "transmitter.status". The last one is not
    // in the contract of the server yet, which leaves it out.
    std::string type;
    std::vector<std::pair<std::string, double>> metrics;
    bool simulated = false;  // true when nothing was measured: the message says so
};

// One reading as the web panel shows it. name: lower case letters, digits and underscores, ending in the unit where it
// has one (_w, _c, _v, _a, _khz, _dbfs, _percent); value: a number as text, or a word; state: empty, "ok", "warn",
// "alarm" or "unknown".
struct PanelReading {
    std::string name;
    std::string value;
    std::string state;
};

struct PanelView {
    std::vector<PanelReading> readings;
    bool simulated = false;  // true when nothing was measured: the panel says so
};

// One function of a node that its web panel switches or sets, used at once. name: lower case letters, digits and
// underscores; kind: "switch" (value "0" or "1"), "choice" (one of choices) or "text".
struct PanelControl {
    std::string name;
    std::string kind;
    std::string value;
    std::vector<std::string> choices;
};

// One alarm of the contract (node.alarm.event). The same code is given again, not active, to clear it.
struct NodeAlarm {
    std::string code;      // lower case letters, digits and underscores
    std::string severity;  // "info", "warning" or "critical"
    std::string message;   // says so when it comes from a simulation
    bool active = false;
};

// What one kind of node adds to the common link.
class NodeApp {
public:
    virtual ~NodeApp() = default;
    // The orders of its own that it takes, for the capabilities report.
    virtual std::vector<std::string> capabilities() { return {}; }
    // What the node cannot do at present, for the health report.
    virtual std::vector<std::string> health_messages() { return {}; }
    // False when the order is not one of the node's own. The order has passed every common check.
    virtual bool handle(const NodeOrder&, std::vector<NodeAnswer>&) { return false; }
    // False while a restart would cut something that must be stopped first.
    virtual bool may_restart() { return true; }
    // What the node has measured; false when it has nothing. A node never fills this with made up values.
    // Called from the thread of tick().
    virtual bool readings(NodeReadings&) { return false; }
    // The status of its audio chain (ChainNode of the contract, dated now_ms), or empty when it has none. The contract
    // has no mark for a simulated status, so a simulated node leaves it empty outside its tests.
    virtual std::string chain_status(const std::string& /*node_id*/, std::uint64_t /*now_ms*/) { return {}; }
    // What the web panel shows; false when there is nothing. Called from the thread of the panel, so a node that changes
    // what it gives here from another thread guards it.
    virtual bool panel_view(PanelView&) { return false; }
    // The functions the web panel switches or sets; empty: none. Only a signed-in panel asks, from its own thread.
    virtual std::vector<PanelControl> panel_controls() { return {}; }
    // Empty when the value was taken and put in use, else why not (lower case letters, digits, underscores, commas).
    virtual std::string set_control(const std::string& /*name*/, const std::string& /*value*/) { return "unknown_control"; }
    // The settings of this start, given once before the panel and the link start.
    virtual void use_settings(const Settings&) {}
    // The simulations the node has, for trying it without hardware; empty: none, else the first is "off". They are never
    // kept after a restart and switch nothing on: what they give is made up and marked as simulated.
    virtual std::vector<std::string> sim_modes() { return {}; }
    virtual std::string sim_mode() { return "off"; }
    virtual bool set_sim(const std::string& /*mode*/) { return false; }
    // Every alarm the node knows about, active or not. Called from the thread of tick() and of on_connected().
    virtual std::vector<NodeAlarm> alarms() { return {}; }
};

// A node whose own function is not there yet: the common orders only, and its health report says what is missing.
class NodeWithout : public NodeApp {
public:
    explicit NodeWithout(const char* missing) : missing_(missing) {}
    std::vector<std::string> health_messages() override { return {missing_}; }

private:
    const char* missing_;
};

// The node ids the server takes: lower case letters, digits and hyphens, up to 63, not starting with a hyphen.
inline bool link_node_id_is_valid(const std::string& id) {
    return !id.empty() && id.size() <= 63 && id.front() != '-' &&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos;
}

inline bool token_is_valid(const std::string& text) {
    return !text.empty() && text.size() <= 64 &&
           text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == std::string::npos;
}

enum class OrderOutcome {
    kIgnored,   // not an order for this node: nothing was done and nothing was said
    kRefused,   // answered with nack
    kHandled,   // answered
    kRepeated,  // seen before: the same answers were sent again, nothing was done again
};

// on_message() belongs to one thread; tick() and on_connected() may run on another.
class NodeLink {
public:
    NodeLink(std::string node_id, LinkClient& client, NodeApp& app) : node_id_(std::move(node_id)), client_(client), app_(app) {}

    std::string command_topic() const { return topic(node_id_, "node.command"); }

    void set_health(Health health) { health_ = health; }

    // 0, the default, publishes no readings. False, and nothing changes, for a period out of range.
    bool set_readings_period(std::uint32_t period_ms) {
        if (period_ms != 0 && (period_ms < kReadingsMinMs || period_ms > kReadingsMaxMs)) return false;
        readings_period_ms_ = period_ms;
        return true;
    }

    // Sent on every connection, so that the server lists the node and knows what it takes.
    void on_connected(std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        std::string list = "\"identify\",\"restart\"";
        for (const std::string& name : app_.capabilities()) list += "," + json_string(name);
        envelope("node.capabilities.report", "{\"node_id\":" + json_string(node_id_) + ",\"capabilities\":[" + list + "]}",
                 uptime_ms, now_ms);
        heartbeat(uptime_ms, now_ms);
        health(uptime_ms, now_ms);
        alarms(true, uptime_ms, now_ms);
    }

    // To be called about once a second while connected.
    void tick(std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        if (uptime_ms - heartbeat_ms_ >= kHeartbeatMs) heartbeat(uptime_ms, now_ms);
        if (uptime_ms - health_ms_ >= kHealthMs) health(uptime_ms, now_ms);
        const std::uint32_t period = readings_period_ms_;
        if (period != 0 && uptime_ms - readings_ms_ >= period) publish_readings(uptime_ms, now_ms);
        alarms(false, uptime_ms, now_ms);
    }

    OrderOutcome on_message(const std::string& where, const std::string& data, bool retained, std::uint64_t uptime_ms,
                            std::optional<std::uint64_t> now_ms) {
        // A retained message is the past, not an order.
        if (retained || where != command_topic() || data.size() > kMaxOrderBytes) return OrderOutcome::kIgnored;
        Json root;
        if (!parse_json(data, root) || root.type != Json::Type::kObject) return OrderOutcome::kIgnored;
        const std::string* version = root.string_of("schema_version");
        const std::string* type = root.string_of("msg_type");
        const std::string* source = root.string_of("source");
        const std::string* destination = root.string_of("destination");
        const Json* payload = root.member("payload");
        if (version == nullptr || *version != kSchemaVersion || type == nullptr || *type != "node.command" || source == nullptr ||
            *source != kServerSource || destination == nullptr || *destination != node_id_ || payload == nullptr ||
            payload->type != Json::Type::kObject) {
            return OrderOutcome::kIgnored;
        }
        const std::string* request = payload->string_of("request_id");
        if (request == nullptr || !token_is_valid(*request)) return OrderOutcome::kIgnored;  // nothing to answer to
        for (const Seen& seen : seen_) {
            if (seen.request_id != *request) continue;
            answer(*request, seen.answers, uptime_ms, now_ms);
            return OrderOutcome::kRepeated;
        }
        std::vector<NodeAnswer> answers;
        const OrderOutcome outcome = decide(*payload, *request, now_ms, answers);
        seen_[next_] = Seen{*request, answers};
        next_ = (next_ + 1) % seen_.size();
        answer(*request, answers, uptime_ms, now_ms);
        return outcome;
    }

    // True once after an accepted restart order; the platform restarts after the answers have left.
    bool take_restart() { return restart_.exchange(false); }

private:
    struct Seen {
        std::string request_id;
        std::vector<NodeAnswer> answers;
    };

    OrderOutcome decide(const Json& payload, const std::string& request, std::optional<std::uint64_t> now_ms,
                        std::vector<NodeAnswer>& answers) {
        const auto refuse = [&answers](const char* reason) {
            answers = {{"nack", reason}};
            return OrderOutcome::kRefused;
        };
        const std::string* name = payload.string_of("name");
        const Json* expires = payload.member("expires_ms");
        const Json* arguments = payload.member("arguments");
        const std::optional<std::uint64_t> limit = expires == nullptr ? std::nullopt : expires->whole();
        if (name == nullptr || !token_is_valid(*name) || !limit.has_value() ||
            (arguments != nullptr && arguments->type != Json::Type::kObject)) {
            return refuse("invalid_order");
        }
        for (const auto& item : payload.members) {
            if (item.first != "request_id" && item.first != "name" && item.first != "expires_ms" && item.first != "arguments") {
                return refuse("invalid_order");
            }
        }
        if (now_ms.has_value() && *now_ms >= *limit) return refuse("expired");
        // Without a clock the age of an order is not known: never enough for one that would switch RF on.
        if (!now_ms.has_value() && *name == "transmitter.start") return refuse("no_clock");
        if (*name == "identify") {
            answers = {{"done", ""}};
            return OrderOutcome::kHandled;
        }
        if (*name == "restart") {
            if (!app_.may_restart()) return refuse("not_now");
            restart_ = true;
            answers = {{"ack", ""}, {"done", ""}};
            return OrderOutcome::kHandled;
        }
        const NodeOrder order{request, *name, *limit, arguments};
        if (!app_.handle(order, answers) || answers.empty()) return refuse("unsupported_order");
        return answers.front().result == "nack" ? OrderOutcome::kRefused : OrderOutcome::kHandled;
    }

    void answer(const std::string& request, const std::vector<NodeAnswer>& answers, std::uint64_t uptime_ms,
                std::optional<std::uint64_t> now_ms) {
        for (const NodeAnswer& item : answers) {
            const std::string reason = item.reason.empty() ? "" : ",\"reason\":" + json_string(item.reason);
            envelope("node.command.result", "{\"request_id\":" + json_string(request) + reason + "}", uptime_ms, now_ms,
                     ",\"correlation_id\":" + json_string(request) + ",\"result\":" + json_string(item.result));
        }
    }

    void heartbeat(std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        heartbeat_ms_ = uptime_ms;
        envelope("state.heartbeat", "{}", uptime_ms, now_ms);
    }

    void health(std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        health_ms_ = uptime_ms;
        std::string messages;
        for (const std::string& text : app_.health_messages()) messages += (messages.empty() ? "" : ",") + json_string(text);
        envelope("node.health.report",
                 "{\"node_id\":" + json_string(node_id_) + ",\"status\":\"" + health_name(health_) +
                     "\",\"uptime_s\":" + std::to_string(uptime_ms / 1000) + ",\"messages\":[" + messages + "]}",
                 uptime_ms, now_ms);
    }

    // A change is sent at once; after a connection every alarm is sent again, so that the server has the present state.
    void alarms(bool all, std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        const std::lock_guard<std::mutex> lock(alarm_mutex_);
        for (const NodeAlarm& alarm : app_.alarms()) {
            if (!metric_name_is_valid(alarm.code) ||
                (alarm.severity != "info" && alarm.severity != "warning" && alarm.severity != "critical")) {
                continue;
            }
            const std::string state = alarm.active ? alarm.severity : std::string();
            const auto known = sent_alarms_.find(alarm.code);
            if (!all && (known == sent_alarms_.end() ? !alarm.active : known->second == state)) continue;
            sent_alarms_[alarm.code] = state;
            envelope("node.alarm.event",
                     "{\"code\":" + json_string(alarm.code) + ",\"severity\":" + json_string(alarm.severity) +
                         ",\"active\":" + (alarm.active ? "true" : "false") + ",\"message\":" + json_string(alarm.message) + "}",
                     uptime_ms, now_ms);
        }
    }

    void publish_readings(std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        readings_ms_ = uptime_ms;
        NodeReadings found;
        if (app_.readings(found)) telemetry(found, uptime_ms, now_ms);
        // The server drops a status by its date: without a clock there is none to give.
        if (!now_ms.has_value()) return;
        const std::string status = app_.chain_status(node_id_, *now_ms);
        const std::string where = topic(node_id_, "chain");
        if (!status.empty() && status.size() <= kMaxChainBytes && !where.empty()) client_.publish(where, status, 1, true);
    }

    // A value that is not a finite number or has a name outside the contract is left out.
    void telemetry(const NodeReadings& found, std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms) {
        if (found.type != "audio.mpx.status" && found.type != "audio.source.status" && found.type != "audio.processing.status" &&
            found.type != "transmitter.status") {
            return;
        }
        std::string metrics;
        std::size_t count = 0;
        for (const auto& [name, value] : found.metrics) {
            if (!metric_name_is_valid(name) || !std::isfinite(value) || count == kMaxMetrics) continue;
            char number[32];
            std::snprintf(number, sizeof number, "%.10g", value);
            metrics += (metrics.empty() ? "" : ",") + json_string(name) + ":" + number;
            ++count;
        }
        if (count == 0) return;
        envelope(found.type,
                 "{\"node_id\":" + json_string(node_id_) + ",\"metrics\":{" + metrics + "}" +
                     (found.simulated ? ",\"simulated\":true}" : "}"),
                 uptime_ms, now_ms, {}, 0);
    }

    static bool metric_name_is_valid(const std::string& name) {
        return !name.empty() && name.size() <= 64 && name.front() >= 'a' && name.front() <= 'z' &&
               name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos;
    }

    // The channel of a message type is the type itself, except that dots are levels of the topic.
    void envelope(const std::string& type, const std::string& payload, std::uint64_t uptime_ms, std::optional<std::uint64_t> now_ms,
                  const std::string& more = {}, int qos = 1) {
        const std::string id = node_id_ + "-" + std::to_string(uptime_ms) + "-" + std::to_string(++sent_);
        const std::string message = std::string("{\"schema_version\":\"") + kSchemaVersion + "\",\"msg_type\":\"" + type +
                                    "\",\"msg_id\":\"" + id + "\",\"timestamp_ms\":" + std::to_string(now_ms.value_or(uptime_ms)) +
                                    ",\"source\":" + json_string(node_id_) + ",\"payload\":" + payload + more + "}";
        const std::string where = topic(node_id_, type);
        if (!where.empty()) client_.publish(where, message, qos, false);
    }

    const std::string node_id_;
    LinkClient& client_;
    NodeApp& app_;
    std::mutex alarm_mutex_;
    std::map<std::string, std::string> sent_alarms_;  // code to the severity last sent; empty: cleared
    std::array<Seen, 32> seen_{};
    std::size_t next_ = 0;
    std::atomic<std::uint64_t> heartbeat_ms_{0};
    std::atomic<std::uint64_t> health_ms_{0};
    std::atomic<std::uint64_t> readings_ms_{0};
    std::atomic<std::uint32_t> readings_period_ms_{0};
    std::atomic<std::uint32_t> sent_{0};
    std::atomic<Health> health_{Health::kOk};
    std::atomic<bool> restart_{false};
};

}  // namespace nexuswave
