// NEXUSWAVE-NODE-IP-MPX - which audio source is in use.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave {

enum class Source { kPrimary, kBackup, kNone };

class SourceSupervisor {
public:
    explicit SourceSupervisor(std::uint32_t timeout_ms) : timeout_ms_(timeout_ms) {}

    void primary_data(std::uint64_t now_ms) { primary_seen_ = now_ms + 1; }
    void backup_data(std::uint64_t now_ms) { backup_seen_ = now_ms + 1; }

    Source active(std::uint64_t now_ms) const {
        if (alive(primary_seen_, now_ms)) {
            return Source::kPrimary;
        }
        return alive(backup_seen_, now_ms) ? Source::kBackup : Source::kNone;
    }

private:
    bool alive(std::uint64_t seen, std::uint64_t now_ms) const { return seen != 0 && now_ms - (seen - 1) <= timeout_ms_; }

    std::uint32_t timeout_ms_;
    std::uint64_t primary_seen_ = 0;
    std::uint64_t backup_seen_ = 0;
};

}  // namespace nexuswave
