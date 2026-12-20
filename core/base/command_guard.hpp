// NEXUSWAVE-FIRMWARE - refuses expired and repeated commands.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nexuswave {

enum class CommandVerdict { kAccept, kExpired, kRepeated, kInvalid };

class CommandGuard {
public:
    CommandVerdict check(const std::string& request_id, std::uint64_t expires_ms, std::uint64_t now_ms) {
        if (request_id.empty()) {
            return CommandVerdict::kInvalid;
        }
        if (now_ms >= expires_ms) {
            return CommandVerdict::kExpired;
        }
        for (const std::string& seen : seen_) {
            if (seen == request_id) {
                return CommandVerdict::kRepeated;
            }
        }
        seen_[next_] = request_id;
        next_ = (next_ + 1) % seen_.size();
        return CommandVerdict::kAccept;
    }

private:
    std::array<std::string, 32> seen_{};
    std::size_t next_ = 0;
};

}  // namespace nexuswave
