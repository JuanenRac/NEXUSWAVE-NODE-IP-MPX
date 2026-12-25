// NEXUSWAVE-AUDIO-DSP - the settings of the RDS of a station: model, strict validation and text form.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The same rules and the same text form are used by the editor of NEXUSWAVE-STUDIO (docs/RDS.md).

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "rds_charset.hpp"
#include "rds_ews.hpp"
#include "rds_tmc.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kRdsPsLength = 8;
constexpr std::size_t kRdsTextLength = 64;  // RadioText and scrolling text
constexpr std::size_t kRdsMaxAf = 25;
constexpr std::size_t kRdsMaxOtherNetworks = 8;
constexpr std::size_t kRdsMaxMapped = 4;
constexpr std::size_t kRdsMaxFileBytes = 8192;
constexpr std::size_t kRdsPtynLength = 8;
constexpr std::size_t kRdsLongPsBytes = 32;    // the long programme name is UTF-8: bytes, not characters
constexpr std::size_t kRdsMaxTitle = 64;       // RadioText Plus: the first tag holds 64 characters, the second 32
constexpr std::size_t kRdsMaxArtist = 32;
constexpr std::size_t kRdsMaxSequence = 32;
constexpr std::size_t kRdsMaxPsFrames = 40;
constexpr std::size_t kRdsMaxFreeGroups = 16;
constexpr std::size_t kRdsMaxOda = 4;
constexpr std::size_t kRdsMaxSlots = 16;
constexpr int kRdsMaxHoldSeconds = 86400;
constexpr int kRdsLowestFrameRepeat = 2;  // a receiver wants to see a name twice before it shows it
constexpr int kRdsHighestFrameRepeat = 99;

// Frequencies are whole tenths of MHz: 987 is 98.7 MHz. Alternative frequencies cover 87.6 to 107.9 MHz.
constexpr int kRdsLowestAf = 876;
constexpr int kRdsHighestAf = 1079;

// Clock offsets are half hours from UTC: -12:00 to +14:00.
constexpr int kRdsLowestOffset = -24;
constexpr int kRdsHighestOffset = 28;

// Another network announced by enhanced other networks (group 14). Texts are UTF-8.
struct RdsOtherNetwork {
    std::uint16_t pi = 0;
    std::string ps;
    bool tp = false;
    bool ta = false;
    std::uint8_t pty = 0;
    std::vector<int> af;
    std::vector<std::pair<int, int>> mapped;  // frequency of this station, frequency of the other network
};

// One name of a list of names: the text is UTF-8, at most eight characters of the RDS set.
struct RdsPsFrame {
    int repeat = kRdsLowestFrameRepeat;  // complete transmissions before the next one
    std::string text;
};

// A group whose content the station writes itself (a free format group, or the data of an open data application). The
// PI, the type, TP and PTY are put by the engine. Version B groups carry the PI in block C, so c is not used there.
struct RdsFreeGroup {
    int type = 0;           // 0 to 15
    bool version_b = false;
    int low = 0;            // the five free bits of block B
    int c = 0;              // block C
    int d = 0;              // block D
};

// An open data application announced by group 3A: the group it travels in, its identification and the message bits.
struct RdsOda {
    int type = 0;
    bool version_b = false;
    int aid = 0;
    int message = 0;
};

// One entry of the timetable. It starts on the days listed (1 Monday to 7 Sunday) at from and ends before to, both in
// minutes of the local day; to before from goes past midnight, and equal ones are the whole day. An empty text and a
// value of -1 leave what the station has.
struct RdsSlot {
    std::string days = "1234567";
    int from = 0;
    int to = 0;
    bool on = true;
    std::string ps;
    std::string radio_text;
    std::string ptyn;
    std::string long_ps;
    int pty = -1;
    int tp = -1;
    int ta = -1;
    int music = -1;
};

// The inputs that change what is sent while the station is on air. All of them are off from the factory, and nothing
// here opens a connection: the program that uses the engine does.
struct RdsInputs {
    bool uecp = false;          // UECP messages (EBU SPB 490), see rds_uecp.hpp
    int uecp_port = 5401;
    std::string uecp_allow;     // the only IPv4 address that may connect; empty: any
    bool uecp_pi = false;       // lets UECP change the programme identification
    int uecp_site = 0;          // 0: every site address is accepted
    int uecp_encoder = 0;       // 0: every encoder address is accepted
    int uecp_psn = 0;           // the programme service whose elements are used, besides 0
    bool now_playing = false;   // one line of text for each item, see rds_now_playing.hpp
    int now_playing_port = 5402;
    std::string now_playing_allow;
    std::string now_playing_format = "{artist} - {title}";
    bool now_playing_rtplus = false;  // tags the title and the artist inside the RadioText
    int now_playing_hold = 600;       // seconds an item stays; 0 keeps it until the next one
};

