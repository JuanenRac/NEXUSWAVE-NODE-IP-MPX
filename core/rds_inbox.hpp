// NEXUSWAVE-NODE-IP-MPX - the RDS settings that arrive as the order "rds.apply", handed to the thread that modulates.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// handle() and restore() may run on the thread of the link and take() on the one of the chain: the rules and the keeping
// are those of RdsOrders (core/dsp/rds_order.hpp), and the generator is only touched by whoever takes the settings.

#pragma once

#include <mutex>
#include <string>
#include <vector>

#include "dsp/rds_order.hpp"

namespace nexuswave {

class RdsInbox {
public:
    // keeper keeps the accepted text for the next start; without one it is kept until the program ends.
    explicit RdsInbox(dsp::RdsStore* keeper = nullptr) : store_(keeper), orders_(rules_, store_) {}

    // At start: the kept settings wait to be taken. False when there are none or they no longer pass the rules.
    bool restore() {
        const std::lock_guard<std::mutex> lock(mutex_);
        const bool restored = orders_.restore();
        fresh_ = fresh_ || restored;
        return restored;
    }

    // The answers of the order; refused settings leave the ones in use as they are.
    std::vector<dsp::RdsAnswer> handle(const std::string& settings, std::uint64_t expires_ms) {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::vector<dsp::RdsAnswer> answers = orders_.handle({"rds.apply", settings, expires_ms});
        fresh_ = fresh_ || (!answers.empty() && answers.back().result == "done");
        return answers;
    }

    // True once for each new set of settings, with them in out.
    bool take(dsp::RdsConfig& out) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!fresh_) return false;
        fresh_ = false;
        out = rules_.config();
        return true;
    }

private:
    struct Store : dsp::RdsStore {
        explicit Store(dsp::RdsStore* to) : keeper(to) {}
        bool load(std::string& out) override { return keeper != nullptr && keeper->load(out); }
        bool save(const std::string& text) override { return keeper == nullptr || keeper->save(text); }
        dsp::RdsStore* keeper;
    };

    std::mutex mutex_;
    Store store_;
    dsp::RdsScheduler rules_{dsp::RdsProfile::kFull};
    dsp::RdsOrders orders_;
    bool fresh_ = false;
};

}  // namespace nexuswave
