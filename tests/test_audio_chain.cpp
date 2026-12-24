// NEXUSWAVE-NODE-IP-MPX - RTP packets through the whole chain to the composite of the real MPX generator, on a PC.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

#include "../core/audio_chain.hpp"
#include "../core/audio_input_config.hpp"
#include "../core/udp_input.hpp"
#include "rtp_tone.hpp"

using nexuswave::AudioChain;
using nexuswave::AudioChainConfig;
using nexuswave::RtpStatus;
using nexuswave::UdpInput;
using nexuswave::UdpInputConfig;

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

constexpr std::size_t kBlock = 1920;  // 10 ms of composite at 192 kHz

// Amplitude of one frequency in the composite.
double amplitude(const std::vector<float>& signal, double hz) {
    double real = 0.0;
    double imaginary = 0.0;
    for (std::size_t i = 0; i < signal.size(); ++i) {
        const double phase = 2.0 * 3.14159265358979323846 * hz * static_cast<double>(i) / 192000.0;
        real += signal[i] * std::cos(phase);
        imaginary += signal[i] * std::sin(phase);
    }
    return 2.0 * std::hypot(real, imaginary) / static_cast<double>(signal.size());
}

// One second of 10 ms packets; returns the last half second of composite.
template <class Deliver>
std::vector<float> run(AudioChain& chain, Deliver deliver) {
    std::vector<float> tail;
    std::vector<float> block(kBlock);
    for (std::uint32_t n = 0; n < 100; ++n) {
        deliver(tone_packet(n));
        CHECK(chain.render(block.data(), block.size()));
        if (n >= 50) {
            tail.insert(tail.end(), block.begin(), block.end());
        }
    }
    return tail;
}

void check_composite(const std::vector<float>& composite) {
    // 0.5 of tone on both channels, 50 us of pre-emphasis at 1 kHz, the share left by pilot and RDS.
    const double expected = 0.5 * 1.048 * (1.0 - 0.09 - 2.0 / 75.0);
    CHECK(std::fabs(amplitude(composite, 1000.0) - expected) < 0.02);
    CHECK(std::fabs(amplitude(composite, 19000.0) - 0.09) < 0.005);
}

}  // namespace

static void test_packets_become_composite() {
    AudioChain chain;
    float sample = 0.0F;
    CHECK(!chain.render(&sample, 1));
    const auto first = tone_packet(0);
    CHECK(chain.on_datagram(first.data(), first.size()) == RtpStatus::kNotConfigured);
    CHECK(chain.configure(AudioChainConfig{}));
    const auto composite = run(chain, [&](const std::vector<std::uint8_t>& packet) {
        CHECK(chain.on_datagram(packet.data(), packet.size()) == RtpStatus::kOk);
    });
    check_composite(composite);
    CHECK(chain.rtp_counters().packets == 100);
    CHECK(chain.buffer().counters().underruns == 0);
    CHECK(chain.buffer().counters().dropped == 0);
    // Only the first fill of the buffer (60 ms) is missing.
    CHECK(chain.generator().counters().underrun < 192 * 70);

    // The stream stops: the audio goes silent and the pilot stays.
    std::vector<float> block(192000 / 2);
    CHECK(chain.render(block.data(), block.size()));
    CHECK(chain.render(block.data(), block.size()));
    CHECK(amplitude(block, 1000.0) < 0.001);
    CHECK(std::fabs(amplitude(block, 19000.0) - 0.09) < 0.005);
}

static void test_a_refused_configuration_changes_nothing() {
    AudioChain chain;
    CHECK(chain.configure(AudioChainConfig{}));
    AudioChainConfig bad;
    bad.buffer.sample_rate = 32000;
    CHECK(!chain.configure(bad));
    bad = AudioChainConfig{};
    bad.rtp.bits = 20;
    CHECK(!chain.configure(bad));
    bad = AudioChainConfig{};
    bad.mpx.sample_rate = 48000;
    CHECK(!chain.configure(bad));
    check_composite(run(chain, [&](const std::vector<std::uint8_t>& packet) { chain.on_datagram(packet.data(), packet.size()); }));
}