struct RdsConfig {
    std::uint16_t pi = 0;
    std::string ps;                 // static name, up to eight characters
    bool scroll = false;            // send scroll_text in eight character frames instead of the static name
    bool framed = false;            // send ps_frames in turn instead of the static name
    std::vector<RdsPsFrame> ps_frames;
    std::string scroll_text;        // up to 64 characters
    int scroll_step = 1;            // characters the window moves each time, 1 to 8
    int scroll_repeat = 2;          // complete transmissions of each frame, 2 to 16
    std::string radio_text;         // up to 64 characters; empty sends no RadioText
    bool keep_ab = false;           // a changed RadioText does not flip the A/B flag, so receivers do not clear it
    std::uint8_t pty = 0;
    bool tp = false;
    bool ta = false;
    bool music = true;
    bool stereo = true;
    bool artificial_head = false;
    bool compressed = false;
    bool dynamic_pty = false;
    std::vector<int> af;
    bool clock = false;
    int clock_offset = 0;           // half hours
    std::vector<RdsOtherNetwork> other_networks;
    std::string ptyn;               // programme type name, up to eight characters; empty sends none (group 10A)
    int ecc = -1;                   // extended country code (group 1A); -1 sends none
    int lic = -1;                   // language identification code, 0 to 127 (group 1A); -1 sends none
    std::string long_ps;            // long programme name, up to 32 bytes of UTF-8 (group 15A)
    std::string rtplus_title;       // RadioText Plus: the part of radio_text that is the title of what plays
    std::string rtplus_artist;      // and the part that is its artist (groups 3A and 11A)
    std::vector<int> sequence;      // group types (version A) in the order they are sent; empty: the engine chooses
    std::vector<RdsFreeGroup> free_groups;  // sent in turn
    std::vector<RdsOda> oda;                // announced in turn with group 3A
    bool schedule = false;                  // the timetable of slots is followed
    std::vector<RdsSlot> slots;             // the first one that is on and holds now is the one used
    RdsInputs inputs;
    RdsTmc tmc;  // traffic message channel (groups 3A and 8A)
    RdsEws ews;  // emergency warnings (groups 1A and 9A, programme types 30 and 31)
};

// The groups a station may fill itself: those the engine does not build from the settings. 0, 2, 4A, 10A, 14 and 15
// carry the settings themselves and 3A announces the applications (RadioText Plus and the ones of oda).
inline bool rds_free_type_allowed(const RdsConfig& config, int type, bool version_b) {
    switch (type) {
        case 1:
            return version_b || (config.ecc < 0 && config.lic < 0 && !(config.ews.on && config.ews.id >= 0));
        case 8:  // TMC travels in 8A
            return version_b || !config.tmc.on;
        case 9:  // emergency warnings travel in 9A
            return version_b || !config.ews.on;
        case 5:
        case 6:
        case 7:
        case 12:
        case 13:
            return true;
        case 11:  // RadioText Plus travels in 11A
            return version_b || (config.rtplus_title.empty() && config.rtplus_artist.empty() && !config.inputs.now_playing_rtplus);
        default:
            return false;
    }
}

// The country code, the first of the four hexadecimal digits, is never zero.
inline bool rds_pi_valid(std::uint16_t pi) { return (pi >> 12) != 0; }

