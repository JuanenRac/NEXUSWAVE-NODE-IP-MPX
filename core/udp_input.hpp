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

namespace nexuswave {

struct UdpInputConfig {
    bool listen = false;                   // off by default: no port is opened
    std::string bind_address = "127.0.0.1";  // address of the interface to listen on; 0.0.0.0 for all of them
    std::uint16_t port = 5004;             // 0 lets the system choose one
};

class UdpInput {
public:
    static constexpr std::size_t kMaxDatagram = 9216;

    UdpInput() = default;
    UdpInput(const UdpInput&) = delete;
    UdpInput& operator=(const UdpInput&) = delete;
    ~UdpInput() { close(); }

    // False when listening is off, the address is not an IPv4 address or the port cannot be bound.
    bool open(const UdpInputConfig& config) {
        close();
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(config.port);
        if (!config.listen || inet_pton(AF_INET, config.bind_address.c_str(), &address.sin_addr) != 1) {
            return false;
        }
        socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (socket_ < 0) {
            return false;
        }
        socklen_t length = sizeof(address);
        if (::bind(socket_, reinterpret_cast<const sockaddr*>(&address), length) != 0 ||
            ::getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
            close();
            return false;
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

    // Hands the waiting datagrams to the chain, at most limit of them, without blocking. Returns how many it took from the socket.
    std::size_t poll(AudioChain& chain, std::size_t limit = 32) {
        std::size_t taken = 0;
        while (socket_ >= 0 && taken < limit) {
            const auto size = ::recv(socket_, data_.data(), data_.size(), MSG_DONTWAIT);
            if (size < 0) {
                break;
            }
            ++taken;
            // The buffer holds one byte more than the largest datagram: a full one was cut short.
            if (static_cast<std::size_t>(size) > kMaxDatagram) {
                ++oversized_;
                continue;
            }
            chain.on_datagram(data_.data(), static_cast<std::size_t>(size));
        }
        return taken;
    }

private:
    int socket_ = -1;
    std::uint16_t port_ = 0;
    std::uint64_t oversized_ = 0;
    std::array<std::uint8_t, kMaxDatagram + 1> data_{};
};

}  // namespace nexuswave
