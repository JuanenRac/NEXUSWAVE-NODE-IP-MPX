// NEXUSWAVE-FIRMWARE - the common base on an ESP32. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "nexuswave_platform.hpp"

#include "board_p4_eth.hpp"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "identity.hpp"
#include "link.hpp"
#include "network.hpp"
#include "nvs.h"
#include "nvs_flash.h"
#include "services.hpp"

namespace nexuswave::esp {
namespace {

constexpr const char* kTag = "nexuswave";
constexpr const char* kNamespace = "nexuswave";
constexpr std::size_t kMaxReleaseBytes = 32 * 1024;

const char* slot_key(int slot) { return slot == 0 ? "config0" : "config1"; }

}  // namespace

bool NvsStore::read(int slot, std::string& out) {
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return false;
    char buffer[kMaxConfigBytes + 1];
    std::size_t length = sizeof(buffer);
    const bool ok = nvs_get_str(handle, slot_key(slot), buffer, &length) == ESP_OK;
    nvs_close(handle);
    if (ok) out.assign(buffer);
    return ok;
}

bool NvsStore::write(int slot, const std::string& data) {
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
    const bool ok = nvs_set_str(handle, slot_key(slot), data.c_str()) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return ok;
}

bool OtaSlots::pending_confirmation() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
}

bool OtaSlots::begin(std::uint32_t size) {
    abort();
    target_ = esp_ota_get_next_update_partition(nullptr);
    if (target_ == nullptr || size > target_->size) return false;
    open_ = esp_ota_begin(target_, size, &handle_) == ESP_OK;
    return open_;
}

bool OtaSlots::write(const std::uint8_t* data, std::size_t length) { return open_ && esp_ota_write(handle_, data, length) == ESP_OK; }

bool OtaSlots::finish() {
    if (!open_) return false;
    open_ = false;  // esp_ota_end releases the handle also when it fails
    return esp_ota_end(handle_) == ESP_OK;
}

bool OtaSlots::activate() { return target_ != nullptr && esp_ota_set_boot_partition(target_) == ESP_OK; }

void OtaSlots::abort() {
    if (open_) esp_ota_abort(handle_);
    open_ = false;
}

bool OtaSlots::confirm() { return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK; }

bool OtaSlots::revert() {
    const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
    return other != nullptr && esp_ota_set_boot_partition(other) == ESP_OK;  // it verifies the image first
}

void GithubFetcher::close() {
    if (client_ != nullptr) esp_http_client_cleanup(client_);
    client_ = nullptr;
}

bool GithubFetcher::request(const std::string& url) {
    close();
    if (url.rfind("https://", 0) != 0) return false;
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.user_agent = "nexuswave-node";
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = 15000;
    config.buffer_size = 4096;
    config.buffer_size_tx = 2048;
    client_ = esp_http_client_init(&config);
    if (client_ == nullptr) return false;
    for (int hop = 0; hop < 4; ++hop) {
        if (esp_http_client_open(client_, 0) != ESP_OK || esp_http_client_fetch_headers(client_) < 0) return false;
        const int status = esp_http_client_get_status_code(client_);
        if (status == 200) return true;
        if (status != 301 && status != 302 && status != 307) return false;
        if (esp_http_client_set_redirection(client_) != ESP_OK) return false;
        esp_http_client_close(client_);
    }
    return false;
}

bool GithubFetcher::fetch_text(const std::string& url, std::size_t limit, std::string& out) {
    if (!request(url)) return false;
    out.clear();
    char buffer[512];
    for (;;) {
        const int count = esp_http_client_read(client_, buffer, sizeof(buffer));
        if (count < 0 || out.size() + static_cast<std::size_t>(count) > limit) return false;
        if (count == 0) return esp_http_client_is_complete_data_received(client_);
        out.append(buffer, static_cast<std::size_t>(count));
    }
}

bool GithubFetcher::latest(const std::string& owner, const std::string& repository, Release& out) {
    std::string text;
    if (!fetch_text("https://api.github.com/repos/" + owner + "/" + repository + "/releases/latest", kMaxReleaseBytes, text)) return false;
    cJSON* root = cJSON_Parse(text.c_str());
    if (root == nullptr) return false;
    const cJSON* tag = cJSON_GetObjectItemCaseSensitive(root, "tag_name");
    if (cJSON_IsString(tag)) out.tag = tag->valuestring;
    const cJSON* asset = nullptr;
    cJSON_ArrayForEach(asset, cJSON_GetObjectItemCaseSensitive(root, "assets")) {
        const cJSON* name = cJSON_GetObjectItemCaseSensitive(asset, "name");
        const cJSON* link = cJSON_GetObjectItemCaseSensitive(asset, "browser_download_url");
        if (cJSON_IsString(name) && cJSON_IsString(link)) out.assets.push_back({name->valuestring, link->valuestring});
    }
    cJSON_Delete(root);
    return !out.tag.empty();
}

bool GithubFetcher::open(const std::string& url, Reader& out) {
    if (!request(url)) return false;
    out = [this](std::uint8_t* buffer, std::size_t capacity) {
        const int count = esp_http_client_read(client_, reinterpret_cast<char*>(buffer), static_cast<int>(capacity));
        if (count == 0 && !esp_http_client_is_complete_data_received(client_)) return -1;
        return count;
    };
    return true;
}

const Settings& start_node(const char* component, const Settings& first_settings, NodeApp* app) {
    // NVS is never erased here: the settings must survive a failed start or a roll back.
    const bool storage = nvs_flash_init() == ESP_OK;
    static NvsStore store;
    static OtaSlots slots;
    static ConfigStore config(store);
    const ConfigSource source = config.load();
    bool saved = source != ConfigSource::kDefaults;
    if (source == ConfigSource::kDefaults && storage) saved = config.save(first_settings);
    static const Settings settings = saved ? config.settings() : first_settings;

    const Identity identity{component, esp_app_get_description()->version, board::kBoardId, settings.node_id};
    ESP_LOGI(kTag, "identity %s", identity_json(identity).c_str());

    // The self-test covers starting, the settings and the Ethernet driver with its PHY. A missing cable is not a failure.
    const bool network = start_network(settings);
    const bool healthy = storage && saved && network;
    const std::uint64_t uptime = static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
    const BootAction action = boot_action(slots.pending_confirmation(), healthy ? SelfTest::kPassed : SelfTest::kFailed, uptime);
    if (action == BootAction::kConfirm && !slots.confirm()) ESP_LOGE(kTag, "the new image could not be confirmed");
    if (action == BootAction::kRollback) {
        ESP_LOGE(kTag, "self-test failed: going back to the previous image");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }

    const UpdatePolicy policy = policy_of(settings);
    Status status;
    status.health = healthy ? Health::kOk : Health::kDegraded;
    status.uptime_ms = uptime;
    status.config_revision = config.revision();
    status.direct_updates = policy.direct;
    status.github_updates = policy.github;
    status.pending_confirmation = slots.pending_confirmation();
    ESP_LOGI(kTag, "status %s", status_json(status).c_str());
    add_link_commands();  // before the console starts
    static NodeApp common;
    NodeApp& node = app != nullptr ? *app : common;
    node.use_settings(settings);
    start_services(config, settings, identity, status, slots, node);
    start_link(settings, status.health, &node);
    return settings;
}

}  // namespace nexuswave::esp