namespace rds_detail {

inline bool text_fits(const std::string& text, std::size_t maximum) {
    std::string codes;
    return rds_encode_text(text, codes) && codes.size() <= maximum;
}

// UTF-8 that is well formed and has no control character.
inline bool long_text_valid(const std::string& text) {
    if (text.size() > kRdsLongPsBytes) return false;
    std::size_t at = 0;
    char32_t character = 0;
    while (at < text.size()) {
        if (!rds_read_utf8(text, at, character) || character < 0x20 || character == 0x7F) return false;
    }
    return true;
}

// A RadioText Plus tag names a part of the RadioText.
inline bool tag_valid(const std::string& tag, const std::string& radio_text) {
    if (tag.empty()) return true;
    std::string part;
    std::string whole;
    return rds_encode_text(tag, part) && rds_encode_text(radio_text, whole) && part.size() <= kRdsMaxTitle &&
           whole.find(part) != std::string::npos;
}

// Besides the groups of the engine, a type the station has a free group of (version A).
inline bool sequence_type_known(const RdsConfig& config, int type) {
    if (type == 0 || type == 1 || type == 2 || type == 3 || type == 10 || type == 11 || type == 14 || type == 15) return true;
    for (const RdsFreeGroup& group : config.free_groups) {
        if (group.type == type && !group.version_b) return true;
    }
    return false;
}

inline bool ipv4_or_empty(const std::string& text) {
    if (text.empty()) return true;
    int parts = 0;
    int number = -1;
    for (const char c : text + '.') {
        if (c >= '0' && c <= '9') {
            number = (number < 0 ? 0 : number * 10) + (c - '0');
            if (number > 255) return false;
        } else if (c == '.' && number >= 0) {
            ++parts;
            number = -1;
        } else {
            return false;
        }
    }
    return parts == 4;
}

inline bool slot_valid(const RdsSlot& slot) {
    std::set<char> days;
    for (const char day : slot.days) {
        if (day < '1' || day > '7' || !days.insert(day).second) return false;
    }
    return !days.empty() && slot.from >= 0 && slot.from < 1440 && slot.to >= 0 && slot.to < 1440 &&
           text_fits(slot.ps, kRdsPsLength) && text_fits(slot.radio_text, kRdsTextLength) &&
           text_fits(slot.ptyn, kRdsPtynLength) && long_text_valid(slot.long_ps) && slot.pty >= -1 && slot.pty <= 31;
}

inline bool af_list_valid(const std::vector<int>& list) {
    std::set<int> seen;
    for (const int frequency : list) {
        if (frequency < kRdsLowestAf || frequency > kRdsHighestAf || !seen.insert(frequency).second) {
            return false;
        }
    }
    return list.size() <= kRdsMaxAf;
}

}  // namespace rds_detail

