// NEXUSWAVE-FIRMWARE - see services.hpp. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// HTTP, only with update_direct on:
//   GET  /status  who the node is and how it is
//   POST /update  the image as the body and the content of its .sig.json in the header X-Update-Signature
// The port asks for no password: what protects the node is the signature of the image and the version, which must be newer.

#include "services.hpp"

#include <cstdio>
#include <memory>
#include <mutex>
#include <string>

#include "board_p4_eth.hpp"
#include "console.hpp"
#include "driver/uart.h"
#include "esp_http_server.h"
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
constexpr int kReceiveRetries = 5;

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
        add_panel_commands(config_);  // before the console starts
        start_panel(config_, settings_, identity_, status_, app, config_mutex_);
        xTaskCreate([](void* self) { static_cast<Services*>(self)->console(); }, "console", 12288, this, 3, nullptr);
        if (settings_.direct_updates()) start_http();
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
        const UpdateResult result = updater_.revert();
        return result == UpdateResult::kOk ? "the previous image starts after a reboot" : update_result_name(result);
    }

    void reboot() override {
        std::printf("restarting\n");
        restart_soon();
    }

private:
    UpdateResult from_github() {
        const std::lock_guard<std::mutex> lock(mutex_);
        GithubFetcher fetcher;
        return update_from_github(updater_, fetcher, settings_.github_owner);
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

    static esp_err_t on_status(httpd_req_t* request) {
        auto* self = static_cast<Services*>(request->user_ctx);
        const std::string text = self->status();
        httpd_resp_set_type(request, "text/plain");
        return httpd_resp_send(request, text.c_str(), HTTPD_RESP_USE_STRLEN);
    }

    static esp_err_t answer(httpd_req_t* request, const char* code, const char* text) {
        httpd_resp_set_status(request, code);
        httpd_resp_set_type(request, "text/plain");
        return httpd_resp_send(request, text, HTTPD_RESP_USE_STRLEN);
    }

    static esp_err_t on_update(httpd_req_t* request) {
        auto* self = static_cast<Services*>(request->user_ctx);
        const std::size_t length = httpd_req_get_hdr_value_len(request, "X-Update-Signature");
        char signature[kMaxSignatureBytes + 1];
        if (length == 0 || length > kMaxSignatureBytes ||
            httpd_req_get_hdr_value_str(request, "X-Update-Signature", signature, sizeof(signature)) != ESP_OK) {
            answer(request, "400 Bad Request", "the header X-Update-Signature is missing or too long\n");
            return ESP_FAIL;  // closes the connection: the body is not read
        }
        std::size_t left = request->content_len;
        const Reader reader = [request, &left](std::uint8_t* buffer, std::size_t capacity) -> int {
            if (left == 0) return 0;
            const std::size_t wanted = left < capacity ? left : capacity;
            for (int attempt = 0; attempt < kReceiveRetries; ++attempt) {
                const int count = httpd_req_recv(request, reinterpret_cast<char*>(buffer), wanted);
                if (count > 0) {
                    left -= static_cast<std::size_t>(count);
                    return count;
                }
                if (count != HTTPD_SOCK_ERR_TIMEOUT) break;
            }
            return -1;
        };
        std::unique_lock<std::mutex> lock(self->mutex_, std::try_to_lock);
        if (!lock.owns_lock()) {
            answer(request, "409 Conflict", "an update is already running\n");
            return ESP_FAIL;
        }
        const UpdateResult result = self->updater_.apply(UpdateSource::kDirect, signature, reader);
        ESP_LOGI(kTag, "direct update: %s", update_result_name(result));
        if (result != UpdateResult::kOk) {
            answer(request, "403 Forbidden", update_result_name(result));
            return ESP_FAIL;
        }
        answer(request, "200 OK", "ok, restarting\n");
        restart_soon();
        return ESP_OK;
    }

    void start_http() {
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.stack_size = 12288;
        httpd_handle_t server = nullptr;
        if (httpd_start(&server, &config) != ESP_OK) {
            ESP_LOGE(kTag, "the update port could not be opened");
            return;
        }
        httpd_uri_t status_page = {};
        status_page.uri = "/status";
        status_page.method = HTTP_GET;
        status_page.handler = on_status;
        status_page.user_ctx = this;
        httpd_uri_t update_page = {};
        update_page.uri = "/update";
        update_page.method = HTTP_POST;
        update_page.handler = on_update;
        update_page.user_ctx = this;
        httpd_register_uri_handler(server, &status_page);
        httpd_register_uri_handler(server, &update_page);
        ESP_LOGI(kTag, "direct updates on: port %u", static_cast<unsigned>(config.server_port));
    }

    ConfigStore& config_;  // written by the console and the panel, under config_mutex_
    const Settings settings_;  // the settings of this start: what the services use
    const Identity identity_;
    const Status status_;
    Updater updater_;
    std::mutex mutex_;  // one update or roll back at a time
    std::mutex config_mutex_;
};

}  // namespace

void start_services(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, OtaSlots& slots, NodeApp& app) {
    static Services services(config, settings, identity, status, slots);
    services.start(app);
}

}  // namespace nexuswave::esp
