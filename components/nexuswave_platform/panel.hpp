// NEXUSWAVE-FIRMWARE - the web panel of the node over HTTPS. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <functional>
#include <mutex>
#include <optional>
#include <string>

#include "identity.hpp"
#include "node_config.hpp"
#include "node_link.hpp"
#include "updater.hpp"

namespace nexuswave::esp {

// Hands a signed package to the updater; nothing when another update or roll back is running.
using PanelUpload = std::function<std::optional<UpdateResult>(const std::string& signature, const Reader& reader)>;

// The look for a newer release on GitHub, on request: start() returns at once, state() says how it went.
struct PanelGithub {
    std::function<bool()> start;
    std::function<std::string()> state;
};

// Adds the `panel` commands of the serial port. Called before the console starts.
void add_panel_commands(ConfigStore& config);

// Serves the panel on port 443 with a certificate the node makes for itself. Only with web_panel 1. config_mutex is
// held while a request reads or changes the settings. app must live as long as the node.
void start_panel(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, NodeApp& app,
                 std::mutex& config_mutex, PanelUpload upload, PanelGithub github);

}  // namespace nexuswave::esp
