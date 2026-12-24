// NEXUSWAVE-NODE-IP-MPX - which IPv4 addresses the audio input may use.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave {

// Addresses are numbers with the first of the four in the highest byte.
enum class Ipv4Kind { kUnspecified, kLoopback, kPrivate, kLinkLocal, kMulticast, kBroadcast, kOther };

inline Ipv4Kind ipv4_kind(std::uint32_t address) {
    if (address == 0) {
        return Ipv4Kind::kUnspecified;
    }
    if (address == 0xFFFFFFFFU) {
        return Ipv4Kind::kBroadcast;
    }
    if ((address >> 24) == 127) {
        return Ipv4Kind::kLoopback;
    }
    if ((address >> 24) == 10 || (address >> 20) == 0xAC1 || (address >> 16) == 0xC0A8) {
        return Ipv4Kind::kPrivate;  // 10/8, 172.16/12, 192.168/16
    }
    if ((address >> 16) == 0xA9FE) {
        return Ipv4Kind::kLinkLocal;  // 169.254/16
    }
    if ((address >> 28) == 0xE) {
        return Ipv4Kind::kMulticast;
    }
    return Ipv4Kind::kOther;  // public and reserved addresses
}

// A multicast group of the administratively scoped range, 239.0.0.0/8 (RFC 2365), where AES67 streams are sent.
inline bool ipv4_is_scoped_group(std::uint32_t address) { return (address >> 24) == 239; }

// A single machine of this network: loopback, private or link-local.
inline bool ipv4_is_local_host(std::uint32_t address) {
    const Ipv4Kind kind = ipv4_kind(address);
    return kind == Ipv4Kind::kLoopback || kind == Ipv4Kind::kPrivate || kind == Ipv4Kind::kLinkLocal;
}

}  // namespace nexuswave
