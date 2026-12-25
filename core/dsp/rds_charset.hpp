// NEXUSWAVE-AUDIO-DSP - the basic RDS character set (IEC 62106, code table E.1) and the way into it from UTF-8.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace nexuswave::dsp {

// Unicode of the codes 0x80 to 0xFE, sixteen to a line.
constexpr char16_t kRdsUpperCharacters[] = {
    0x00E1, 0x00E0, 0x00E9, 0x00E8, 0x00ED, 0x00EC, 0x00F3, 0x00F2, 0x00FA, 0x00F9, 0x00D1, 0x00C7, 0x015E, 0x00DF, 0x00A1, 0x0132,
    0x00E2, 0x00E4, 0x00EA, 0x00EB, 0x00EE, 0x00EF, 0x00F4, 0x00F6, 0x00FB, 0x00FC, 0x00F1, 0x00E7, 0x015F, 0x01E7, 0x0131, 0x0133,
    0x00AA, 0x03B1, 0x00A9, 0x2030, 0x01E6, 0x011B, 0x0148, 0x0151, 0x03C0, 0x20AC, 0x00A3, 0x0024, 0x2190, 0x2191, 0x2192, 0x2193,
    0x00BA, 0x00B9, 0x00B2, 0x00B3, 0x00B1, 0x0130, 0x0144, 0x0171, 0x00B5, 0x00BF, 0x00F7, 0x00B0, 0x00BC, 0x00BD, 0x00BE, 0x00A7,
    0x00C1, 0x00C0, 0x00C9, 0x00C8, 0x00CD, 0x00CC, 0x00D3, 0x00D2, 0x00DA, 0x00D9, 0x0158, 0x010C, 0x0160, 0x017D, 0x00D0, 0x013F,
    0x00C2, 0x00C4, 0x00CA, 0x00CB, 0x00CE, 0x00CF, 0x00D4, 0x00D6, 0x00DB, 0x00DC, 0x0159, 0x010D, 0x0161, 0x017E, 0x0111, 0x0140,
    0x00C3, 0x00C5, 0x00C6, 0x0152, 0x0177, 0x00DD, 0x00D5, 0x00D8, 0x00DE, 0x014A, 0x0154, 0x0106, 0x015A, 0x0179, 0x0166, 0x00F0,
    0x00E3, 0x00E5, 0x00E6, 0x0153, 0x0175, 0x00FD, 0x00F5, 0x00F8, 0x00FE, 0x014B, 0x0155, 0x0107, 0x015B, 0x017A, 0x0167};

static_assert(sizeof(kRdsUpperCharacters) / sizeof(kRdsUpperCharacters[0]) == 127, "codes 0x80 to 0xFE");

// Unicode of a code of the table, or 0 when the code holds no character. Below 0x80 it is ASCII except for four positions.
inline char32_t rds_character(std::uint8_t code) {
    if (code >= 0x80) {
        return code == 0xFF ? 0 : kRdsUpperCharacters[code - 0x80];
    }
    switch (code) {
        case 0x24:
            return 0x00A4;  // currency sign; the dollar is at 0xAB
        case 0x5E:
            return 0x2015;  // horizontal bar
        case 0x60:
            return 0x2016;  // double vertical line
        case 0x7E:
            return 0x00AF;  // overline
        case 0x7F:
            return 0;
        default:
            return code < 0x20 ? 0 : code;
    }
}

// The UTF-8 text of codes of the table. A code without a character is left out.
inline std::string rds_decode_text(const std::string& codes) {
    std::string text;
    for (const char code : codes) {
        const char32_t c = rds_character(static_cast<std::uint8_t>(code));
        if (c == 0) continue;
        if (c < 0x80) {
            text += static_cast<char>(c);
        } else if (c < 0x800) {
            text += static_cast<char>(0xC0U | (c >> 6));
            text += static_cast<char>(0x80U | (c & 0x3FU));
        } else {
            text += static_cast<char>(0xE0U | (c >> 12));
            text += static_cast<char>(0x80U | ((c >> 6) & 0x3FU));
            text += static_cast<char>(0x80U | (c & 0x3FU));
        }
    }
    return text;
}

