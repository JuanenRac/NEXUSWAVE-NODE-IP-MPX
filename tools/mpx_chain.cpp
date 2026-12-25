// NEXUSWAVE-NODE-IP-MPX - the whole chain on a computer: audio from a tone, a file or RTP, the audio processor, stereo and
// RDS, the MPX composite, and from there the standard output, a file or a sound device.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
//   mpx_chain [--config FILE] [--rtp-config FILE] [--sdp FILE] [--link FILE [--link-password-file FILE]] [--rds-file FILE]
//             [--set key=value ...]
//
// --link joins the chain to the MQTT broker of this computer as a node of NEXUSWAVE-SERVER, so that the RDS settings
// edited in NEXUSWAVE-STUDIO (the order rds.apply) reach the modulator; --rds-file keeps the last ones accepted. The
// file of --link has the keys node_id, port and user.
//
// The keys are those of config/chain_run.conf. It works on samples in memory: nothing is transmitted and no output is
// used unless it is asked for. NEXUSWAVE-NODE-MONITOR measures the composite:
//
//   mpx_chain --set output=- | mpx_monitor --file - --rate 192000 --simulated

#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <sys/timex.h>

#include "../core/audio_chain.hpp"
#include "../core/audio_input_config.hpp"
#include "../core/ip_mpx_link_app.hpp"
#include "../core/loopback_mqtt.hpp"
#include "../core/network_session.hpp"
#include "../core/utc_feed.hpp"
#endif
#include "../core/chain_meters.hpp"
#include "../core/chain_status.hpp"
#include "../core/dsp/mpx_generator.hpp"
#include "../core/dsp/processor_profile.hpp"
#include "../core/dsp/rate_converter.hpp"
#include "../core/mpx_analyzer.hpp"
#include "../core/processed_source.hpp"

namespace {

using nexuswave::dsp::StereoFrame;

constexpr std::uint32_t kRate = 192000;
constexpr std::size_t kBlock = kRate / 100;  // 10 ms

int fail(const std::string& why) {
    std::fprintf(stderr, "mpx_chain: %s\n", why.c_str());
    return 2;
}

// 1 kHz on the left and 440 Hz on the right: a made-up programme.
class ToneSource final : public nexuswave::dsp::AudioSource {
public:
    std::uint32_t sample_rate() const override { return 48000; }
    std::size_t read(StereoFrame* frames, std::size_t count) override {
        constexpr double two_pi = 6.28318530717958647692;
        for (std::size_t i = 0; i < count; ++i, ++index_) {
            const double time = static_cast<double>(index_) / 48000.0;
            frames[i].left = static_cast<float>(0.5 * std::sin(two_pi * 1000.0 * time));
            frames[i].right = static_cast<float>(0.3 * std::sin(two_pi * 440.0 * time));
        }
        return count;
    }

private:
    unsigned long long index_ = 0;
};

// A WAV file (PCM 16 or 24 bits, or 32-bit float; mono or stereo) or raw s16le stereo at 48 kHz.
class FileSource final : public nexuswave::dsp::AudioSource {
public:
    bool open(const std::string& path, bool wav, bool loop, std::string& error) {
        loop_ = loop;
        if (path == "-") {
            if (wav) {
                error = "a WAV file cannot be read from the standard input: use input = pcm";
                return false;
            }
#ifdef _WIN32
            _setmode(_fileno(stdin), _O_BINARY);
#endif
            stream_ = &std::cin;
            loop_ = false;
            return true;
        }
        file_.open(path, std::ios::binary);
        if (!file_) {
            error = "cannot read " + path;
            return false;
        }
        stream_ = &file_;
        if (!wav) {
            return true;
        }
        unsigned char head[12] = {};
        if (!take(head, 12) || std::memcmp(head, "RIFF", 4) != 0 || std::memcmp(head + 8, "WAVE", 4) != 0) {
            error = path + " is not a WAV file";
            return false;
        }
        bool format = false;
        for (;;) {
            unsigned char chunk[8] = {};
            if (!take(chunk, 8)) {
                error = path + " has no audio";
                return false;
            }
            const std::uint32_t size = number(chunk + 4, 4);
            if (std::memcmp(chunk, "data", 4) == 0) {
                if (!format) {
                    error = path + " has no format before its audio";
                    return false;
                }
                start_ = file_.tellg();
                length_ = size;
                left_ = size;
                return true;
            }
            std::uint32_t skip = size + (size & 1U);
            if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16 && size <= 64) {
                unsigned char body[65] = {};
                if (!take(body, skip)) {
                    error = path + " is cut short";
                    return false;
                }
                std::uint32_t kind = number(body, 2);
                if (kind == 0xFFFE && size >= 40) {
                    kind = number(body + 24, 2);
                }
                channels_ = number(body + 2, 2);
                rate_ = number(body + 4, 4);
                bits_ = number(body + 14, 2);
                floating_ = kind == 3;
                format = (channels_ == 1 || channels_ == 2) &&
                         ((kind == 1 && (bits_ == 16 || bits_ == 24)) || (kind == 3 && bits_ == 32)) &&
                         nexuswave::dsp::RateConverter::rates_are_supported(rate_, kRate);
                if (!format) {
                    error = path + ": only 16 or 24 bit PCM or 32 bit float, mono or stereo, 44100, 48000, 88200 or 96000 Hz";
                    return false;
                }
                skip = 0;
            }
            file_.seekg(skip, std::ios::cur);
        }
    }

