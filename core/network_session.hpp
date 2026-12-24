// NEXUSWAVE-NODE-IP-MPX - the network input as a whole: the audio sockets of one or two paths, the RTCP reports, the
// announcements (SAP) and the PTP clock, around the audio chain. Plain BSD sockets, as Linux and lwIP give them.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// NetworkSession belongs to one thread, the one that renders. PtpSocket runs in a thread of its own, because the time at
// which a message comes is what it measures: it must not wait for a block of audio.

#pragma once

#include <sys/select.h>
#include <sys/time.h>

#include <mutex>
#include <string>

#include "audio_input_config.hpp"
#include "ptp.hpp"
#include "rtcp.hpp"
#include "sap.hpp"

namespace nexuswave {

// A UDP socket bound to a group or an interface, the group joined when there is one.
inline int open_udp(const std::string& interface_address, const std::string& group, std::uint16_t port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    in_addr interface_number{};
    in_addr group_number{};
    if (inet_pton(AF_INET, interface_address.c_str(), &interface_number) != 1 ||
        (!group.empty() && inet_pton(AF_INET, group.c_str(), &group_number) != 1)) {
        return -1;
    }
    address.sin_addr = group.empty() ? interface_number : group_number;
    const int handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (handle < 0) return -1;
    const int on = 1;
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    ip_mreq membership{};
    membership.imr_multiaddr = group_number;
    membership.imr_interface = interface_number;
    if (::bind(handle, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        (!group.empty() && ::setsockopt(handle, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership)) != 0)) {
        ::close(handle);
        return -1;
    }
    return handle;
}

// Waits for nothing: the next datagram of a local sender, or -1.
inline long receive_local(int handle, std::uint8_t* data, std::size_t size, sockaddr_in& sender) {
    socklen_t length = sizeof(sender);
    const long got = static_cast<long>(
        ::recvfrom(handle, data, size, MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&sender), &length));
    return got > 0 && ipv4_is_local_host(ntohl(sender.sin_addr.s_addr)) ? got : -1;
}

class PtpSocket {
public:
    static constexpr const char* kGroup = "224.0.1.129";  // the PTP messages of IEEE 1588 over UDP and IPv4

    PtpSocket() = default;
    PtpSocket(const PtpSocket&) = delete;
    PtpSocket& operator=(const PtpSocket&) = delete;
    ~PtpSocket() { close(); }

    // identity: 8 bytes that name this node, made from its network address.
    bool open(const std::string& interface_address, const NetworkOptions& options,
              const std::array<std::uint8_t, 8>& identity) {
        close();
        if (!options.ptp) return false;
        follower_.configure(options.ptp_domain, identity);
        event_port_ = options.ptp_event_port;
        event_ = open_udp(interface_address, kGroup, options.ptp_event_port);
        general_ = open_udp(interface_address, kGroup, options.ptp_general_port);
        in_addr interface_number{};
        if (event_ < 0 || general_ < 0 || inet_pton(AF_INET, interface_address.c_str(), &interface_number) != 1) {
            close();
            return false;
        }
        ::setsockopt(event_, IPPROTO_IP, IP_MULTICAST_IF, &interface_number, sizeof(interface_number));
        return true;
    }

    void close() {
        if (event_ >= 0) ::close(event_);
        if (general_ >= 0) ::close(general_);
        event_ = general_ = -1;
    }

    bool is_open() const { return event_ >= 0; }

    // Waits at most wait_ms for messages and answers. now() gives the time of this computer in microseconds, the same
    // clock as the arrival times of the audio.
    template <class Clock>
    void run_once(int wait_ms, Clock&& now) {
        if (!is_open()) return;
        fd_set set;
        FD_ZERO(&set);
        FD_SET(event_, &set);
        FD_SET(general_, &set);
        timeval wait{wait_ms / 1000, (wait_ms % 1000) * 1000};
        if (::select((event_ > general_ ? event_ : general_) + 1, &set, nullptr, nullptr, &wait) > 0) {
            std::uint8_t data[128];
            for (const int handle : {event_, general_}) {
                sockaddr_in sender{};
                long got = 0;
                while (FD_ISSET(handle, &set) && (got = receive_local(handle, data, sizeof(data), sender)) > 0) {
                    const std::int64_t at = now();
                    const std::lock_guard<std::mutex> lock(mutex_);
                    follower_.on_message(data, static_cast<std::size_t>(got), at);
                }
            }
        }
        const std::int64_t at = now();
        const std::lock_guard<std::mutex> lock(mutex_);
        if (follower_.request_due(at)) {
            std::uint8_t request[kPtpDelayReqBytes];
            follower_.make_request(request, now());
            sockaddr_in to{};
            to.sin_family = AF_INET;
            to.sin_port = htons(event_port_);
            inet_pton(AF_INET, kGroup, &to.sin_addr);
            ::sendto(event_, request, sizeof(request), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
        }
    }

    PtpState state(std::int64_t now_us) {
        const std::lock_guard<std::mutex> lock(mutex_);
        return follower_.state(now_us);
    }

private:
    int event_ = -1;
    int general_ = -1;
    std::uint16_t event_port_ = 319;
    std::mutex mutex_;
    PtpFollower follower_;
};

class NetworkSession {
public:
    NetworkSession() = default;
    NetworkSession(const NetworkSession&) = delete;
    NetworkSession& operator=(const NetworkSession&) = delete;
    ~NetworkSession() { close(); }

