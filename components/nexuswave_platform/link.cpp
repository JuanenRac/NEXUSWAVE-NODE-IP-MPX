// NEXUSWAVE-FIRMWARE - see link.hpp. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "link.hpp"

#include <atomic>
#include <ctime>
#include <optional>
#include <string>
#include <sys/time.h>

#include "console.hpp"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "mqtt_link.hpp"
#include "nvs.h"

namespace nexuswave::esp {
namespace {

constexpr const char* kTag = "nexuswave-mqtt";
constexpr const char* kNamespace = "mqtt";
constexpr std::time_t kClockIsSet = 1700000000;  // a chip that has not been told the time starts at 1970

// NVS is not encrypted on this board: whoever holds it can read the password.
class NvsMqttLinkStore : public MqttLinkStore {
public:
    std::string load(const char* key) override {
        nvs_handle_t handle;
        if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return {};
        std::string out;
        std::size_t length = 0;
        if (nvs_get_blob(handle, key, nullptr, &length) == ESP_OK && length > 0 && length <= kMaxMqttCaBytes) {
            out.resize(length);
            if (nvs_get_blob(handle, key, &out[0], &length) != ESP_OK) out.clear();
        }
        nvs_close(handle);
        return out;
    }

    bool save(const char* key, const std::string& value) override {
        nvs_handle_t handle;
        if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
        bool ok = false;
        if (value.empty()) {
            const esp_err_t erased = nvs_erase_key(handle, key);
            ok = erased == ESP_OK || erased == ESP_ERR_NVS_NOT_FOUND;
        } else {
            ok = nvs_set_blob(handle, key, value.data(), value.size()) == ESP_OK;
        }
        ok = ok && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return ok;
    }
};

NvsMqttLinkStore& mqtt_store() {
    static NvsMqttLinkStore store;
    return store;
}

std::uint64_t uptime_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

std::optional<std::uint64_t> clock_ms() {
    timeval now = {};
    if (gettimeofday(&now, nullptr) != 0 || now.tv_sec < kClockIsSet) return std::nullopt;
    return static_cast<std::uint64_t>(now.tv_sec) * 1000U + static_cast<std::uint64_t>(now.tv_usec) / 1000U;
}

class EspLinkClient : public LinkClient {
public:
    esp_mqtt_client_handle_t handle = nullptr;
    bool publish(const std::string& topic, const std::string& payload, int qos, bool retain) override {
        return handle != nullptr &&
               esp_mqtt_client_enqueue(handle, topic.c_str(), payload.data(), static_cast<int>(payload.size()), qos, retain, true) >= 0;
    }
};

class Link {
public:
    Link(const Settings& settings, NodeApp& app) : node_id_(settings.node_id), link_(node_id_, client_, app) {}

    void start(const std::string& uri, const MqttLinkSettings& security, Health health) {
        security_ = security;  // the client is handed pointers into it
        link_.set_health(health);
        link_.set_readings_period(security_.readings_ms);
        esp_mqtt_client_config_t config = {};
        config.broker.address.uri = uri.c_str();
        if (uri.rfind("mqtts://", 0) == 0) {
            // The certificate and the name of the broker are always checked.
            if (security_.ca.empty()) {
                config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
            } else {
                config.broker.verification.certificate = security_.ca.c_str();
            }
        } else {
            ESP_LOGW(kTag, "the link with the broker is not encrypted");
        }
        if (!security_.user.empty()) config.credentials.username = security_.user.c_str();
        if (!security_.password.empty()) config.credentials.authentication.password = security_.password.c_str();
        config.credentials.client_id = node_id_.c_str();
        config.buffer.size = static_cast<int>(kMaxOrderBytes) + 512;
        config.task.stack_size = 12288;
        client_.handle = esp_mqtt_client_init(&config);
        if (client_.handle == nullptr) {
            ESP_LOGE(kTag, "the MQTT client could not be made");
            return;
        }
        esp_mqtt_client_register_event(client_.handle, static_cast<esp_mqtt_event_id_t>(ESP_EVENT_ANY_ID), on_event, this);
        if (esp_mqtt_client_start(client_.handle) != ESP_OK) {
            ESP_LOGE(kTag, "the MQTT client could not be started");
            return;
        }
        xTaskCreate([](void* self) { static_cast<Link*>(self)->beat(); }, "mqtt-beat", 8192, this, 2, nullptr);
    }

private:
    static void on_event(void* self, esp_event_base_t, int32_t id, void* data) {
        auto* link = static_cast<Link*>(self);
        const auto* event = static_cast<esp_mqtt_event_handle_t>(data);
        if (id == MQTT_EVENT_CONNECTED) {
            // A clean session: an order sent while the node was away is not delivered later.
            esp_mqtt_client_subscribe_single(event->client, link->link_.command_topic().c_str(), 1);
            link->link_.on_connected(uptime_ms(), clock_ms());
            link->connected_ = true;
        } else if (id == MQTT_EVENT_DISCONNECTED) {
            link->connected_ = false;
        } else if (id == MQTT_EVENT_DATA) {
            if (event->data_len != event->total_data_len) return;  // a cut message is not an order
            link->link_.on_message(std::string(event->topic, static_cast<std::size_t>(event->topic_len)),
                                   std::string(event->data, static_cast<std::size_t>(event->data_len)), event->retain, uptime_ms(),
                                   clock_ms());
        }
    }

    void beat() {
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            if (link_.take_restart()) {
                ESP_LOGW(kTag, "restarting on the order of the server");
                vTaskDelay(pdMS_TO_TICKS(1000));  // the answers leave first
                esp_restart();
            }
            if (connected_) link_.tick(uptime_ms(), clock_ms());
        }
    }

    const std::string node_id_;
    EspLinkClient client_;
    NodeLink link_;
    MqttLinkSettings security_;
    std::atomic<bool> connected_{false};
};

}  // namespace

void add_link_commands() {
    static MqttLinkConsole console(mqtt_store());
    static const NodeCommands own = node_commands();
    node_commands() = [](const std::string& line, std::string& answer) {
        return console.handle(line, answer) || (own && own(line, answer));
    };
}

void start_link(const Settings& settings, Health health, NodeApp* app) {
    if (!settings.ntp_server.empty()) {
        esp_sntp_config_t time_config = ESP_NETIF_SNTP_DEFAULT_CONFIG(settings.ntp_server.c_str());
        if (esp_netif_sntp_init(&time_config) != ESP_OK) ESP_LOGE(kTag, "the time server could not be asked");
    }
    if (settings.mqtt_uri.empty()) {
        ESP_LOGI(kTag, "mqtt_uri is empty: no link with the server");
        return;
    }
    if (!link_node_id_is_valid(settings.node_id)) {
        ESP_LOGE(kTag, "no link with the server: node_id takes lower case letters, digits and hyphens");
        return;
    }
    const MqttLinkSettings security = load_mqtt_link(mqtt_store());
    if (const char* refusal = mqtt_link_refusal(settings.mqtt_uri, security)) {
        ESP_LOGE(kTag, "no link with the server: %s", refusal);
        return;
    }
    static NodeApp common;
    static Link link(settings, app != nullptr ? *app : common);
    link.start(settings.mqtt_uri, security, health);
}

}  // namespace nexuswave::esp