// Every rule the settings break, as short codes; empty means they can be sent. Each code appears once.
inline std::vector<std::string> rds_validate(const RdsConfig& config) {
    std::vector<std::string> errors;
    const auto add = [&errors](const char* code) {
        if (std::find(errors.begin(), errors.end(), code) == errors.end()) {
            errors.push_back(code);
        }
    };
    if (!rds_pi_valid(config.pi)) add("pi_invalid");
    if (!rds_detail::text_fits(config.ps, kRdsPsLength)) add("ps_invalid");
    if (!rds_detail::text_fits(config.scroll_text, kRdsTextLength) || (config.scroll && config.scroll_text.empty())) {
        add("scroll_text_invalid");
    }
    if (config.framed && config.ps_frames.empty()) add("ps_frame_invalid");
    if (config.ps_frames.size() > kRdsMaxPsFrames) add("ps_frame_invalid");
    for (const RdsPsFrame& frame : config.ps_frames) {
        if (frame.repeat < kRdsLowestFrameRepeat || frame.repeat > kRdsHighestFrameRepeat ||
            !rds_detail::text_fits(frame.text, kRdsPsLength)) {
            add("ps_frame_invalid");
        }
    }
    if (config.scroll_step < 1 || config.scroll_step > 8) add("scroll_step_invalid");
    if (config.scroll_repeat < 2 || config.scroll_repeat > 16) add("scroll_repeat_invalid");
    if (!rds_detail::text_fits(config.radio_text, kRdsTextLength)) add("radiotext_invalid");
    if (config.pty > 31) add("pty_invalid");
    if (!rds_detail::af_list_valid(config.af)) add("af_invalid");
    if (config.clock_offset < kRdsLowestOffset || config.clock_offset > kRdsHighestOffset) add("clock_offset_invalid");
    if (config.other_networks.size() > kRdsMaxOtherNetworks) add("eon_too_many");
    if (!rds_detail::text_fits(config.ptyn, kRdsPtynLength)) add("ptyn_invalid");
    if (config.ecc < -1 || config.ecc > 255) add("ecc_invalid");
    if (config.lic < -1 || config.lic > 127) add("lic_invalid");
    if (!rds_detail::long_text_valid(config.long_ps)) add("long_ps_invalid");
    std::string artist;
    if (!rds_detail::tag_valid(config.rtplus_title, config.radio_text)) add("rtplus_title_invalid");
    if (!rds_detail::tag_valid(config.rtplus_artist, config.radio_text)) add("rtplus_artist_invalid");
    // Two tags travel together: one of them has to fit in the shorter place.
    if (rds_encode_text(config.rtplus_artist, artist) && artist.size() > kRdsMaxArtist && !config.rtplus_title.empty()) {
        add("rtplus_artist_invalid");
    }
    if (!config.sequence.empty()) {
        std::size_t names = 0;
        bool known = config.sequence.size() <= kRdsMaxSequence;
        for (const int type : config.sequence) {
            known = known && rds_detail::sequence_type_known(config, type);
            names += type == 0 ? 1U : 0U;
        }
        if (!known) add("sequence_invalid");
        // The name, the traffic flags and the frequencies travel in 0A: it keeps at least two groups in five.
        if (names * 5 < config.sequence.size() * 2) add("sequence_needs_0a");
    }
    if (config.free_groups.size() > kRdsMaxFreeGroups) add("free_group_invalid");
    for (const RdsFreeGroup& group : config.free_groups) {
        if (!rds_free_type_allowed(config, group.type, group.version_b) || group.low < 0 || group.low > 31 || group.c < 0 ||
            group.c > 0xFFFF || group.d < 0 || group.d > 0xFFFF) {
            add("free_group_invalid");
        }
    }
    if (config.oda.size() > kRdsMaxOda) add("oda_invalid");
    for (const RdsOda& oda : config.oda) {
        if (!rds_free_type_allowed(config, oda.type, oda.version_b) || oda.aid < 1 || oda.aid > 0xFFFF || oda.message < 0 ||
            oda.message > 0xFFFF) {
            add("oda_invalid");
        }
    }
    if (config.slots.size() > kRdsMaxSlots) add("slot_invalid");
    for (const RdsSlot& slot : config.slots) {
        if (!rds_detail::slot_valid(slot)) add("slot_invalid");
    }
    const RdsInputs& inputs = config.inputs;
    if (inputs.uecp_port < 1 || inputs.uecp_port > 65535 || inputs.now_playing_port < 1 || inputs.now_playing_port > 65535 ||
        inputs.uecp_port == inputs.now_playing_port) {
        add("input_port_invalid");
    }
    if (!rds_detail::ipv4_or_empty(inputs.uecp_allow) || !rds_detail::ipv4_or_empty(inputs.now_playing_allow)) {
        add("input_allow_invalid");
    }
    if (inputs.uecp_site < 0 || inputs.uecp_site > 1023 || inputs.uecp_encoder < 0 || inputs.uecp_encoder > 63 ||
        inputs.uecp_psn < 0 || inputs.uecp_psn > 255) {
        add("uecp_address_invalid");
    }
    if (inputs.now_playing_format.empty() || !rds_detail::long_text_valid(inputs.now_playing_format) ||
        inputs.now_playing_hold < 0 || inputs.now_playing_hold > kRdsMaxHoldSeconds) {
        add("now_playing_invalid");
    }
    if (!rds_tmc_service_valid(config.tmc)) add("tmc_invalid");
    if (config.tmc.messages.size() > kRdsMaxTmcMessages) add("tmc_message_invalid");
    for (const RdsTmcMessage& message : config.tmc.messages) {
        if (!rds_tmc_message_valid(message)) add("tmc_message_invalid");
    }
    if (!rds_ews_valid(config.ews)) add("ews_invalid");
    std::set<std::uint16_t> seen;
    bool other_traffic = false;
    for (const RdsOtherNetwork& other : config.other_networks) {
        if (!rds_pi_valid(other.pi) || other.pi == config.pi || !seen.insert(other.pi).second) add("eon_pi_invalid");
        if (!rds_detail::text_fits(other.ps, kRdsPsLength)) add("eon_ps_invalid");
        if (other.pty > 31) add("eon_pty_invalid");
        if (other.ta && !other.tp) add("eon_ta_without_tp");
        if (!rds_detail::af_list_valid(other.af)) add("eon_af_invalid");
        if (other.mapped.size() > kRdsMaxMapped) add("eon_map_invalid");
        for (const auto& pair : other.mapped) {
            if (pair.first < kRdsLowestAf || pair.first > kRdsHighestAf || pair.second < kRdsLowestAf ||
                pair.second > kRdsHighestAf) {
                add("eon_map_invalid");
            }
        }
        other_traffic = other_traffic || other.tp;
    }
    // TA without TP says "I carry information about a station with traffic announcements": there must be one.
    if (config.ta && !config.tp && !other_traffic) add("ta_without_tp");
    return errors;
}

