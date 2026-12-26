// NEXUSWAVE-FIRMWARE - see panel.hpp. What the panel answers is in web_panel.hpp. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The certificate is self-signed: a browser warns the first time. `panel show` prints its SHA-256 to compare with what
// the browser shows. The key and the record of the password are kept in NVS, which is not encrypted on this board.

#include "panel.hpp"

#include <cstring>
#include <string>
#include <vector>

#include "bootloader_random.h"
#include "console.hpp"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/ecp.h"
#include "mbedtls/entropy.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "mbedtls/x509_crt.h"
#include "network.hpp"
#include "nvs.h"
#include "web_panel.hpp"

extern const char kPanelHtml[] asm("_binary_panel_html_start");
extern const char kPanelJs[] asm("_binary_panel_js_start");
extern const char kPanelCss[] asm("_binary_panel_css_start");
extern const char kPinMap[] asm("_binary_pins_p4_eth_json_start");

namespace nexuswave::esp {
namespace {

constexpr const char* kTag = "nexuswave-panel";
constexpr const char* kNamespace = "panel";
constexpr std::size_t kMaxCookieHeader = 512;
constexpr std::size_t kMaxPemBytes = 2048;
constexpr int kReceiveRetries = 5;

bool nvs_read(const char* key, std::string& out) {
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READONLY, &handle) != ESP_OK) return false;
    std::size_t length = 0;
    bool ok = nvs_get_blob(handle, key, nullptr, &length) == ESP_OK && length > 0 && length <= kMaxPemBytes;
    if (ok) {
        out.resize(length);
        ok = nvs_get_blob(handle, key, &out[0], &length) == ESP_OK;
    }
    nvs_close(handle);
    return ok;
}

bool nvs_write(const char* key, const std::string& value) {
    nvs_handle_t handle;
    if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
    bool ok = false;
    if (value.empty()) {
        const esp_err_t erased = nvs_erase_key(handle, key);
        ok = erased == ESP_OK || erased == ESP_ERR_NVS_NOT_FOUND;
    } else {
        ok = nvs_set_blob(handle, key, value.data(), value.size()) == ESP_OK;
    }
    ok = ok && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return ok;
}

class NvsPanelStore : public PanelStore {
public:
    std::string load() override {
        std::string out;
        return nvs_read("password", out) ? out : std::string();
    }
    bool save(const std::string& record) override { return nvs_write("password", record); }
};

// The node has no radio, so the generator is fed by the noise of the converter while it is read.
void random_bytes(std::uint8_t* out, std::size_t length) {
    static std::mutex lock;
    const std::lock_guard<std::mutex> guard(lock);
    bootloader_random_enable();
    esp_fill_random(out, length);
    bootloader_random_disable();
}

class EspPanelHost : public PanelHost {
public:
    void set(const Identity& identity, const Status& status, NodeApp& app) {
        identity_ = identity;
        status_ = status;
        app_ = &app;
    }
    void random(std::uint8_t* out, std::size_t length) override { random_bytes(out, length); }
    Identity identity() override { return identity_; }
    Status status() override {
        Status now = status_;
        now.uptime_ms = static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
        return now;
    }
    std::string address() override { return network_address(); }
    std::vector<std::string> health_messages() override { return app_ != nullptr ? app_->health_messages() : std::vector<std::string>{}; }
    std::vector<std::string> capabilities() override { return app_ != nullptr ? app_->capabilities() : std::vector<std::string>{}; }
    std::string pin_map() override { return kPinMap; }
    bool view(PanelView& out) override { return app_ != nullptr && app_->panel_view(out); }
    std::vector<std::string> sim_modes() override { return app_ != nullptr ? app_->sim_modes() : std::vector<std::string>{}; }
    std::string sim_mode() override { return app_ != nullptr ? app_->sim_mode() : "off"; }
    bool set_sim(const std::string& mode) override { return app_ != nullptr && app_->set_sim(mode); }
    std::vector<PanelControl> controls() override { return app_ != nullptr ? app_->panel_controls() : std::vector<PanelControl>{}; }
    std::string set_control(const std::string& name, const std::string& value) override {
        return app_ != nullptr ? app_->set_control(name, value) : "unknown_control";
    }
    void use_github(PanelGithub github) { github_ = std::move(github); }
    bool check_github() override { return github_.start && github_.start(); }
    std::string github_state() override { return github_.state ? github_.state() : "idle"; }
    bool may_restart() override { return app_ == nullptr || app_->may_restart(); }
    void restart() override {
        xTaskCreate(
            [](void*) {
                vTaskDelay(pdMS_TO_TICKS(1000));  // the answer leaves first
                esp_restart();
            },
            "restart", 4096, nullptr, 5, nullptr);
    }

private:
    Identity identity_;
    Status status_;
    NodeApp* app_ = nullptr;
    PanelGithub github_;
};