    bool finished() const { return finished_; }
    std::uint32_t sample_rate() const override { return rate_; }

    std::size_t read(StereoFrame* frames, std::size_t count) override {
        const std::size_t width = bits_ / 8;
        std::size_t done = 0;
        bool rewound = false;
        while (done < count && !finished_) {
            unsigned char raw[8] = {};
            const std::size_t bytes = width * channels_;
            if ((length_ > 0 && left_ < bytes) || !take(raw, bytes)) {
                if (!loop_ || rewound) {
                    finished_ = true;
                    break;
                }
                rewound = true;
                stream_->clear();
                stream_->seekg(start_);
                left_ = length_;
                continue;
            }
            rewound = false;
            if (length_ > 0) {
                left_ -= static_cast<std::uint32_t>(bytes);
            }
            frames[done].left = value(raw);
            frames[done].right = channels_ == 2 ? value(raw + width) : frames[done].left;
            ++done;
        }
        return done;
    }

private:
    bool take(unsigned char* to, std::size_t bytes) {
        stream_->read(reinterpret_cast<char*>(to), static_cast<std::streamsize>(bytes));
        return static_cast<std::size_t>(stream_->gcount()) == bytes;
    }

    static std::uint32_t number(const unsigned char* at, int bytes) {
        std::uint32_t result = 0;
        for (int i = bytes - 1; i >= 0; --i) {
            result = (result << 8) | at[i];
        }
        return result;
    }

    float value(const unsigned char* at) const {
        if (floating_) {
            const std::uint32_t bits = number(at, 4);
            float result = 0.0F;
            std::memcpy(&result, &bits, sizeof(result));
            return result;
        }
        const std::uint32_t raw = number(at, static_cast<int>(bits_ / 8)) << (32 - bits_);
        return static_cast<float>(static_cast<std::int32_t>(raw) / 2147483648.0);
    }

    std::ifstream file_;
    std::istream* stream_ = nullptr;
    std::streampos start_ = 0;
    std::uint32_t length_ = 0;  // bytes of audio in a WAV file; 0 for raw audio
    std::uint32_t left_ = 0;
    std::uint32_t rate_ = 48000;
    std::uint32_t channels_ = 2;
    std::uint32_t bits_ = 16;
    bool floating_ = false;
    bool loop_ = false;
    bool finished_ = false;
};

using Settings = std::map<std::string, std::string>;

bool read_text(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream text;
    text << file.rdbuf();
    out = text.str();
    return true;
}

std::string trimmed(const std::string& text) { return nexuswave::dsp::detail::trimmed(text); }

