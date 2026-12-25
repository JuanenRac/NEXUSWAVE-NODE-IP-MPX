// NEXUSWAVE-AUDIO-DSP - "now playing": the line that says what is on air and the RadioText made from it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// One item is one line of UTF-8: "artist<TAB>title", "artist - title" or only a title. An empty line says that nothing
// is playing. The text comes from outside, so it is not trusted: control characters are dropped, a character that RDS
// does not have becomes "?", and it is cut at the 64 characters of RadioText.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "rds_charset.hpp"

namespace nexuswave::dsp {

constexpr std::size_t kRdsMaxLine = 512;  // bytes of a line; a longer one is refused

struct RdsNowPlaying {
    std::string artist;
    std::string title;
    bool empty() const { return artist.empty() && title.empty(); }
};

// A text with only characters of the RDS set, without blanks at the ends and of at most maximum characters.
inline std::string rds_clean_text(const std::string& text, std::size_t maximum) {
    std::string codes;
    for (std::size_t at = 0; at < text.size() && codes.size() < maximum;) {
        char32_t character = 0;
        std::uint8_t code = 0;
        if (!rds_read_utf8(text, at, character)) {
            ++at;
            character = U'?';
        }
        if (character < 0x20 || character == 0x7F || character == 0xFEFF) continue;
        if (!rds_code_of(character, code)) code = '?';
        if (code == ' ' && codes.empty()) continue;
        codes += static_cast<char>(code);
    }
    while (!codes.empty() && codes.back() == ' ') codes.pop_back();
    return rds_decode_text(codes);
}

inline RdsNowPlaying rds_now_playing_line(const std::string& line) {
    RdsNowPlaying item;
    std::string text = line.substr(0, line.find_first_of("\r\n"));
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    std::size_t at = text.find('\t');
    std::size_t length = 1;
    if (at == std::string::npos) {
        at = text.find(" - ");
        length = 3;
    }
    if (at == std::string::npos) {
        item.title = rds_clean_text(text, 64);
    } else {
        item.artist = rds_clean_text(text.substr(0, at), 64);
        item.title = rds_clean_text(text.substr(at + length), 64);
    }
    return item;
}

// The RadioText of an item: {artist} and {title} of the format are replaced. Without an artist or without a title the
// other one goes alone. An item with nothing gives an empty text.
inline std::string rds_now_playing_text(const std::string& format, const RdsNowPlaying& item) {
    if (item.empty()) return "";
    std::string text;
    if (item.artist.empty()) {
        text = item.title;
    } else if (item.title.empty()) {
        text = item.artist;
    } else {
        for (std::size_t at = 0; at < format.size();) {
            if (format.compare(at, 8, "{artist}") == 0) {
                text += item.artist;
                at += 8;
            } else if (format.compare(at, 7, "{title}") == 0) {
                text += item.title;
                at += 7;
            } else {
                text += format[at++];
            }
        }
    }
    return rds_clean_text(text, 64);
}

}  // namespace nexuswave::dsp