// The text form: one "key=value" per line, the first line "nexuswave-rds=1". The keys after "eon.pi" that start with
// "eon." belong to that network. An unknown or repeated key, or a value that cannot be read, refuses the whole text.
struct RdsParseResult {
    bool ok = false;
    int line = 0;  // line of the first problem, from 1
    RdsConfig config;
};

namespace rds_detail {

inline bool read_number(const std::string& text, int lowest, int highest, int& value) {
    const bool negative = !text.empty() && text[0] == '-';
    const std::size_t start = negative ? 1 : 0;
    if (text.size() == start || text.size() - start > 5) return false;
    int result = 0;
    for (std::size_t i = start; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        result = result * 10 + (text[i] - '0');
    }
    result = negative ? -result : result;
    if (result < lowest || result > highest) return false;
    value = result;
    return true;
}

inline bool read_flag(const std::string& text, bool& value) {
    if (text != "0" && text != "1") return false;
    value = text == "1";
    return true;
}

inline bool read_pi(const std::string& text, std::uint16_t& value) {
    if (text.size() != 4) return false;
    unsigned result = 0;
    for (const char c : text) {
        unsigned digit = 0;
        if (c >= '0' && c <= '9') digit = static_cast<unsigned>(c - '0');
        else if (c >= 'A' && c <= 'F') digit = static_cast<unsigned>(c - 'A' + 10);
        else return false;
        result = (result << 4) | digit;
    }
    value = static_cast<std::uint16_t>(result);
    return true;
}

// "98.7" is 987: two or three digits, a point and one decimal.
inline bool read_frequency(const std::string& text, int& value) {
    const std::size_t point = text.size() >= 2 ? text.size() - 2 : 0;
    if (text.size() < 4 || text.size() > 5 || text[point] != '.') return false;
    return read_number(text.substr(0, point) + text.substr(point + 1), 0, 9999, value) && text[0] != '-';
}

inline std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (std::size_t at = text.find(separator); at != std::string::npos; at = text.find(separator, start)) {
        parts.push_back(text.substr(start, at - start));
        start = at + 1;
    }
    parts.push_back(text.substr(start));
    return parts;
}

inline bool read_frequencies(const std::string& text, std::vector<int>& list) {
    list.clear();
    if (text.empty()) return true;
    for (const std::string& part : split(text, ',')) {
        int frequency = 0;
        if (!read_frequency(part, frequency) || list.size() > kRdsMaxAf) return false;
        list.push_back(frequency);
    }
    return true;
}

inline bool read_mapped(const std::string& text, std::vector<std::pair<int, int>>& list) {
    list.clear();
    if (text.empty()) return true;
    for (const std::string& part : split(text, ',')) {
        const std::vector<std::string> sides = split(part, '>');
        int tuned = 0;
        int other = 0;
        if (sides.size() != 2 || !read_frequency(sides[0], tuned) || !read_frequency(sides[1], other) ||
            list.size() > kRdsMaxMapped) {
            return false;
        }
        list.emplace_back(tuned, other);
    }
    return true;
}

// Two hexadecimal digits in capitals.
inline bool read_byte(const std::string& text, int& value) {
    std::uint16_t read = 0;
    if (text.size() != 2 || !read_pi("00" + text, read)) return false;
    value = read;
    return true;
}

// "0A,2A,11A": group types, all of version A.
inline bool read_sequence(const std::string& text, std::vector<int>& list) {
    list.clear();
    if (text.empty()) return true;
    for (const std::string& part : split(text, ',')) {
        int type = 0;
        if (part.size() < 2 || part.back() != 'A' || !read_number(part.substr(0, part.size() - 1), 0, 15, type) ||
            list.size() > kRdsMaxSequence) {
            return false;
        }
        list.push_back(type);
    }
    return true;
}

// Four hexadecimal digits in capitals.
inline bool read_word(const std::string& text, int& value) {
    std::uint16_t read = 0;
    if (!read_pi(text, read)) return false;
    value = read;
    return true;
}

// "8A", "13B": a group type and its version.
inline bool read_group_type(const std::string& text, int& type, bool& version_b) {
    if (text.size() < 2 || text.size() > 3 || (text.back() != 'A' && text.back() != 'B') || text[0] == '-') return false;
    version_b = text.back() == 'B';
    return read_number(text.substr(0, text.size() - 1), 0, 15, type);
}

// "8A:1F:1234:ABCD", and "8B:1F:ABCD" for version B, whose block C is the PI.
inline bool read_free_group(const std::string& text, RdsFreeGroup& group) {
    const std::vector<std::string> parts = split(text, ':');
    if (parts.size() < 3 || !read_group_type(parts[0], group.type, group.version_b) ||
        parts.size() != (group.version_b ? 3U : 4U) || !read_byte(parts[1], group.low) || group.low > 31) {
        return false;
    }
    return (group.version_b || read_word(parts[2], group.c)) && read_word(parts.back(), group.d);
}

