// NEXUSWAVE-FIRMWARE - the persistent settings of a node, in two copies.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The platform gives two places where a text can be kept (BlobStore). A save writes over the older copy,
// so a power cut during a write leaves the previous settings. A copy whose checksum does not hold is ignored.

#pragma once

#include <cstdint>
#include <map>
#include <string>

#include "sha256.hpp"

namespace nexuswave {

constexpr std::size_t kMaxConfigBytes = 1024;

class BlobStore {
public:
    virtual ~BlobStore() = default;
    virtual bool read(int slot, std::string& out) = 0;  // false when the slot holds nothing
    virtual bool write(int slot, const std::string& data) = 0;
};

inline bool only_of(const std::string& text, const char* extra) {
    for (const char c : text) {
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!alnum && std::string(extra).find(c) == std::string::npos) return false;
    }
    return true;
}

// The settings and their defaults. Updates are off until somebody switches them on.
struct Settings {
    std::string node_id = "node-1";
    std::string mqtt_uri;
    std::string update_direct = "0";
    std::string update_github = "0";
    std::string github_owner = "JuanenRac";

    bool direct_updates() const { return update_direct == "1"; }
    bool github_updates() const { return update_github == "1"; }

    // false for an unknown key or a value that is not allowed; nothing changes then.
    bool set(const std::string& key, const std::string& value) {
        if (key == "node_id") {
            if (value.empty() || value.size() > 32 || !only_of(value, "-_")) return false;
            node_id = value;
        } else if (key == "mqtt_uri") {
            const bool scheme = value.rfind("mqtt://", 0) == 0 || value.rfind("mqtts://", 0) == 0;
            if (!value.empty() && (value.size() > 128 || !scheme || !only_of(value, ":/.-_[]"))) return false;
            mqtt_uri = value;
        } else if (key == "update_direct" || key == "update_github") {
            if (value != "0" && value != "1") return false;
            (key == "update_direct" ? update_direct : update_github) = value;
        } else if (key == "github_owner") {
            if (value.empty() || value.size() > 39 || !only_of(value, "-")) return false;
            github_owner = value;
        } else {
            return false;
        }
        return true;
    }

    std::map<std::string, std::string> values() const {
        return {{"node_id", node_id}, {"mqtt_uri", mqtt_uri}, {"update_direct", update_direct},
                {"update_github", update_github}, {"github_owner", github_owner}};
    }
};

inline std::string encode_config(const Settings& settings, std::uint32_t revision) {
    std::string body = "NXCFG 1\nrevision=" + std::to_string(revision) + "\n";
    for (const auto& item : settings.values()) body += item.first + "=" + item.second + "\n";
    return body + "sha256=" + sha256_hex(body) + "\n";
}

// Unknown keys are ignored, so that an image that was rolled back still reads what a newer one saved.
inline bool decode_config(const std::string& text, Settings& settings, std::uint32_t& revision) {
    const std::size_t mark = text.rfind("sha256=");
    if (text.size() > kMaxConfigBytes || mark == std::string::npos) return false;
    const std::string body = text.substr(0, mark);
    if (body.rfind("NXCFG 1\n", 0) != 0 || text.substr(mark) != "sha256=" + sha256_hex(body) + "\n") return false;
    Settings read;
    std::uint32_t number = 0;
    bool numbered = false;
    for (std::size_t at = body.find('\n') + 1; at < body.size();) {
        const std::size_t end = body.find('\n', at);
        if (end == std::string::npos) return false;
        const std::string line = body.substr(at, end - at);
        at = end + 1;
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) return false;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        if (key == "revision") {
            if (value.empty() || value.size() > 9 || value.find_first_not_of("0123456789") != std::string::npos) return false;
            for (const char c : value) number = number * 10 + static_cast<std::uint32_t>(c - '0');
            numbered = true;
        } else if (read.values().count(key) != 0 && !read.set(key, value)) {
            return false;
        }
    }
    if (!numbered) return false;
    settings = read;
    revision = number;
    return true;
}

enum class ConfigSource { kDefaults, kStored, kRecovered };

class ConfigStore {
public:
    explicit ConfigStore(BlobStore& store) : store_(store) {}

    ConfigSource load() {
        settings_ = Settings{};
        revision_ = 0;
        newest_ = -1;
        bool damaged = false;
        for (int slot = 0; slot < 2; ++slot) {
            std::string text;
            if (!store_.read(slot, text)) continue;
            Settings settings;
            std::uint32_t revision = 0;
            if (!decode_config(text, settings, revision)) {
                damaged = true;
            } else if (newest_ < 0 || revision > revision_) {
                settings_ = settings;
                revision_ = revision;
                newest_ = slot;
            }
        }
        if (damaged) return ConfigSource::kRecovered;
        return newest_ < 0 ? ConfigSource::kDefaults : ConfigSource::kStored;
    }

    bool save(const Settings& settings) {
        const int slot = newest_ == 0 ? 1 : 0;
        const std::uint32_t revision = revision_ + 1;
        if (!store_.write(slot, encode_config(settings, revision))) return false;
        settings_ = settings;
        revision_ = revision;
        newest_ = slot;
        return true;
    }

    const Settings& settings() const { return settings_; }
    std::uint32_t revision() const { return revision_; }

private:
    BlobStore& store_;
    Settings settings_;
    std::uint32_t revision_ = 0;
    int newest_ = -1;
};

}  // namespace nexuswave
