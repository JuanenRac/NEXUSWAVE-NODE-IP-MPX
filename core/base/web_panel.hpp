// NEXUSWAVE-FIRMWARE - what the web panel of a node answers: sign in, status, settings, pin map, update and restart.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Nothing here opens a port: the platform hands over each request and serves it over HTTPS. Without a password on the
// node, or without a session, nothing is shown and nothing is changed. There is no request that carries out an order of
// the station: none here switches RF on.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "identity.hpp"
#include "json.hpp"
#include "node_config.hpp"
#include "node_link.hpp"
#include "password.hpp"
#include "updater.hpp"

namespace nexuswave {

constexpr std::size_t kMaxPanelBody = 1024;
constexpr std::size_t kPanelSessions = 3;
constexpr std::uint64_t kSessionIdleMs = 15ULL * 60ULL * 1000ULL;
constexpr unsigned kFreeFailures = 5;
constexpr std::uint64_t kFirstLockMs = 30000;
constexpr std::uint64_t kLongestLockMs = 300000;
constexpr const char* kSessionCookie = "nxs";
// Settings the panel shows and does not change. Whoever could change the address of the broker here would receive the
// password the node signs in with, so it is changed on the serial port only.
constexpr const char* kSerialOnlyKey = "mqtt_uri";

// Where the record of the password is kept.
class PanelStore {
public:
    virtual ~PanelStore() = default;
    virtual std::string load() = 0;  // empty: no password
    virtual bool save(const std::string& record) = 0;  // an empty record removes it
};

// What the panel asks the node.
class PanelHost {
public:
    virtual ~PanelHost() = default;
    virtual void random(std::uint8_t* out, std::size_t length) = 0;  // from a generator fit for secrets
    virtual Identity identity() = 0;
    virtual Status status() = 0;
    virtual std::string address() = 0;
    virtual std::vector<std::string> health_messages() = 0;
    virtual std::vector<std::string> capabilities() = 0;
    virtual std::string pin_map() = 0;  // JSON
    virtual bool view(PanelView&) { return false; }  // the readings of the node; false when it has none
    virtual std::vector<std::string> sim_modes() { return {}; }  // the simulations of the node; empty: none
    virtual std::string sim_mode() { return "off"; }
    virtual bool set_sim(const std::string&) { return false; }
    virtual std::vector<PanelControl> controls() { return {}; }  // the functions of the node; empty: none
    virtual std::string set_control(const std::string&, const std::string&) { return "unknown_control"; }
    virtual bool check_github() { return false; }  // starts a look for a newer release; false while one is running
    virtual std::string github_state() { return "idle"; }  // "idle", "checking" or the name of the last result
    virtual bool may_restart() = 0;
    virtual void restart() = 0;  // returns first, restarts shortly after
};

struct PanelRequest {
    std::string method;
    std::string path;
    std::string content_type;
    std::string cookie;  // the whole Cookie header
    std::string body;
};

struct PanelResponse {
    int status = 200;
    std::string body;        // JSON
    std::string set_cookie;  // empty: none
};

inline std::string json_list(const std::vector<std::string>& items) {
    std::string out = "[";
    for (const std::string& item : items) out += (out.size() > 1 ? "," : "") + json_string(item);
    return out + "]";
}

// The value of one cookie of a Cookie header, or empty.
inline std::string cookie_value(const std::string& header, const std::string& name) {
    std::size_t at = 0;
    while (at < header.size()) {
        while (at < header.size() && (header[at] == ' ' || header[at] == ';')) ++at;
        std::size_t end = header.find(';', at);
        if (end == std::string::npos) end = header.size();
        const std::string pair = header.substr(at, end - at);
        if (pair.compare(0, name.size() + 1, name + "=") == 0) return pair.substr(name.size() + 1);
        at = end;
    }
    return {};
}

class WebPanel {
public:
    WebPanel(ConfigStore& config, PanelStore& store, PanelHost& host) : config_(config), store_(store), host_(host) {}

