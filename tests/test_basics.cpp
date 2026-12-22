// NEXUSWAVE-FIRMWARE - settings, identity, signed updates and rollback on a simulated node.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "identity.hpp"
#include "release_source.hpp"
#include "sim_platform.hpp"
#include "update_key.hpp"
#include "update_vectors.hpp"

using namespace nexuswave;

#define CHECK(condition)                              \
    do {                                              \
        if (!(condition)) {                           \
            std::printf("FAIL line %d\n", __LINE__); \
            return 1;                                 \
        }                                             \
    } while (false)

static std::string image_bytes(std::size_t length = 5000) {
    std::string image;
    for (std::size_t i = 0; i < length; ++i) image += static_cast<char>((i * 7) % 256);
    return image;
}

static Reader reader_of(const std::string& data) {
    std::size_t at = 0;
    return [data, at](std::uint8_t* buffer, std::size_t capacity) mutable {
        const std::size_t count = std::min(capacity, data.size() - at);
        std::memcpy(buffer, data.data() + at, count);
        at += count;
        return static_cast<int>(count);
    };
}

static const RunningImage kRunning{"nexuswave-test", "sim", "0.1.0"};

static UpdatePolicy both_on() {
    UpdatePolicy policy;
    policy.direct = true;
    policy.github = true;
    return policy;
}

static int digests() {
    CHECK(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    std::uint8_t key[32];
    CHECK(from_hex(kUpdatePublicKeyHex, key, 32));
    return 0;
}

static int settings() {
    SimStore memory;
    ConfigStore store(memory);
    CHECK(store.load() == ConfigSource::kDefaults);
    CHECK(!store.settings().direct_updates() && !store.settings().github_updates());
    Settings wanted = store.settings();
    CHECK(!policy_of(wanted).direct && !policy_of(wanted).github);
    CHECK(wanted.set("node_id", "studio-2"));
    CHECK(!wanted.set("node_id", "a/b") && !wanted.set("node_id", "") && !wanted.set("update_github", "yes"));
    CHECK(!wanted.set("mqtt_uri", "http://broker") && !wanted.set("password", "x"));
    CHECK(wanted.set("mqtt_uri", "mqtts://broker.local:8883") && wanted.set("update_direct", "1"));
    CHECK(store.save(wanted) && store.revision() == 1);
    CHECK(wanted.set("node_id", "studio-3") && store.save(wanted));

    ConfigStore again(memory);
    CHECK(again.load() == ConfigSource::kStored);
    CHECK(again.revision() == 2 && again.settings().node_id == "studio-3" && again.settings().direct_updates());
    memory.slots[1] += "x";  // the newest copy is damaged: the one before is used
    CHECK(again.load() == ConfigSource::kRecovered);
    CHECK(again.revision() == 1 && again.settings().node_id == "studio-2");
    CHECK(again.save(again.settings()) && again.load() == ConfigSource::kStored && again.revision() == 2);
    memory.fail_writes = true;
    CHECK(!again.save(wanted) && again.settings().node_id == "studio-2");
    memory.slots[0] = memory.slots[1] = "rubbish";
    CHECK(again.load() == ConfigSource::kRecovered && again.settings().node_id == "node-1");

    // A key that a newer image added does not hide the rest.
    const std::string body = "NXCFG 1\nrevision=7\nfuture=1\nnode_id=kept\n";
    memory.slots[0] = body + "sha256=" + sha256_hex(body) + "\n";
    memory.slots[1].clear();
    CHECK(again.load() == ConfigSource::kStored && again.settings().node_id == "kept" && again.revision() == 7);
    return 0;
}

static int identity() {
    CHECK(identity_json({"nexuswave-test", "0.1.0", "sim", "a\"b\n"}) ==
          "{\"component\":\"nexuswave-test\",\"version\":\"0.1.0\",\"board\":\"sim\",\"node_id\":\"a\\\"b\\u000a\"}");
    Status status;
    status.uptime_ms = 5;
    CHECK(status_json(status) ==
          "{\"health\":\"ok\",\"uptime_ms\":5,\"config_revision\":0,\"direct_updates\":false,\"github_updates\":false,"
          "\"pending_confirmation\":false}");
    CHECK(is_newer("0.10.0", "0.9.9") && is_newer("1.0.0.1", "1.0.0") && !is_newer("0.1.0", "0.1.0"));
    CHECK(!is_newer("0.0.9", "0.1.0") && !is_newer("1.0", "0.1.0") && !is_newer("x.y.z", "0.1.0"));
    return 0;
}

static int direct_update() {
    SimSlots slots;
    Updater updater(slots, kRunning, kTestKeyHex);
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kDisabled);
    UpdatePolicy policy = both_on();
    policy.safe_to_update = false;
    updater.set_policy(policy);
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kNotSafe);
    updater.set_policy(both_on());
    CHECK(updater.apply(UpdateSource::kDirect, "{}", reader_of(image_bytes())) == UpdateResult::kBadSignatureFile);
    std::string altered = kGood;
    altered.replace(altered.find("0.2.0"), 5, "0.3.0");
    CHECK(updater.apply(UpdateSource::kDirect, altered, reader_of(image_bytes())) == UpdateResult::kBadSignature);
    CHECK(updater.apply(UpdateSource::kDirect, kOlder, reader_of(image_bytes())) == UpdateResult::kNotNewer);
    CHECK(updater.apply(UpdateSource::kDirect, kOtherComponent, reader_of(image_bytes())) == UpdateResult::kWrongComponent);
    CHECK(updater.apply(UpdateSource::kDirect, kOtherBoard, reader_of(image_bytes())) == UpdateResult::kWrongBoard);
    Updater other_key(slots, kRunning, kUpdatePublicKeyHex);
    other_key.set_policy(both_on());
    CHECK(other_key.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kBadSignature);
    Updater no_key(slots, kRunning, "");
    no_key.set_policy(both_on());
    CHECK(no_key.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kNoKey);
    CHECK(slots.writes == 0 && slots.next == 0);  // nothing was written for any of the refusals

    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes(4999))) == UpdateResult::kSizeMismatch);
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes(5001))) == UpdateResult::kSizeMismatch);
    std::string changed = image_bytes();
    changed[10] ^= 1;
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(changed)) == UpdateResult::kHashMismatch);
    CHECK(updater.apply(UpdateSource::kDirect, kGood, [](std::uint8_t*, std::size_t) { return -1; }) == UpdateResult::kReadFailed);
    slots.fail_write_at = slots.writes + 1;
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kWriteFailed);
    slots.fail_write_at = -1;
    slots.reject_image = true;
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kImageRejected);
    slots.reject_image = false;
    slots.capacity = 100;
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kNoRoom);
    slots.capacity = 64 * 1024;
    CHECK(slots.next == 0 && slots.images[1].empty());

    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kOk);
    slots.reboot();
    CHECK(slots.running == 1 && slots.pending && slots.images[1] == image_bytes());
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kPendingConfirmation);
    return 0;
}

