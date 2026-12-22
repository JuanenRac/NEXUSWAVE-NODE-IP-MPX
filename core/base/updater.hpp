// NEXUSWAVE-FIRMWARE - signed firmware update and safe rollback, as a model over the flash of the platform.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// An image comes with a small signature file (schema nexuswave-fw-update/1). The signature covers
// nexuswave-fw/1|<component>|<board>|<version>|<size>|<sha256>. Nothing is written before the signature holds,
// and the new image is not chosen for the next boot unless its size and hash match what was signed.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <utility>

#include "ed25519_verify.hpp"
#include "sha256.hpp"

namespace nexuswave {

constexpr std::size_t kMaxSignatureBytes = 1024;
constexpr std::uint32_t kDefaultConfirmDeadlineMs = 30000;

// The two application slots of the platform.
class Slots {
public:
    virtual ~Slots() = default;
    virtual bool pending_confirmation() = 0;                 // the running image is new and not confirmed yet
    virtual bool begin(std::uint32_t size) = 0;              // prepares the slot that is not running
    virtual bool write(const std::uint8_t* data, std::size_t length) = 0;
    virtual bool finish() = 0;                               // the platform's own check of the image
    virtual bool activate() = 0;                             // boot the new image next, once, until it is confirmed
    virtual void abort() = 0;
    virtual bool confirm() = 0;                              // keep the running image
    virtual bool revert() = 0;                               // boot the other image next
};

// Gives up to `capacity` bytes: the count, 0 at the end, a negative number on a failure.
using Reader = std::function<int(std::uint8_t* buffer, std::size_t capacity)>;

enum class UpdateSource { kDirect, kGithub };

struct UpdatePolicy {
    bool direct = false;
    bool github = false;
    bool safe_to_update = true;  // the caller clears it while the node must not restart (RF on, for example)
    bool allows(UpdateSource source) const { return source == UpdateSource::kDirect ? direct : github; }
};

enum class UpdateResult {
    kOk, kDisabled, kNotSafe, kPendingConfirmation, kNoKey, kBadSignatureFile, kBadSignature, kWrongComponent,
    kWrongBoard, kNotNewer, kNoRoom, kReadFailed, kWriteFailed, kSizeMismatch, kHashMismatch, kImageRejected, kNoRelease
};

inline const char* update_result_name(UpdateResult result) {
    static const char* names[] = {"ok", "disabled", "not_safe", "pending_confirmation", "no_key", "bad_signature_file",
                                  "bad_signature", "wrong_component", "wrong_board", "not_newer", "no_room",
                                  "read_failed", "write_failed", "size_mismatch", "hash_mismatch", "image_rejected",
                                  "no_release"};
    return names[static_cast<int>(result)];
}

// Three or four numbers separated by dots.
inline bool parse_version(const std::string& text, std::uint32_t (&out)[4]) {
    out[0] = out[1] = out[2] = out[3] = 0;
    int part = 0;
    int digits = 0;
    for (const char c : text) {
        if (c >= '0' && c <= '9') {
            if (++digits > 6) return false;
            out[part] = out[part] * 10 + static_cast<std::uint32_t>(c - '0');
        } else if (c == '.' && digits > 0 && part < 3) {
            ++part;
            digits = 0;
        } else {
            return false;
        }
    }
    return digits > 0 && part >= 2;
}

// Downgrades and the same version are refused; so is anything that is not a version.
inline bool is_newer(const std::string& candidate, const std::string& running) {
    std::uint32_t a[4];
    std::uint32_t b[4];
    if (!parse_version(candidate, a) || !parse_version(running, b)) return false;
    for (int i = 0; i < 4; ++i) {
        if (a[i] != b[i]) return a[i] > b[i];
    }
    return false;
}

inline bool from_hex(const std::string& text, std::uint8_t* out, std::size_t bytes) {
    if (text.size() != bytes * 2) return false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        int value = -1;
        if (c >= '0' && c <= '9') value = c - '0';
        if (c >= 'a' && c <= 'f') value = c - 'a' + 10;
        if (value < 0) return false;
        out[i / 2] = static_cast<std::uint8_t>(i % 2 == 0 ? value << 4 : out[i / 2] | value);
    }
    return true;
}

// The value of a key of a flat JSON object: a string without escapes, or a whole number. Empty when absent.
inline std::string json_field(const std::string& text, const std::string& key) {
    const std::string name = "\"" + key + "\"";
    std::size_t at = text.find(name);
    if (at == std::string::npos) return {};
    at = text.find_first_not_of(" \t\r\n", at + name.size());
    if (at == std::string::npos || text[at] != ':') return {};
    at = text.find_first_not_of(" \t\r\n", at + 1);
    if (at == std::string::npos) return {};
    if (text[at] == '"') {
        const std::size_t end = text.find('"', at + 1);
        if (end == std::string::npos) return {};
        const std::string value = text.substr(at + 1, end - at - 1);
        return value.find('\\') == std::string::npos ? value : std::string();
    }
    const std::size_t end = text.find_first_not_of("0123456789", at);
    return text.substr(at, (end == std::string::npos ? text.size() : end) - at);
}

struct ImageSignature {
    std::string component;
    std::string board;
    std::string version;
    std::string sha256;
    std::string signature;
    std::uint32_t size = 0;
};

