// NEXUSWAVE-FIRMWARE - the MQTT link of a node on an ESP32. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include "health.hpp"
#include "node_config.hpp"
#include "node_link.hpp"

namespace nexuswave::esp {

// Adds the `mqtt ...` commands to the serial console, in front of the node's own. Call it before the console starts.
void add_link_commands();

// With mqtt_uri set and the settings of the broker acceptable, connects, says that the node is there and takes orders.
// With ntp_server set, asks it for the time. app must live as long as the node; nullptr: the common orders only.
void start_link(const Settings& settings, Health health, NodeApp* app);

}  // namespace nexuswave::esp