static int rollback() {
    CHECK(boot_action(false, SelfTest::kFailed, 0) == BootAction::kNone);
    CHECK(boot_action(true, SelfTest::kRunning, 30000) == BootAction::kWait);
    CHECK(boot_action(true, SelfTest::kRunning, 30001) == BootAction::kRollback);
    CHECK(boot_action(true, SelfTest::kFailed, 0) == BootAction::kRollback);
    CHECK(boot_action(true, SelfTest::kPassed, 99999) == BootAction::kConfirm);

    SimSlots slots;
    Updater updater(slots, kRunning, kTestKeyHex);
    updater.set_policy(both_on());
    CHECK(updater.revert() == UpdateResult::kImageRejected);  // there is no other image yet
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kOk);
    slots.reboot();
    slots.reboot();  // power cut before the confirmation
    CHECK(slots.running == 0 && !slots.pending);
    CHECK(updater.apply(UpdateSource::kDirect, kGood, reader_of(image_bytes())) == UpdateResult::kOk);
    slots.reboot();
    CHECK(slots.confirm());
    slots.reboot();
    CHECK(slots.running == 1 && !slots.pending);
    CHECK(updater.revert() == UpdateResult::kOk);
    slots.reboot();
    CHECK(slots.running == 0);
    return 0;
}

struct FakeGithub : ReleaseFetcher {
    Release release;
    std::string signature = kGood;
    std::string image = image_bytes();
    int requests = 0;
    bool latest(const std::string& owner, const std::string& repository, Release& out) override {
        ++requests;
        out = release;
        return owner == "JuanenRac" && repository == "NEXUSWAVE-TEST";
    }
    bool fetch_text(const std::string&, std::size_t limit, std::string& out) override {
        ++requests;
        out = signature;
        return out.size() <= limit;
    }
    bool open(const std::string&, Reader& out) override {
        ++requests;
        out = reader_of(image);
        return true;
    }
};

static int github_update() {
    SimSlots slots;
    Updater updater(slots, kRunning, kTestKeyHex);
    FakeGithub github;
    const std::string base = "https://github.com/JuanenRac/NEXUSWAVE-TEST/releases/download/v0.2.0/";
    const std::string name = "nexuswave-test-0.2.0-sim-app.bin";
    github.release = {"v0.2.0", {{name, base + name}, {name + ".sig.json", base + name + ".sig.json"}}};
    UpdatePolicy direct_only;
    direct_only.direct = true;
    updater.set_policy(direct_only);
    CHECK(update_from_github(updater, github, "JuanenRac") == UpdateResult::kDisabled && github.requests == 0);
    updater.set_policy(both_on());

    Release elsewhere = github.release;
    elsewhere.assets[0].url = "https://example.org/" + name;
    ReleaseChoice choice;
    CHECK(!choose_release(elsewhere, "JuanenRac", "nexuswave-test", "sim", choice));
    CHECK(!choose_release(github.release, "JuanenRac", "nexuswave-test", "other", choice));
    github.release.tag = "nightly";
    CHECK(update_from_github(updater, github, "JuanenRac") == UpdateResult::kNoRelease);
    github.release.tag = "v0.2.0";
    github.signature = kOlder;  // signed, but not the version of the release
    CHECK(update_from_github(updater, github, "JuanenRac") == UpdateResult::kNotNewer);
    github.signature = kGood;
    CHECK(update_from_github(updater, github, "JuanenRac") == UpdateResult::kOk);
    slots.reboot();
    CHECK(slots.running == 1 && slots.pending);
    return 0;
}

int main() {
    if (digests() || settings() || identity() || direct_update() || rollback() || github_update()) return 1;
    std::printf("PASS\n");
    return 0;
}