static void test_receiving_and_rendering_in_two_threads() {
    AudioChain chain;
    CHECK(chain.configure(AudioChainConfig{}));
    std::thread network([&] {
        for (std::uint32_t n = 0; n < 200; ++n) {
            const auto packet = tone_packet(n);
            chain.on_datagram(packet.data(), packet.size());
            std::this_thread::yield();
        }
    });
    std::vector<float> block(kBlock);
    for (int n = 0; n < 200; ++n) {
        CHECK(chain.render(block.data(), block.size()));
    }
    network.join();
    CHECK(chain.rtp_counters().packets == 200);
}

static void test_the_configuration_file() {
    std::ifstream file(AUDIO_INPUT_CONF);
    std::stringstream text;
    text << file.rdbuf();
    UdpInputConfig udp;
    UdpInputConfig second;
    AudioChainConfig config;
    CHECK(!text.str().empty());
    CHECK(nexuswave::parse_audio_input_config(text.str(), udp, second, config));
    CHECK(!second.listen && second.port == 5006 && config.protection.wait_ms == 0 && !config.protection.fec);
    CHECK(!udp.listen && udp.port == 5004 && udp.bind_address == "127.0.0.1");
    CHECK(config.buffer.sample_rate == 48000 && config.rtp.bits == 24 && !config.mpx.limiter.enabled);
    for (const char* bad : {"udp_listen = yes", "udp_port = 70000", "udp_bind = here", "rtp_bits = 20", "nothing = 1",
                            "udp_port = 1\nudp_port = 2", "udp_port", "target_ms = -1"}) {
        CHECK(!nexuswave::parse_audio_input_config(bad, udp, second, config));
    }
    // Unsafe addresses and ports, and two paths that cannot work.
    for (const char* bad : {"udp_bind = 0.0.0.0", "udp_bind = 8.8.8.8", "udp_bind = 224.0.0.1", "udp_bind = 255.255.255.255",
                            "udp_bind_b = 100.64.0.1", "udp_source = 1.1.1.1", "udp_source = 0.0.0.0", "udp_port = 80",
                            "udp_port = 0", "udp_port_b = 1023", "path_b = on",
                            "path_b = on\nreorder_wait_ms = 20\nudp_port_b = 5004", "fec = maybe",
                            "fec_payload_type = 200"}) {
        CHECK(!nexuswave::parse_audio_input_config(bad, udp, second, config));
    }
    CHECK(!second.listen && udp.bind_address == "127.0.0.1" && config.protection.wait_ms == 0);
    CHECK(udp.port == 5004);
    CHECK(nexuswave::parse_audio_input_config(
        "udp_bind = 0.0.0.0\nudp_any_interface = on\npath_b = on\nreorder_wait_ms = 30\nfec = on\nudp_source = 192.168.1.20",
        udp, second, config));
    CHECK(udp.any_interface && second.listen && config.protection.fec && udp.source == "192.168.1.20");

    AudioChain chain;
    AudioChainConfig bad;
    bad.protection.wait_ms = bad.buffer.target_ms;  // a wait as long as the audio held
    CHECK(!chain.configure(bad));
    bad = AudioChainConfig{};
    bad.protection.fec = true;  // parity without a wait
    CHECK(!chain.configure(bad));
    bad.protection.wait_ms = 30;
    bad.protection.fec_payload_type = bad.rtp.payload_type;
    CHECK(!chain.configure(bad));
}

