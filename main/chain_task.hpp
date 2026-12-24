// NEXUSWAVE-NODE-IP-MPX - runs the audio chain on the chip: buffer and MPX generator, with no output.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include "ip_mpx_link_app.hpp"
#include "node_config.hpp"

namespace nexuswave {

// Reads config/audio_input.conf as built into the image and starts the task. The setting audio_listen opens the UDP port
// on every address of the node. The composite is computed and thrown away: there is no converter and no RF or audio output.
// With a port open, the state of the chain is handed to app once a second; app must live as long as the node.
void start_audio_chain(const Settings& settings, IpMpxLinkApp& app);

}  // namespace nexuswave