    // Whether this request may send an image. It is asked before the body is read: only on 200 does the platform hand
    // the body to the updater, which checks the signature, the version and that update_direct is on.
    PanelResponse may_upload(const PanelRequest& head, std::uint64_t now_ms) {
        if (head.method != "POST") return error(405, "method");
        // Not a type a page of another site can send without asking first.
        if (head.content_type.compare(0, 24, "application/octet-stream") != 0) return error(415, "type");
        const std::string record = store_.load();
        if (record.empty()) return error(403, "no_password");
        Session* session = find(head.cookie, record, now_ms);
        if (session == nullptr) return error(401, "sign_in");
        session->seen_ms = now_ms;
        if (!host_.may_restart()) return error(409, "not_now");
        return ok("{}");
    }

    // What the panel says about the result of an update.
    static PanelResponse upload_answer(UpdateResult result) {
        if (result == UpdateResult::kOk) return ok("{}");
        return PanelResponse{403, "{\"error\":\"update_refused\",\"reason\":" + json_string(update_result_name(result)) + "}", {}};
    }

    PanelResponse handle(const PanelRequest& request, std::uint64_t now_ms) {
        const bool post = request.method == "POST";
        if (!post && request.method != "GET") return error(405, "method");
        if (request.body.size() > kMaxPanelBody) return error(413, "too_large");
        // A page of another site cannot send this type without asking first, and the cookie does not leave this site.
        if (post && request.content_type.compare(0, 16, "application/json") != 0) return error(415, "type");

        const std::string record = store_.load();
        Session* session = find(request.cookie, record, now_ms);
        if (!post && request.path == "/api/session") {
            return ok(std::string("{\"password_set\":") + (record.empty() ? "false" : "true") +
                      ",\"signed_in\":" + (session != nullptr ? "true" : "false") + "}");
        }
        if (record.empty()) return error(403, "no_password");
        if (post && request.path == "/api/login") return login(request.body, record, now_ms);
        if (session == nullptr) return error(401, "sign_in");
        // The page asks for the readings on its own: that does not keep a session alive.
        if (!post && request.path == "/api/readings") return ok(readings());
        if (!post && request.path == "/api/update/github") return ok("{\"state\":" + json_string(host_.github_state()) + "}");
        session->seen_ms = now_ms;

        if (!post && request.path == "/api/status") {
            return ok("{\"identity\":" + identity_json(host_.identity()) + ",\"status\":" + status_json(host_.status()) +
                      ",\"address\":" + json_string(host_.address()) + ",\"health_messages\":" + json_list(host_.health_messages()) +
                      ",\"capabilities\":" + json_list(host_.capabilities()) + "}");
        }
        if (!post && request.path == "/api/settings") return ok(settings());
        if (!post && request.path == "/api/pins") return ok(host_.pin_map());
        if (post && request.path == "/api/settings") return change(request.body);
        if (post && request.path == "/api/password") return change_password(request.body, record, now_ms);
        if (post && request.path == "/api/logout") {
            *session = Session{};
            PanelResponse response = ok("{}");
            response.set_cookie = cookie("", 0);
            return response;
        }
        if (post && request.path == "/api/sim") return change_sim(request.body);
        if (post && request.path == "/api/update/github") return look_on_github();
        if (!post && request.path == "/api/controls") return ok(controls());
        if (post && request.path == "/api/control") return change_control(request.body);
        if (post && request.path == "/api/restart") {
            if (!host_.may_restart()) return error(409, "not_now");
            host_.restart();
            return ok("{}");
        }
        return error(404, "not_found");
    }

private:
    struct Session {
        std::string token;
        std::string record;  // the password it was opened with: a new password ends it
        std::uint64_t seen_ms = 0;
    };

    static PanelResponse ok(const std::string& body) { return PanelResponse{200, body, {}}; }
    static PanelResponse error(int status, const std::string& code) { return PanelResponse{status, "{\"error\":" + json_string(code) + "}", {}}; }

    static std::string cookie(const std::string& value, std::uint64_t seconds) {
        return std::string(kSessionCookie) + "=" + value + "; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=" + std::to_string(seconds);
    }

    Session* find(const std::string& header, const std::string& record, std::uint64_t now_ms) {
        const std::string token = cookie_value(header, kSessionCookie);
        if (token.size() != 2 * kSaltBytes || record.empty()) return nullptr;
        for (Session& session : sessions_) {
            if (session.token.empty() || !same_secret(session.token, token)) continue;
            if (session.record != record || now_ms - session.seen_ms > kSessionIdleMs) {
                session = Session{};
                return nullptr;
            }
            return &session;
        }
        return nullptr;
    }

