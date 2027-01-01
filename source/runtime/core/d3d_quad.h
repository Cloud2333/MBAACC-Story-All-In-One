#pragma once
// Host D3D9 quad ABI, managed BGRA texture upload/LRU cache, and sprite render-state RAII guard.
#include "device_lifecycle.h"
#include <wrl/client.h>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <list>
#include <utility>

namespace mbaa {
// --- Native Queue & Surface Contracts ---
using Microsoft::WRL::ComPtr;
using Texture = ComPtr<IDirect3DTexture9>;
// Host queue ABI: x, y, w, h, u, v, source w/h, ARGB, flags, layer.
using Quad = int[11];
static_assert(sizeof(Quad) == 44);

struct NativeTexture {
    DWORD pad[2]{};
    IDirect3DTexture9* texture{};
    DWORD reserved[7]{};
    DWORD w{}, h{};
};

static_assert(sizeof(NativeTexture) == 0x30 && offsetof(NativeTexture, texture) == 0x08 &&
              offsetof(NativeTexture, w) == 0x28 && offsetof(NativeTexture, h) == 0x2c);

struct Surface {
    const BYTE* bgra;
    unsigned width, height, stride;
    uint64_t key;
    size_t available;
};

// --- Texture Upload & Row Copy Helpers ---

// A locked partial rect already points at its first pixel. Padding after the
// final row may be outside the source buffer, notably for a horizontal crop.
inline bool writable(const D3DLOCKED_RECT& dst, unsigned rowBytes, unsigned height) noexcept {
    return dst.pBits && dst.Pitch >= 0 && unsigned(dst.Pitch) >= rowBytes &&
           uint64_t(dst.Pitch) * height <= PTRDIFF_MAX;
}

inline bool copyRows(const D3DLOCKED_RECT& dst, const BYTE* src, int stride, unsigned rowBytes,
                     unsigned height) noexcept {
    if (!src || !writable(dst, rowBytes, height)) {
        return false;
    }
    if (height == 0 || rowBytes == 0) {
        return true;
    }
    if (stride == dst.Pitch && static_cast<unsigned>(dst.Pitch) == rowBytes) {
        std::memcpy(dst.pBits, src, static_cast<size_t>(rowBytes) * height);
        return true;
    }
    for (unsigned y = 0; y < height; ++y) {
        std::memcpy(static_cast<BYTE*>(dst.pBits) + ptrdiff_t(y) * dst.Pitch,
                    src + ptrdiff_t(y) * stride, rowBytes);
    }
    return true;
}
// Each dirty rectangle has its own origin. Never release the borrowed texture
// until UnlockRect has completed, including on exceptions from the paint callback.
enum class TextureWrite { LockFailed, InvalidRows, UnlockFailed, Written };

template <class Paint>
TextureWrite writeTexture(IDirect3DTexture9* texture, const RECT* area, Paint paint) {
    if (!texture) {
        return TextureWrite::LockFailed;
    }
    D3DLOCKED_RECT lock{};
    if (FAILED(texture->LockRect(0, &lock, area, 0))) {
        return TextureWrite::LockFailed;
    }

    struct Unlock {
        IDirect3DTexture9* texture;

        ~Unlock() {
            if (texture) {
                texture->UnlockRect(0);
            }
        }
    } pending{texture};

    const bool painted = paint(lock);
    pending.texture = nullptr;
    if (FAILED(texture->UnlockRect(0))) {
        return TextureWrite::UnlockFailed;
    }
    return painted ? TextureWrite::Written : TextureWrite::InvalidRows;
}

inline TextureWrite writeRows(IDirect3DTexture9* texture, const BYTE* src, int stride,
                              unsigned rowBytes, unsigned height) noexcept {
    return writeTexture(texture, nullptr, [&](const D3DLOCKED_RECT& dst) {
        return copyRows(dst, src, stride, rowBytes, height);
    });
}

inline bool validSurface(const Surface& s, unsigned* outRowBytes = nullptr) noexcept {
    if (!s.bgra || !s.width || !s.height || s.width > 8192 || s.height > 8192) {
        return false;
    }
    const unsigned rowBytes = s.width * 4;
    const auto required = uint64_t(s.height - 1) * s.stride + rowBytes;
    if (s.stride < rowBytes || s.stride > 64u * 1024 * 1024 || required > s.available ||
        required > 64u * 1024 * 1024) {
        return false;
    }
    if (outRowBytes) {
        *outRowBytes = rowBytes;
    }
    return true;
}

inline Texture uploadValidatedBgra(IDirect3DDevice9* device, const Surface& s,
                                   unsigned rowBytes) noexcept {
    Texture texture;
    if (FAILED(device->CreateTexture(s.width, s.height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                     &texture, nullptr)) ||
        !texture) {
        return {};
    }
    if (writeRows(texture.Get(), s.bgra, int(s.stride), rowBytes, s.height) !=
        TextureWrite::Written) {
        return {};
    }
    return texture;
}

inline Texture uploadBgra(IDirect3DDevice9* device, const Surface& s) noexcept {
    unsigned rowBytes = 0;
    if (!device || !validSurface(s, &rowBytes)) {
        return {};
    }
    return uploadValidatedBgra(device, s, rowBytes);
}

// --- Resident Texture LRU Cache ---

struct Resident {
    uint64_t key;
    unsigned w, h;
    Texture tex;
};

struct ImageCache {
    static constexpr size_t budget = 32u * 1024 * 1024;
    std::list<Resident> images, retired;
    size_t bytes{};

