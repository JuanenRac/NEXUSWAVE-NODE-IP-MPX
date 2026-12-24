// NEXUSWAVE-FIRMWARE - what runs once the node is up: the serial console and the two ways of updating. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include "identity.hpp"
#include "node_link.hpp"
#include "node_config.hpp"
#include "nexuswave_platform.hpp"

namespace nexuswave::esp {

// The console always runs. A package sent to the node arrives through the web panel and is taken only with update_direct on; GitHub is asked only with update_github on.
void start_services(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, OtaSlots& slots, NodeApp& app);

}  // namespace nexuswave::esp