NvsPanelStore& panel_store() {
    static NvsPanelStore store;
    return store;
}

EspPanelHost& panel_host() {
    static EspPanelHost host;
    return host;
}

std::string fingerprint_of(const std::string& certificate) {
    mbedtls_x509_crt crt;
    mbedtls_x509_crt_init(&crt);
    std::string out;
    if (mbedtls_x509_crt_parse(&crt, reinterpret_cast<const unsigned char*>(certificate.data()), certificate.size()) == 0) {
        unsigned char digest[32];
        if (mbedtls_sha256(crt.raw.p, crt.raw.len, digest, 0) == 0) out = hex_of(digest, sizeof(digest));
    }
    mbedtls_x509_crt_free(&crt);
    return out;
}

// An ECDSA P-256 key and a certificate it signs for itself, both as PEM with the final NUL.
bool make_certificate(const std::string& node_id, std::string& certificate, std::string& key_pem) {
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_pk_context key;
    mbedtls_x509write_cert crt;
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&crt);
    bool ok = false;
    std::vector<unsigned char> buffer(1600);  // on the heap: the task stack is needed by mbedTLS itself
    do {
        unsigned char seed[32];
        random_bytes(seed, sizeof(seed));
        if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, seed, sizeof(seed)) != 0) break;
        if (mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) != 0) break;
        if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), mbedtls_ctr_drbg_random, &drbg) != 0) break;
        const std::string subject = "CN=" + node_id + ",O=NEXUSWAVE";
        unsigned char serial[16];
        if (mbedtls_ctr_drbg_random(&drbg, serial, sizeof(serial)) != 0) break;
        serial[0] = static_cast<unsigned char>((serial[0] & 0x7f) | 0x01);  // positive and never zero
        mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&crt, &key);
        mbedtls_x509write_crt_set_issuer_key(&crt, &key);
        if (mbedtls_x509write_crt_set_subject_name(&crt, subject.c_str()) != 0) break;
        if (mbedtls_x509write_crt_set_issuer_name(&crt, subject.c_str()) != 0) break;
        if (mbedtls_x509write_crt_set_serial_raw(&crt, serial, sizeof(serial)) != 0) break;
        // The span a certificate needs; the node may not know the time of day.
        if (mbedtls_x509write_crt_set_validity(&crt, "20240101000000", "20741231235959") != 0) break;
        if (mbedtls_x509write_crt_set_basic_constraints(&crt, 0, -1) != 0) break;
        if (mbedtls_x509write_crt_pem(&crt, buffer.data(), buffer.size(), mbedtls_ctr_drbg_random, &drbg) != 0) break;
        certificate.assign(reinterpret_cast<char*>(buffer.data()), std::strlen(reinterpret_cast<char*>(buffer.data())) + 1);
        if (mbedtls_pk_write_key_pem(&key, buffer.data(), buffer.size()) != 0) break;
        key_pem.assign(reinterpret_cast<char*>(buffer.data()), std::strlen(reinterpret_cast<char*>(buffer.data())) + 1);
        ok = true;
    } while (false);
    mbedtls_x509write_crt_free(&crt);
    mbedtls_pk_free(&key);
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    return ok;
}

class Panel {
public:
    Panel(ConfigStore& config, const Settings& settings, std::mutex& config_mutex, PanelUpload upload)
        : node_id_(settings.node_id), config_mutex_(config_mutex), upload_(std::move(upload)),
          panel_(config, panel_store(), panel_host()) {}

