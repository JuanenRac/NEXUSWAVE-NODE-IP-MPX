// NEXUSWAVE-AUDIO-DSP - Emergency Warning System of RDS: the settings.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// From IEC 62106: group 1A variant 7 identifies the warning channel, group 9A carries the warning (37 bits whose meaning
// each country or authority sets: the station writes them as they are) and the programme types 31 and 30 mean alarm and
// alarm test. Off from the factory. Checked against the field layout only: no receiver has decoded these groups.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nexuswave::dsp {

constexpr std::size_t kRdsMaxEwsMessages = 8;
constexpr std::uint8_t kRdsPtyAlarmTest = 30;
constexpr std::uint8_t kRdsPtyAlarm = 31;
constexpr int kRdsEwsEvery = 4;  // while warning, one group 9A in every so many groups
constexpr int kRdsEwsDefaultMinutes = 30;  // how long an alarm or a test lasts from the factory
constexpr int kRdsEwsMaxMinutes = 1440;    // the longest limit that can be set; 0 sets none

enum class RdsAlarm { kOff, kTest, kAlarm };

// The content of one group 9A.
struct RdsEwsMessage {
    int bits = 0;  // the five bits of block B
    int c = 0;     // block C
    int d = 0;     // block D
};

struct RdsEws {
    bool on = false;
    int id = -1;  // identification of the warning channel, 12 bits, sent in 1A; -1 sends none
    RdsAlarm alarm = RdsAlarm::kOff;  // what is being said now; without `on` it has no effect
    std::vector<RdsEwsMessage> messages;  // sent while the alarm or the test is on
    int max_min = kRdsEwsDefaultMinutes;  // the alarm or the test ends by itself after this; 0 never

    bool warning() const { return on && alarm != RdsAlarm::kOff; }
};

// The limit counted in groups on air, at 1187.5 bit/s and 104 bits a group, so that it needs no clock; 0 is no limit.
inline std::uint64_t rds_ews_groups(const RdsEws& ews) { return static_cast<std::uint64_t>(ews.max_min) * 71250U / 104U; }

inline bool rds_ews_valid(const RdsEws& ews) {
    if (ews.id < -1 || ews.id > 0xFFF || ews.max_min < 0 || ews.max_min > kRdsEwsMaxMinutes ||
        ews.messages.size() > kRdsMaxEwsMessages) return false;
    for (const RdsEwsMessage& message : ews.messages) {
        if (message.bits < 0 || message.bits > 31 || message.c < 0 || message.c > 0xFFFF || message.d < 0 || message.d > 0xFFFF) {
            return false;
        }
    }
    return true;
}

}  // namespace nexuswave::dsp
