// NEXUSWAVE-NODE-IP-MPX - firmware entry point (skeleton: it only reports that it started).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "contract_version.hpp"
#include "esp_log.h"

extern "C" void app_main(void) {
    ESP_LOGI("nexuswave", "NEXUSWAVE-NODE-IP-MPX skeleton, contract %s", nexuswave::kContractVersion);
}