// Code of a character. Returns false for one that is not in the table: it is never replaced by another.
inline bool rds_code_of(char32_t character, std::uint8_t& code) {
    // The sharp s of code 0x8D is drawn like a Greek beta and some decoders read it as one.
    if (character == 0x03B2) {
        code = 0x8D;
        return true;
    }
    if (character == 0) {
        return false;
    }
    for (unsigned candidate = 0x20; candidate <= 0xFE; ++candidate) {
        if (rds_character(static_cast<std::uint8_t>(candidate)) == character) {
            code = static_cast<std::uint8_t>(candidate);
            return true;
        }
    }
    return false;
}

enum class RdsTextProblem { none, too_long, not_utf8, not_in_table };

// Why a text was refused.
struct RdsTextError {
    RdsTextProblem problem = RdsTextProblem::none;
    std::size_t position = 0;  // character of the text where it was found, from 0
    char32_t character = 0;    // the one that is not in the table

    bool ok() const { return problem == RdsTextProblem::none; }
};

inline std::string rds_text_error_message(const RdsTextError& error) {
    char message[96] = "";
    const unsigned long long at = static_cast<unsigned long long>(error.position) + 1;
    switch (error.problem) {
        case RdsTextProblem::too_long:
            std::snprintf(message, sizeof(message), "the text is longer than %llu characters", at - 1);
            break;
        case RdsTextProblem::not_utf8:
            std::snprintf(message, sizeof(message), "character %llu is not valid UTF-8", at);
            break;
        case RdsTextProblem::not_in_table:
            std::snprintf(message, sizeof(message), "character %llu (U+%04lX) is not in the RDS character table", at,
                          static_cast<unsigned long>(error.character));
            break;
        case RdsTextProblem::none:
            break;
    }
    return message;
}

// Reads the character that starts at byte at of a UTF-8 text and moves at past it. Returns false for a sequence that is
// cut, too long for its value, a surrogate or above the last code point.
inline bool rds_read_utf8(const std::string& text, std::size_t& at, char32_t& character) {
    const unsigned char first = static_cast<unsigned char>(text[at]);
    std::size_t length = 1;
    char32_t value = first;
    char32_t lowest = 0;
    if (first >= 0xF0 && first <= 0xF4) {
        length = 4;
        value = first & 0x07U;
        lowest = 0x10000;
    } else if (first >= 0xE0 && first <= 0xEF) {
        length = 3;
        value = first & 0x0FU;
        lowest = 0x800;
    } else if (first >= 0xC2 && first <= 0xDF) {
        length = 2;
        value = first & 0x1FU;
        lowest = 0x80;
    } else if (first >= 0x80) {
        return false;
    }
    if (length > text.size() - at) {
        return false;
    }
    for (std::size_t i = 1; i < length; ++i) {
        const unsigned char next = static_cast<unsigned char>(text[at + i]);
        if ((next & 0xC0U) != 0x80U) {
            return false;
        }
        value = (value << 6) | (next & 0x3FU);
    }
    if (value < lowest || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) {
        return false;
    }
    at += length;
    character = value;
    return true;
}

// Turns a UTF-8 text of at most maximum characters into the codes of the table, one byte each. On an error codes is left
// as it was. Accented letters must come as one character (composed form, NFC), not as a letter followed by the accent.
inline RdsTextError rds_encode_text(const std::string& text, std::size_t maximum, std::string& codes) {
    std::string result;
    RdsTextError error;
    for (std::size_t at = 0; at < text.size(); ++error.position) {
        char32_t character = 0;
        std::uint8_t code = 0;
        if (error.position == maximum) {
            error.problem = RdsTextProblem::too_long;
            return error;
        }
        if (!rds_read_utf8(text, at, character)) {
            error.problem = RdsTextProblem::not_utf8;
            return error;
        }
        if (!rds_code_of(character, code)) {
            error.problem = RdsTextProblem::not_in_table;
            error.character = character;
            return error;
        }
        result += static_cast<char>(code);
    }
    codes = result;
    return RdsTextError{};
}

// The same without a limit of characters and without the reason. False leaves codes as it was.
inline bool rds_encode_text(const std::string& text, std::string& codes) {
    return rds_encode_text(text, text.size(), codes).ok();
}

// True when every character of the UTF-8 text is in the basic RDS character set.
inline bool rds_text_is_valid(const std::string& text) {
    std::string codes;
    return rds_encode_text(text, codes);
}

}  // namespace nexuswave::dsp
