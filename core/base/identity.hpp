// NEXUSWAVE-FIRMWARE - who a node is and how it is doing, as JSON.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>
#include <string>

#include "health.hpp"

namespace nexuswave {

struct Identity {
    std::string component;  // the repository in lower case, for example nexuswave-node-rds
    std::string version;
    std::string board;
    std::string node_id;
};

struct Status {
    Health health = Health::kOk;
    std::uint64_t uptime_ms = 0;
    std::uint32_t config_revision = 0;
    bool direct_updates = false;
    bool github_updates = false;
    bool pending_confirmation = false;  // a new image that can still be rolled back
};

inline std::string json_string(const std::string& text) {
    static const char* digits = "0123456789abcdef";
    std::string out = "\"";
    for (const char c : text) {
        const unsigned char code = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (code < 0x20 || code == 0x7f) {
            out += "\\u00";
            out += digits[code >> 4];
            out += digits[code & 0xf];
        } else {
            out += c;
        }
    }
    return out + "\"";
}

inline std::string identity_json(const Identity& identity) {
    return "{\"component\":" + json_string(identity.component) + ",\"version\":" + json_string(identity.version) +
           ",\"board\":" + json_string(identity.board) + ",\"node_id\":" + json_string(identity.node_id) + "}";
}

inline std::string status_json(const Status& status) {
    const auto flag = [](bool value) { return std::string(value ? "true" : "false"); };
    return std::string("{\"health\":\"") + health_name(status.health) + "\",\"uptime_ms\":" + std::to_string(status.uptime_ms) +
           ",\"config_revision\":" + std::to_string(status.config_revision) + ",\"direct_updates\":" + flag(status.direct_updates) +
           ",\"github_updates\":" + flag(status.github_updates) + ",\"pending_confirmation\":" + flag(status.pending_confirmation) + "}";
}

}  // namespace nexuswave
