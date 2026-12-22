// NEXUSWAVE-FIRMWARE - MQTT topic names.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

namespace nexuswave {

inline bool has_forbidden(const std::string& text, bool wildcards) {
    for (const char character : text) {
        const unsigned char code = static_cast<unsigned char>(character);
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
        if (wildcards && (character == '+' || character == '#')) {
            return true;
        }
    }
    return false;
}

// nexuswave/<node>/<channel with slashes>; empty when the node id or the channel is not valid
// (no wildcards in a published topic, no control characters such as a line break or NUL).
inline std::string topic(const std::string& node_id, const std::string& channel) {
    if (node_id.empty() || node_id.find('/') != std::string::npos || has_forbidden(node_id, true) ||
        has_forbidden(channel, true)) {
        return {};
    }
    std::string path = "nexuswave/" + node_id + "/";
    for (const char character : channel) {
        path += character == '.' ? '/' : character;
    }
    return path;
}

}  // namespace nexuswave