// Takes "key = value" into the settings; only the keys that are already there are accepted.
bool take_setting(Settings& settings, const std::string& line) {
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos) {
        return false;
    }
    const auto at = settings.find(trimmed(line.substr(0, equals)));
    if (at == settings.end()) {
        return false;
    }
    at->second = trimmed(line.substr(equals + 1));
    return true;
}

bool whole_number(const std::string& text, unsigned long& out) {
    if (text.empty() || text.size() > 9 || text.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    out = std::strtoul(text.c_str(), nullptr, 10);
    return true;
}

// Where the composite goes: a stream (file or standard output), a sound device, both or neither.
class Outputs {
public:
    ~Outputs() {
        if (file_ != nullptr && file_ != stdout) {
            std::fclose(file_);
        }
#ifndef _WIN32
        if (device_ != nullptr) {
            pclose(device_);
        }
#endif
    }

    bool open(const std::string& output, const std::string& device, std::string& error) {
        if (output == "-") {
#ifdef _WIN32
            _setmode(_fileno(stdout), _O_BINARY);
#endif
            file_ = stdout;
        } else if (output != "off" && !output.empty()) {
            file_ = std::fopen(output.c_str(), "wb");
            if (file_ == nullptr) {
                error = "cannot write " + output;
                return false;
            }
        }
        if (device == "off" || device.empty()) {
            return true;
        }
#ifdef _WIN32
        error = "a sound device is only supported on Linux";
        return false;
#else
        if (device.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:,=_.-") != std::string::npos) {
            error = "the device name has characters that are not accepted";
            return false;
        }
        const std::string command = "aplay -q -t raw -f FLOAT_LE -c 1 -r " + std::to_string(kRate) + " -D " + device;
        device_ = popen(command.c_str(), "w");
        if (device_ == nullptr) {
            error = "aplay could not be started";
            return false;
        }
        return true;
#endif
    }

    bool has_device() const { return device_ != nullptr; }

    // False when a reader has gone or a disk is full.
    bool write(const float* samples, std::size_t count) {
        for (std::FILE* to : {file_, device_}) {
            if (to != nullptr && (std::fwrite(samples, sizeof(float), count, to) != count || std::fflush(to) != 0)) {
                return false;
            }
        }
        return true;
    }

private:
    std::FILE* file_ = nullptr;
    std::FILE* device_ = nullptr;
};

#ifndef _WIN32
// The text of the last accepted order, written whole or not at all.
class FileRdsStore final : public nexuswave::dsp::RdsStore {
public:
    explicit FileRdsStore(std::string path) : path_(std::move(path)) {}

    bool load(std::string& out) override { return read_text(path_, out) && out.size() <= nexuswave::dsp::kRdsMaxFileBytes; }

    bool save(const std::string& text) override {
        const std::string draft = path_ + ".new";
        std::ofstream file(draft, std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
        return !file.fail() && std::rename(draft.c_str(), path_.c_str()) == 0;
    }

private:
    std::string path_;
};

// Whether the clock of the computer follows a time server.
bool clock_is_synchronised() {
    struct timex state {};
    const int result = adjtimex(&state);
    return result != -1 && result != TIME_ERROR;
}

std::uint64_t milliseconds_of(std::chrono::nanoseconds since) {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(since).count());
}
#endif

// Half hours between UTC and the time of this computer, for the clock time of the settings of the file.
int local_offset_half_hours() {
    const std::time_t now = std::time(nullptr);
    std::tm utc = *std::gmtime(&now);
    utc.tm_isdst = -1;
    const double seconds = std::difftime(now, std::mktime(&utc));
    return static_cast<int>(std::lround(seconds / 1800.0));
}

void say_rds(const nexuswave::dsp::RdsConfig& config, const char* from) {
    std::fprintf(stderr, "mpx_chain: RDS settings in use (%s): pi=%04X ps=\"%s\" radiotext=\"%s\" clock_time=%s\n", from,
                 static_cast<unsigned>(config.pi), (config.scroll ? config.scroll_text : config.ps).c_str(),
                 config.radio_text.c_str(), config.clock ? "on" : "off");
}

}  // namespace

