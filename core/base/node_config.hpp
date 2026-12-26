// NEXUSWAVE-FIRMWARE - the persistent settings of a node, in two copies.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The platform gives two places where a text can be kept (BlobStore). A save writes over the older copy,
// so a power cut during a write leaves the previous settings. A copy whose checksum does not hold is ignored.

#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "sha256.hpp"

namespace nexuswave {

constexpr std::size_t kMaxConfigBytes = 2048;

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

// A dotted IPv4 address: four numbers of 0 to 255, no leading zeros.
inline bool parse_ipv4(const std::string& text, std::uint32_t& out) {
    std::uint32_t address = 0;
    std::uint32_t number = 0;
    int digits = 0;
    int parts = 0;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : '.';
        if (c >= '0' && c <= '9') {
            if (digits > 0 && number == 0) return false;
            number = number * 10 + static_cast<std::uint32_t>(c - '0');
            if (++digits > 3 || number > 255) return false;
        } else if (c == '.' && digits > 0 && parts < 4) {
            address = (address << 8) | number;
            number = 0;
            digits = 0;
            ++parts;
        } else {
            return false;
        }
    }
    if (parts != 4) return false;
    out = address;
    return true;
}

// One bits first, then zeros; neither all zeros nor all ones.
inline bool is_netmask(std::uint32_t mask) {
    const std::uint32_t host = ~mask;
    return mask != 0 && host != 0 && (host & (host + 1U)) == 0;
}

// One step of a power timetable: from this minute of the day on, this many watts.
struct PowerSlot {
    int minute = 0;
    std::uint32_t watts = 0;
};

constexpr std::size_t kMaxPowerSlots = 12;

// "HH:MM=watts" separated by commas, each time once; empty is an empty timetable. The steps come back in the order of
// the day. False, and out is not changed, for anything else.
inline bool parse_power_slots(const std::string& text, std::vector<PowerSlot>& out) {
    std::vector<PowerSlot> slots;
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    for (std::size_t at = 0; !text.empty();) {
        const std::size_t end = std::min(text.find(',', at), text.size());
        const std::string item = text.substr(at, end - at);
        if (item.size() < 7 || item.size() > 12 || !digit(item[0]) || !digit(item[1]) || item[2] != ':' || !digit(item[3]) ||
            !digit(item[4]) || item[5] != '=') {
            return false;
        }
        const int hour = (item[0] - '0') * 10 + (item[1] - '0');
        const int minute = (item[3] - '0') * 10 + (item[4] - '0');
        PowerSlot slot{hour * 60 + minute, 0};
        for (std::size_t i = 6; i < item.size(); ++i) {
            if (!digit(item[i])) return false;
            slot.watts = slot.watts * 10 + static_cast<std::uint32_t>(item[i] - '0');
        }
        if (hour > 23 || minute > 59 || slot.watts > 100000 || slots.size() >= kMaxPowerSlots) return false;
        auto place = slots.begin();
        while (place != slots.end() && place->minute < slot.minute) ++place;
        if (place != slots.end() && place->minute == slot.minute) return false;
        slots.insert(place, slot);
        if (end == text.size()) break;
        at = end + 1;
    }
    out = slots;
    return true;
}

// Minutes to add to UTC, -720 to 840.
inline bool parse_utc_offset(const std::string& text, int& out) {
    const std::size_t start = !text.empty() && text[0] == '-' ? 1 : 0;
    if (text.size() <= start || text.size() > start + 3 || text.find_first_not_of("0123456789", start) != std::string::npos) {
        return false;
    }
    int number = 0;
    for (std::size_t i = start; i < text.size(); ++i) number = number * 10 + (text[i] - '0');
    if (start == 1) number = -number;
    if (number < -720 || number > 840) return false;
    out = number;
    return true;
}

