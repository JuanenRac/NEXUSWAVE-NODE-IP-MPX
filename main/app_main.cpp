// NEXUSWAVE-NODE-IP-MPX - firmware entry point: the common base, then the audio chain with its output off.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "chain_task.hpp"
#include "contract_version.hpp"
#include "esp_log.h"
#include "nexuswave_platform.hpp"
#include "sdkconfig.h"

extern "C" void app_main(void) {
    ESP_LOGI("nexuswave", "NEXUSWAVE-NODE-IP-MPX, contract %s", nexuswave::kContractVersion);
    nexuswave::Settings first;  // used until settings are saved; a value of the build that is not valid is ignored
    first.set("node_id", CONFIG_NEXUSWAVE_NODE_ID);
    first.set("mqtt_uri", CONFIG_NEXUSWAVE_MQTT_URI);
    static nexuswave::IpMpxLinkApp node;  // its health report says that there is no audio output
    const nexuswave::Settings& settings = nexuswave::esp::start_node("nexuswave-node-ip-mpx", first, &node);
    nexuswave::start_audio_chain(settings, node);
}