inline bool parse_signature(const std::string& text, ImageSignature& out) {
    if (text.size() > kMaxSignatureBytes || json_field(text, "schema") != "nexuswave-fw-update/1") return false;
    out.component = json_field(text, "component");
    out.board = json_field(text, "board");
    out.version = json_field(text, "version");
    out.sha256 = json_field(text, "sha256");
    out.signature = json_field(text, "signature");
    const std::string size = json_field(text, "size");
    if (size.empty() || size.size() > 9 || size.find_first_not_of("0123456789") != std::string::npos) return false;
    out.size = 0;
    for (const char c : size) out.size = out.size * 10 + static_cast<std::uint32_t>(c - '0');
    std::uint8_t digest[32];
    return !out.component.empty() && !out.board.empty() && !out.version.empty() && out.size > 0 && from_hex(out.sha256, digest, 32);
}

inline std::string signed_message(const ImageSignature& image) {
    return "nexuswave-fw/1|" + image.component + "|" + image.board + "|" + image.version + "|" + std::to_string(image.size) +
           "|" + image.sha256;
}

struct RunningImage {
    std::string component;
    std::string board;
    std::string version;
};

class Updater {
public:
    Updater(Slots& slots, RunningImage running, std::string public_key_hex)
        : slots_(slots), running_(std::move(running)), key_hex_(std::move(public_key_hex)) {}

    void set_policy(const UpdatePolicy& policy) { policy_ = policy; }
    const UpdatePolicy& policy() const { return policy_; }
    const RunningImage& running() const { return running_; }

    // What can be decided before anything is asked to anybody.
    UpdateResult may_update(UpdateSource source) {
        if (!policy_.allows(source)) return UpdateResult::kDisabled;
        if (!policy_.safe_to_update) return UpdateResult::kNotSafe;
        // The other slot holds the image to go back to until the running one is confirmed.
        if (slots_.pending_confirmation()) return UpdateResult::kPendingConfirmation;
        return UpdateResult::kOk;
    }

    UpdateResult check(const std::string& signature_text, ImageSignature& image) const {
        std::uint8_t key[32];
        std::uint8_t signature[64];
        if (!from_hex(key_hex_, key, 32)) return UpdateResult::kNoKey;
        if (!parse_signature(signature_text, image)) return UpdateResult::kBadSignatureFile;
        if (!from_hex(image.signature, signature, 64)) return UpdateResult::kBadSignatureFile;
        const std::string message = signed_message(image);
        if (!ed25519::verify(signature, reinterpret_cast<const std::uint8_t*>(message.data()), message.size(), key)) {
            return UpdateResult::kBadSignature;
        }
        if (image.component != running_.component) return UpdateResult::kWrongComponent;
        if (image.board != running_.board) return UpdateResult::kWrongBoard;
        if (!is_newer(image.version, running_.version)) return UpdateResult::kNotNewer;
        return UpdateResult::kOk;
    }

    UpdateResult apply(UpdateSource source, const std::string& signature_text, const Reader& reader) {
        UpdateResult result = may_update(source);
        if (result != UpdateResult::kOk) return result;
        ImageSignature image;
        result = check(signature_text, image);
        if (result != UpdateResult::kOk) return result;
        if (!slots_.begin(image.size)) return UpdateResult::kNoRoom;
        result = stream(image, reader);
        if (result != UpdateResult::kOk) slots_.abort();
        return result;
    }

    // Goes back to the other image, on request.
    UpdateResult revert() {
        if (!policy_.safe_to_update) return UpdateResult::kNotSafe;
        return slots_.revert() ? UpdateResult::kOk : UpdateResult::kImageRejected;
    }

private:
    UpdateResult stream(const ImageSignature& image, const Reader& reader) {
        Sha256 hash;
        std::uint8_t buffer[1024];
        std::uint32_t total = 0;
        for (;;) {
            const int count = reader(buffer, sizeof(buffer));
            if (count < 0) return UpdateResult::kReadFailed;
            if (count == 0) break;
            const std::uint32_t length = static_cast<std::uint32_t>(count);
            if (length > image.size - total) return UpdateResult::kSizeMismatch;
            if (!slots_.write(buffer, length)) return UpdateResult::kWriteFailed;
            hash.update(buffer, length);
            total += length;
        }
        if (total != image.size) return UpdateResult::kSizeMismatch;
        if (hash.hex() != image.sha256) return UpdateResult::kHashMismatch;
        if (!slots_.finish() || !slots_.activate()) return UpdateResult::kImageRejected;
        return UpdateResult::kOk;
    }

    Slots& slots_;
    RunningImage running_;
    std::string key_hex_;
    UpdatePolicy policy_;
};

enum class SelfTest { kRunning, kPassed, kFailed };
enum class BootAction { kNone, kWait, kConfirm, kRollback };

// What to do with the running image. A new one is kept only after its self-test; if that fails or takes too long, it goes back.
inline BootAction boot_action(bool pending, SelfTest test, std::uint64_t uptime_ms,
                              std::uint32_t deadline_ms = kDefaultConfirmDeadlineMs) {
    if (!pending) return BootAction::kNone;
    if (test == SelfTest::kFailed) return BootAction::kRollback;
    if (test == SelfTest::kPassed) return BootAction::kConfirm;
    return uptime_ms > deadline_ms ? BootAction::kRollback : BootAction::kWait;
}

}  // namespace nexuswave
