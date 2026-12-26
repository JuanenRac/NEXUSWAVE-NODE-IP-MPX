// NEXUSWAVE-FIRMWARE - see services.hpp. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// No port is opened here. A package sent to the node arrives through the web panel (panel.cpp), over HTTPS and with a
// session; the updater still asks for update_direct, a good signature and a newer version.

#include "services.hpp"

#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "board_p4_eth.hpp"
#include "console.hpp"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.hpp"
#include "panel.hpp"
#include "sdkconfig.h"
#include "update_key.hpp"

namespace nexuswave::esp {
namespace {

constexpr const char* kTag = "nexuswave-srv";
constexpr uart_port_t kConsole = UART_NUM_0;

void restart_soon() {
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

class Services : public ConsoleActions {
public:
    Services(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, OtaSlots& slots)
        : config_(config), settings_(settings), identity_(identity), status_(status),
          updater_(slots, {identity.component, identity.board, identity.version}, kUpdatePublicKeyHex) {
        updater_.set_policy(policy_of(settings_));
    }

    void start(NodeApp& app) {
        app_ = &app;
        add_panel_commands(config_);  // before the console starts
        start_panel(config_, settings_, identity_, status_, app, config_mutex_,
                    [this](const std::string& signature, const Reader& reader) { return from_panel(signature, reader); },
                    {[this]() { return look_on_github(); }, [this]() { return github_state(); }});
        xTaskCreate([](void* self) { static_cast<Services*>(self)->console(); }, "console", 12288, this, 3, nullptr);
        if (settings_.github_updates()) {
            xTaskCreate([](void* self) { static_cast<Services*>(self)->check_github(); }, "github", 12288, this, 2, nullptr);
        }
    }

    std::string status() override {
        Status now = status_;
        now.uptime_ms = static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
        const std::string address = network_address();
        return identity_json(identity_) + "\n" + status_json(now) + "\naddress " + (address.empty() ? "none" : address);
    }

    std::string update_github() override {
        const UpdateResult result = from_github();
        if (result == UpdateResult::kOk) {
            std::printf("ok, restarting\n");
            restart_soon();
        }
        return update_result_name(result);
    }

    std::string revert() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        judge_restart();
        const UpdateResult result = updater_.revert();
        return result == UpdateResult::kOk ? "the previous image starts after a reboot" : update_result_name(result);
    }

    void reboot() override {
        std::printf("restarting\n");
        restart_soon();
    }

private:
    std::optional<UpdateResult> from_panel(const std::string& signature, const Reader& reader) {
        const std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
        if (!lock.owns_lock()) return std::nullopt;
        judge_restart();
        return updater_.apply(UpdateSource::kDirect, signature, reader);
    }

    UpdateResult from_github() {
        const std::lock_guard<std::mutex> lock(mutex_);
        judge_restart();
        GithubFetcher fetcher;
        const UpdateResult result = update_from_github(updater_, fetcher, settings_.github_owner);
        last_github_ = static_cast<int>(result);
        return result;
    }

    // No image is taken, and none goes back, while the node says that a restart would cut something.
    void judge_restart() {
        UpdatePolicy policy = policy_of(settings_);
        policy.safe_to_update = app_ == nullptr || app_->may_restart();
        updater_.set_policy(policy);
    }

    // On request of the panel, in a task of its own: the download does not hold up the page.
    bool look_on_github() {
        if (!settings_.github_updates() || looking_.exchange(true)) return false;
        const auto look = [](void* self) {
            auto* services = static_cast<Services*>(self);
            const UpdateResult result = services->from_github();
            services->looking_ = false;
            if (result == UpdateResult::kOk) restart_soon();
            vTaskDelete(nullptr);
        };
        if (xTaskCreate(look, "github-now", 12288, this, 2, nullptr) != pdPASS) {
            looking_ = false;
            return false;
        }
        return true;
    }

    std::string github_state() const {
        if (looking_) return "checking";
        const int last = last_github_;
        return last < 0 ? "idle" : update_result_name(static_cast<UpdateResult>(last));
    }

    void check_github() {
        while (!network_has_address()) vTaskDelay(pdMS_TO_TICKS(5000));
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(60000));
            const UpdateResult result = from_github();
            ESP_LOGI(kTag, "update from GitHub: %s", update_result_name(result));
            if (result == UpdateResult::kOk) restart_soon();
            vTaskDelay(pdMS_TO_TICKS(static_cast<std::uint32_t>(CONFIG_NEXUSWAVE_UPDATE_CHECK_HOURS) * 3600U * 1000U));
        }
    }

    void console() {
        if (uart_driver_install(kConsole, 512, 0, 0, nullptr, 0) != ESP_OK) {
            ESP_LOGE(kTag, "the serial console could not be started");
            vTaskDelete(nullptr);
        }
        std::string line;
        std::uint8_t byte = 0;
        for (;;) {
            if (uart_read_bytes(kConsole, &byte, 1, portMAX_DELAY) != 1) continue;
            if (byte == '\r' || byte == '\n') {
                // The web panel reads and changes the same settings. An update takes long and uses its own lock.
                std::unique_lock<std::mutex> lock(config_mutex_, std::defer_lock);
                if (line.find("update github") == std::string::npos) lock.lock();
                const std::string answer = run_command(line, config_, *this);
                if (lock.owns_lock()) lock.unlock();
                if (!answer.empty()) std::printf("%s\n", answer.c_str());
                line.clear();
            } else if (line.size() <= kMaxCommandBytes) {
                line += static_cast<char>(byte);
            }
        }
    }

    ConfigStore& config_;  // written by the console and the panel, under config_mutex_
    const Settings settings_;  // the settings of this start: what the services use
    const Identity identity_;
    const Status status_;
    Updater updater_;
    NodeApp* app_ = nullptr;
    std::atomic<bool> looking_{false};
    std::atomic<int> last_github_{-1};
    std::mutex mutex_;  // one update or roll back at a time
    std::mutex config_mutex_;
};

}  // namespace

void start_services(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, OtaSlots& slots, NodeApp& app) {
    static Services services(config, settings, identity, status, slots);
    services.start(app);
}

}  // namespace nexuswave::esp
