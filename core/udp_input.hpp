// NEXUSWAVE-NODE-IP-MPX - the UDP socket that hands the datagrams of the network to the audio chain.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Plain BSD sockets, as Linux and the lwIP of ESP-IDF give them. Bringing up the network interface is the job of the board.

#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "audio_chain.hpp"
#include "net_policy.hpp"

namespace nexuswave {

struct UdpInputConfig {
    bool listen = false;                   // off by default: no port is opened
    std::string bind_address = "127.0.0.1";  // loopback, private or link-local address of the interface to listen on
    bool any_interface = false;            // must be true to listen on 0.0.0.0
    std::uint16_t port = 5004;             // 0 lets the system choose one; 1 to 1023 are refused
    std::string source;                    // the one sender accepted; empty: any sender of a local address
    bool multicast = false;                // off by default: no group is joined, whatever `group` says
    std::string group;                     // multicast group of 239.0.0.0/8 to join on bind_address; empty: unicast only
};

// The number of a dotted IPv4 address; false when the text is not one.
inline bool ipv4_number(const std::string& text, std::uint32_t& out) {
    in_addr address{};
    if (inet_pton(AF_INET, text.c_str(), &address) != 1) {
        return false;
    }
    out = ntohl(address.s_addr);
    return true;
}

// The address, the sender and the group of a configuration. Public and broadcast addresses are refused, and a multicast
// group outside 239.0.0.0/8.
inline bool udp_addresses_are_safe(const UdpInputConfig& config) {
    std::uint32_t bind = 0;
    std::uint32_t source = 0;
    if (!ipv4_number(config.bind_address, bind) || !(ipv4_is_local_host(bind) || (bind == 0 && config.any_interface))) {
        return false;
    }
    std::uint32_t group = 0;
    if (!config.group.empty() && !(ipv4_number(config.group, group) && ipv4_is_scoped_group(group))) {
        return false;
    }
    return config.source.empty() || (ipv4_number(config.source, source) && ipv4_is_local_host(source));
}

class UdpInput {
public:
    static constexpr std::size_t kMaxDatagram = 9216;

    UdpInput() = default;
    UdpInput(const UdpInput&) = delete;
    UdpInput& operator=(const UdpInput&) = delete;
    ~UdpInput() { close(); }

    // False when listening is off, an address is not safe, the port is below 1024 or it cannot be bound.
    bool open(const UdpInputConfig& config) {
        close();
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(config.port);
        if (!config.listen || !udp_addresses_are_safe(config) || (config.port != 0 && config.port < 1024) ||
            inet_pton(AF_INET, config.bind_address.c_str(), &address.sin_addr) != 1) {
            return false;
        }
        source_ = 0;
        if (!config.source.empty()) {
            ipv4_number(config.source, source_);
        }
        socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (socket_ < 0) {
            return false;
        }
        const in_addr interface_address = address.sin_addr;
        const bool joins = config.multicast && !config.group.empty();
        in_addr group{};
        if (joins) {
            inet_pton(AF_INET, config.group.c_str(), &group);
            // Bound to the group, the socket takes nothing but the datagrams sent to it. On the chip it is bound to any
            // address: that is the form of its network stack that has been relied on.
#ifdef ESP_PLATFORM
            address.sin_addr.s_addr = htonl(INADDR_ANY);
#else
            address.sin_addr = group;
#endif
        }
        socklen_t length = sizeof(address);
        if (::bind(socket_, reinterpret_cast<const sockaddr*>(&address), length) != 0 ||
            ::getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
            close();
            return false;
        }
        if (joins) {
            ip_mreq membership{};
            membership.imr_multiaddr = group;
            membership.imr_interface = interface_address;  // 0.0.0.0: the interface the system chooses
            if (::setsockopt(socket_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership)) != 0) {
                close();
                return false;
            }
        }
        port_ = ntohs(address.sin_port);
        return true;
    }

    void close() {
        if (socket_ >= 0) {
            ::close(socket_);
        }
        socket_ = -1;
        port_ = 0;
    }

    bool is_open() const { return socket_ >= 0; }
    std::uint16_t port() const { return port_; }
    std::uint64_t oversized() const { return oversized_; }
    std::uint64_t refused_senders() const { return refused_senders_; }

    // Hands the waiting datagrams to the chain, at most limit of them, without blocking. Returns how many it took from the socket.
    // path and now_us are handed to the chain: which of the two paths this socket is, and the time of arrival.
    std::size_t poll(AudioChain& chain, std::size_t limit = 32, std::size_t path = 0, std::uint64_t now_us = 0) {
        std::size_t taken = 0;
        while (socket_ >= 0 && taken < limit) {
            sockaddr_in sender{};
            socklen_t length = sizeof(sender);
            const auto size = ::recvfrom(socket_, data_.data(), data_.size(), MSG_DONTWAIT,
                                         reinterpret_cast<sockaddr*>(&sender), &length);
            if (size < 0) {
                break;
            }
            ++taken;
            // The buffer holds one byte more than the largest datagram: a full one was cut short.
            if (static_cast<std::size_t>(size) > kMaxDatagram) {
                ++oversized_;
                continue;
            }
            const std::uint32_t from = ntohl(sender.sin_addr.s_addr);
            if (source_ != 0 ? from != source_ : !ipv4_is_local_host(from)) {
                ++refused_senders_;
                continue;
            }
            chain.on_datagram(data_.data(), static_cast<std::size_t>(size), path, now_us);
        }
        return taken;
    }

private:
    int socket_ = -1;
    std::uint16_t port_ = 0;
    std::uint64_t oversized_ = 0;
    std::uint64_t refused_senders_ = 0;
    std::uint32_t source_ = 0;
    std::array<std::uint8_t, kMaxDatagram + 1> data_{};
};

}  // namespace nexuswave
