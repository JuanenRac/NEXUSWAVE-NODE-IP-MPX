// NEXUSWAVE-AUDIO-DSP - the two TCP inputs of a station, UECP and "now playing", over BSD sockets (Linux and lwIP).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A port is open only while the settings switch its input on. Each input takes one connection; a new one from an allowed
// address takes the place of the old one. Only addresses of a local network are taken; one of them may be given as the only
// one allowed. The protocols have no password: keep the port inside a trusted network. Tried on a PC only.

#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <mutex>
#include <string>

#include "rds_live.hpp"

namespace nexuswave::dsp {

class RdsInputServer {
public:
    // bind_address: empty listens on every interface.
    explicit RdsInputServer(std::string bind_address = "") : bind_address_(std::move(bind_address)) {}
    RdsInputServer(const RdsInputServer&) = delete;
    RdsInputServer& operator=(const RdsInputServer&) = delete;
    ~RdsInputServer() {
        close_input(uecp_);
        close_input(text_);
    }

    // Opens and closes the ports as the settings say, then waits at most wait_ms for something to read. guard is held
    // only while live is used, never while waiting.
    template <class Mutex>
    void poll(RdsLive& live, Mutex& guard, int wait_ms) {
        RdsInputs inputs;
        {
            const std::lock_guard<Mutex> lock(guard);
            inputs = live.base().inputs;
        }
        match(uecp_, inputs.uecp, inputs.uecp_port, inputs.uecp_allow);
        match(text_, inputs.now_playing, inputs.now_playing_port, inputs.now_playing_allow);

        fd_set ready;
        FD_ZERO(&ready);
        int highest = -1;
        for (const int fd : {uecp_.listener, uecp_.client, text_.listener, text_.client}) {
            if (fd < 0) continue;
            FD_SET(fd, &ready);
            if (fd > highest) highest = fd;
        }
        timeval wait{wait_ms / 1000, (wait_ms % 1000) * 1000};
        if (select(highest + 1, &ready, nullptr, nullptr, &wait) <= 0) return;

        std::uint8_t data[512];
        const int from_uecp = receive(uecp_, ready, data, sizeof data);
        if (from_uecp > 0) {
            const std::lock_guard<Mutex> lock(guard);
            live.uecp(reader_, data, static_cast<std::size_t>(from_uecp));
        }
        const int from_text = receive(text_, ready, data, sizeof data);
        for (int i = 0; i < from_text; ++i) {
            const char c = static_cast<char>(data[i]);
            if (c != '\n') {
                // A line that is too long is dropped whole.
                if (line_.size() <= kRdsMaxLine) line_ += c;
                continue;
            }
            if (line_.size() <= kRdsMaxLine) {
                const std::lock_guard<Mutex> lock(guard);
                live.now_playing(line_);
            }
            line_.clear();
        }
        accept_client(uecp_, ready);
        accept_client(text_, ready);
    }

    // The ports that are listening now; 0 when closed.
    int uecp_port() const { return uecp_.listener >= 0 ? uecp_.port : 0; }
    int now_playing_port() const { return text_.listener >= 0 ? text_.port : 0; }

private:
    struct Input {
        int listener = -1;
        int client = -1;
        int port = 0;
        std::string allow;
    };

    static void close_socket(int& fd) {
        if (fd >= 0) ::close(fd);
        fd = -1;
    }

    void close_client(Input& input) {
        close_socket(input.client);
        if (&input == &uecp_) reader_ = UecpReader{};
        if (&input == &text_) line_.clear();
    }

    void close_input(Input& input) {
        close_client(input);
        close_socket(input.listener);
    }

    void match(Input& input, bool on, int port, const std::string& allow) {
        if (input.listener >= 0 && (!on || port != input.port || allow != input.allow)) close_input(input);
        if (!on || input.listener >= 0) return;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<std::uint16_t>(port));
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        if (!bind_address_.empty() && inet_pton(AF_INET, bind_address_.c_str(), &address.sin_addr) != 1) return;
        const int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return;
        if (fd >= FD_SETSIZE) {  // select() cannot watch it: FD_SET would write past the end of the set
            ::close(fd);
            return;
        }
        const int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
        if (bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof address) != 0 || listen(fd, 1) != 0) {
            ::close(fd);
            return;  // tried again at the next call
        }
        input.listener = fd;
        input.port = port;
        input.allow = allow;
    }

    void accept_client(Input& input, const fd_set& ready) {
        if (input.listener < 0 || !FD_ISSET(input.listener, &ready)) return;
        sockaddr_in peer{};
        socklen_t length = sizeof peer;
        int fd = accept(input.listener, reinterpret_cast<sockaddr*>(&peer), &length);
        if (fd < 0) return;
        if (fd >= FD_SETSIZE) {
            ::close(fd);
            return;
        }
        if (!rds_local_address(ntohl(peer.sin_addr.s_addr))) {
            ::close(fd);
            return;
        }
        if (!input.allow.empty()) {
            in_addr wanted{};
            if (inet_pton(AF_INET, input.allow.c_str(), &wanted) != 1 || wanted.s_addr != peer.sin_addr.s_addr) {
                ::close(fd);
                return;
            }
        }
        close_client(input);
        input.client = fd;
    }

    // Bytes read from the connection of an input; 0 when there is nothing.
    int receive(Input& input, const fd_set& ready, std::uint8_t* data, std::size_t size) {
        if (input.client < 0 || !FD_ISSET(input.client, &ready)) return 0;
        const int count = static_cast<int>(recv(input.client, data, size, 0));
        if (count > 0) return count;
        // The last line of "now playing" may come without its end.
        if (&input == &text_ && !line_.empty()) {
            const std::string last = line_;
            close_client(input);
            line_ = last;
            data[0] = '\n';
            return 1;
        }
        close_client(input);
        return 0;
    }

    std::string bind_address_;
    Input uecp_;
    Input text_;
    UecpReader reader_;
    std::string line_;
};

}  // namespace nexuswave::dsp
