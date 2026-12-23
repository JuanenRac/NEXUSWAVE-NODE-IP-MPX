// NEXUSWAVE-AUDIO-DSP - profiles of the audio processor as files of a folder, for programs that run on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "processor_profile.hpp"

namespace nexuswave::dsp {

// Writes folder/<name>.profile through a temporary file, so that a cut during the write leaves the previous one.
inline bool save_profile_file(const std::filesystem::path& folder, const ProcessorProfile& profile) {
    std::string text;
    if (!profile_to_text(profile, text)) {
        return false;
    }
    const std::filesystem::path target = folder / (profile.name + ".profile");
    const std::filesystem::path temporary = folder / (profile.name + ".profile.tmp");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file << text;
        if (!file.flush()) {
            return false;
        }
    }
    std::error_code failed;
    std::filesystem::rename(temporary, target, failed);
    return !failed;
}

// Reads folder/<name>.profile. false, leaving out untouched, when there is none, it is refused or it holds another name.
inline bool load_profile_file(const std::filesystem::path& folder, const std::string& name, ProcessorProfile& out,
                              std::string* error = nullptr) {
    const auto refuse = [error](const char* why) {
        if (error != nullptr) {
            *error = why;
        }
        return false;
    };
    if (!profile_name_is_valid(name)) {
        return refuse("name not allowed");
    }
    std::ifstream file(folder / (name + ".profile"), std::ios::binary);
    if (!file) {
        return refuse("no such profile");
    }
    std::string text(kMaxProfileBytes + 1, '\0');
    file.read(&text[0], static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(file.gcount()));
    ProcessorProfile profile;
    if (!profile_from_text(text, profile, error)) {
        return false;
    }
    if (profile.name != name) {
        return refuse("the file holds another name");
    }
    out = profile;
    return true;
}

}  // namespace nexuswave::dsp
