// NEXUSWAVE-FIRMWARE - the common base on an ESP32: settings in NVS, the two OTA slots and the GitHub requests.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Board: Waveshare ESP32-P4-ETH (board_p4_eth.hpp). Not yet run on it.

#pragma once

#include <string>

#include "esp_http_client.h"
#include "esp_ota_ops.h"
#include "node_config.hpp"
#include "node_link.hpp"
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

// HTTPS with the certificate bundle of ESP-IDF, over the network of network.hpp.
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

// Loads (or first saves) the settings, starts the network, keeps or rolls back a new image and starts the services and
// the MQTT link. app is what this kind of node adds to the link; it must live as long as the node.
// Returns the settings of this start; they stay valid as long as the node runs.
const Settings& start_node(const char* component, const Settings& first_settings = Settings{}, NodeApp* app = nullptr);

}  // namespace nexuswave::esp
