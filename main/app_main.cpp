// NEXUSWAVE-NODE-IP-MPX - firmware entry point: the common base; the audio chain is not started on the chip yet.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "contract_version.hpp"
#include "esp_log.h"
#include "nexuswave_platform.hpp"
#include "sdkconfig.h"

extern "C" void app_main(void) {
    ESP_LOGI("nexuswave", "NEXUSWAVE-NODE-IP-MPX, contract %s", nexuswave::kContractVersion);
    nexuswave::Settings first;  // used until settings are saved; a value of the build that is not valid is ignored
    first.set("node_id", CONFIG_NEXUSWAVE_NODE_ID);
    first.set("mqtt_uri", CONFIG_NEXUSWAVE_MQTT_URI);
    nexuswave::esp::start_node("nexuswave-node-ip-mpx", "esp32p4", first);
}