    // Runs in a task of its own: making the key and the certificate needs more stack than app_main has left.
    void serve() {
        if (!nvs_read("cert", certificate_) || !nvs_read("key", key_) || fingerprint_of(certificate_).empty()) {
            ESP_LOGI(kTag, "making the certificate of this node");
            if (!make_certificate(node_id_, certificate_, key_)) {
                ESP_LOGE(kTag, "no certificate: the panel is off");  // never on plain HTTP
                return;
            }
            if (!nvs_write("cert", certificate_) || !nvs_write("key", key_)) ESP_LOGW(kTag, "the certificate could not be kept");
        }
        httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
        config.httpd.stack_size = 16384;
        config.httpd.max_open_sockets = 4;
        config.httpd.lru_purge_enable = true;
        config.httpd.ctrl_port = 32769;  // port 80 keeps the default control port
        config.httpd.uri_match_fn = httpd_uri_match_wildcard;
        config.servercert = reinterpret_cast<const std::uint8_t*>(certificate_.data());
        config.servercert_len = certificate_.size();
        config.prvtkey_pem = reinterpret_cast<const std::uint8_t*>(key_.data());
        config.prvtkey_len = key_.size();
        httpd_handle_t server = nullptr;
        if (httpd_ssl_start(&server, &config) != ESP_OK) {
            ESP_LOGE(kTag, "the panel could not be started");
            return;
        }
        for (const httpd_method_t method : {HTTP_GET, HTTP_POST}) {
            httpd_uri_t any = {};
            any.uri = "/*";
            any.method = method;
            any.handler = on_request;
            any.user_ctx = this;
            httpd_register_uri_handler(server, &any);
        }
        ESP_LOGI(kTag, "panel on port 443, certificate SHA-256 %s", fingerprint_of(certificate_).c_str());
    }

private:
    static void headers(httpd_req_t* request) {
        httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'; base-uri 'none'");
        httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    }

    static const char* status_line(int status) {
        switch (status) {
            case 200: return "200 OK";
            case 400: return "400 Bad Request";
            case 401: return "401 Unauthorized";
            case 403: return "403 Forbidden";
            case 404: return "404 Not Found";
            case 405: return "405 Method Not Allowed";
            case 409: return "409 Conflict";
            case 413: return "413 Content Too Large";
            case 415: return "415 Unsupported Media Type";
            case 429: return "429 Too Many Requests";
            default: return "500 Internal Server Error";
        }
    }

    static std::string header(httpd_req_t* request, const char* name, std::size_t limit) {
        const std::size_t length = httpd_req_get_hdr_value_len(request, name);
        if (length == 0 || length > limit) return {};
        std::vector<char> buffer(length + 1);
        if (httpd_req_get_hdr_value_str(request, name, buffer.data(), buffer.size()) != ESP_OK) return {};
        return std::string(buffer.data());
    }

    static esp_err_t file(httpd_req_t* request, const char* type, const char* text) {
        headers(request);
        httpd_resp_set_type(request, type);
        return httpd_resp_send(request, text, HTTPD_RESP_USE_STRLEN);
    }

    static std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

    static esp_err_t reply(httpd_req_t* request, const PanelResponse& answer) {
        headers(request);
        httpd_resp_set_status(request, status_line(answer.status));
        httpd_resp_set_type(request, "application/json");
        if (!answer.set_cookie.empty()) httpd_resp_set_hdr(request, "Set-Cookie", answer.set_cookie.c_str());
        return httpd_resp_send(request, answer.body.c_str(), static_cast<ssize_t>(answer.body.size()));
    }