int main(int argc, char** argv) {
    std::string link_path;
    std::string link_password_path;
    std::string rds_path;
    std::string config_path = "config/chain_run.conf";
    std::string rtp_path = "config/audio_input.conf";
    std::string sdp_path;
    std::vector<std::string> overrides;
    for (int i = 1; i < argc; i += 2) {
        const std::string name = argv[i];
        if (i + 1 >= argc || (name != "--config" && name != "--rtp-config" && name != "--set" && name != "--link" &&
                              name != "--link-password-file" && name != "--rds-file" && name != "--sdp")) {
            return fail("usage: mpx_chain [--config FILE] [--rtp-config FILE] [--sdp FILE] [--link FILE [--link-password-file FILE]] "
                        "[--rds-file FILE] [--set key=value ...]");
        }
        if (name == "--link") {
            link_path = argv[i + 1];
        } else if (name == "--link-password-file") {
            link_password_path = argv[i + 1];
        } else if (name == "--rds-file") {
            rds_path = argv[i + 1];
        } else if (name == "--config") {
            config_path = argv[i + 1];
        } else if (name == "--sdp") {
            sdp_path = argv[i + 1];
        } else if (name == "--rtp-config") {
            rtp_path = argv[i + 1];
        } else {
            overrides.emplace_back(argv[i + 1]);
        }
    }

    Settings settings{{"input", "tone"},       {"file", ""},      {"loop", "off"},    {"processor", "safe"},
                      {"pre_emphasis_us", "50"}, {"rds_pi", ""},  {"rds_ps", ""},     {"rds_text", ""},
                      {"rds_clock", "on"},  {"output", "off"},       {"device", "off"}, {"seconds", "0"},   {"report_s", "10"},
                      {"meters_ms", "500"}, {"silence_dbfs", "-60"}};
    std::string text;
    if (!read_text(config_path, text)) {
        return fail("cannot read " + config_path);
    }
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        line = trimmed(line.substr(0, line.find('#')));
        if (!line.empty() && !take_setting(settings, line)) {
            return fail(config_path + ": not accepted: " + line);
        }
    }
    for (const std::string& line : overrides) {
        if (!take_setting(settings, line)) {
            return fail("not accepted: " + line);
        }
    }

    const std::string input = settings["input"];
    unsigned long seconds = 0;
    unsigned long report = 0;
    unsigned long emphasis = 0;
    if (!whole_number(settings["seconds"], seconds) || !whole_number(settings["report_s"], report) || report == 0 ||
        !whole_number(settings["pre_emphasis_us"], emphasis) || (emphasis != 50 && emphasis != 75)) {
        return fail("seconds, report_s or pre_emphasis_us is not accepted");
    }
    if (input != "tone" && input != "wav" && input != "pcm" && input != "rtp") {
        return fail("input must be tone, wav, pcm or rtp");
    }
    const bool to_file = settings["output"] != "off" && settings["output"] != "-" && !settings["output"].empty();
    if (to_file && seconds == 0) {
        return fail("a file as output needs seconds above 0");
    }
    unsigned long meters_ms = 0;
    unsigned long silence_below = 0;
    const std::string& silence_text = settings["silence_dbfs"];
    if (!whole_number(settings["meters_ms"], meters_ms) || (meters_ms != 0 && (meters_ms < 250 || meters_ms > 60000)) ||
        meters_ms % 10 != 0 || silence_text.size() < 2 || silence_text[0] != '-' ||
        !whole_number(silence_text.substr(1), silence_below) || silence_below > 119) {
        return fail("meters_ms is 0 or 250 to 60000 in steps of 10, and silence_dbfs -1 to -119");
    }
    const double silence_dbfs = -static_cast<double>(silence_below);
    nexuswave::StereoMeter input_meter;
    nexuswave::MpxAnalyzer analyzer;
    analyzer.configure(kRate);

    nexuswave::dsp::ProcessorProfile profile;
    const bool process = settings["processor"] != "off";
    if (process && !nexuswave::dsp::built_in_profile(settings["processor"], profile)) {
        return fail("processor must be off, safe, speech or music");
    }

    nexuswave::dsp::MpxConfig mpx;
    mpx.sample_rate = kRate;
    mpx.pre_emphasis_us = static_cast<double>(emphasis);

    nexuswave::dsp::MpxGenerator local;
    nexuswave::dsp::MpxGenerator* generator = &local;
    local.configure(mpx);

    ToneSource tone;
    FileSource file;
    std::unique_ptr<nexuswave::MeteredSource> metered;
    std::unique_ptr<nexuswave::ProcessedSource> processed;
    std::unique_ptr<nexuswave::dsp::RateConvertingSource> converted;