static void test_the_sender_of_a_datagram_is_checked() {
    AudioChain chain;
    CHECK(chain.configure(AudioChainConfig{}));
    UdpInput input;
    UdpInputConfig config;
    config.listen = true;
    config.port = 0;
    config.bind_address = "0.0.0.0";
    CHECK(!input.open(config));  // all interfaces only when asked for
    config.bind_address = "8.8.8.8";
    CHECK(!input.open(config));
    config.bind_address = "127.0.0.1";
    config.port = 514;
    CHECK(!input.open(config));
    config.port = 0;
    config.source = "192.168.77.1";  // the sender of this test is another one
    CHECK(input.open(config));
    const int sender = ::socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(input.port());
    CHECK(inet_pton(AF_INET, "127.0.0.1", &to.sin_addr) == 1);
    const auto packet = tone_packet(0);
    CHECK(::sendto(sender, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) > 0);
    for (int tries = 0; input.refused_senders() == 0 && tries < 1000; ++tries) {
        input.poll(chain);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(input.refused_senders() == 1 && chain.rtp_counters().packets == 0);
    ::close(sender);
}

static void test_datagrams_from_a_socket() {
    AudioChain chain;
    CHECK(chain.configure(AudioChainConfig{}));
    UdpInput input;
    UdpInputConfig config;
    CHECK(!input.open(config));  // off by default
    config.listen = true;
    config.port = 0;
    CHECK(input.open(config));
    const int sender = ::socket(AF_INET, SOCK_DGRAM, 0);
    CHECK(sender >= 0);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(input.port());
    CHECK(inet_pton(AF_INET, "127.0.0.1", &to.sin_addr) == 1);
    const auto send = [&](const std::vector<std::uint8_t>& packet) {
        CHECK(::sendto(sender, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) ==
              static_cast<long>(packet.size()));
    };
    check_composite(run(chain, [&](const std::vector<std::uint8_t>& packet) {
        send(packet);
        std::size_t taken = 0;
        for (int tries = 0; taken == 0 && tries < 1000; ++tries) {
            taken = input.poll(chain);
            if (taken == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        CHECK(taken == 1);
    }));
    CHECK(chain.rtp_counters().packets == 100);
    send(std::vector<std::uint8_t>(UdpInput::kMaxDatagram + 100, 0));
    for (int tries = 0; input.oversized() == 0 && tries < 1000; ++tries) {
        input.poll(chain);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(input.oversized() == 1);
    CHECK(chain.rtp_counters().rejected == 0);
    ::close(sender);
    input.close();
    CHECK(!input.is_open() && input.poll(chain) == 0);
}

// The stream of an AES67 description goes into the settings, and a multicast group is joined on the loopback.
static void test_a_multicast_stream_from_its_description() {
    nexuswave::SdpStream stream;
    CHECK(nexuswave::parse_sdp("v=0\nc=IN IP4 239.69.11.44/1\nm=audio 5004 RTP/AVP 96\na=rtpmap:96 L24/48000/2\n", stream));
    UdpInputConfig udp;
    AudioChainConfig config;
    CHECK(!nexuswave::apply_sdp(stream, udp, config));  // multicast is off as delivered
    udp.multicast = true;
    CHECK(nexuswave::apply_sdp(stream, udp, config));
    CHECK(udp.group == "239.69.11.44" && udp.port == 5004 && !udp.listen);
    for (const char* refused : {"224.0.0.1", "8.8.8.8", "255.255.255.255"}) {
        nexuswave::SdpStream other = stream;
        other.connection = refused;
        CHECK(!nexuswave::apply_sdp(other, udp, config));
        UdpInputConfig direct;
        direct.group = refused;
        CHECK(!nexuswave::udp_addresses_are_safe(direct));
    }
    CHECK(udp.group == "239.69.11.44");

    AudioChain chain;
    CHECK(chain.configure(config));
    UdpInput input;
    udp.listen = true;
    udp.port = 0;
    CHECK(input.open(udp));
    const int sender = ::socket(AF_INET, SOCK_DGRAM, 0);
    in_addr loopback{};
    CHECK(inet_pton(AF_INET, "127.0.0.1", &loopback) == 1);
    CHECK(::setsockopt(sender, IPPROTO_IP, IP_MULTICAST_IF, &loopback, sizeof(loopback)) == 0);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(input.port());
    CHECK(inet_pton(AF_INET, "239.69.11.44", &to.sin_addr) == 1);
    const auto packet = tone_packet(0);
    CHECK(::sendto(sender, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) > 0);
    for (int tries = 0; chain.rtp_counters().packets == 0 && tries < 1000; ++tries) {
        input.poll(chain);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(chain.rtp_counters().packets == 1);
    ::close(sender);
}

static void test_the_switches_of_the_network_features() {
    UdpInputConfig udp;
    UdpInputConfig second;
    AudioChainConfig config;
    CHECK(!udp.listen && !udp.multicast && config.measure_jitter);
    CHECK(nexuswave::parse_audio_input_config("multicast = on\nudp_group = 239.69.1.1\njitter_stats = off\n", udp, second,
                                              config));
    CHECK(udp.multicast && second.multicast && udp.group == "239.69.1.1" && !config.measure_jitter && !udp.listen);
    CHECK(!nexuswave::parse_audio_input_config("multicast = yes\n", udp, second, config));
    CHECK(!nexuswave::parse_audio_input_config("udp_group = 224.1.1.1\n", udp, second, config));
    AudioChain chain;
    CHECK(chain.configure(config));
    for (int i = 0; i < 20; ++i) {
        const auto packet = tone_packet(i);
        chain.on_datagram(packet.data(), packet.size(), 0, 1000000 + static_cast<std::uint64_t>(i) * 17000);
    }
    CHECK(chain.jitter_us() == 0.0);
    config.measure_jitter = true;
    CHECK(chain.configure(config));
    for (int i = 0; i < 20; ++i) {
        const auto packet = tone_packet(i);
        chain.on_datagram(packet.data(), packet.size(), 0, 1000000 + static_cast<std::uint64_t>(i) * 17000);
    }
    CHECK(chain.jitter_us() > 0.0);
}

// Two sockets, the same stream on both; each path loses a different third of the packets.
static void test_two_paths_through_sockets() {
    AudioChainConfig chain_config;
    chain_config.protection.wait_ms = 30;
    AudioChain chain;
    CHECK(chain.configure(chain_config));
    UdpInput inputs[2];
    sockaddr_in to[2]{};
    for (int path = 0; path < 2; ++path) {
        UdpInputConfig config;
        config.listen = true;
        config.port = 0;
        CHECK(inputs[path].open(config));
        to[path].sin_family = AF_INET;
        to[path].sin_port = htons(inputs[path].port());
        CHECK(inet_pton(AF_INET, "127.0.0.1", &to[path].sin_addr) == 1);
    }
    const int sender = ::socket(AF_INET, SOCK_DGRAM, 0);
    std::uint32_t n = 0;
    check_composite(run(chain, [&](const std::vector<std::uint8_t>& packet) {
        const std::uint64_t now = std::uint64_t{n} * 10000;
        for (int path = 0; path < 2; ++path) {
            if (n > 0 && n % 3 == static_cast<std::uint32_t>(path)) {
                continue;
            }
            ::sendto(sender, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&to[path]), sizeof(to[path]));
            std::size_t taken = 0;
            for (int tries = 0; taken == 0 && tries < 1000; ++tries) {
                taken = inputs[path].poll(chain, 32, static_cast<std::size_t>(path), now);
                if (taken == 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            }
            CHECK(taken == 1);
        }
        chain.poll(now);
        ++n;
    }));
    CHECK(chain.rtp_counters().packets == 100 && chain.rtp_counters().lost == 0);
    CHECK(chain.protector().counters().lost == 0);
    CHECK(chain.protector().path_alive(0, std::uint64_t{n} * 10000) && chain.protector().path_alive(1, std::uint64_t{n} * 10000));
    ::close(sender);
}

static void test_the_audio_processor_in_the_chain() {
    UdpInputConfig udp;
    UdpInputConfig second;
    AudioChainConfig config;
    CHECK(!config.process);
    CHECK(nexuswave::parse_audio_input_config("processor = speech", udp, second, config));
    CHECK(config.process && config.processor.agc.enabled);
    CHECK(!nexuswave::parse_audio_input_config("processor = loud", udp, second, config));
    AudioChain chain;
    CHECK(chain.configure(config));
    const std::vector<float> composite = run(chain, [&](const std::vector<std::uint8_t>& packet) {
        CHECK(chain.on_datagram(packet.data(), packet.size()) == RtpStatus::kOk);
    });
    CHECK(amplitude(composite, 19000.0) > 0.08 && amplitude(composite, 1000.0) > 0.05);
    CHECK(nexuswave::parse_audio_input_config("processor = off", udp, second, config));
    CHECK(!config.process);
}

int main() {
    test_the_audio_processor_in_the_chain();
    test_packets_become_composite();
    test_a_refused_configuration_changes_nothing();
    test_receiving_and_rendering_in_two_threads();
    test_the_configuration_file();
    test_datagrams_from_a_socket();
    test_the_sender_of_a_datagram_is_checked();
    test_two_paths_through_sockets();
    test_a_multicast_stream_from_its_description();
    test_the_switches_of_the_network_features();
    std::printf(failures == 0 ? "OK\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
