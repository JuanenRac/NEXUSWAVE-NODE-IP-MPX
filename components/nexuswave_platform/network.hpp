// NEXUSWAVE-FIRMWARE - the Ethernet port of the node: DHCP or the fixed address of the settings. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

#include "node_config.hpp"

namespace nexuswave::esp {

// Starts the driver and returns without waiting for a cable or an address. False when the driver or the PHY does not answer.
bool start_network(const Settings& settings);
bool network_has_address();
std::string network_address();  // empty while there is none

}  // namespace nexuswave::esp