#ifndef _WIN32
    nexuswave::AudioChain chain;
    nexuswave::NetworkSession session;
    nexuswave::PtpSocket ptp;
    std::atomic<bool> ptp_runs{false};
    std::thread ptp_thread;
    const auto monotonic_us = [] {
        return static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                             std::chrono::steady_clock::now().time_since_epoch())
                                             .count());
    };
    struct Stop {
        std::atomic<bool>& runs;
        std::thread& thread;
        ~Stop() {
            runs = false;
            if (thread.joinable()) thread.join();
        }
    } stop_ptp{ptp_runs, ptp_thread};
#endif
    const bool network = input == "rtp";
    if (!sdp_path.empty() && !network) {
        return fail("--sdp needs input = rtp");
    }
    std::string error;
    if (network) {
#ifdef _WIN32
        return fail("input = rtp is only supported on Linux");
#else
        nexuswave::UdpInputConfig udp_config;
        nexuswave::UdpInputConfig second_config;
        nexuswave::AudioChainConfig config;
        nexuswave::NetworkOptions options;
        if (!read_text(rtp_path, text) ||
            !nexuswave::parse_audio_input_config(text, udp_config, second_config, config, &options)) {
            return fail("cannot use " + rtp_path);
        }
        udp_config.listen = true;
        if (!sdp_path.empty()) {
            // The description of the sender overrides the format, the port and the group of the settings.
            nexuswave::SdpStream stream;
            if (!read_text(sdp_path, text) || !nexuswave::parse_sdp(text, stream) ||
                !nexuswave::apply_sdp(stream, udp_config, config, &second_config)) {
                return fail("cannot use " + sdp_path + " (a multicast group needs multicast = on in " + rtp_path + ")");
            }
            std::fprintf(stderr, "mpx_chain: SDP \"%s\": L%u/%u/%u port %u%s; clock reference %s\n", stream.name.c_str(),
                         static_cast<unsigned>(stream.bits), static_cast<unsigned>(stream.sample_rate),
                         static_cast<unsigned>(stream.channels), static_cast<unsigned>(stream.port),
                         stream.duplicated ? ", duplicated" : "",
                         options.ptp ? "followed by PTP in software" : "not followed (ptp = off)");
        }
        config.mpx.pre_emphasis_us = mpx.pre_emphasis_us;
        config.process = process;
        config.processor = profile.settings;
        chain.set_input_meter(&input_meter);
        if (!session.open(chain, udp_config, second_config, config, options)) {
            return fail("the settings of " + rtp_path + " are not valid or a port could not be opened");
        }
        std::fprintf(stderr, "mpx_chain: listening for RTP on %s:%u\n", udp_config.bind_address.c_str(),
                     static_cast<unsigned>(session.port()));
        if (options.ptp) {
            // PTP time is told by a clock of its own: the group is joined on the interface of the audio.
            if (!ptp.open(udp_config.bind_address, options, {0x4E, 0x58, 0x57, 0xFF, 0xFE, 0x53, 0x49, 0x4D})) {
                return fail("the PTP ports could not be opened (319 and 320 need the permission of the system)");
            }
            ptp_runs = true;
            ptp_thread = std::thread([&] {
                while (ptp_runs) ptp.run_once(50, monotonic_us);
            });
        }
        generator = &chain.generator();
#endif
    } else {
        nexuswave::dsp::AudioSource* source = &tone;
        if (input != "tone") {
            if (!file.open(settings["file"], input == "wav", settings["loop"] == "on", error)) {
                return fail(error);
            }
            source = &file;
        }
        metered = std::make_unique<nexuswave::MeteredSource>(*source, input_meter);
        source = metered.get();
        if (process) {
            processed = std::make_unique<nexuswave::ProcessedSource>(*source, profile.settings);
            source = processed.get();
        }
        converted = std::make_unique<nexuswave::dsp::RateConvertingSource>(*source, kRate);
        if (!converted->valid()) {
            return fail("the rate of the audio is not supported");
        }
    }

    if (settings["rds_clock"] != "on" && settings["rds_clock"] != "off") {
        return fail("rds_clock must be on or off");
    }
    if (!settings["rds_pi"].empty()) {
        char* end = nullptr;
        const unsigned long pi = std::strtoul(settings["rds_pi"].c_str(), &end, 16);
        nexuswave::dsp::RdsConfig rds;
        rds.pi = static_cast<std::uint16_t>(pi);
        rds.pty = 10;
        rds.ps = settings["rds_ps"];
        rds.radio_text = settings["rds_text"];
        rds.clock = settings["rds_clock"] == "on";
        rds.clock_offset = local_offset_half_hours();
        if (*end != '\0' || pi == 0 || pi > 0xFFFF || !generator->rds().set_config(rds).empty()) {
            return fail("rds_pi, rds_ps or rds_text is not accepted");
        }
    }

