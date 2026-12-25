// NEXUSWAVE-NODE-IP-MPX - see chain_task.hpp. Not yet run on a board; whether the chip keeps real time is not known.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "chain_task.hpp"

#include <new>
#include <string>
#include <sys/time.h>
#include <vector>

#include "audio_input_config.hpp"
#include "esp_mac.h"
#include "network_session.hpp"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "utc_feed.hpp"

extern const char audio_input_start[] asm("_binary_audio_input_conf_start");

namespace nexuswave {
namespace {

constexpr const char* kTag = "nexuswave-chain";
constexpr std::int64_t kBlockUs = 10000;
constexpr std::int64_t kReportUs = 10 * 1000 * 1000;
constexpr std::int64_t kStateUs = 1000 * 1000;
// The chip has no battery for its clock: a later time than this one was given by the time server.
constexpr std::int64_t kClockIsSet = 1700000000;

struct Chain {
    AudioChain audio;
    NetworkSession network;
    PtpSocket ptp;
    NetworkOptions options;
    UdpInputConfig udp_config;
    UdpInputConfig second_config;
    AudioChainConfig config;
    IpMpxLinkApp* app = nullptr;
};

std::int64_t microseconds() { return esp_timer_get_time(); }

// The PTP messages are timed as they come: a task of its own that only waits for them.
void run_ptp(void* argument) {
    Chain& chain = *static_cast<Chain*>(argument);
    std::array<std::uint8_t, 6> mac = {};
    esp_read_mac(mac.data(), ESP_MAC_ETH);
    const std::array<std::uint8_t, 8> identity = {mac[0], mac[1], mac[2], 0xFF, 0xFE, mac[3], mac[4], mac[5]};
    for (;;) {
        // The group cannot be joined before the network is up: it is tried again every second.
        if (!chain.ptp.is_open() && !chain.ptp.open(chain.udp_config.bind_address, chain.options, identity)) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        chain.ptp.run_once(100, microseconds);
    }
}

void run(void* argument) {
    Chain& chain = *static_cast<Chain*>(argument);
    if (!chain.audio.configure(chain.config)) {
        ESP_LOGE(kTag, "the settings of the audio chain are not valid: it is not started");
        vTaskDelete(nullptr);
    }
    // A multicast group cannot be joined before the network is up: the ports are tried again every second.
    bool listening = chain.udp_config.listen &&
                     chain.network.open(chain.audio, chain.udp_config, chain.second_config, chain.config, chain.options);
    if (chain.udp_config.listen && !listening) ESP_LOGW(kTag, "the audio ports could not be opened yet");
    ESP_LOGI(kTag, "chain started, output off; audio port %s", listening ? "open" : "closed");
    std::vector<float> composite(chain.config.mpx.sample_rate / (1000000 / kBlockUs));
    std::int64_t next = esp_timer_get_time();
    std::int64_t report = next;
    std::int64_t state = next;
    std::int64_t retried = next;
    std::int64_t busy = 0;
    std::uint32_t blocks = 0;
    std::uint32_t late = 0;
    UtcFeed time_feed;
    dsp::RdsConfig rds;
    for (;;) {
        if (chain.app->take_rds(rds)) {
            chain.audio.generator().rds().set_config(rds);
            ESP_LOGI(kTag, "RDS settings in use");
        }
        timeval wall = {};
        const bool synchronised = gettimeofday(&wall, nullptr) == 0 && wall.tv_sec >= kClockIsSet;
        time_feed.update(chain.audio.generator(), synchronised, static_cast<std::uint64_t>(wall.tv_sec));
        const auto arrived = static_cast<std::uint64_t>(esp_timer_get_time());
        if (chain.udp_config.listen && !listening && esp_timer_get_time() - retried >= kStateUs) {
            retried = esp_timer_get_time();
            listening = chain.network.open(chain.audio, chain.udp_config, chain.second_config, chain.config, chain.options);
            if (listening) ESP_LOGI(kTag, "audio port open");
        }
        if (chain.options.ptp) {
            const PtpState clock = chain.ptp.state(static_cast<std::int64_t>(arrived));
            chain.audio.set_clock(clock.locked, clock.offset_us);
        }
        if (listening) listening = chain.network.poll(chain.audio, arrived);
        const std::int64_t before = esp_timer_get_time();
        chain.audio.render(composite.data(), composite.size(), arrived);  // no output driver: the samples are dropped here
        chain.app->observe(composite.data(), composite.size());
        const std::int64_t now = esp_timer_get_time();
        // With no port open there is no audio to tell about.
        if (listening && now - state >= kStateUs) {
            chain.app->report(chain.audio, chain.network.config());
            state = now;
        }
        busy += now - before;
        ++blocks;
        next += kBlockUs;
        TickType_t wait = 1;  // always at least one tick, so the idle task of this core runs
        if (next > now) {
            const TickType_t ticks = pdMS_TO_TICKS((next - now) / 1000);
            if (ticks > wait) wait = ticks;
        } else {
            ++late;
            next = now;
        }
        if (now - report >= kReportUs) {
            ESP_LOGI(kTag, "load %d%% of real time, %u of %u blocks late, %llu packets, %llu lost, jitter %.0f us, %.1f ppm",
                     static_cast<int>(busy * 100 / (static_cast<std::int64_t>(blocks) * kBlockUs)), static_cast<unsigned>(late),
                     static_cast<unsigned>(blocks), static_cast<unsigned long long>(chain.audio.network_counters().packets),
                     static_cast<unsigned long long>(chain.audio.stream_counters().lost), chain.audio.jitter_us(),
                     chain.audio.buffer().correction_ppm());
            report = now;
            busy = 0;
            blocks = 0;
            late = 0;
        }
        vTaskDelay(wait);
    }
}

}  // namespace

void start_audio_chain(const Settings& settings, IpMpxLinkApp& app) {
    auto* chain = new (std::nothrow) Chain;
    if (chain == nullptr) {
        ESP_LOGE(kTag, "not enough memory for the audio chain");
        return;
    }
    chain->app = &app;
    if (!parse_audio_input_config(audio_input_start, chain->udp_config, chain->second_config, chain->config,
                                  &chain->options)) {
        ESP_LOGE(kTag, "config/audio_input.conf of this image is not valid: the chain is not started");
        delete chain;
        return;
    }
    if (settings.audio_listen == "1") {
        chain->udp_config.listen = true;
        chain->udp_config.bind_address = "0.0.0.0";
        chain->udp_config.any_interface = true;
        chain->second_config.bind_address = "0.0.0.0";
        chain->second_config.any_interface = true;
    }
    // The switches of the serial port and of the web panel, over those of the image.
    if (!apply_node_settings(settings.values(), chain->udp_config, chain->second_config, chain->config, chain->options))
        ESP_LOGE(kTag, "the audio settings of the node are not accepted: those of the image are used");
    if (chain->options.ptp && chain->udp_config.listen &&
        xTaskCreatePinnedToCore(run_ptp, "audio-ptp", 6144, chain, 6, nullptr, 0) != pdPASS)
        ESP_LOGE(kTag, "the PTP task could not be created");
    if (xTaskCreatePinnedToCore(run, "audio-chain", 12288, chain, 5, nullptr, 1) != pdPASS) {
        ESP_LOGE(kTag, "the audio chain task could not be created");
        delete chain;
    }
}

}  // namespace nexuswave
