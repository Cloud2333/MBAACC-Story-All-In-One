#pragma once
// Coordinator initialization: live gameplay-manifest hashing and executable identity verification.
#include "coordinator.h"

namespace netplay {
inline bool Coordinator::init(void* gameImage, const wchar_t* exePath,
                              const wchar_t* gameplayManifestPath) try {
    const auto locale = i18n::current();
    if (!locale || !locale->catalog || active()) {
        return false;
    }
    const auto manifest = buildGameplayManifest(*locale->catalog);
    wire::Identity id{};
    if (manifest.empty() || !transport::sha256File(exePath, id.exeSha256)) {
        return false;
    }
    // The optional cache is evidence only. It can never override the live catalog.
    if (gameplayManifestPath) {
        if (!transport::sha256File(gameplayManifestPath, id.contentSha256) ||
            hexDigest(id.contentSha256) != i18n::sha256(manifest)) {
            return false;
        }
    } else {
        mbaa::Digest digest;
        digest.add(manifest.data(), ULONG(manifest.size()));
        digest.finish(id.contentSha256);
    }
    return initVerified({static_cast<uint8_t*>(gameImage), bridge::imageSize}, id);
} catch (...) {
    return false;
}

inline bool Coordinator::initVerified(bridge::MutableImage image, const wire::Identity& id) {
    if (active() || closing_ || !image.view().valid() || !wire::validIdentity(id) ||
        std::memcmp(id.exeSha256, transport::kExeSha256, 32)) {
        return false;
    }
    image_ = image;
    identity_ = id;
    return true;
}
} // namespace netplay
