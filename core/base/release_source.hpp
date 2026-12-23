// NEXUSWAVE-FIRMWARE - update from the latest GitHub release of the node's repository. Off by default.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A release is used only when it carries <component>-<version>-<board>-app.bin and the same name plus .sig.json,
// with <version> the one of its tag. The platform does the HTTPS requests (ReleaseFetcher).

#pragma once

#include <string>
#include <vector>

#include "node_config.hpp"
#include "updater.hpp"

namespace nexuswave {

struct ReleaseAsset {
    std::string name;
    std::string url;
};

struct Release {
    std::string tag;
    std::vector<ReleaseAsset> assets;
};

class ReleaseFetcher {
public:
    virtual ~ReleaseFetcher() = default;
    virtual bool latest(const std::string& owner, const std::string& repository, Release& out) = 0;
    virtual bool fetch_text(const std::string& url, std::size_t limit, std::string& out) = 0;
    virtual bool open(const std::string& url, Reader& out) = 0;
};

inline std::string repository_of(const std::string& component) {
    std::string out = component;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

struct ReleaseChoice {
    std::string version;
    std::string image_url;
    std::string signature_url;
};

// The downloads must come from the releases of that same repository.
inline bool choose_release(const Release& release, const std::string& owner, const std::string& component,
                           const std::string& board, ReleaseChoice& out) {
    std::uint32_t numbers[4];
    const std::string version = release.tag.rfind('v', 0) == 0 ? release.tag.substr(1) : release.tag;
    if (!parse_version(version, numbers)) return false;
    const std::string name = component + "-" + version + "-" + board + "-app.bin";
    const std::string prefix = "https://github.com/" + owner + "/" + repository_of(component) + "/releases/download/";
    ReleaseChoice choice{version, "", ""};
    for (const ReleaseAsset& asset : release.assets) {
        if (asset.url.rfind(prefix, 0) != 0) continue;
        if (asset.name == name) choice.image_url = asset.url;
        if (asset.name == name + ".sig.json") choice.signature_url = asset.url;
    }
    if (choice.image_url.empty() || choice.signature_url.empty()) return false;
    out = choice;
    return true;
}

// The update switches of the settings.
inline UpdatePolicy policy_of(const Settings& settings) {
    UpdatePolicy policy;
    policy.direct = settings.direct_updates();
    policy.github = settings.github_updates();
    return policy;
}

// Nothing is asked to GitHub while the policy does not allow it.
inline UpdateResult update_from_github(Updater& updater, ReleaseFetcher& fetcher, const std::string& owner) {
    const UpdateResult allowed = updater.may_update(UpdateSource::kGithub);
    if (allowed != UpdateResult::kOk) return allowed;
    const RunningImage& running = updater.running();
    Release release;
    ReleaseChoice choice;
    if (!fetcher.latest(owner, repository_of(running.component), release) ||
        !choose_release(release, owner, running.component, running.board, choice)) {
        return UpdateResult::kNoRelease;
    }
    if (!is_newer(choice.version, running.version)) return UpdateResult::kNotNewer;
    std::string signature;
    Reader reader;
    if (!fetcher.fetch_text(choice.signature_url, kMaxSignatureBytes, signature)) return UpdateResult::kReadFailed;
    ImageSignature image;
    const UpdateResult checked = updater.check(signature, image);
    if (checked != UpdateResult::kOk) return checked;
    if (image.version != choice.version) return UpdateResult::kBadSignatureFile;
    if (!fetcher.open(choice.image_url, reader)) return UpdateResult::kReadFailed;
    return updater.apply(UpdateSource::kGithub, signature, reader);
}

}  // namespace nexuswave
