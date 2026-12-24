// NEXUSWAVE-FIRMWARE - the commands typed on the serial port of the node, which is how its settings are changed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Whoever has the cable of the serial port has the node, so there is no password here. A change is saved at once
// and used from the next start.

#pragma once

#include <functional>
#include <string>

#include "node_config.hpp"

namespace nexuswave {

constexpr std::size_t kMaxCommandBytes = 200;

class ConsoleActions {
public:
    virtual ~ConsoleActions() = default;
    virtual std::string status() = 0;
    virtual std::string update_github() = 0;  // the result, as text
    virtual std::string revert() = 0;
    virtual void reboot() = 0;
};

// The commands of one kind of node, offered the lines that the base does not know. True when the line was theirs; the
// answer may be empty. A node sets them before the console starts.
using NodeCommands = std::function<bool(const std::string& line, std::string& answer)>;

inline NodeCommands& node_commands() {
    static NodeCommands commands;
    return commands;
}

inline const char* console_help() {
    return "show | status | set <key> [value] | mqtt ... | panel ... | update github | revert | reboot | help";
}

inline std::string run_command(const std::string& line, ConfigStore& config, ConsoleActions& actions) {
    const std::size_t first = line.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    if (line.size() > kMaxCommandBytes) return "too long";
    const std::string text = line.substr(first, line.find_last_not_of(" \t\r\n") - first + 1);
    if (text == "help") return console_help();
    if (text == "show") {
        std::string out;
        for (const auto& item : config.settings().values()) out += item.first + "=" + item.second + "\n";
        return out;
    }
    if (text == "status") return actions.status();
    if (text == "update github") return actions.update_github();
    if (text == "revert") return actions.revert();
    if (text == "reboot") {
        actions.reboot();
        return "restarting";
    }
    if (text.rfind("set ", 0) == 0) {
        const std::size_t space = text.find(' ', 4);
        const std::string key = text.substr(4, space == std::string::npos ? std::string::npos : space - 4);
        const std::string value = space == std::string::npos ? std::string() : text.substr(space + 1);
        Settings next = config.settings();
        if (!next.set(key, value)) return "not accepted: unknown key or value not allowed";
        return config.save(next) ? "saved; used from the next start" : "could not be saved";
    }
    std::string own;
    if (node_commands() && node_commands()(text, own)) return own;
    return std::string("unknown command; ") + console_help();
}

}  // namespace nexuswave
