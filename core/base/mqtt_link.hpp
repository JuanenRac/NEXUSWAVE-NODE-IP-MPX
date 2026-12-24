// NEXUSWAVE-FIRMWARE - user, password, authority and TLS of the MQTT broker: the console commands and what may be sent.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Nothing here opens a connection. No answer of this file repeats the password. By default a node connects only with
// TLS and an account: each of the two is switched off on its own, on the serial port, for a bench network. The node
// publishes its readings only after `mqtt readings <ms>`; off by default.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "node_link.hpp"

namespace nexuswave {

constexpr std::size_t kMaxMqttUserBytes = 64;
constexpr std::size_t kMaxMqttPasswordBytes = 128;
constexpr std::size_t kMaxMqttCaBytes = 3072;

// Where the settings of the broker are kept, apart from the settings of the node, so that "show" never lists them.
class MqttLinkStore {
public:
    virtual ~MqttLinkStore() = default;
    virtual std::string load(const char* key) = 0;                        // empty when nothing was kept
    virtual bool save(const char* key, const std::string& value) = 0;  // an empty value removes it
};

struct MqttLinkSettings {
    std::string user;
    std::string password;
    std::string ca;          // PEM of the authority of the installation; when there is one, no other is trusted
    bool plaintext = false;  // lets the node use mqtt://
    bool anonymous = false;  // lets the node connect without user and password
    std::uint32_t readings_ms = 0;  // period of the readings; 0: not published
};

// The kept period: a number of milliseconds in range, and anything else is off.
inline std::uint32_t mqtt_readings_period(const std::string& text) {
    if (text.empty() || text.size() > 5 || text.find_first_not_of("0123456789") != std::string::npos) return 0;
    std::uint32_t value = 0;
    for (const char c : text) value = value * 10 + static_cast<std::uint32_t>(c - '0');
    return value >= kReadingsMinMs && value <= kReadingsMaxMs ? value : 0;
}

inline MqttLinkSettings load_mqtt_link(MqttLinkStore& store) {
    return {store.load("user"), store.load("password"), store.load("ca"), store.load("plaintext") == "1",
            store.load("anonymous") == "1", mqtt_readings_period(store.load("readings"))};
}

// Why the node must not connect with these settings, or nullptr. A mistake means no link, never a weaker one.
inline const char* mqtt_link_refusal(const std::string& uri, const MqttLinkSettings& link) {
    const bool encrypted = uri.rfind("mqtts://", 0) == 0;
    if (!encrypted && uri.rfind("mqtt://", 0) != 0) return "mqtt_uri must start with mqtts:// or mqtt://";
    if (!link.password.empty() && link.user.empty()) return "the MQTT password needs a user";
    if (!link.ca.empty() && !encrypted) return "an authority needs an mqtts:// mqtt_uri";
    if (!encrypted && !link.plaintext) return "the link would not be encrypted: use mqtts://, or `mqtt plaintext 1`";
    if ((link.user.empty() || link.password.empty()) && !link.anonymous) {
        return "no account: set `mqtt user` and `mqtt password`, or `mqtt anonymous 1`";
    }
    return nullptr;
}

// The `mqtt ...` commands of the serial port. A certificate is pasted line by line after `mqtt ca`.
class MqttLinkConsole {
public:
    explicit MqttLinkConsole(MqttLinkStore& store) : store_(store) {}

    bool handle(const std::string& line, std::string& answer) {
        answer.clear();
        const bool command = line == "mqtt" || line.rfind("mqtt ", 0) == 0;
        if (reading_ && !command) return certificate_line(line, answer);
        if (!command) return false;
        reading_ = false;  // a command ends a certificate that was not finished
        pem_.clear();
        const std::string rest = line.size() > 5 ? line.substr(5) : std::string();
        const std::size_t space = rest.find(' ');
        const std::string key = rest.substr(0, space);
        const std::string value = space == std::string::npos ? std::string() : rest.substr(space + 1);
        if (key == "show" && value.empty()) {
            const MqttLinkSettings link = load_mqtt_link(store_);
            answer = "user=" + link.user + "\npassword=" + (link.password.empty() ? "not set" : "set") +
                     "\nca=" + (link.ca.empty() ? "public authorities" : "set") + "\nplaintext=" + (link.plaintext ? "1" : "0") +
                     "\nanonymous=" + (link.anonymous ? "1" : "0") + "\nreadings=" + std::to_string(link.readings_ms);
        } else if (key == "user") {
            answer = keep("user", value, kMaxMqttUserBytes);
        } else if (key == "password") {
            answer = keep("password", value, kMaxMqttPasswordBytes);
        } else if ((key == "plaintext" || key == "anonymous") && (value == "0" || value == "1")) {
            answer = keep(key == "plaintext" ? "plaintext" : "anonymous", value == "1" ? value : std::string(), 1);
        } else if (key == "readings" && (value == "0" || mqtt_readings_period(value) != 0)) {
            answer = keep("readings", value == "0" ? std::string() : value, 5);
        } else if (key == "ca" && value.empty()) {
            reading_ = true;
            answer = "paste the certificate in PEM";
        } else if (key == "ca" && value == "clear") {
            answer = store_.save("ca", "") ? "saved; used from the next start" : "could not be saved";
        } else {
            answer = "mqtt show | user [name] | password [secret] | ca | ca clear | plaintext 0|1 | anonymous 0|1 | readings 0|1000-60000";
        }
        return true;
    }

private:
    std::string keep(const char* key, const std::string& value, std::size_t limit) {
        if (value.size() > limit) return "not accepted: too long";
        for (const char c : value) {
            if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return "not accepted: control character";
        }
        return store_.save(key, value) ? "saved; used from the next start" : "could not be saved";
    }

    bool certificate_line(const std::string& line, std::string& answer) {
        const std::string begin = "-----BEGIN CERTIFICATE-----";
        const std::string end = "-----END CERTIFICATE-----";
        const bool base64 = line.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=") ==
                            std::string::npos;
        if ((pem_.empty() ? line != begin : line != end && !base64) || pem_.size() + line.size() + 1 > kMaxMqttCaBytes) {
            reading_ = false;
            pem_.clear();
            answer = "not a certificate in PEM, or too long; nothing changed";
            return true;
        }
        const bool complete = !pem_.empty() && line == end;
        pem_ += line + "\n";
        if (complete) {
            reading_ = false;
            answer = store_.save("ca", pem_) ? "saved; used from the next start" : "could not be saved";
            pem_.clear();
        }
        return true;
    }

    MqttLinkStore& store_;
    std::string pem_;
    bool reading_ = false;
};

}  // namespace nexuswave