// The settings and their defaults. Updates are off until somebody switches them on.
struct Settings {
    std::string node_id = "node-1";
    std::string mqtt_uri;
    std::string update_direct = "0";
    std::string update_github = "0";
    std::string github_owner = "JuanenRac";
    std::string ip_address;  // empty: the address is asked for by DHCP
    std::string ip_netmask;
    std::string ip_gateway;
    std::string ip_dns;      // empty: the gateway
    std::string audio_listen = "0";  // used by a node that receives audio from the network
    std::string ntp_server;  // empty: the node does not know the time of day
    std::string web_panel = "0";  // "1" serves the web panel over HTTPS; it also needs a panel password
    std::string panel_sim = "1";  // "1" lets the signed-in panel switch the simulation of a node on and off
    std::string power_control = "0";  // used by a node that controls a transmitter: "1" takes power orders
    std::string max_power_w = "0";    // and the most it lets them ask for, in watts; "0": none set, no order is taken
    std::string power_schedule = "0";  // "1": the node follows its own power timetable, within max_power_w
    std::string power_slots;           // "HH:MM=watts,..." (parse_power_slots)
    std::string power_utc_offset_min = "0";  // local time of the timetable; summer time is not applied by itself
    // When the node takes the server as gone, and its own timetable may act: "link", the link with the broker is lost;
    // "silent", no order of the server has arrived either way. In both, only after the delay.
    std::string power_fallback = "link";
    std::string power_fallback_delay_s = "300";  // 60 to 86400
    // Network audio, for a node that receives it. Empty: as the image was built; a switch is "0" off or "1" on.
    std::string audio_multicast, audio_group, audio_group_b, audio_redundancy, audio_rtcp, audio_ptp, audio_ptp_domain;
    std::string audio_link_offset_ms, audio_sap, audio_sap_session, audio_jitter_stats;
    std::string audio_link_align;  // with a link offset: steer by the playout time, so that receivers are in step

    bool direct_updates() const { return update_direct == "1"; }
    bool github_updates() const { return update_github == "1"; }
    bool panel_enabled() const { return web_panel == "1"; }