    // The image as the body and the content of its .sig.json, on one line, in the header X-Update-Signature. A refusal
    // closes the connection, so the rest of the body is not read.
    static esp_err_t on_upload(Panel& self, httpd_req_t* request) {
        PanelRequest head;
        head.method = "POST";
        head.content_type = header(request, "Content-Type", 128);
        head.cookie = header(request, "Cookie", kMaxCookieHeader);
        PanelResponse allowed;
        {
            const std::lock_guard<std::mutex> lock(self.config_mutex_);
            allowed = self.panel_.may_upload(head, now_ms());
        }
        const std::string signature = header(request, "X-Update-Signature", kMaxSignatureBytes);
        if (allowed.status == 200 && signature.empty()) allowed = PanelResponse{400, "{\"error\":\"request\"}", {}};
        if (allowed.status != 200) {
            reply(request, allowed);
            return ESP_FAIL;
        }
        std::size_t left = request->content_len;
        const Reader reader = [request, &left](std::uint8_t* buffer, std::size_t capacity) -> int {
            if (left == 0) return 0;
            const std::size_t wanted = left < capacity ? left : capacity;
            for (int attempt = 0; attempt < kReceiveRetries; ++attempt) {
                const int count = httpd_req_recv(request, reinterpret_cast<char*>(buffer), wanted);
                if (count > 0) {
                    left -= static_cast<std::size_t>(count);
                    return count;
                }
                if (count != HTTPD_SOCK_ERR_TIMEOUT) break;
            }
            return -1;
        };
        const std::optional<UpdateResult> result = self.upload_(signature, reader);
        if (!result.has_value()) {
            reply(request, PanelResponse{409, "{\"error\":\"busy\"}", {}});
            return ESP_FAIL;
        }
        ESP_LOGI(kTag, "update sent to the panel: %s", update_result_name(*result));
        const esp_err_t sent = reply(request, WebPanel::upload_answer(*result));
        if (*result != UpdateResult::kOk) return ESP_FAIL;
        panel_host().restart();
        return sent;
    }

    static esp_err_t on_request(httpd_req_t* request) {
        auto* self = static_cast<Panel*>(request->user_ctx);
        const std::string path(request->uri, std::strcspn(request->uri, "?"));
        if (request->method == HTTP_GET) {
            if (path == "/") return file(request, "text/html; charset=utf-8", kPanelHtml);
            if (path == "/panel.js") return file(request, "text/javascript; charset=utf-8", kPanelJs);
            if (path == "/panel.css") return file(request, "text/css; charset=utf-8", kPanelCss);
        }
        if (request->method == HTTP_POST && path == "/api/update") return on_upload(*self, request);
        PanelRequest asked;
        asked.method = request->method == HTTP_POST ? "POST" : "GET";
        asked.path = path;
        asked.content_type = header(request, "Content-Type", 128);
        asked.cookie = header(request, "Cookie", kMaxCookieHeader);
        if (request->content_len > kMaxPanelBody) return ESP_FAIL;  // closes the connection: the body is not read
        asked.body.resize(request->content_len);
        for (std::size_t at = 0; at < asked.body.size();) {
            const int count = httpd_req_recv(request, &asked.body[at], asked.body.size() - at);
            if (count <= 0) return ESP_FAIL;
            at += static_cast<std::size_t>(count);
        }
        PanelResponse answer;
        {
            const std::lock_guard<std::mutex> lock(self->config_mutex_);
            answer = self->panel_.handle(asked, now_ms());
        }
        return reply(request, answer);
    }

    const std::string node_id_;
    std::mutex& config_mutex_;
    const PanelUpload upload_;
    WebPanel panel_;
    std::string certificate_;
    std::string key_;
};

}  // namespace

void add_panel_commands(ConfigStore& config) {
    static PanelConsole console(config, panel_store(), panel_host());
    static const NodeCommands own = node_commands();
    node_commands() = [](const std::string& line, std::string& answer) {
        if (console.handle(line, answer)) {
            std::string certificate;
            if (line == "panel show" && nvs_read("cert", certificate)) answer += "\ncertificate_sha256=" + fingerprint_of(certificate);
            return true;
        }
        return own && own(line, answer);
    };
}

void start_panel(ConfigStore& config, const Settings& settings, const Identity& identity, const Status& status, NodeApp& app,
                 std::mutex& config_mutex, PanelUpload upload, PanelGithub github) {
    panel_host().set(identity, status, app);
    panel_host().use_github(std::move(github));
    if (!settings.panel_enabled()) return;
    static Panel panel(config, settings, config_mutex, std::move(upload));
    xTaskCreate(
        [](void* self) {
            static_cast<Panel*>(self)->serve();
            vTaskDelete(nullptr);
        },
        "panel", 16384, &panel, 2, nullptr);
}

}  // namespace nexuswave::esp
