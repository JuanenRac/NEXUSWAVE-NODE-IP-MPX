// NEXUSWAVE-FIRMWARE - the common base on an ESP32: settings in NVS, the two OTA slots and the GitHub requests.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Not yet run on a board. No network is brought up and no port is opened here: the board is not chosen.

#pragma once

#include <string>

#include "esp_http_client.h"
#include "esp_ota_ops.h"
#include "node_config.hpp"
#include "release_source.hpp"
#include "updater.hpp"

namespace nexuswave::esp {

class NvsStore : public BlobStore {
public:
    bool read(int slot, std::string& out) override;
    bool write(int slot, const std::string& data) override;
};

class OtaSlots : public Slots {
public:
    bool pending_confirmation() override;
    bool begin(std::uint32_t size) override;
    bool write(const std::uint8_t* data, std::size_t length) override;
    bool finish() override;
    bool activate() override;
    void abort() override;
    bool confirm() override;
    bool revert() override;

private:
    const esp_partition_t* target_ = nullptr;
    esp_ota_handle_t handle_ = 0;
    bool open_ = false;
};

// HTTPS with the certificate bundle of ESP-IDF. Needs a network that the board code brings up.
class GithubFetcher : public ReleaseFetcher {
public:
    ~GithubFetcher() override { close(); }
    bool latest(const std::string& owner, const std::string& repository, Release& out) override;
    bool fetch_text(const std::string& url, std::size_t limit, std::string& out) override;
    bool open(const std::string& url, Reader& out) override;

private:
    bool request(const std::string& url);
    void close();
    esp_http_client_handle_t client_ = nullptr;
};

// Loads (or first saves) the settings, logs who the node is and how it is, and keeps or rolls back a new image.
void start_node(const char* component, const char* board, const Settings& first_settings = Settings{});

}  // namespace nexuswave::esp