    // false for an unknown key or a value that is not allowed; nothing changes then.
    bool set(const std::string& key, const std::string& value) {
        if (key == "node_id") {
            if (value.empty() || value.size() > 32 || !only_of(value, "-_")) return false;
            node_id = value;
        } else if (key == "mqtt_uri") {
            const bool scheme = value.rfind("mqtt://", 0) == 0 || value.rfind("mqtts://", 0) == 0;
            if (!value.empty() && (value.size() > 128 || !scheme || !only_of(value, ":/.-_[]"))) return false;
            mqtt_uri = value;
        } else if (key == "update_direct" || key == "update_github" || key == "audio_listen" || key == "web_panel" ||
                   key == "panel_sim" || key == "power_control" || key == "power_schedule") {
            if (value != "0" && value != "1") return false;
            (key == "update_direct" ? update_direct : key == "update_github" ? update_github : key == "audio_listen" ? audio_listen
             : key == "web_panel" ? web_panel : key == "panel_sim" ? panel_sim : key == "power_control" ? power_control
             : power_schedule) = value;
        } else if (key == "max_power_w") {
            if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos ||
                std::stoul(value) > 100000) {
                return false;
            }
            max_power_w = value;
        } else if (key == "power_slots") {
            std::vector<PowerSlot> slots;
            if (!parse_power_slots(value, slots)) return false;
            power_slots = value;
        } else if (key == "power_utc_offset_min") {
            int minutes = 0;
            if (!parse_utc_offset(value, minutes)) return false;
            power_utc_offset_min = value;
        } else if (key == "power_fallback") {
            if (value != "link" && value != "silent") return false;
            power_fallback = value;
        } else if (key == "power_fallback_delay_s") {
            if (value.empty() || value.size() > 5 || value.find_first_not_of("0123456789") != std::string::npos ||
                std::stoul(value) < 60 || std::stoul(value) > 86400) {
                return false;
            }
            power_fallback_delay_s = value;
        } else if (key == "ntp_server") {
            if (value.size() > 64 || !only_of(value, ".-")) return false;
            ntp_server = value;
        } else if (key == "github_owner") {
            if (value.empty() || value.size() > 39 || !only_of(value, "-")) return false;
            github_owner = value;
        } else if (key == "ip_address" || key == "ip_netmask" || key == "ip_gateway" || key == "ip_dns") {
            std::uint32_t number = 0;
            if (!value.empty() && !parse_ipv4(value, number)) return false;
            if (key == "ip_netmask" && !value.empty() && !is_netmask(number)) return false;
            (key == "ip_address" ? ip_address : key == "ip_netmask" ? ip_netmask : key == "ip_gateway" ? ip_gateway : ip_dns) = value;
        } else if (key == "audio_multicast" || key == "audio_redundancy" || key == "audio_rtcp" || key == "audio_ptp" ||
                   key == "audio_sap" || key == "audio_jitter_stats" || key == "audio_link_align") {
            if (!value.empty() && value != "0" && value != "1") return false;
            (key == "audio_multicast"    ? audio_multicast
             : key == "audio_redundancy" ? audio_redundancy
             : key == "audio_rtcp"       ? audio_rtcp
             : key == "audio_ptp"        ? audio_ptp
             : key == "audio_sap"        ? audio_sap
             : key == "audio_link_align" ? audio_link_align
                                         : audio_jitter_stats) = value;
        } else if (key == "audio_group" || key == "audio_group_b") {
            std::uint32_t number = 0;
            if (!value.empty() && (!parse_ipv4(value, number) || (number >> 24) != 239)) return false;
            (key == "audio_group" ? audio_group : audio_group_b) = value;
        } else if (key == "audio_ptp_domain" || key == "audio_link_offset_ms") {
            const std::uint32_t most = key == "audio_ptp_domain" ? 127 : 1000;
            if (value.size() > 4 || value.find_first_not_of("0123456789") != std::string::npos) return false;
            std::uint32_t number = 0;
            for (const char c : value) number = number * 10 + static_cast<std::uint32_t>(c - '0');
            if (number > most) return false;
            (key == "audio_ptp_domain" ? audio_ptp_domain : audio_link_offset_ms) = value;
        } else if (key == "audio_sap_session") {
            if (value.size() > 80 || !only_of(value, " -_.")) return false;
            audio_sap_session = value;
        } else {
            return false;
        }
        return true;
    }

    std::map<std::string, std::string> values() const {
        return {{"node_id", node_id}, {"mqtt_uri", mqtt_uri}, {"update_direct", update_direct},
                {"update_github", update_github}, {"github_owner", github_owner},
                {"ip_address", ip_address}, {"ip_netmask", ip_netmask}, {"ip_gateway", ip_gateway}, {"ip_dns", ip_dns},
                {"audio_listen", audio_listen}, {"ntp_server", ntp_server}, {"web_panel", web_panel},
                {"panel_sim", panel_sim}, {"power_control", power_control}, {"max_power_w", max_power_w},
                {"power_schedule", power_schedule}, {"power_slots", power_slots},
                {"power_utc_offset_min", power_utc_offset_min},
                {"power_fallback", power_fallback}, {"power_fallback_delay_s", power_fallback_delay_s},
                {"audio_multicast", audio_multicast}, {"audio_group", audio_group}, {"audio_group_b", audio_group_b},
                {"audio_redundancy", audio_redundancy}, {"audio_rtcp", audio_rtcp}, {"audio_ptp", audio_ptp},
                {"audio_ptp_domain", audio_ptp_domain}, {"audio_link_offset_ms", audio_link_offset_ms},
                {"audio_sap", audio_sap}, {"audio_sap_session", audio_sap_session},
                {"audio_jitter_stats", audio_jitter_stats}, {"audio_link_align", audio_link_align}};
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

// The address the node takes. A fixed one needs an address and a netmask; anything short of that is DHCP.
struct NetPlan {
    bool dhcp = true;
    std::uint32_t address = 0;  // the four numbers, the first one in the highest byte
    std::uint32_t netmask = 0;
    std::uint32_t gateway = 0;
    std::uint32_t dns = 0;
};

inline NetPlan net_plan(const Settings& settings) {
    NetPlan plan;
    NetPlan fixed;
    fixed.dhcp = false;
    if (!parse_ipv4(settings.ip_address, fixed.address) || fixed.address == 0 || !parse_ipv4(settings.ip_netmask, fixed.netmask) ||
        !is_netmask(fixed.netmask)) {
        return plan;
    }
    if (!parse_ipv4(settings.ip_gateway, fixed.gateway)) fixed.gateway = 0;
    if (!parse_ipv4(settings.ip_dns, fixed.dns)) fixed.dns = fixed.gateway;
    return fixed;
}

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
