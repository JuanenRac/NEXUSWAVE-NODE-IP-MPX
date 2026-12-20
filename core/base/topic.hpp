// NEXUSWAVE-FIRMWARE - MQTT topic names.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

namespace nexuswave {

// nexuswave/<node>/<channel with slashes>; empty when the node id is not valid.
inline std::string topic(const std::string& node_id, const std::string& channel) {
    if (node_id.empty() || node_id.find_first_of("/+#") != std::string::npos) {
        return {};
    }
    std::string path = "nexuswave/" + node_id + "/";
    for (const char character : channel) {
        path += character == '.' ? '/' : character;
    }
    return path;
}

}  // namespace nexuswave