    // False when the settings are not valid or the audio port cannot be opened. The chain is configured here.
    bool open(AudioChain& chain, const UdpInputConfig& udp, const UdpInputConfig& second, const AudioChainConfig& config,
              const NetworkOptions& options) {
        close();
        udp_config_ = udp;
        second_config_ = second;
        config_ = config;
        options_ = options;
        if (!chain.configure(config_)) return false;
        return open_sockets();
    }

    void close() {
        first_.close();
        other_.close();
        if (rtcp_ >= 0) ::close(rtcp_);
        if (sap_ >= 0) ::close(sap_);
        rtcp_ = sap_ = -1;
        report_us_ = 0;
        have_sr_ = false;
    }

    // Takes what has arrived, gives up what waited too long, answers RTCP and follows announcements. Returns false when
    // an announced description has been applied and the sockets could not be opened again.
    bool poll(AudioChain& chain, std::uint64_t now_us) {
        // Room for packets of 125 us, 80 in a block of 10 ms, and for catching up after a stall.
        if (first_.is_open()) first_.poll(chain, 256, 0, now_us);
        if (other_.is_open()) other_.poll(chain, 256, 1, now_us);
        chain.poll(now_us);
        if (rtcp_ >= 0) reports(chain, now_us);
        return sap_ < 0 || announcements(chain);
    }

    bool audio_open() const { return first_.is_open(); }
    std::uint16_t port() const { return first_.port(); }
    const UdpInputConfig& udp_config() const { return udp_config_; }
    const AudioChainConfig& config() const { return config_; }
    const NetworkOptions& options() const { return options_; }
    const std::string& announced() const { return announced_; }  // the description taken from the announcements

private:
    bool open_sockets() {
        if (!first_.open(udp_config_) || (second_config_.listen && !other_.open(second_config_))) return false;
        const std::string group = udp_config_.multicast ? udp_config_.group : std::string();
        if (options_.rtcp && udp_config_.port != 0 && udp_config_.port < 65535) {
            rtcp_ = open_udp(udp_config_.bind_address, group, static_cast<std::uint16_t>(udp_config_.port + 1));
        }
        if (options_.sap) {
            sap_ = open_udp(udp_config_.bind_address, "239.255.255.255", options_.sap_port);
        }
        return (!options_.rtcp || udp_config_.port == 0 || rtcp_ >= 0) && (!options_.sap || sap_ >= 0);
    }

    void reports(AudioChain& chain, std::uint64_t now_us) {
        std::uint8_t data[512];
        sockaddr_in sender{};
        long got = 0;
        SenderReport report;
        for (int taken = 0; taken < 8 && (got = receive_local(rtcp_, data, sizeof(data), sender)) > 0; ++taken) {
            if (parse_sender_report(data, static_cast<std::size_t>(got), report)) {
                sender_report_ = report;
                sender_ = sender;
                sr_us_ = now_us;
                have_sr_ = true;
            }
        }
        // Reports go only to who has sent one, every five seconds.
        if (!have_sr_ || (report_us_ != 0 && now_us - report_us_ < 5000000)) return;
        report_us_ = now_us;
        const RtpCounters counters = chain.stream_counters();
        ReceiverReport out;
        out.own_ssrc = 0x4E585752;  // "NXWR"
        out.source_ssrc = sender_report_.ssrc;
        out.received = counters.packets;
        out.lost = counters.lost;
        out.lost_since_last = counters.lost >= last_lost_ ? counters.lost - last_lost_ : counters.lost;
        const std::uint64_t expected = counters.packets + counters.lost;
        out.expected_since_last = expected >= last_expected_ ? expected - last_expected_ : expected;
        out.highest_sequence = chain.highest_sequence();
        out.jitter = static_cast<std::uint32_t>(chain.jitter_us() * config_.buffer.sample_rate / 1.0e6);
        out.last_sr = sender_report_.ntp_middle;
        out.delay_since_sr = static_cast<std::uint32_t>((now_us - sr_us_) * 65536 / 1000000);
        last_lost_ = counters.lost;
        last_expected_ = expected;
        std::uint8_t packet[kReceiverReportBytes];
        build_receiver_report(out, packet);
        ::sendto(rtcp_, packet, sizeof(packet), 0, reinterpret_cast<const sockaddr*>(&sender_), sizeof(sender_));
    }

    bool announcements(AudioChain& chain) {
        std::uint8_t data[2048];
        sockaddr_in sender{};
        long got = 0;
        for (int taken = 0; taken < 4 && (got = receive_local(sap_, data, sizeof(data), sender)) > 0; ++taken) {
            std::string sdp;
            SdpStream stream;
            if (!parse_sap(data, static_cast<std::size_t>(got), sdp) || sdp == announced_ || !parse_sdp(sdp, stream) ||
                stream.name != options_.sap_session) {
                continue;
            }
            UdpInputConfig udp = udp_config_;
            UdpInputConfig second = second_config_;
            AudioChainConfig config = config_;
            if (!apply_sdp(stream, udp, config, &second) || !chain.configure(config)) continue;
            announced_ = sdp;
            udp_config_ = udp;
            second_config_ = second;
            config_ = config;
            close();
            return open_sockets();
        }
        return true;
    }

    UdpInput first_;
    UdpInput other_;
    UdpInputConfig udp_config_;
    UdpInputConfig second_config_;
    AudioChainConfig config_;
    NetworkOptions options_;
    std::string announced_;
    int rtcp_ = -1;
    int sap_ = -1;
    SenderReport sender_report_;
    sockaddr_in sender_{};
    bool have_sr_ = false;
    std::uint64_t sr_us_ = 0;
    std::uint64_t report_us_ = 0;
    std::uint64_t last_lost_ = 0;
    std::uint64_t last_expected_ = 0;
};

}  // namespace nexuswave