    // Wrong passwords are counted for the whole node: after five, each one more doubles the wait, up to five minutes.
    bool locked(std::uint64_t now_ms) const { return now_ms < locked_until_ms_; }
    bool try_password(const std::string& password, const std::string& record, std::uint64_t now_ms) {
        if (check_password(password, record)) {
            failures_ = 0;
            return true;
        }
        if (++failures_ >= kFreeFailures) {
            const unsigned doublings = failures_ - kFreeFailures < 4 ? failures_ - kFreeFailures : 4;
            const std::uint64_t wait = kFirstLockMs << doublings;
            locked_until_ms_ = now_ms + (wait < kLongestLockMs ? wait : kLongestLockMs);
        }
        return false;
    }

    PanelResponse open_session(const std::string& record, std::uint64_t now_ms) {
        std::array<std::uint8_t, kSaltBytes> bytes{};
        host_.random(bytes.data(), bytes.size());
        Session* slot = &sessions_[0];
        for (Session& session : sessions_) {
            if (session.token.empty()) {
                slot = &session;
                break;
            }
            if (session.seen_ms < slot->seen_ms) slot = &session;
        }
        *slot = Session{hex_of(bytes.data(), bytes.size()), record, now_ms};
        PanelResponse response = ok("{}");
        response.set_cookie = cookie(slot->token, kSessionIdleMs / 1000 * 8);
        return response;
    }

    PanelResponse login(const std::string& body, const std::string& record, std::uint64_t now_ms) {
        if (locked(now_ms)) return error(429, "locked");
        Json root;
        const std::string* password = parse_json(body, root) ? root.string_of("password") : nullptr;
        if (password == nullptr) return error(400, "request");
        if (!try_password(*password, record, now_ms)) return error(401, "wrong_password");
        return open_session(record, now_ms);
    }

    PanelResponse change_password(const std::string& body, const std::string& record, std::uint64_t now_ms) {
        if (locked(now_ms)) return error(429, "locked");
        Json root;
        if (!parse_json(body, root)) return error(400, "request");
        const std::string* current = root.string_of("current");
        const std::string* next = root.string_of("new");
        if (current == nullptr || next == nullptr) return error(400, "request");
        if (!try_password(*current, record, now_ms)) return error(403, "wrong_password");
        if (password_refusal(*next, config_.settings().node_id) != nullptr) return error(400, "weak_password");
        std::array<std::uint8_t, kSaltBytes> salt{};
        host_.random(salt.data(), salt.size());
        const std::string fresh = make_password_record(*next, salt);
        if (!store_.save(fresh)) return error(500, "not_saved");
        for (Session& session : sessions_) session = Session{};
        return open_session(fresh, now_ms);
    }

    // Only with update_github on: the node asks for the latest release of its repository, checks its signature and
    // version like any other package, and restarts when it takes it. The page asks for the result afterwards.
    PanelResponse look_on_github() {
        if (!host_.status().github_updates) return upload_answer(UpdateResult::kDisabled);
        if (!host_.may_restart()) return error(409, "not_now");
        if (!host_.check_github()) return error(409, "busy");
        return ok("{}");
    }

    // Only a signed-in session gets here: the one password of the panel is that of its administrator.
    PanelResponse change_sim(const std::string& body) {
        if (config_.settings().panel_sim != "1") return error(403, "sim_off");
        if (host_.sim_modes().empty()) return error(404, "not_found");
        Json root;
        const std::string* mode = parse_json(body, root) ? root.string_of("mode") : nullptr;
        if (mode == nullptr) return error(400, "request");
        if (!host_.set_sim(*mode)) return error(400, "not_accepted");
        return ok("{}");
    }

    std::string controls() const {
        std::string items;
        for (const PanelControl& control : host_.controls()) {
            items += (items.empty() ? "" : ",") + std::string("{\"name\":") + json_string(control.name) +
                     ",\"kind\":" + json_string(control.kind) + ",\"value\":" + json_string(control.value) +
                     ",\"choices\":" + json_list(control.choices) + "}";
        }
        return "{\"controls\":[" + items + "]}";
    }

