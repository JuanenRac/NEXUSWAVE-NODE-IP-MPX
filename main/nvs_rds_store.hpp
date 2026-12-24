// NEXUSWAVE-NODE-IP-MPX - keeps the RDS settings of the order "rds.apply" in the settings store of the chip.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Not yet run on a board.

#pragma once

#include <cstddef>
#include <string>

#include "dsp/rds_order.hpp"
#include "nvs.h"

namespace nexuswave {

class NvsRdsStore : public dsp::RdsStore {
public:
    bool load(std::string& out) override {
        nvs_handle_t handle;
        if (nvs_open(kSpace, NVS_READONLY, &handle) != ESP_OK) return false;
        std::size_t length = 0;
        bool ok = nvs_get_blob(handle, kKey, nullptr, &length) == ESP_OK && length > 0 && length <= dsp::kRdsMaxFileBytes;
        if (ok) {
            out.resize(length);
            ok = nvs_get_blob(handle, kKey, &out[0], &length) == ESP_OK;
        }
        nvs_close(handle);
        return ok;
    }

    bool save(const std::string& text) override {
        nvs_handle_t handle;
        if (nvs_open(kSpace, NVS_READWRITE, &handle) != ESP_OK) return false;
        const bool ok = nvs_set_blob(handle, kKey, text.data(), text.size()) == ESP_OK && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return ok;
    }

private:
    static constexpr const char* kSpace = "rds";
    static constexpr const char* kKey = "settings";
};

}  // namespace nexuswave