#ifdef _WIN32
    if (!link_path.empty() || !rds_path.empty()) {
        return fail("--link and --rds-file are only supported on Linux");
    }
#else
    std::unique_ptr<FileRdsStore> rds_store;
    if (!rds_path.empty()) {
        rds_store = std::make_unique<FileRdsStore>(rds_path);
    }
    // It refuses the order to restart: whoever installed the program decides when it stops.
    nexuswave::IpMpxLinkApp app(rds_store.get(), "simulated_chain_no_transmitter", false);
    nexuswave::dsp::RdsConfig ordered;
    if (app.restore_rds() && app.take_rds(ordered)) {
        generator->rds().set_config(ordered);
    }
    std::unique_ptr<nexuswave::NodeLink> node;
    std::string node_id_of_link;
    std::unique_ptr<nexuswave::LoopbackMqtt> broker;
    const auto uptime = [] { return milliseconds_of(std::chrono::steady_clock::now().time_since_epoch()); };
    const auto wall = [] { return milliseconds_of(std::chrono::system_clock::now().time_since_epoch()); };
    if (!link_path.empty()) {
        Settings link{{"node_id", "ip-mpx-sim"}, {"port", "18883"}, {"user", ""}};
        if (!read_text(link_path, text)) {
            return fail("cannot read " + link_path);
        }
        std::istringstream rows(text);
        for (std::string line; std::getline(rows, line);) {
            line = trimmed(line.substr(0, line.find('#')));
            if (!line.empty() && !take_setting(link, line)) {
                return fail(link_path + ": not accepted: " + line);
            }
        }
        unsigned long port = 0;
        if (!nexuswave::link_node_id_is_valid(link["node_id"]) || !whole_number(link["port"], port) || port == 0 ||
            port > 65535) {
            return fail(link_path + ": node_id or port is not accepted");
        }
        std::string password;
        if (!link_password_path.empty() && !read_text(link_password_path, password)) {
            return fail("cannot read " + link_password_path);
        }
        // The password is one line of its file.
        password.erase(password.find_last_not_of(" \t\r\n") + 1);
        const std::string node_id = link["node_id"];
        node_id_of_link = node_id;
        broker = std::make_unique<nexuswave::LoopbackMqtt>(
            nexuswave::LoopbackMqtt::Settings{static_cast<std::uint16_t>(port), node_id, link["user"], password,
                                              "nexuswave/" + node_id + "/node/command"},
            [&node, uptime, wall] {
                std::fprintf(stderr, "mpx_chain: linked to the MQTT broker of this computer\n");
                node->on_connected(uptime(), wall());
            },
            [&node, uptime, wall](const std::string& topic, const std::string& payload, bool retained) {
                node->on_message(topic, payload, retained, uptime(), wall());
            });
        node = std::make_unique<nexuswave::NodeLink>(node_id, *broker, app);
    }
    nexuswave::UtcFeed time_feed;
    std::uint64_t ticked_ms = 0;
