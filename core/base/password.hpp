// NEXUSWAVE-FIRMWARE - the password of the web panel: its rules and how it is kept (PBKDF2 with HMAC-SHA256).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A node leaves the factory without a password, and without one the panel changes nothing and shows nothing.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

#include "sha256.hpp"

namespace nexuswave {

constexpr std::size_t kMinPasswordBytes = 10;
constexpr std::size_t kMaxPasswordBytes = 64;
constexpr std::size_t kMinPasswordDistinct = 5;
constexpr std::uint32_t kPasswordIterations = 10000;
constexpr std::size_t kSaltBytes = 16;

inline std::string hex_of(const std::uint8_t* data, std::size_t length) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (std::size_t i = 0; i < length; ++i) {
        out += digits[data[i] >> 4];
        out += digits[data[i] & 0xf];
    }
    return out;
}

// Compares two texts in a time that does not depend on where they first differ.
inline bool same_secret(const std::string& a, const std::string& b) {
    unsigned difference = a.size() != b.size() ? 1U : 0U;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) difference |= static_cast<unsigned>(a[i] ^ b[i]);
    return difference == 0;
}

// nullptr when the password can be used; otherwise what is wrong with it.
inline const char* password_refusal(const std::string& password, const std::string& node_id) {
    if (password.size() < kMinPasswordBytes) return "too short: 10 characters or more";
    if (password.size() > kMaxPasswordBytes) return "too long: 64 characters at most";
    std::string lower;
    std::set<char> distinct;
    for (const char c : password) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return "control characters are not allowed";
        distinct.insert(c);
        lower += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    }
    if (distinct.size() < kMinPasswordDistinct) return "too simple: use 5 different characters or more";
    for (const char* word : {"password", "nexuswave", "12345678", "qwertyui"}) {
        if (lower.find(word) != std::string::npos) return "too easy to guess";
    }
    if (node_id.size() >= 4 && lower.find(node_id) != std::string::npos) return "it holds the name of the node";
    return nullptr;
}

// PBKDF2 with HMAC-SHA256, the first block: 32 bytes as hexadecimal.
inline std::string pbkdf2_sha256_hex(const std::string& password, const std::string& salt, std::uint32_t iterations) {
    std::array<std::uint8_t, 64> key{};
    if (password.size() > key.size()) {
        Sha256 shortened;
        shortened.update(password);
        const auto digest = shortened.digest();
        for (std::size_t i = 0; i < digest.size(); ++i) key[i] = digest[i];
    } else {
        for (std::size_t i = 0; i < password.size(); ++i) key[i] = static_cast<std::uint8_t>(password[i]);
    }
    std::array<std::uint8_t, 64> pad{};
    Sha256 inner;
    Sha256 outer;
    for (std::size_t i = 0; i < pad.size(); ++i) pad[i] = static_cast<std::uint8_t>(key[i] ^ 0x36);
    inner.update(pad.data(), pad.size());
    for (std::size_t i = 0; i < pad.size(); ++i) pad[i] = static_cast<std::uint8_t>(key[i] ^ 0x5c);
    outer.update(pad.data(), pad.size());

    const auto mac = [&inner, &outer](const std::uint8_t* data, std::size_t length) {
        Sha256 first = inner;
        first.update(data, length);
        const auto digest = first.digest();
        Sha256 second = outer;
        second.update(digest.data(), digest.size());
        return second.digest();
    };

    std::string block = salt;
    block += std::string("\x00\x00\x00\x01", 4);
    auto u = mac(reinterpret_cast<const std::uint8_t*>(block.data()), block.size());
    auto out = u;
    for (std::uint32_t round = 1; round < iterations; ++round) {
        u = mac(u.data(), u.size());
        for (std::size_t i = 0; i < out.size(); ++i) out[i] ^= u[i];
    }
    return hex_of(out.data(), out.size());
}

// What is kept: "1$<iterations>$<salt>$<hash>". The salt is kSaltBytes of the random generator of the platform.
inline std::string make_password_record(const std::string& password, const std::array<std::uint8_t, kSaltBytes>& salt,
                                        std::uint32_t iterations = kPasswordIterations) {
    const std::string salt_text = hex_of(salt.data(), salt.size());
    return "1$" + std::to_string(iterations) + "$" + salt_text + "$" + pbkdf2_sha256_hex(password, salt_text, iterations);
}

// False for a record that is not exactly one of make_password_record.
inline bool check_password(const std::string& password, const std::string& record) {
    const std::size_t first = record.find('$');
    const std::size_t second = first == std::string::npos ? first : record.find('$', first + 1);
    const std::size_t third = second == std::string::npos ? second : record.find('$', second + 1);
    if (third == std::string::npos || record.substr(0, first) != "1") return false;
    const std::string count = record.substr(first + 1, second - first - 1);
    if (count.empty() || count.size() > 6 || count.find_first_not_of("0123456789") != std::string::npos) return false;
    std::uint32_t iterations = 0;
    for (const char c : count) iterations = iterations * 10 + static_cast<std::uint32_t>(c - '0');
    const std::string salt = record.substr(second + 1, third - second - 1);
    const std::string hash = record.substr(third + 1);
    if (iterations == 0 || salt.size() != 2 * kSaltBytes || hash.size() != 64 || password.size() > kMaxPasswordBytes) return false;
    return same_secret(pbkdf2_sha256_hex(password, salt, iterations), hash);
}

}  // namespace nexuswave
