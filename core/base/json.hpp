// NEXUSWAVE-FIRMWARE - a small strict JSON reader for the messages that reach a node.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Refuses what is not exactly one JSON value: trailing text, repeated keys, control characters inside a string, broken
// escapes and anything nested deeper than kMaxJsonDepth. The caller limits the size of the text.

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nexuswave {

constexpr int kMaxJsonDepth = 8;
constexpr std::size_t kMaxJsonValues = 256;

struct Json {
    enum class Type { kNull, kBool, kNumber, kString, kObject, kArray };

    Type type = Type::kNull;
    std::string text;  // the string, or the number as written
    bool flag = false;
    std::map<std::string, std::shared_ptr<Json>> members;
    std::vector<std::shared_ptr<Json>> items;

    // The member of an object, or nullptr.
    const Json* member(const std::string& key) const {
        const auto found = members.find(key);
        return type == Type::kObject && found != members.end() ? found->second.get() : nullptr;
    }

    // The member when it is a string, or nullptr.
    const std::string* string_of(const std::string& key) const {
        const Json* value = member(key);
        return value != nullptr && value->type == Type::kString ? &value->text : nullptr;
    }

    // A whole number that is not negative and fits; nothing for any other value.
    std::optional<std::uint64_t> whole() const {
        if (type != Type::kNumber || text.empty() || text.size() > 19 ||
            text.find_first_not_of("0123456789") != std::string::npos) {
            return std::nullopt;
        }
        std::uint64_t value = 0;
        for (const char c : text) value = value * 10 + static_cast<std::uint64_t>(c - '0');
        return value;
    }
};

namespace detail {

class JsonReader {
public:
    explicit JsonReader(const std::string& text) : text_(text) {}

    bool read(Json& out) {
        if (!value(out, 0)) return false;
        blanks();
        return at_ == text_.size();
    }

private:
    void blanks() {
        while (at_ < text_.size() && (text_[at_] == ' ' || text_[at_] == '\t' || text_[at_] == '\n' || text_[at_] == '\r')) ++at_;
    }

    bool take(char c) {
        blanks();
        if (at_ >= text_.size() || text_[at_] != c) return false;
        ++at_;
        return true;
    }

    bool word(const char* expected) {
        const std::string wanted = expected;
        if (text_.compare(at_, wanted.size(), wanted) != 0) return false;
        at_ += wanted.size();
        return true;
    }

    bool value(Json& out, int depth) {
        blanks();
        if (at_ >= text_.size() || depth > kMaxJsonDepth || ++values_ > kMaxJsonValues) return false;
        const char c = text_[at_];
        if (c == '{') return object(out, depth);
        if (c == '[') return array(out, depth);
        if (c == '"') {
            out.type = Json::Type::kString;
            return string(out.text);
        }
        if (c == 't' || c == 'f') {
            out.type = Json::Type::kBool;
            out.flag = c == 't';
            return word(c == 't' ? "true" : "false");
        }
        if (c == 'n') return word("null");
        out.type = Json::Type::kNumber;
        return number(out.text);
    }

    bool object(Json& out, int depth) {
        out.type = Json::Type::kObject;
        ++at_;
        if (take('}')) return true;
        do {
            std::string key;
            blanks();
            if (at_ >= text_.size() || text_[at_] != '"' || !string(key) || !take(':')) return false;
            auto child = std::make_shared<Json>();
            if (!value(*child, depth + 1) || !out.members.emplace(key, child).second) return false;
        } while (take(','));
        return take('}');
    }

    bool array(Json& out, int depth) {
        out.type = Json::Type::kArray;
        ++at_;
        if (take(']')) return true;
        do {
            auto child = std::make_shared<Json>();
            if (!value(*child, depth + 1)) return false;
            out.items.push_back(child);
        } while (take(','));
        return take(']');
    }

    bool digits() {
        const std::size_t start = at_;
        while (at_ < text_.size() && text_[at_] >= '0' && text_[at_] <= '9') ++at_;
        return at_ > start;
    }

    bool number(std::string& out) {
        const std::size_t start = at_;
        if (at_ < text_.size() && text_[at_] == '-') ++at_;
        const std::size_t whole = at_;
        if (!digits() || (text_[whole] == '0' && at_ - whole > 1)) return false;
        if (at_ < text_.size() && text_[at_] == '.') {
            ++at_;
            if (!digits()) return false;
        }
        if (at_ < text_.size() && (text_[at_] == 'e' || text_[at_] == 'E')) {
            ++at_;
            if (at_ < text_.size() && (text_[at_] == '+' || text_[at_] == '-')) ++at_;
            if (!digits()) return false;
        }
        out = text_.substr(start, at_ - start);
        return true;
    }

    bool hex4(std::uint32_t& out) {
        if (at_ + 4 > text_.size()) return false;
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[at_++];
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return false;
            out = out * 16 + static_cast<std::uint32_t>(digit);
        }
        return true;
    }

    static void utf8(std::string& out, std::uint32_t code) {
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xc0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3f));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xe0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (code & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3f));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (code & 0x3f));
        }
    }

    bool escape(std::string& out) {
        if (at_ >= text_.size()) return false;
        const char c = text_[at_++];
        if (c == '"' || c == '\\' || c == '/') {
            out += c;
        } else if (c == 'b' || c == 'f' || c == 'n' || c == 'r' || c == 't') {
            out += c == 'b' ? '\b' : c == 'f' ? '\f' : c == 'n' ? '\n' : c == 'r' ? '\r' : '\t';
        } else if (c == 'u') {
            std::uint32_t code = 0;
            if (!hex4(code) || code == 0 || (code >= 0xdc00 && code < 0xe000)) return false;
            if (code >= 0xd800 && code < 0xdc00) {
                std::uint32_t low = 0;
                if (!word("\\u") || !hex4(low) || low < 0xdc00 || low > 0xdfff) return false;
                code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
            }
            utf8(out, code);
        } else {
            return false;
        }
        return true;
    }

    bool string(std::string& out) {
        ++at_;
        out.clear();
        while (at_ < text_.size()) {
            const char c = text_[at_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
            } else if (!escape(out)) {
                return false;
            }
        }
        return false;
    }

    const std::string& text_;
    std::size_t at_ = 0;
    std::size_t values_ = 0;
};

}  // namespace detail

inline bool parse_json(const std::string& text, Json& out) {
    out = Json{};
    return detail::JsonReader(text).read(out);
}

}  // namespace nexuswave
