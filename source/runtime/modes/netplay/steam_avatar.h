#pragma once
// Bounded per-frame Steam avatar texture cache with safe D3D queue retirement.
#include "steam_abi.h"
#include "../../ui/glyph.h"
#include <list>
#include <utility>
#include <vector>

namespace netplay::steam {
// Callback pump, draws, retirement and reset all run on the owner thread.
// Stable nodes are necessary even after replacement: 06D344 follows the
// NativeTexture** and 06D40B retains a raw COM pointer through the queue drain.
struct Image {
    expui::detail::Texture pixels;
    expui::detail::NativeTexture native{};
    expui::detail::NativeTexture* handle{};
    Image() = default;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    bool upload(const BYTE* bgra, UINT w, UINT h) noexcept {
        pixels = expui::detail::upload({bgra, w, h, w * 4, 0, size_t(w) * h * 4});
        if (!pixels) {
            native = {};
            handle = nullptr;
            return false;
        }
        native.texture = pixels.Get();
        native.w = w;
        native.h = h;
        handle = &native;
        return true;
    }
};

class Avatars final : private CallbackBase {
    struct Entry : Image {
        Id member{};
        int image{};
        AvatarImageLoaded pending{};
        uint64_t next{};
        bool used{};
    };
    std::list<Entry> live_, retired_;
    const Api* api_{};
    void __thiscall result(void*, bool, Call) override {
    } // never a call result
    int __thiscall size() override {
        return sizeof(AvatarImageLoaded);
    }
    void __thiscall run(void* raw) override {
        if (!api_ || !raw) {
            return;
        }
        AvatarImageLoaded event{};
        std::memcpy(&event, raw, sizeof(event));
        if (!event.member || event.image <= 0 || event.width <= 0 || event.width != event.height ||
            event.width > 256) {
            return;
        }
        for (auto& item : live_) {
            if (item.member == event.member) {
                item.pending = event;
                item.next = 0; // no Steam reentry, allocation or D3D inside the callback
                break;
            }
        }
    }
    bool load(Entry& out, int image, const AvatarImageLoaded& expected) const {
        uint32_t w{}, h{};
        if (image <= 0 || !api_->GetImageSize(api_->Utils, image, &w, &h) || !w || w != h ||
            w > 256 || (expected.image && unsigned(expected.width) != w)) {
            return false;
        }
        std::vector<BYTE> rgba(w * h * 4);
        if (!api_->GetImageRGBA(api_->Utils, image, rgba.data(), int(rgba.size()))) {
            return false;
        }
        for (size_t at = 0; at < rgba.size(); at += 4) {
            std::swap(rgba[at], rgba[at + 2]);
        }
        return out.upload(rgba.data(), w, h);
    }

public:
    Avatars() noexcept {
        id = kAvatarImageLoaded;
    }
    Avatars(const Avatars&) = delete;
    Avatars& operator=(const Avatars&) = delete;
    ~Avatars() {
        leave();
    }
    void bind(const Api* api) noexcept {
        if (api == api_) {
            return;
        }
        leave();
        if (api && api->hasAvatars()) {
            api_ = api;
            api_->RegisterCallback(this, id);
        }
    }
    Image* get(Id member, uint64_t now) {
        if (!member || !api_ || !expui::detail::frame.dev) {
            return nullptr;
        }
        auto it = live_.begin();
        while (it != live_.end() && it->member != member) {
            ++it;
        }
        if (it == live_.end()) {
            // Room UI renders up to 8 avatars per frame (4 seats + 4 spectators).
            static constexpr size_t kMaxLive = 8;
            if (live_.size() >= kMaxLive) {
                auto old = live_.end();
                do {
                    --old;
                } while (old != live_.begin() && old->used);
                retired_.splice(retired_.end(), live_, old);
            }
            it = live_.emplace(live_.begin());
            it->member = member;
        }
        it->used = true;
        if (it->next > now) {
            return it->pixels ? &*it : nullptr;
        }
        const auto event = it->pending;
        it->pending = {};
        // 334 normally accompanies a large-avatar request. Small/medium can
        // become available without it, so retry misses and poll handles slowly.
        it->next = now + 1500;
        for (int pass = event.image ? 0 : 1; pass < 3; ++pass) {
            const int image = !pass       ? event.image
                              : pass == 1 ? api_->GetMediumFriendAvatar(api_->Friends, member)
                                          : api_->GetSmallFriendAvatar(api_->Friends, member);
            if (image <= 0) {
                continue;
            }
            if (pass && image == it->image && it->pixels) {
                it->next = now + 15000;
                return &*it;
            }
            std::list<Entry> fresh;
            auto& e = fresh.emplace_back();
            if (!load(e, image, pass ? AvatarImageLoaded{} : event)) {
                continue;
            }
            e.member = member;
            e.image = image;
            e.used = true;
            e.next = now + 15000;
            retired_.splice(retired_.end(), live_, it);
            live_.splice(live_.begin(), fresh);
            return &e;
        }
        return it->pixels ? &*it : nullptr;
    }
    void presented() noexcept {
        retired_.clear();
        for (auto it = live_.begin(); it != live_.end();) {
            if (!it->used) {
                it = live_.erase(it);
            } else {
                it->used = false;
                ++it;
            }
        }
    }
    void lost() noexcept {
        live_.clear();
        retired_.clear();
    }
    void leave() noexcept {
        if (api_) {
            api_->UnregisterCallback(this);
        }
        api_ = nullptr;
        retired_.splice(retired_.end(), live_);
    }
};
} // namespace netplay::steam