    void clear() noexcept {
        retired.splice(retired.end(), images);
        bytes = 0;
    }

    void drained() noexcept {
        retired.clear();
    }

    IDirect3DTexture9* find(uint64_t key, unsigned width, unsigned height) noexcept {
        if (!key) {
            return nullptr;
        }
        for (auto it = images.begin(); it != images.end(); ++it) {
            if (it->key == key && it->w == width && it->h == height) {
                if (it != images.begin()) {
                    images.splice(images.begin(), images, it);
                }
                return it->tex.Get();
            }
        }
        return nullptr;
    }

    IDirect3DTexture9* store(IDirect3DDevice9* device, const Surface& s) {
        unsigned rowBytes = 0;
        if (!device || !validSurface(s, &rowBytes)) {
            return nullptr;
        }
        const uint64_t pixels = uint64_t(s.width) * s.height;
        if (pixels > budget / 4) {
            return nullptr;
        }
        auto tex = uploadValidatedBgra(device, s, rowBytes);
        if (!tex) {
            return nullptr;
        }
        const auto size = size_t(pixels * 4);
        images.push_front({s.key, s.width, s.height, std::move(tex)});
        bytes += size;
        while (images.size() > 1 && (images.size() > 6 || bytes > budget)) {
            bytes -= size_t(images.back().w) * images.back().h * 4;
            retired.splice(retired.end(), images, std::prev(images.end()));
        }
        return images.front().tex.Get();
    }
};

// --- Sprite Render State Guard ---

// RAII guard for the host's sprite filter (0x1CB62E) and blend (0x1CB62F) flags.
class ScopedSpriteState {
    static constexpr size_t kFilterRva = 0x1CB62E;
    static constexpr size_t kBlendRva = 0x1CB62F;

    BYTE* filter_ = nullptr;
    BYTE* blend_ = nullptr;
    BYTE savedFilter_ = 0;
    BYTE savedBlend_ = 0;

  public:
    ScopedSpriteState(BYTE* base, BYTE filter) noexcept {
        if (!base) {
            return;
        }
        filter_ = base + kFilterRva;
        savedFilter_ = *filter_;
        *filter_ = filter;
    }

    ScopedSpriteState(BYTE* base, BYTE filter, BYTE blend) noexcept
        : ScopedSpriteState(base, filter) {
        if (!base) {
            return;
        }
        blend_ = base + kBlendRva;
        savedBlend_ = *blend_;
        *blend_ = blend;
    }

    ~ScopedSpriteState() noexcept {
        if (blend_) {
            *blend_ = savedBlend_;
        }
        if (filter_) {
            *filter_ = savedFilter_;
        }
    }

    ScopedSpriteState(const ScopedSpriteState&) = delete;
    ScopedSpriteState& operator=(const ScopedSpriteState&) = delete;
};
} // namespace mbaa