// "12A:CD46:0000": the group, the application identification and the message bits of 3A.
inline bool read_oda(const std::string& text, RdsOda& oda) {
    const std::vector<std::string> parts = split(text, ':');
    return parts.size() == 3 && read_group_type(parts[0], oda.type, oda.version_b) && read_word(parts[1], oda.aid) &&
           read_word(parts[2], oda.message);
}

// "07:30" is 450.
inline bool read_time(const std::string& text, int& minutes) {
    int hour = 0;
    int minute = 0;
    if (text.size() != 5 || text[2] != ':' || text[0] == '-' || text[3] == '-' || !read_number(text.substr(0, 2), 0, 23, hour) ||
        !read_number(text.substr(3), 0, 59, minute)) {
        return false;
    }
    minutes = hour * 60 + minute;
    return true;
}

inline bool read_optional_flag(const std::string& text, int& value) {
    bool flag = false;
    if (!read_flag(text, flag)) return false;
    value = flag ? 1 : 0;
    return true;
}

inline bool apply_slot_key(RdsSlot& slot, const std::string& key, const std::string& value) {
    if (key == "slot.from") return read_time(value, slot.from);
    if (key == "slot.to") return read_time(value, slot.to);
    if (key == "slot.on") return read_flag(value, slot.on);
    if (key == "slot.ps") { slot.ps = value; return true; }
    if (key == "slot.radiotext") { slot.radio_text = value; return true; }
    if (key == "slot.ptyn") { slot.ptyn = value; return true; }
    if (key == "slot.long_ps") { slot.long_ps = value; return true; }
    if (key == "slot.pty") return read_number(value, 0, 255, slot.pty);
    if (key == "slot.tp") return read_optional_flag(value, slot.tp);
    if (key == "slot.ta") return read_optional_flag(value, slot.ta);
    if (key == "slot.music") return read_optional_flag(value, slot.music);
    return false;
}

inline bool apply_input_key(RdsInputs& inputs, const std::string& key, const std::string& value) {
    if (key == "uecp") return read_flag(value, inputs.uecp);
    if (key == "uecp_port") return read_number(value, -99999, 99999, inputs.uecp_port);
    if (key == "uecp_allow") { inputs.uecp_allow = value; return true; }
    if (key == "uecp_pi") return read_flag(value, inputs.uecp_pi);
    if (key == "uecp_site") return read_number(value, -99999, 99999, inputs.uecp_site);
    if (key == "uecp_encoder") return read_number(value, -99999, 99999, inputs.uecp_encoder);
    if (key == "uecp_psn") return read_number(value, -99999, 99999, inputs.uecp_psn);
    if (key == "now_playing") return read_flag(value, inputs.now_playing);
    if (key == "now_playing_port") return read_number(value, -99999, 99999, inputs.now_playing_port);
    if (key == "now_playing_allow") { inputs.now_playing_allow = value; return true; }
    if (key == "now_playing_format") { inputs.now_playing_format = value; return true; }
    if (key == "now_playing_rtplus") return read_flag(value, inputs.now_playing_rtplus);
    if (key == "now_playing_hold") return read_number(value, -99999, 99999, inputs.now_playing_hold);
    return false;
}

inline bool apply_tmc_key(RdsTmc& tmc, const std::string& key, const std::string& value) {
    if (key == "tmc") return read_flag(value, tmc.on);
    if (key == "tmc_ltn") return read_number(value, -999, 999, tmc.ltn);
    if (key == "tmc_sid") return read_number(value, -999, 999, tmc.sid);
    if (key == "tmc_afi") return read_flag(value, tmc.afi);
    if (key == "tmc_scope") { tmc.scope = value; return true; }
    if (key == "tmc_gap") return read_number(value, -999, 999, tmc.gap);
    if (key == "tmc_repeat") return read_number(value, -999, 999, tmc.repeat);
    if (key == "tmc_provider") { tmc.provider = value; return true; }
    return false;
}

