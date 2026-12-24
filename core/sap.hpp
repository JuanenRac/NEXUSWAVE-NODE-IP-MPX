// NEXUSWAVE-NODE-IP-MPX - reads announcements of sessions (SAP, RFC 2974). SAP carries no authentication.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "sdp.hpp"

namespace nexuswave {

// The description of an announcement of version 1 over IPv4, not encrypted nor compressed. False for anything else, and for
// a deletion, which leaves the session in use as it is.
inline bool parse_sap(const std::uint8_t* data, std::size_t size, std::string& sdp) {
    if (data == nullptr || size <= 8 || size > kSdpMaxBytes + 64 || (data[0] >> 5) != 1 || (data[0] & 0x17) != 0) {
        return false;
    }
    std::size_t start = 8 + 4 * std::size_t{data[1]};
    if (start >= size) return false;
    std::string body(reinterpret_cast<const char*>(data) + start, size - start);
    const std::string type("application/sdp\0", 16);
    if (body.compare(0, type.size(), type) == 0) body.erase(0, type.size());
    if (body.compare(0, 3, "v=0") != 0) return false;
    sdp = body;
    return true;
}

}  // namespace nexuswave
