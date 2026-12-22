// NEXUSWAVE-NODE-IP-MPX - publication of the audio chain status over MQTT, as a model that needs no network.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The contract (NEXUSWAVE-API, asyncapi): topic nexuswave/<node_id>/chain, QoS 1, retained, one JSON object per message with the
// fields of ChainNode (the text of chain_status_to_json), one message every chain_period_ms. The MQTT client is an interface
// that the caller gives: the firmware will give the real one, the tests give a double. Nothing here opens a socket.

#pragma once

#include <cstdint>
#include <string>

#include "base/topic.hpp"
#include "chain_status.hpp"

namespace nexuswave {

constexpr int kChainQos = 1;
constexpr bool kChainRetain = true;
constexpr std::uint32_t kChainPeriodMinMs = 250;
constexpr std::uint32_t kChainPeriodMaxMs = 60000;
constexpr const char* kChainChannel = "chain";

// The MQTT client that the publisher needs. Returns true when the message was handed to the client.
class MqttClient {
public:
    virtual ~MqttClient() = default;
    virtual bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) = 0;
};

struct ChainPublishConfig {
    bool enabled = false;                 // off by default
    std::string node_id = "ip-mpx-1";
    std::uint32_t period_ms = 1000;
};

inline bool chain_publish_config_is_valid(const ChainPublishConfig& config) {
    return chain_node_id_is_valid(config.node_id) && config.period_ms >= kChainPeriodMinMs && config.period_ms <= kChainPeriodMaxMs;
}

// Topic of the status of a node; empty when the node id is not valid.
inline std::string chain_topic(const std::string& node_id) {
    return chain_node_id_is_valid(node_id) ? topic(node_id, kChainChannel) : std::string();
}

namespace detail {

inline std::string trim(const std::string& text) {
    const char* blanks = " \t\r";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

}  // namespace detail

// Reads the text of config/chain.conf. Returns false, and leaves config untouched, when a line is not "key = value", a key is
// unknown or repeated, or a value is out of range. error, when given, says which line.
inline bool parse_chain_publish_config(const std::string& text, ChainPublishConfig& config, std::string* error = nullptr) {
    ChainPublishConfig result;
    bool seen_publish = false;
    bool seen_node = false;
    bool seen_period = false;
    std::size_t line_number = 0;
    std::size_t start = 0;
    const auto fail = [&](const std::string& why) {
        if (error != nullptr) {
            *error = "line " + std::to_string(line_number) + ": " + why;
        }
        return false;
    };
    while (start <= text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        ++line_number;
        std::string line = text.substr(start, end - start);
        start = end + 1;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) {
            line.erase(hash);
        }
        line = detail::trim(line);
        if (line.empty()) {
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            return fail("not key = value");
        }
        const std::string key = detail::trim(line.substr(0, equals));
        const std::string value = detail::trim(line.substr(equals + 1));
        if (key == "chain_publish") {
            if (seen_publish) {
                return fail("repeated key");
            }
            seen_publish = true;
            if (value != "on" && value != "off") {
                return fail("chain_publish is on or off");
            }
            result.enabled = value == "on";
        } else if (key == "node_id") {
            if (seen_node) {
                return fail("repeated key");
            }
            seen_node = true;
            if (!chain_node_id_is_valid(value)) {
                return fail("node_id is not valid");
            }
            result.node_id = value;
        } else if (key == "chain_period_ms") {
            if (seen_period) {
                return fail("repeated key");
            }
            seen_period = true;
            if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos) {
                return fail("chain_period_ms is a whole number");
            }
            const std::uint32_t period = static_cast<std::uint32_t>(std::stoul(value));
            if (period < kChainPeriodMinMs || period > kChainPeriodMaxMs) {
                return fail("chain_period_ms is out of range");
            }
            result.period_ms = period;
        } else {
            return fail("unknown key");
        }
    }
    config = result;
    return true;
}

enum class ChainPublishResult {
    kIdle,      // disabled, or the period has not passed
    kPublished,
    kRefused,   // the status is not valid as the contract says: nothing was sent
    kFailed,    // the client did not take the message
};

// Publishes the status once every period. The caller asks due() and, when it is true, builds the status and calls publish():
// the status is not built when nothing will be sent. A message that was refused or not taken is not repeated before the next
// period.
class ChainPublisher {
public:
    // False, and nothing changes, when the configuration is not valid.
    bool configure(const ChainPublishConfig& config) {
        if (!chain_publish_config_is_valid(config)) {
            return false;
        }
        config_ = config;
        sent_any_ = false;
        return true;
    }

    const ChainPublishConfig& config() const { return config_; }

    bool due(std::uint64_t now_ms) const {
        if (!config_.enabled) {
            return false;
        }
        // A clock that went back is taken as a new start.
        return !sent_any_ || now_ms < last_ms_ || now_ms - last_ms_ >= config_.period_ms;
    }

    ChainPublishResult publish(MqttClient& client, const ChainStatus& status, std::uint64_t now_ms) {
        if (!due(now_ms)) {
            return ChainPublishResult::kIdle;
        }
        sent_any_ = true;
        last_ms_ = now_ms;
        std::string payload;
        // The topic is the one of the node of the configuration; a status of another node would be read as that other node.
        if (status.node_id != config_.node_id || !chain_status_to_json(status, payload)) {
            ++refused_;
            return ChainPublishResult::kRefused;
        }
        if (!client.publish(chain_topic(config_.node_id), payload, kChainQos, kChainRetain)) {
            ++failed_;
            return ChainPublishResult::kFailed;
        }
        ++published_;
        return ChainPublishResult::kPublished;
    }

    std::uint64_t published() const { return published_; }
    std::uint64_t refused() const { return refused_; }
    std::uint64_t failed() const { return failed_; }

private:
    ChainPublishConfig config_{};
    bool sent_any_ = false;
    std::uint64_t last_ms_ = 0;
    std::uint64_t published_ = 0;
    std::uint64_t refused_ = 0;
    std::uint64_t failed_ = 0;
};

}  // namespace nexuswave