// "LOCATION:EVENT:+EXTENT:DURATION:DIVERSION" and then any number of ":LABEL=VALUE", all in decimal.
inline bool read_tmc_message(const std::string& text, RdsTmcMessage& message) {
    const std::vector<std::string> parts = split(text, ':');
    if (parts.size() < 5 || parts[2].size() != 2 || (parts[2][0] != '+' && parts[2][0] != '-') ||
        !read_number(parts[0], 0, 99999, message.location) || !read_number(parts[1], 0, 99999, message.event) ||
        !read_number(parts[2].substr(1), 0, 9, message.extent) || !read_number(parts[3], 0, 9, message.duration) ||
        !read_flag(parts[4], message.diversion)) {
        return false;
    }
    message.negative = parts[2][0] == '-';
    for (std::size_t i = 5; i < parts.size(); ++i) {
        const std::vector<std::string> sides = split(parts[i], '=');
        RdsTmcField field;
        if (sides.size() != 2 || !read_number(sides[0], 0, 15, field.label) || !read_number(sides[1], 0, 99999, field.value) ||
            message.fields.size() > 4 * 28 / 4) {
            return false;
        }
        message.fields.push_back(field);
    }
    return true;
}

inline bool apply_ews_key(RdsEws& ews, const std::string& key, const std::string& value) {
    if (key == "ews") return read_flag(value, ews.on);
    if (key == "ews_max_min") return read_number(value, -99999, 99999, ews.max_min);
    if (key == "ews_id") {
        // Three hexadecimal digits, or nothing.
        std::uint16_t read = 0;
        ews.id = -1;
        if (value.empty()) return true;
        if (value.size() != 3 || !read_pi("0" + value, read)) return false;
        ews.id = read;
        return true;
    }
    if (key == "ews_alarm") {
        ews.alarm = value == "alarm" ? RdsAlarm::kAlarm : value == "test" ? RdsAlarm::kTest : RdsAlarm::kOff;
        return value == "off" || value == "test" || value == "alarm";
    }
    return false;
}

// "BB:CCCC:DDDD": the five bits of block B and blocks C and D, in hexadecimal.
inline bool read_ews_message(const std::string& text, RdsEwsMessage& message) {
    const std::vector<std::string> parts = split(text, ':');
    return parts.size() == 3 && read_byte(parts[0], message.bits) && message.bits <= 31 && read_word(parts[1], message.c) &&
           read_word(parts[2], message.d);
}

inline bool apply_key(RdsConfig& config, const std::string& key, const std::string& value) {
    int number = 0;
    if (key == "schedule") return read_flag(value, config.schedule);
    if (key.rfind("tmc", 0) == 0) return apply_tmc_key(config.tmc, key, value);
    if (key.rfind("ews", 0) == 0) return apply_ews_key(config.ews, key, value);
    if (key.rfind("uecp", 0) == 0 || key.rfind("now_playing", 0) == 0) return apply_input_key(config.inputs, key, value);
    if (key == "ptyn") { config.ptyn = value; return true; }
    if (key == "ecc") { config.ecc = -1; return value.empty() || read_byte(value, config.ecc); }
    if (key == "lic") { config.lic = -1; return value.empty() || read_byte(value, config.lic); }
    if (key == "long_ps") { config.long_ps = value; return true; }
    if (key == "rtplus_title") { config.rtplus_title = value; return true; }
    if (key == "rtplus_artist") { config.rtplus_artist = value; return true; }
    if (key == "sequence") return read_sequence(value, config.sequence);
    if (key == "pi") return read_pi(value, config.pi);
    if (key == "ps") { config.ps = value; return true; }
    if (key == "ps_mode") {
        config.scroll = value == "scroll";
        config.framed = value == "frames";
        return config.scroll || config.framed || value == "static";
    }
    if (key == "scroll_text") { config.scroll_text = value; return true; }
    if (key == "scroll_step") return read_number(value, -999, 999, config.scroll_step);
    if (key == "scroll_repeat") return read_number(value, -999, 999, config.scroll_repeat);
    if (key == "radiotext") { config.radio_text = value; return true; }
    if (key == "rt_ab") { config.keep_ab = value == "keep"; return value == "keep" || value == "change"; }
    if (key == "pty") {
        if (!read_number(value, 0, 255, number)) return false;
        config.pty = static_cast<std::uint8_t>(number);
        return true;
    }
    if (key == "tp") return read_flag(value, config.tp);
    if (key == "ta") return read_flag(value, config.ta);
    if (key == "music") return read_flag(value, config.music);
    if (key == "stereo") return read_flag(value, config.stereo);
    if (key == "artificial_head") return read_flag(value, config.artificial_head);
    if (key == "compressed") return read_flag(value, config.compressed);
    if (key == "dynamic_pty") return read_flag(value, config.dynamic_pty);
    if (key == "af") return read_frequencies(value, config.af);
    if (key == "clock") return read_flag(value, config.clock);
    if (key == "clock_offset") return read_number(value, -999, 999, config.clock_offset);
    return false;
}

