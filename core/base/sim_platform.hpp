// NEXUSWAVE-FIRMWARE - a node in memory: settings store and two application slots, for tests on a PC.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <string>

#include "node_config.hpp"
#include "updater.hpp"

namespace nexuswave {

struct SimStore : BlobStore {
    std::string slots[2];
    bool fail_writes = false;

    bool read(int slot, std::string& out) override {
        out = slots[slot];
        return !out.empty();
    }
    bool write(int slot, const std::string& data) override {
        if (fail_writes) return false;
        slots[slot] = data;
        return true;
    }
};

// Behaves like a bootloader with rollback: a new image gets one boot to be confirmed.
struct SimSlots : Slots {
    std::string images[2] = {"factory", ""};
    int running = 0;
    int next = 0;
    bool pending = false;
    bool fresh = false;  // activated and not booted yet
    std::size_t capacity = 64 * 1024;
    int writes = 0;
    int fail_write_at = -1;
    bool reject_image = false;

    bool pending_confirmation() override { return pending; }
    bool begin(std::uint32_t size) override {
        if (size > capacity) return false;
        images[1 - running].clear();
        return true;
    }
    bool write(const std::uint8_t* data, std::size_t length) override {
        if (writes++ == fail_write_at) return false;
        images[1 - running].append(reinterpret_cast<const char*>(data), length);
        return true;
    }
    bool finish() override { return !reject_image; }
    bool activate() override {
        next = 1 - running;
        fresh = true;
        return true;
    }
    void abort() override { images[1 - running].clear(); }
    bool confirm() override {
        pending = false;
        return true;
    }
    bool revert() override {
        if (images[1 - running].empty()) return false;
        next = 1 - running;
        pending = false;
        fresh = false;
        return true;
    }

    void reboot() {
        if (pending) {
            next = 1 - running;  // it was never confirmed
            pending = false;
        }
        running = next;
        if (fresh) {
            pending = true;
            fresh = false;
        }
    }
};

}  // namespace nexuswave
