// NEXUSWAVE-NODE-IP-MPX - reads config/audio_input.conf.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include "audio_chain.hpp"
#include "udp_input.hpp"

namespace nexuswave {

// Lines are "key = value"; # starts a comment. A key that is absent keeps the value the two configurations already had.
// False, leaving them untouched, when a line is malformed, a key is unknown or repeated, or a value is not accepted. The ranges
// that depend on several keys are checked by AudioChain::configure().
inline bool parse_audio_input_config(const std::string& text, UdpInputConfig& udp, AudioChainConfig& chain) {
    UdpInputConfig udp_result = udp;
    AudioChainConfig result = chain;
    std::set<std::string> seen;
    const auto trim = [](const std::string& value) {
        const std::size_t first = value.find_first_not_of(" \t\r");
        return first == std::string::npos ? std::string() : value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
    };
    for (std::size_t start = 0; start <= text.size();) {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end;
        std::string line = text.substr(start, end - start);
        start = end + 1;
        line = trim(line.substr(0, line.find('#')));
        if (line.empty()) {
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            return false;
        }
        const std::string key = trim(line.substr(0, equals));
        const std::string value = trim(line.substr(equals + 1));
        if (!seen.insert(key).second) {
            return false;
        }
        if (key == "udp_listen" || key == "limiter") {
            if (value != "on" && value != "off") {
                return false;
            }
            (key == "limiter" ? result.mpx.limiter.enabled : udp_result.listen) = value == "on";
            continue;
        }
        if (key == "udp_bind") {
            in_addr address{};
            if (inet_pton(AF_INET, value.c_str(), &address) != 1) {
                return false;
            }
            udp_result.bind_address = value;
            continue;
        }
        if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos) {
            return false;
        }
        const std::uint32_t number = static_cast<std::uint32_t>(std::stoul(value));
        if (key == "udp_port" && number <= 65535) {
            udp_result.port = static_cast<std::uint16_t>(number);
        } else if (key == "sample_rate") {
            result.buffer.sample_rate = number;
        } else if (key == "target_ms") {
            result.buffer.target_ms = number;
        } else if (key == "capacity_ms") {
            result.buffer.capacity_ms = number;
        } else if (key == "max_gap_ms") {
            result.network.max_gap_ms = number;
        } else if (key == "rtp_payload_type" && number <= 127) {
            result.rtp.payload_type = static_cast<std::uint8_t>(number);
        } else if (key == "rtp_bits" && (number == 16 || number == 24)) {
            result.rtp.bits = static_cast<std::uint8_t>(number);
        } else if (key == "rtp_channels" && (number == 1 || number == 2)) {
            result.rtp.channels = static_cast<std::uint8_t>(number);
        } else {
            return false;
        }
    }
    udp = udp_result;
    chain = result;
    return true;
}

}  // namespace nexuswave