inline bool apply_other_key(RdsOtherNetwork& other, const std::string& key, const std::string& value) {
    int number = 0;
    if (key == "eon.ps") { other.ps = value; return true; }
    if (key == "eon.tp") return read_flag(value, other.tp);
    if (key == "eon.ta") return read_flag(value, other.ta);
    if (key == "eon.pty") {
        if (!read_number(value, 0, 255, number)) return false;
        other.pty = static_cast<std::uint8_t>(number);
        return true;
    }
    if (key == "eon.af") return read_frequencies(value, other.af);
    if (key == "eon.map") return read_mapped(value, other.mapped);
    return false;
}

}  // namespace rds_detail

// Reads the text form. It does not validate: call rds_validate on the result.
inline RdsParseResult rds_parse(const std::string& text) {
    RdsParseResult result;
    if (text.size() > kRdsMaxFileBytes) return result;
    std::set<std::string> seen;
    std::set<std::string> seen_in_network;
    std::set<std::string> seen_in_slot;
    const std::vector<std::string> lines = rds_detail::split(text, '\n');
    bool header = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string line = lines[i];
        if (!line.empty() && line.back() == '\r') line.pop_back();
        result.line = static_cast<int>(i) + 1;
        if (line.empty()) continue;
        if (!header) {
            if (line != "nexuswave-rds=1") return result;
            header = true;
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) return result;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        auto& networks = result.config.other_networks;
        if (key == "eon.pi") {
            RdsOtherNetwork other;
            if (networks.size() >= kRdsMaxOtherNetworks || !rds_detail::read_pi(value, other.pi)) return result;
            networks.push_back(other);
            seen_in_network.clear();
        } else if (key.rfind("eon.", 0) == 0) {
            if (networks.empty() || !seen_in_network.insert(key).second ||
                !rds_detail::apply_other_key(networks.back(), key, value)) {
                return result;
            }
        } else if (key == "slot.days") {
            // Starts an entry of the timetable; the keys that begin with "slot." after it belong to it.
            if (result.config.slots.size() >= kRdsMaxSlots) return result;
            RdsSlot slot;
            slot.days = value;
            result.config.slots.push_back(slot);
            seen_in_slot.clear();
        } else if (key.rfind("slot.", 0) == 0) {
            if (result.config.slots.empty() || !seen_in_slot.insert(key).second ||
                !rds_detail::apply_slot_key(result.config.slots.back(), key, value)) {
                return result;
            }
        } else if (key == "free_group") {
            RdsFreeGroup group;
            if (result.config.free_groups.size() >= kRdsMaxFreeGroups || !rds_detail::read_free_group(value, group)) return result;
            result.config.free_groups.push_back(group);
        } else if (key == "tmc_message") {
            // Repeated, one line for each message, like ews_message.
            RdsTmcMessage message;
            if (result.config.tmc.messages.size() >= kRdsMaxTmcMessages || !rds_detail::read_tmc_message(value, message)) {
                return result;
            }
            result.config.tmc.messages.push_back(message);
        } else if (key == "ews_message") {
            RdsEwsMessage message;
            if (result.config.ews.messages.size() >= kRdsMaxEwsMessages || !rds_detail::read_ews_message(value, message)) {
                return result;
            }
            result.config.ews.messages.push_back(message);
        } else if (key == "oda") {
            RdsOda oda;
            if (result.config.oda.size() >= kRdsMaxOda || !rds_detail::read_oda(value, oda)) return result;
            result.config.oda.push_back(oda);
        } else if (key == "ps_frame") {
            // "repeat:text"; this key, and only this one, is repeated: one line for each name of the list.
            const std::size_t colon = value.find(':');
            RdsPsFrame frame;
            if (colon == std::string::npos || result.config.ps_frames.size() >= kRdsMaxPsFrames ||
                !rds_detail::read_number(value.substr(0, colon), 0, 999, frame.repeat)) {
                return result;
            }
            frame.text = value.substr(colon + 1);
            result.config.ps_frames.push_back(frame);
        } else if (!seen.insert(key).second || !rds_detail::apply_key(result.config, key, value)) {
            return result;
        }
    }
    result.ok = header;
    result.line = header ? 0 : 1;
    return result;
}

}  // namespace nexuswave::dsp
