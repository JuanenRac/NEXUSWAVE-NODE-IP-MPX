// NEXUSWAVE-NODE-MONITOR - a reading says how its value was obtained.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

namespace nexuswave {

enum class Origin { kMeasured, kCalculated, kEstimated };

struct Reading {
    std::string name;
    float value = 0.0F;
    Origin origin = Origin::kEstimated;
};

inline bool over_limit(const Reading& reading, float limit) { return reading.value > limit; }

inline const char* origin_name(Origin origin) {
    switch (origin) {
        case Origin::kMeasured:
            return "measured";
        case Origin::kCalculated:
            return "calculated";
        case Origin::kEstimated:
            return "estimated";
    }
    return "estimated";
}

}  // namespace nexuswave