#endif
    if (generator->rds().configured()) {
        say_rds(generator->rds().config(), "at start");
    }

    Outputs outputs;
    if (!outputs.open(settings["output"], settings["device"], error)) {
        return fail(error);
    }
#ifndef _WIN32
    std::signal(SIGPIPE, SIG_IGN);
#endif
    std::fprintf(stderr,
                 "mpx_chain: SIMULATED chain (no transmitter): input=%s processor=%s pre_emphasis=%lu output=%s device=%s\n",
                 input.c_str(), settings["processor"].c_str(), emphasis, settings["output"].c_str(), settings["device"].c_str());

    // The clock of the computer sets the pace, unless a sound device does it or a file is being made.
    const bool paced = !outputs.has_device() && !to_file;
    std::vector<float> composite(kBlock);
    auto next = std::chrono::steady_clock::now();
    float peak = 0.0F;
    nexuswave::ChainMeter chain_meter;
    std::optional<nexuswave::InputLevels> heard;
    std::uint64_t clipped_seen = 0;
    const unsigned long long meter_blocks = meters_ms / 10;
    for (unsigned long long block = 0; seconds == 0 || block < seconds * 100ULL; ++block) {
#ifndef _WIN32
        if (broker) {
            const std::uint64_t at = uptime();
            broker->poll(at);
            if (broker->ready() && at - ticked_ms >= 1000) {
                node->tick(at, wall());
                ticked_ms = at;
            }
        }
        if (app.take_rds(ordered)) {
            generator->rds().set_config(ordered);
            say_rds(ordered, "order rds.apply");
        }
        const std::uint64_t utc = wall() / 1000;
        time_feed.update(*generator, clock_is_synchronised(), utc);
#endif
        if (network) {
#ifndef _WIN32
            const auto now = static_cast<std::uint64_t>(monotonic_us());
            if (ptp.is_open()) {
                const nexuswave::PtpState clock = ptp.state(monotonic_us());
                chain.set_clock(clock.locked, clock.offset_us);
            }
            if (!session.poll(chain, now)) {
                return fail("the ports of the announced session could not be opened");
            }
            // A file is written as fast as it goes: it has no playout time. The latency of a device is not subtracted.
            chain.render(composite.data(), composite.size(), to_file ? 0 : now);
#endif
        } else {
            generator->render(*converted, composite.data(), composite.size());
        }
        for (const float sample : composite) {
            peak = std::fabs(sample) > peak ? std::fabs(sample) : peak;
        }
        if (!outputs.write(composite.data(), composite.size())) {
            return fail("the output was closed");
        }
        chain_meter.observe(composite.data(), composite.size());
        analyzer.process(composite.data(), composite.size());
        // Every meters_ms: what came in and what went out. Sent to the server only when linked, marked as simulated.
        if (meter_blocks != 0 && (block + 1) % meter_blocks == 0) {
            const nexuswave::MpxReport measured = analyzer.finish_window();
            const nexuswave::dsp::MpxCounters& counted = generator->counters();
            nexuswave::ChainMeterReadings readings;
            readings.window_ms = static_cast<std::uint32_t>(meters_ms);
            readings.input = input_meter.take(silence_dbfs);
            heard = readings.input;
            // A configuration given again starts the counters from zero.
            const std::uint64_t clipped = counted.audio_clipped >= clipped_seen ? counted.audio_clipped - clipped_seen
                                                                                : counted.audio_clipped;
            clipped_seen = counted.audio_clipped;
            readings.mpx = nexuswave::MpxLevels{measured.deviation_khz, measured.pilot_percent, measured.rds_percent, clipped};
#ifndef _WIN32
            if (broker && broker->ready()) {
                const nexuswave::dsp::RdsConfig& rds_now = generator->rds().config();
                const bool has_rds = generator->rds().configured();
                // The status accepts printable ASCII only: any other letter of the name is shown as '?'.
                std::string ps = has_rds && !rds_now.scroll ? rds_now.ps : std::string();
                for (char& letter : ps) {
                    letter = letter >= 0x20 && letter <= 0x7E ? letter : '?';
                }
                const nexuswave::ChainStatus status = chain_meter.snapshot(
                    node_id_of_link, counted, generator->config().limiter,
                    network ? chain.stream_counters() : nexuswave::RtpCounters{},
                    network ? chain.buffer().correction_ppm() : 0.0, has_rds ? rds_now.pi : 0,
                    ps.substr(0, 8), wall());
                std::string plain;
                std::string full;
                if (nexuswave::chain_status_to_json(status, plain) &&
                    nexuswave::chain_status_with_meters(plain, true, readings, full)) {
                    broker->publish("nexuswave/" + node_id_of_link + "/chain", full, 1, true);
                }
            }
#endif
        }
        if ((block + 1) % (report * 100ULL) == 0) {
            const nexuswave::dsp::MpxCounters& counters = generator->counters();
            unsigned long long packets = 0;
            unsigned long long lost = 0;
            unsigned long long reordered = 0;
            unsigned long long duplicates = 0;
            double jitter_us = 0.0;
            char clock_text[128] = "ptp=off";
            unsigned long long underruns = 0;
            unsigned long long dropped = 0;
#ifndef _WIN32
            if (network) {
                reordered = chain.stream_counters().reordered;
                duplicates = chain.stream_counters().duplicates;
                jitter_us = chain.jitter_us();
                underruns = chain.buffer().counters().underruns;
                if (ptp.is_open()) {
                    const nexuswave::PtpState clock = ptp.state(monotonic_us());
                    std::snprintf(clock_text, sizeof clock_text, "ptp=%s ptp_delay_us=%lld link_transit_us=%.0f late=%llu",
                                  clock.locked ? "locked" : "searching", static_cast<long long>(clock.delay_us),
                                  chain.link_transit_us(), static_cast<unsigned long long>(chain.beyond_link_offset()));
                    if (chain.synchronised()) {
                        const std::size_t used = std::strlen(clock_text);
                        std::snprintf(clock_text + used, sizeof clock_text - used, " sync_us=%.0f", chain.sync_error_us());
                    }
                }
                dropped = chain.buffer().counters().dropped;
                packets = chain.stream_counters().packets;
                lost = chain.stream_counters().lost;
            }
#endif
#ifndef _WIN32
            const char* clock_state = time_feed.given() ? "synchronised" : "not_synchronised";
#else
            const char* clock_state = "not_synchronised";
#endif
            char input_text[64] = "no data";
            if (heard) {
                std::snprintf(input_text, sizeof input_text, "L %.1f R %.1f dBFS%s", heard->left.peak_dbfs,
                              heard->right.peak_dbfs, heard->silence ? " silence" : "");
            }
            std::fprintf(stderr,
                         "mpx_chain: SIMULATED t=%llus peak=%.1fkHz silent_frames=%llu clipped=%llu rtp_packets=%llu "
                         "rtp_lost=%llu rtp_reordered=%llu rtp_duplicates=%llu rtp_jitter_us=%.0f underruns=%llu dropped_frames=%llu %s clock=%s input=%s\n",
                         (block + 1) / 100ULL, peak * 75.0, static_cast<unsigned long long>(counters.underrun),
                         static_cast<unsigned long long>(counters.audio_clipped), packets, lost, reordered, duplicates,
                         jitter_us, underruns, dropped, clock_text, clock_state, input_text);
            peak = 0.0F;
        }
        if (paced) {
            next += std::chrono::milliseconds(10);
            std::this_thread::sleep_until(next);
        }
        if (input != "tone" && !network && file.finished()) {
            break;
        }
    }
    return 0;
}
