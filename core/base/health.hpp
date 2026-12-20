// NEXUSWAVE-FIRMWARE - health state of a node.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

namespace nexuswave {

enum class Health { kOk, kDegraded, kFault };

inline const char* health_name(Health health) {
    switch (health) {
        case Health::kOk:
            return "ok";
        case Health::kDegraded:
            return "degraded";
        case Health::kFault:
            return "fault";
    }
    return "unknown";
}

inline Health worst(Health a, Health b) { return static_cast<int>(a) > static_cast<int>(b) ? a : b; }

}  // namespace nexuswave
