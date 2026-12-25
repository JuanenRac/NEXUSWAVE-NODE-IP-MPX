// NEXUSWAVE-AUDIO-DSP - Traffic Message Channel (ALERT-C) over RDS: the settings and the words of its groups.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Own implementation from the published standards: ISO 14819-1 (ALERT-C) and IEC 62106 (RDS, groups 3A and 8A). Only the
// open service (application CD46) with basic timing is made; the conditional access one is not. No event list and no
// location table come with it: the station writes the codes of the tables it is entitled to use. Checked against the
// field layout only: no receiver has decoded these groups.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "rds_charset.hpp"

namespace nexuswave::dsp {

constexpr int kRdsTmcAid = 0xCD46;  // application identification of ALERT-C, announced by 3A
constexpr int kRdsTmcGroup = 8;     // the group type (version A) it travels in
constexpr std::size_t kRdsMaxTmcMessages = 16;
constexpr std::size_t kRdsTmcMaxFree = 4;  // groups that may follow the first one of a message
constexpr std::size_t kRdsTmcNameLength = 8;
constexpr std::size_t kRdsTmcServiceEvery = 16;  // turns of TMC between two announcements (3A and provider name)

// An optional field of a message: a label of four bits and its value (ISO 14819-1, free format).
struct RdsTmcField {
    int label = 0;
    int value = 0;
};

struct RdsTmcMessage {
    int location = 0;  // 1 to 65535, a code of the location table of the service
    int event = 0;     // 1 to 2047, a code of the event list
    int extent = 0;    // 0 to 7 further locations affected
    bool negative = false;  // direction of the queue from the location
    int duration = 0;  // duration and persistence, 0 to 7
    bool diversion = false;  // drivers are advised to take a diversion
    std::vector<RdsTmcField> fields;
};

struct RdsTmc {
    bool on = false;
    int ltn = 0;   // location table number, 1 to 63
    int sid = 0;   // service identifier, 0 to 63
    bool afi = false;  // the frequencies of 0A carry the same TMC service
    std::string scope = "N";  // letters of INRU: international, national, regional, urban
    int gap = 5;     // other groups between two TMC groups: 3, 5, 8 or 11
    int repeat = 2;  // times each message is sent in a row (a receiver wants to see it twice)
    std::string provider;  // service provider name, up to eight characters
    std::vector<RdsTmcMessage> messages;
};

// Bits of the value of each label; -1: reserved, not accepted.
inline int rds_tmc_field_bits(int label) {
    static constexpr int bits[16] = {3, 3, 5, 5, 5, 8, 8, 8, 8, 11, 16, 16, -1, 16, 0, -1};
    return label >= 0 && label < 16 ? bits[label] : -1;
}

// The optional fields of a message as they are sent. In a message of several groups there is no room for the duration and
// for the diversion advice in their own places, so they travel as the fields 0 and 1 (control code 5).
inline std::vector<RdsTmcField> rds_tmc_sent_fields(const RdsTmcMessage& message) {
    std::vector<RdsTmcField> fields;
    if (message.fields.empty()) return fields;
    if (message.duration > 0) fields.push_back({0, message.duration});
    if (message.diversion) fields.push_back({1, 5});
    fields.insert(fields.end(), message.fields.begin(), message.fields.end());
    return fields;
}

// The fields packed most significant bit first into pieces of 28 bits, one for each group after the first; the rest of
// the last piece is zero.
inline std::vector<std::uint32_t> rds_tmc_pieces(const RdsTmcMessage& message) {
    std::vector<std::uint32_t> pieces;
    int used = 28;
    const auto put = [&pieces, &used](unsigned value, int bits) {
        for (int bit = bits - 1; bit >= 0; --bit) {
            if (used == 28) {
                pieces.push_back(0);
                used = 0;
            }
            pieces.back() |= static_cast<std::uint32_t>((value >> bit) & 1U) << (27 - used);
            ++used;
        }
    };
    for (const RdsTmcField& field : rds_tmc_sent_fields(message)) {
        const int bits = rds_tmc_field_bits(field.label);
        if (bits < 0) continue;
        put(static_cast<unsigned>(field.label), 4);
        put(static_cast<unsigned>(field.value), bits);
    }
    return pieces;
}

// What goes in one group 8A: the five bits of block B and blocks C and D.
struct RdsTmcWords {
    unsigned low = 0;
    std::uint16_t c = 0;
    std::uint16_t d = 0;
};

// The groups of one message: one group, or a first one and up to four more. continuity (1 to 6) tells a message of
// several groups from the one sent before it.
inline std::vector<RdsTmcWords> rds_tmc_words(const RdsTmcMessage& message, unsigned continuity) {
    const std::uint16_t main = static_cast<std::uint16_t>(((message.negative ? 1U : 0U) << 14) |
                                                          ((static_cast<unsigned>(message.extent) & 7U) << 11) |
                                                          (static_cast<unsigned>(message.event) & 0x7FFU));
    const std::uint16_t location = static_cast<std::uint16_t>(message.location);
    const std::vector<std::uint32_t> pieces = rds_tmc_pieces(message);
    if (pieces.empty()) {  // single group: T=0, F=1 and the duration in block B
        return {{0x08U | (static_cast<unsigned>(message.duration) & 7U),
                 static_cast<std::uint16_t>(main | (message.diversion ? 0x8000U : 0U)), location}};
    }
    std::vector<RdsTmcWords> words = {{continuity & 7U, static_cast<std::uint16_t>(main | 0x8000U), location}};
    for (std::size_t i = 0; i < pieces.size() && i < kRdsTmcMaxFree; ++i) {
        // The second group says so, and every one says how many follow it.
        const unsigned head = ((i == 0 ? 1U : 0U) << 14) | (static_cast<unsigned>(pieces.size() - 1 - i) << 12);
        words.push_back({continuity & 7U, static_cast<std::uint16_t>(head | ((pieces[i] >> 16) & 0x0FFFU)),
                         static_cast<std::uint16_t>(pieces[i] & 0xFFFFU)});
    }
    return words;
}

// The message bits of the 3A that announces the service: variant 0 (location table, scope) and variant 1 (gap, service).
inline int rds_tmc_announcement(const RdsTmc& tmc, int variant) {
    if (variant == 0) {
        const auto has = [&tmc](char letter) { return tmc.scope.find(letter) != std::string::npos ? 1 : 0; };
        return (tmc.ltn << 6) | ((tmc.afi ? 1 : 0) << 5) | (has('I') << 3) | (has('N') << 2) | (has('R') << 1) | has('U');
    }
    const int gap = tmc.gap == 3 ? 0 : tmc.gap == 5 ? 1 : tmc.gap == 8 ? 2 : 3;
    return (1 << 14) | (gap << 12) | (tmc.sid << 6);
}

// The two tuning groups 8A (variants 4 and 5) with the name of the service provider; none without a name.
inline std::vector<RdsTmcWords> rds_tmc_provider_words(const RdsTmc& tmc) {
    std::string name;
    if (tmc.provider.empty() || !rds_encode_text(tmc.provider, name)) return {};
    name.resize(kRdsTmcNameLength, ' ');
    const auto pair = [&name](std::size_t at) {
        return static_cast<std::uint16_t>((static_cast<unsigned char>(name[at]) << 8) | static_cast<unsigned char>(name[at + 1]));
    };
    return {{0x14U, pair(0), pair(2)}, {0x15U, pair(4), pair(6)}};
}

inline bool rds_tmc_message_valid(const RdsTmcMessage& message) {
    if (message.location < 1 || message.location > 0xFFFF || message.event < 1 || message.event > 2047 || message.extent < 0 ||
        message.extent > 7 || message.duration < 0 || message.duration > 7) {
        return false;
    }
    for (const RdsTmcField& field : message.fields) {
        const int bits = rds_tmc_field_bits(field.label);
        if (bits < 0 || field.value < 0 || field.value >= (1 << bits)) return false;
    }
    return rds_tmc_pieces(message).size() <= kRdsTmcMaxFree;
}

// The rules of the settings of the service, apart from those of each message.
inline bool rds_tmc_service_valid(const RdsTmc& tmc) {
    std::string name;
    if (tmc.ltn < 0 || tmc.ltn > 63 || (tmc.on && tmc.ltn == 0) || tmc.sid < 0 || tmc.sid > 63) return false;
    if (tmc.gap != 3 && tmc.gap != 5 && tmc.gap != 8 && tmc.gap != 11) return false;
    if (tmc.repeat < 1 || tmc.repeat > 3) return false;
    if (tmc.scope.empty()) return false;
    for (std::size_t i = 0; i < tmc.scope.size(); ++i) {
        const char letter = tmc.scope[i];
        if (std::string("INRU").find(letter) == std::string::npos || tmc.scope.find(letter) != i) return false;
    }
    return tmc.provider.empty() || (rds_encode_text(tmc.provider, name) && name.size() <= kRdsTmcNameLength);
}

inline bool operator==(const RdsTmcField& a, const RdsTmcField& b) { return a.label == b.label && a.value == b.value; }

inline bool operator==(const RdsTmcMessage& a, const RdsTmcMessage& b) {
    return a.location == b.location && a.event == b.event && a.extent == b.extent && a.negative == b.negative &&
           a.duration == b.duration && a.diversion == b.diversion && a.fields == b.fields;
}

inline bool operator==(const RdsTmc& a, const RdsTmc& b) {
    return a.on == b.on && a.ltn == b.ltn && a.sid == b.sid && a.afi == b.afi && a.scope == b.scope && a.gap == b.gap &&
           a.repeat == b.repeat && a.provider == b.provider && a.messages == b.messages;
}

}  // namespace nexuswave::dsp
