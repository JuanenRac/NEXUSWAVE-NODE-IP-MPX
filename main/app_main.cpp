// NEXUSWAVE-NODE-IP-MPX - firmware entry point: the common base, then the audio chain with its output off.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "chain_task.hpp"
#include "console.hpp"
#include "contract_version.hpp"
#include "esp_log.h"
#include "nexuswave_platform.hpp"
#include "nvs_rds_store.hpp"
#include "sdkconfig.h"

extern "C" void app_main(void) {
    ESP_LOGI("nexuswave", "NEXUSWAVE-NODE-IP-MPX, contract %s", nexuswave::kContractVersion);
    nexuswave::Settings first;  // used until settings are saved; a value of the build that is not valid is ignored
    first.set("node_id", CONFIG_NEXUSWAVE_NODE_ID);
    first.set("mqtt_uri", CONFIG_NEXUSWAVE_MQTT_URI);
    static nexuswave::NvsRdsStore rds_store;
    static nexuswave::IpMpxLinkApp node(&rds_store);  // its health report says that there is no audio output
    // "audio" and "sim ..." on the serial port.
    nexuswave::node_commands() = [](const std::string& line, std::string& answer) { return node.command(line, answer); };
    const nexuswave::Settings& settings = nexuswave::esp::start_node("nexuswave-node-ip-mpx", first, &node);
    if (node.restore_rds()) ESP_LOGI("nexuswave", "the kept RDS settings are in use");  // the settings store is open by now
    nexuswave::start_audio_chain(settings, node);
}
