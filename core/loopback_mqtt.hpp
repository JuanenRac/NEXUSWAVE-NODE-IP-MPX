// NEXUSWAVE-NODE-IP-MPX - a small MQTT 3.1.1 client for a broker on the same computer, for the chain run on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// It connects to 127.0.0.1 only: there is no encryption, so no other address is accepted. poll() never waits, so it can be
// called between two blocks of audio. It does what the node link needs: connect with an account, one subscription at
// QoS 1, publications at QoS 0 and 1 (not sent again when the connection is lost), and the keep alive.

#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include "base/node_link.hpp"

namespace nexuswave {

class LoopbackMqtt : public LinkClient {
public:
    struct Settings {
        std::uint16_t port = 0;
        std::string client_id;
        std::string user;
        std::string password;
        std::string subscription;
    };
    using OnConnected = std::function<void()>;
    using OnMessage = std::function<void(const std::string& topic, const std::string& payload, bool retained)>;

    LoopbackMqtt(Settings settings, OnConnected connected, OnMessage message)
        : settings_(std::move(settings)), connected_(std::move(connected)), message_(std::move(message)) {}
    ~LoopbackMqtt() override { drop(); }
    LoopbackMqtt(const LoopbackMqtt&) = delete;
    LoopbackMqtt& operator=(const LoopbackMqtt&) = delete;

    bool ready() const { return ready_; }

    bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) override {
        if (!ready_) return false;
        std::string body = text(topic);
        if (qos > 0) body += number(next_id());
        body += payload;
        return send_packet(static_cast<std::uint8_t>(0x30 | (qos > 0 ? 2 : 0) | (retain ? 1 : 0)), body);
    }

    // now_ms is a clock that only goes forward. Connects, reads what arrived and keeps the connection.
    void poll(std::uint64_t now_ms) {
        if (socket_ < 0) {
            if (now_ms < retry_at_ms_) return;
            retry_at_ms_ = now_ms + kRetryMs;
            open();
            heard_ms_ = sent_ms_ = now_ms;
            return;
        }
        char data[4096];
        for (int reads = 0; reads < 8; ++reads) {
            const ssize_t got = ::recv(socket_, data, sizeof(data), MSG_DONTWAIT);
            if (got > 0) {
                heard_ms_ = now_ms;
                input_.append(data, static_cast<std::size_t>(got));
                if (!take_packets()) return;
                continue;
            }
            if (got == 0) drop();
            break;
        }
        if (socket_ < 0) return;
        if (now_ms - heard_ms_ >= kSilenceMs) {
            drop();
        } else if (ready_ && now_ms - sent_ms_ >= kPingMs) {
            sent_ms_ = now_ms;
            send_packet(0xC0, {});
        }
    }

private:
    static constexpr std::uint64_t kRetryMs = 5000;
    static constexpr std::uint64_t kPingMs = 15000;
    static constexpr std::uint64_t kSilenceMs = 60000;
    static constexpr std::size_t kMaxPacket = kMaxOrderBytes + 512;

    static std::string number(std::uint16_t value) {
        return {static_cast<char>(value >> 8), static_cast<char>(value & 0xFF)};
    }
    static std::string text(const std::string& value) { return number(static_cast<std::uint16_t>(value.size())) + value; }

    std::uint16_t next_id() {
        id_ = id_ == 0xFFFF ? 1 : static_cast<std::uint16_t>(id_ + 1);
        return id_;
    }

    void open() {
        socket_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ < 0) return;
        sockaddr_in to{};
        to.sin_family = AF_INET;
        to.sin_port = htons(settings_.port);
        to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        // On the loopback the answer is immediate, so this does not hold the audio.
        if (::connect(socket_, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) != 0 ||
            ::fcntl(socket_, F_SETFL, O_NONBLOCK) != 0) {
            drop();
            return;
        }
        std::string body = text("MQTT");
        body += '\x04';
        body += static_cast<char>(0x02 | (settings_.user.empty() ? 0 : 0x80) | (settings_.password.empty() ? 0 : 0x40));
        body += number(30);
        body += text(settings_.client_id);
        if (!settings_.user.empty()) body += text(settings_.user);
        if (!settings_.password.empty()) body += text(settings_.password);
        send_packet(0x10, body);
    }

    void drop() {
        if (socket_ >= 0) ::close(socket_);
        socket_ = -1;
        ready_ = false;
        input_.clear();
    }

    bool send_packet(std::uint8_t head, const std::string& body) {
        if (socket_ < 0) return false;
        std::string packet(1, static_cast<char>(head));
        std::size_t left = body.size();
        do {
            const std::uint8_t byte = static_cast<std::uint8_t>(left % 128);
            left /= 128;
            packet += static_cast<char>(left > 0 ? byte | 0x80 : byte);
        } while (left > 0);
        packet += body;
        // A broker that does not take it at once is dropped: the audio is never held for it.
        if (::send(socket_, packet.data(), packet.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(packet.size())) {
            drop();
            return false;
        }
        return true;
    }

    bool take_packets() {
        for (;;) {
            std::size_t length = 0;
            std::size_t at = 1;
            for (unsigned shift = 0;; shift += 7) {
                if (at >= input_.size()) return true;
                const auto byte = static_cast<std::uint8_t>(input_[at++]);
                length |= static_cast<std::size_t>(byte & 0x7F) << shift;
                if ((byte & 0x80) == 0) break;
                if (shift >= 21) return fail();
            }
            if (length > kMaxPacket) return fail();
            if (input_.size() - at < length) return true;
            const auto head = static_cast<std::uint8_t>(input_[0]);
            const std::string body = input_.substr(at, length);
            input_.erase(0, at + length);
            if (!take(head, body)) return fail();
            if (socket_ < 0) return false;
        }
    }

    bool fail() {
        drop();
        return false;
    }

    bool take(std::uint8_t head, const std::string& body) {
        const int type = head >> 4;
        if (type == 2) {  // CONNACK
            if (body.size() != 2 || body[1] != 0) return false;
            send_packet(0x82, number(next_id()) + text(settings_.subscription) + '\x01');
        } else if (type == 9) {  // SUBACK
            if (body.size() != 3 || static_cast<std::uint8_t>(body[2]) > 2) return false;
            ready_ = true;
            connected_();
        } else if (type == 3) {  // PUBLISH
            const int qos = (head >> 1) & 3;
            if (body.size() < 2 || qos > 1) return false;
            const std::size_t name = (static_cast<std::uint8_t>(body[0]) << 8) | static_cast<std::uint8_t>(body[1]);
            std::size_t at = 2 + name;
            if (at + (qos > 0 ? 2U : 0U) > body.size()) return false;
            if (qos > 0) {
                send_packet(0x40, body.substr(at, 2));
                at += 2;
            }
            message_(body.substr(2, name), body.substr(at), (head & 1) != 0);
        }
        return true;  // PUBACK and PINGRESP ask for nothing
    }

    Settings settings_;
    OnConnected connected_;
    OnMessage message_;
    int socket_ = -1;
    bool ready_ = false;
    std::string input_;
    std::uint16_t id_ = 0;
    std::uint64_t retry_at_ms_ = 0;
    std::uint64_t heard_ms_ = 0;
    std::uint64_t sent_ms_ = 0;
};

}  // namespace nexuswave