    PanelResponse change_control(const std::string& body) {
        Json root;
        if (!parse_json(body, root)) return error(400, "request");
        const std::string* name = root.string_of("name");
        const std::string* value = root.string_of("value");
        if (name == nullptr || value == nullptr) return error(400, "request");
        // A function whose name ends in "_alarm" puts a warning on air: anything but "off" needs the person's word for it.
        const bool alarm = name->size() > 6 && name->compare(name->size() - 6, 6, "_alarm") == 0 && *value != "off";
        const std::string* confirm = root.string_of("confirm");
        const std::string refusal = alarm && (confirm == nullptr || *confirm != "yes") ? std::string("confirmation_needed")
                                                                                      : host_.set_control(*name, *value);
        if (refusal.empty()) return ok("{}");
        return PanelResponse{400, "{\"error\":\"not_accepted\",\"reason\":" + json_string(refusal) + "}", {}};
    }

    std::string readings() const {
        PanelView view;
        const bool available = host_.view(view);
        std::string items;
        for (const PanelReading& reading : view.readings) {
            items += (items.empty() ? "" : ",") + std::string("{\"name\":") + json_string(reading.name) +
                     ",\"value\":" + json_string(reading.value) + ",\"state\":" + json_string(reading.state) + "}";
        }
        return std::string("{\"available\":") + (available ? "true" : "false") + ",\"simulated\":" +
               (view.simulated ? "true" : "false") + ",\"readings\":[" + items + "]" + simulation() + "}";
    }

    std::string simulation() const {
        const std::vector<std::string> modes = config_.settings().panel_sim == "1" ? host_.sim_modes() : std::vector<std::string>{};
        if (modes.empty()) return "";
        return ",\"sim\":{\"mode\":" + json_string(host_.sim_mode()) + ",\"modes\":" + json_list(modes) + "}";
    }

    std::string settings() const {
        std::string out = "{\"settings\":{";
        bool first = true;
        for (const auto& item : config_.settings().values()) {
            out += (first ? "" : ",") + json_string(item.first) + ":" + json_string(item.second);
            first = false;
        }
        return out + "},\"serial_only\":[" + json_string(kSerialOnlyKey) + "],\"revision\":" + std::to_string(config_.revision()) + "}";
    }

    // One setting at a time, checked as on the serial port; it is used from the next start.
    PanelResponse change(const std::string& body) {
        Json root;
        if (!parse_json(body, root)) return error(400, "request");
        const std::string* key = root.string_of("key");
        const std::string* value = root.string_of("value");
        if (key == nullptr || value == nullptr) return error(400, "request");
        if (*key == kSerialOnlyKey) return error(403, "serial_only");
        Settings next = config_.settings();
        if (!next.set(*key, *value)) return error(400, "not_accepted");
        if (!config_.save(next)) return error(500, "not_saved");
        return ok("{}");
    }

    ConfigStore& config_;
    PanelStore& store_;
    PanelHost& host_;
    std::array<Session, kPanelSessions> sessions_{};
    unsigned failures_ = 0;
    std::uint64_t locked_until_ms_ = 0;
};

// The `panel ...` commands of the serial port, which is where the first password is set.
class PanelConsole {
public:
    PanelConsole(ConfigStore& config, PanelStore& store, PanelHost& host) : config_(config), store_(store), host_(host) {}

    bool handle(const std::string& line, std::string& answer) {
        if (line != "panel" && line.rfind("panel ", 0) != 0) return false;
        const std::string rest = line.size() > 6 ? line.substr(6) : std::string();
        if (rest == "show") {
            answer = std::string("web_panel=") + config_.settings().web_panel + "\npassword=" + (store_.load().empty() ? "not set" : "set");
        } else if (rest.rfind("password ", 0) == 0) {
            const std::string password = rest.substr(9);
            if (const char* refusal = password_refusal(password, config_.settings().node_id)) {
                answer = std::string("not accepted: ") + refusal;
            } else {
                std::array<std::uint8_t, kSaltBytes> salt{};
                host_.random(salt.data(), salt.size());
                answer = store_.save(make_password_record(password, salt)) ? "saved" : "could not be saved";
            }
        } else if (rest == "clear") {
            answer = store_.save("") ? "password removed: the panel shows and changes nothing" : "could not be saved";
        } else {
            answer = "panel show | password <secret> | clear (the panel itself: set web_panel 0|1)";
        }
        return true;
    }

private:
    ConfigStore& config_;
    PanelStore& store_;
    PanelHost& host_;
};

}  // namespace nexuswave
