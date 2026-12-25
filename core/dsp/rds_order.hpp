// NEXUSWAVE-AUDIO-DSP - the order "rds.apply" of the server: checks the settings, keeps them and puts them in use.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Nothing here opens a connection: the platform reads the message, calls handle() and sends back each answer in order.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "rds_config.hpp"
#include "rds_live.hpp"
#include "rds_scheduler.hpp"

namespace nexuswave::dsp {

// Where the accepted text is kept, so that it is in use again after a restart.
class RdsStore {
public:
    virtual ~RdsStore() = default;
    virtual bool load(std::string& out) = 0;  // false when nothing was kept
    virtual bool save(const std::string& text) = 0;
};

struct RdsOrder {
    std::string name;
    std::string settings;  // arguments.settings, empty when the order has none
    std::uint64_t expires_ms = 0;
};

struct RdsAnswer {
    std::string result;  // "ack", "nack", "done" or "failed", as in node.command.result
    std::string reason;  // empty when there is nothing to say
};

class RdsOrders {
public:
    RdsOrders(RdsScheduler& scheduler, RdsStore& store) : scheduler_(scheduler), store_(store) {}

    // With a live layer the settings go through it, so that the timetable and the inputs work over them.
    RdsOrders(RdsLive& live, RdsStore& store) : scheduler_(live.scheduler()), store_(store), live_(&live) {}

    // At start: puts the kept settings in use. False when there are none or they no longer pass the rules.
    bool restore() {
        std::string text;
        if (!store_.load(text)) return false;
        RdsParseResult read = rds_parse(text);
        read.config.ews.alarm = RdsAlarm::kOff;  // a restart never brings an old warning back on air
        return read.ok && use(read.config);
    }

    // now_ms is the time since 1970 when the node knows it. Refused settings leave the ones in use as they are.
    std::vector<RdsAnswer> handle(const RdsOrder& order, std::optional<std::uint64_t> now_ms = std::nullopt) {
        if (order.name != "rds.apply") return {{"nack", "unsupported_order"}};
        if (now_ms.has_value() && *now_ms >= order.expires_ms) return {{"nack", "expired"}};
        const RdsParseResult read = rds_parse(order.settings);
        if (!read.ok) return {{"nack", "settings_unreadable"}};
        const std::vector<std::string> errors = rds_validate(read.config);
        if (!errors.empty()) {
            std::string reason;
            for (const std::string& error : errors) reason += (reason.empty() ? "" : ",") + error;
            return {{"nack", reason}};
        }
        // Kept first: what is in use is always what a restart brings back.
        if (!store_.save(order.settings)) return {{"ack", ""}, {"failed", "not_saved"}};
        use(read.config);
        return {{"ack", ""}, {"done", ""}};
    }

private:
    bool use(const RdsConfig& config) {
        if (live_ != nullptr) return live_->apply(config).empty();
        scheduler_.rearm_warning();
        return scheduler_.set_config(config).empty();
    }

    RdsScheduler& scheduler_;
    RdsStore& store_;
    RdsLive* live_ = nullptr;
};

}  // namespace nexuswave::dsp
