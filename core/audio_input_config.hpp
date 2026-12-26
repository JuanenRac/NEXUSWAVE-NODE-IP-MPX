// NEXUSWAVE-NODE-IP-MPX - reads config/audio_input.conf.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "audio_chain.hpp"
#include "dsp/processor_profile.hpp"
#include "sdp.hpp"
#include "udp_input.hpp"

namespace nexuswave {

// The parts of the network input beside the audio itself. All off unless switched on.
struct NetworkOptions {
    bool rtcp = false;            // receive the reports of the sender and send those of this receiver, on the port + 1
    bool ptp = false;             // follow a PTPv2 clock
    std::uint8_t ptp_domain = 0;
    std::uint16_t ptp_event_port = 319;
    std::uint16_t ptp_general_port = 320;
    bool sap = false;             // listen to announcements and take the description of the session named below
    std::string sap_session;
    std::uint16_t sap_port = 9875;
};

// Lines are "key = value"; # starts a comment. A key that is absent keeps the value the two configurations already had.
// False, leaving them untouched, when a line is malformed, a key is unknown or repeated, or a value is not accepted. The ranges
// that depend on several keys are checked by AudioChain::configure(). `second` is the second path: its `listen` says that the
// file asks for it. Unsafe addresses, ports below 1024 and two paths on the same port are refused here.
inline bool parse_audio_input_config(const std::string& text, UdpInputConfig& udp, UdpInputConfig& second,
                                     AudioChainConfig& chain, NetworkOptions* network = nullptr) {
    NetworkOptions options = network != nullptr ? *network : NetworkOptions{};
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
                     : key == "rtcp"              ? &options.rtcp
                     : key == "ptp"               ? &options.ptp
                     : key == "sap"               ? &options.sap
                     : key == "link_align"        ? &result.link_align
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
        if (key == "sap_session") {
            if (value.size() > 80) {
                return false;
            }
            options.sap_session = value;
            continue;
        }
        if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos) {
            return false;
        }
        const std::uint32_t number = static_cast<std::uint32_t>(std::stoul(value));
        if ((key == "udp_port" || key == "udp_port_b") && number >= 1024 && number <= 65535) {
            (key == "udp_port" ? udp_result : second_result).port = static_cast<std::uint16_t>(number);
        } else if ((key == "ptp_event_port" || key == "ptp_general_port" || key == "sap_port") &&
                   (number == 319 || number == 320 || number >= 1024) && number <= 65535) {
            (key == "ptp_event_port"     ? options.ptp_event_port
             : key == "ptp_general_port" ? options.ptp_general_port
                                         : options.sap_port) = static_cast<std::uint16_t>(number);
        } else if (key == "ptp_domain" && number <= 127) {
            options.ptp_domain = static_cast<std::uint8_t>(number);
        } else if (key == "link_offset_ms" && number <= 1000) {
            result.link_offset_ms = number;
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
        const bool two_groups = udp_result.multicast && !udp_result.group.empty() && !second_result.group.empty() &&
                                udp_result.group != second_result.group;
        if (result.protection.wait_ms == 0 || (shared && !two_groups && second_result.port == udp_result.port)) {
            return false;
        }
    }
    // The announcements come by multicast, and a link offset is counted from the PTP clock.
    if ((options.sap && !udp_result.multicast) || (result.link_offset_ms != 0 && !options.ptp)) {
        return false;
    }
    udp = udp_result;
    second = second_result;
    chain = result;
    if (network != nullptr) {
        *network = options;
    }
    return true;
}

// The settings of the node (its serial port and web panel) over those built into the image. An empty value keeps what the
// image says; "0" and "1" switch off and on. False, leaving everything untouched, when the result is not accepted.
inline bool apply_node_settings(const std::map<std::string, std::string>& values, UdpInputConfig& udp,
                                UdpInputConfig& second, AudioChainConfig& chain, NetworkOptions& network) {
    static constexpr const char* kSwitches[][2] = {
        {"audio_multicast", "multicast"}, {"audio_redundancy", "path_b"}, {"audio_rtcp", "rtcp"},
        {"audio_ptp", "ptp"},             {"audio_sap", "sap"},           {"audio_jitter_stats", "jitter_stats"},
        {"audio_link_align", "link_align"}};
    static constexpr const char* kValues[][2] = {
        {"audio_group", "udp_group"},           {"audio_group_b", "udp_group_b"}, {"audio_ptp_domain", "ptp_domain"},
        {"audio_link_offset_ms", "link_offset_ms"}, {"audio_sap_session", "sap_session"}};
    std::string text;
    const auto value_of = [&values](const char* key) {
        const auto at = values.find(key);
        // A value of more than one line, or with a comment sign, could add settings of its own.
        return at == values.end() || at->second.find_first_of("\n\r#") != std::string::npos ? std::string() : at->second;
    };
    for (const auto& item : kSwitches) {
        const std::string value = value_of(item[0]);
        if (value == "0" || value == "1") text += std::string(item[1]) + (value == "1" ? " = on\n" : " = off\n");
    }
    for (const auto& item : kValues) {
        const std::string value = value_of(item[0]);
        if (!value.empty()) text += std::string(item[1]) + " = " + value + "\n";
    }
    // Two paths are merged by the repair stage, which needs a wait.
    if (value_of("audio_redundancy") == "1" && chain.protection.wait_ms == 0) text += "reorder_wait_ms = 20\n";
    return parse_audio_input_config(text, udp, second, chain, &network);
}

// Takes the stream of an SDP description into settings already read: port, multicast group, payload type, format and rate.
// A unicast connection address is the one of the receiver, and the interface of the settings is kept. False, leaving them
// untouched, when the description names an address, a port or a rate that the node does not accept, or a multicast group
// while `multicast` is off.
// With `second`, and when its path is switched on, the second path of a duplicated stream is taken too.
inline bool apply_sdp(const SdpStream& stream, UdpInputConfig& udp, AudioChainConfig& chain,
                      UdpInputConfig* second = nullptr) {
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
    if (second != nullptr && second->listen && stream.duplicated) {
        UdpInputConfig other = *second;
        std::uint32_t at = 0;
        if (!ipv4_number(stream.second_connection, at) || stream.second_port < 1024 ||
            !((udp.multicast && ipv4_is_scoped_group(at)) || ipv4_is_local_host(at))) {
            return false;
        }
        other.multicast = udp.multicast;
        other.group = ipv4_is_scoped_group(at) ? stream.second_connection : std::string();
        other.port = stream.second_port;
        if (!udp_addresses_are_safe(other) || (other.group == udp_result.group && other.port == udp_result.port)) {
            return false;
        }
        *second = other;
    }
    udp = udp_result;
    chain = result;
    return true;
}

}  // namespace nexuswave
