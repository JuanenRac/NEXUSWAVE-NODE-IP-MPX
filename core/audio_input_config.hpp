// NEXUSWAVE-NODE-IP-MPX - reads config/audio_input.conf.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include "audio_chain.hpp"
#include "dsp/processor_profile.hpp"
#include "sdp.hpp"
#include "udp_input.hpp"

namespace nexuswave {

// Lines are "key = value"; # starts a comment. A key that is absent keeps the value the two configurations already had.
// False, leaving them untouched, when a line is malformed, a key is unknown or repeated, or a value is not accepted. The ranges
// that depend on several keys are checked by AudioChain::configure(). `second` is the second path: its `listen` says that the
// file asks for it. Unsafe addresses, ports below 1024 and two paths on the same port are refused here.
inline bool parse_audio_input_config(const std::string& text, UdpInputConfig& udp, UdpInputConfig& second,
                                     AudioChainConfig& chain) {
    UdpInputConfig udp_result = udp;
    UdpInputConfig second_result = second;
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
        bool* flag = key == "udp_listen"          ? &udp_result.listen
                     : key == "limiter"           ? &result.mpx.limiter.enabled
                     : key == "path_b"            ? &second_result.listen
                     : key == "udp_any_interface" ? &udp_result.any_interface
                     : key == "fec"               ? &result.protection.fec
                     : key == "multicast"         ? &udp_result.multicast
                     : key == "jitter_stats"      ? &result.measure_jitter
                                                  : nullptr;
        if (flag != nullptr) {
            if (value != "on" && value != "off") {
                return false;
            }
            *flag = value == "on";
            continue;
        }
        if (key == "processor") {
            // off, or a built-in profile of the audio processor (safe, speech, music).
            dsp::ProcessorProfile profile;
            result.process = value != "off";
            if (result.process) {
                if (!dsp::built_in_profile(value, profile)) {
                    return false;
                }
                result.processor = profile.settings;
            }
            continue;
        }
        std::string* address = key == "udp_bind"       ? &udp_result.bind_address
                               : key == "udp_bind_b"   ? &second_result.bind_address
                               : key == "udp_source"   ? &udp_result.source
                               : key == "udp_source_b" ? &second_result.source
                               : key == "udp_group"    ? &udp_result.group
                               : key == "udp_group_b"  ? &second_result.group
                                                       : nullptr;
        if (address != nullptr) {
            // A sender may be left empty, which means any local one, and a group, which means unicast.
            std::uint32_t ignored = 0;
            const bool is_source = key == "udp_source" || key == "udp_source_b" || key == "udp_group" || key == "udp_group_b";
            if (!(is_source && value.empty()) && !ipv4_number(value, ignored)) {
                return false;
            }
            *address = value;
            continue;
        }
        if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos) {
            return false;
        }
        const std::uint32_t number = static_cast<std::uint32_t>(std::stoul(value));
        if ((key == "udp_port" || key == "udp_port_b") && number >= 1024 && number <= 65535) {
            (key == "udp_port" ? udp_result : second_result).port = static_cast<std::uint16_t>(number);
        } else if (key == "reorder_wait_ms") {
            result.protection.wait_ms = number;
        } else if (key == "window_packets") {
            result.protection.window_packets = number;
        } else if (key == "path_timeout_ms") {
            result.protection.path_timeout_ms = number;
        } else if (key == "fec_payload_type" && number <= 127) {
            result.protection.fec_payload_type = static_cast<std::uint8_t>(number);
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
        } else if (key == "rtp_channels" && number >= 1 && number <= 8) {
            result.rtp.channels = static_cast<std::uint8_t>(number);
        } else {
            return false;
        }
    }
    second_result.any_interface = udp_result.any_interface;
    second_result.multicast = udp_result.multicast;
    if (!udp_addresses_are_safe(udp_result) || !udp_addresses_are_safe(second_result)) {
        return false;
    }
    if (second_result.listen) {
        // Two paths need the protection that merges them, and their own port or their own interface.
        const bool shared = second_result.bind_address == udp_result.bind_address || second_result.bind_address == "0.0.0.0" ||
                            udp_result.bind_address == "0.0.0.0";
        if (result.protection.wait_ms == 0 || (shared && second_result.port == udp_result.port)) {
            return false;
        }
    }
    udp = udp_result;
    second = second_result;
    chain = result;
    return true;
}

// Takes the stream of an SDP description into settings already read: port, multicast group, payload type, format and rate.
// A unicast connection address is the one of the receiver, and the interface of the settings is kept. False, leaving them
// untouched, when the description names an address, a port or a rate that the node does not accept, or a multicast group
// while `multicast` is off.
inline bool apply_sdp(const SdpStream& stream, UdpInputConfig& udp, AudioChainConfig& chain) {
    UdpInputConfig udp_result = udp;
    AudioChainConfig result = chain;
    std::uint32_t address = 0;
    if (!ipv4_number(stream.connection, address) || stream.port < 1024 ||
        !((udp.multicast && ipv4_is_scoped_group(address)) || ipv4_is_local_host(address))) {
        return false;
    }
    udp_result.group = ipv4_is_scoped_group(address) ? stream.connection : std::string();
    udp_result.port = stream.port;
    result.rtp.payload_type = stream.payload_type;
    result.rtp.bits = stream.bits;
    result.rtp.channels = stream.channels;
    result.buffer.sample_rate = stream.sample_rate;
    if (!udp_addresses_are_safe(udp_result) || !StreamBuffer::config_is_valid(result.buffer)) {
        return false;
    }
    udp = udp_result;
    chain = result;
    return true;
}

}  // namespace nexuswave
