// Shared D3D9/GDI+/UTF-8/atomic-file utilities for in-game overlay players
// (VN, Drama, Heroine12). Uses two-stage include guards so decodeVorbisFile()
// unlocks automatically when re-included after stb_vorbis.c.
#ifndef MBAACC_PLAYER_COMMON_CORE_H
#define MBAACC_PLAYER_COMMON_CORE_H

#include <windows.h>
#include <objidl.h>
#include <d3d9.h>
#include <gdiplus.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace player_common {

inline bool isSupportedLocale(std::string_view code) noexcept {
    return code == "jpn" || code == "eng" || code == "zh" || code == "kor" ||
           code == "rus" || code == "fra" || code == "spa";
}

inline bool isGuillemetLocale(std::string_view code) noexcept {
    return code == "rus" || code == "fra" || code == "spa";
}

inline bool isWesternLocale(std::string_view code) noexcept {
    return code == "eng" || isGuillemetLocale(code);
}

inline std::wstring utf8ToWide(std::string_view raw) {
    if (raw.empty() || raw.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
    const int bytes = static_cast<int>(raw.size());
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), bytes, nullptr, 0);
    if (count <= 0) return {};
    std::wstring out(static_cast<size_t>(count), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), bytes, out.data(), count) <= 0) return {};
    return out;
}

template<typename WriteFn>
inline bool writeAtomicFile(const std::filesystem::path& path, WriteFn&& write) {
    if (path.empty()) return false;
    std::error_code ec;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) return false;
    }
    auto pending = path;
    pending += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    struct PendingCleanup {
        const std::filesystem::path* file = nullptr;
        ~PendingCleanup() {
            if (file) {
                std::error_code ignore;
                std::filesystem::remove(*file, ignore);
            }
        }
    } cleanup;
    bool ok = false;
    {
        std::ofstream out(pending, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        cleanup.file = &pending;
        write(out);
        out.close();
        ok = static_cast<bool>(out);
    }
    if (!ok || !MoveFileExW(pending.c_str(), path.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return false;
    cleanup.file = nullptr;
    return true;
}

inline bool setAlphaAttributes(Gdiplus::ImageAttributes& attributes, float opacity) {
    const Gdiplus::ColorMatrix matrix = {{
        {1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, static_cast<Gdiplus::REAL>(opacity), 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f, 1.0f},
    }};
    return attributes.GetLastStatus() == Gdiplus::Ok &&
           attributes.SetColorMatrix(&matrix, Gdiplus::ColorMatrixFlagsDefault,
                                     Gdiplus::ColorAdjustTypeBitmap) == Gdiplus::Ok;
}

class D3D9StateBlockGuard {
public:
    D3D9StateBlockGuard() = default;
    D3D9StateBlockGuard(const D3D9StateBlockGuard&) = delete;
    D3D9StateBlockGuard& operator=(const D3D9StateBlockGuard&) = delete;

    explicit D3D9StateBlockGuard(IDirect3DDevice9* device) {
        if (device && FAILED(device->CreateStateBlock(D3DSBT_ALL, &state_))) {
            state_ = nullptr;
        }
    }

    ~D3D9StateBlockGuard() {
        if (state_) {
            state_->Apply();
            state_->Release();
        }
    }

    explicit operator bool() const { return state_ != nullptr; }

private:
    IDirect3DStateBlock9* state_ = nullptr;
};

struct Vertex2D {
    float x, y, z, rhw, u, v;
};

inline void begin2DPass(IDirect3DDevice9* device, bool alphaBlend, D3DTEXTUREFILTERTYPE filter) {
    device->SetVertexShader(nullptr);
    device->SetPixelShader(nullptr);
    device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, alphaBlend ? TRUE : FALSE);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0F);
    device->SetRenderState(D3DRS_FOGENABLE, FALSE);
    device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);

    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
    device->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

inline bool drawTexturedQuad(IDirect3DDevice9* device, float left, float top, float right, float bottom,
                             float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f) {
    const Vertex2D quad[4] = {
        {left,  top,    0.0f, 1.0f, u0, v0},
        {right, top,    0.0f, 1.0f, u1, v0},
        {left,  bottom, 0.0f, 1.0f, u0, v1},
        {right, bottom, 0.0f, 1.0f, u1, v1},
    };
    return SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex2D)));
}

template<typename ReleaseFn>
inline bool uploadBitmapToTexture(Gdiplus::Bitmap& bitmap, IDirect3DTexture9* texture,
                                  int width, int height, ReleaseFn&& onUnlockFailure) {
    if (!texture || width <= 0 || height <= 0 ||
        static_cast<unsigned>(width) >
            static_cast<unsigned>((std::numeric_limits<int>::max)()) / sizeof(DWORD))
        return false;
    const Gdiplus::Rect area(0, 0, width, height);
    Gdiplus::BitmapData src{};
    if (bitmap.LockBits(&area, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &src) != Gdiplus::Ok)
        return false;
    D3DLOCKED_RECT dst{};
    HRESULT unlockHr = E_FAIL;
    bool lockedTexture = false;
    bool copied = false;
    if (SUCCEEDED(texture->LockRect(0, &dst, nullptr, 0))) {
        lockedTexture = true;
        const size_t rowBytes = static_cast<size_t>(width) * sizeof(DWORD);
        const std::uint64_t absSrcStride =
            src.Stride < 0 ? static_cast<std::uint64_t>(-static_cast<std::int64_t>(src.Stride))
                           : static_cast<std::uint64_t>(src.Stride);
        const bool validLayout =
            src.Scan0 && dst.pBits && dst.Pitch >= 0 &&
            static_cast<size_t>(dst.Pitch) >= rowBytes &&
            static_cast<std::uint64_t>(dst.Pitch) * static_cast<std::uint64_t>(height) <=
                static_cast<std::uint64_t>(PTRDIFF_MAX) &&
            absSrcStride >= rowBytes &&
            absSrcStride * static_cast<std::uint64_t>(height) <=
                static_cast<std::uint64_t>(PTRDIFF_MAX);
        if (validLayout) {
            const auto* sp = static_cast<const BYTE*>(src.Scan0);
            auto* dp = static_cast<BYTE*>(dst.pBits);
            if (src.Stride == dst.Pitch && static_cast<size_t>(dst.Pitch) == rowBytes) {
                std::memcpy(dp, sp, rowBytes * static_cast<size_t>(height));
            } else {
                for (int y = 0; y < height; ++y) {
                    std::memcpy(dp + static_cast<ptrdiff_t>(y) * dst.Pitch,
                                sp + static_cast<ptrdiff_t>(y) * src.Stride, rowBytes);
                }
            }
            copied = true;
        }
        unlockHr = texture->UnlockRect(0);
    }
    const auto bitmapStatus = bitmap.UnlockBits(&src);
    if (lockedTexture && FAILED(unlockHr)) onUnlockFailure();
    return copied && SUCCEEDED(unlockHr) && bitmapStatus == Gdiplus::Ok;
}

} // namespace player_common

#endif // MBAACC_PLAYER_COMMON_CORE_H

#if (defined(STB_VORBIS_NO_PUSHDATA_API) || defined(STB_VORBIS_INCLUDE_STB_VORBIS_H)) && !defined(MBAACC_PLAYER_COMMON_VORBIS_H)
#define MBAACC_PLAYER_COMMON_VORBIS_H

namespace player_common {

struct VorbisInfo {
    unsigned sampleRate = 0;
    int channels = 0;
    unsigned frames = 0;
};

template<typename SampleT>
inline bool decodeVorbisFile(const std::filesystem::path& path, std::vector<SampleT>& out,
                             VorbisInfo& outInfo, size_t maxBytes = 100u * 1024u * 1024u) {
    static_assert(std::is_same_v<SampleT, int16_t> || std::is_same_v<SampleT, char>);
    std::vector<SampleT>{}.swap(out);
    outInfo = {};
    FILE* input = nullptr;
    if (_wfopen_s(&input, path.c_str(), L"rb") != 0 || !input) return false;
    // stb owns the file on both successful decode and failed initialization.
    std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> decoder(
        stb_vorbis_open_file(input, 1, nullptr, nullptr), stb_vorbis_close);
    if (!decoder) return false;
    const auto info = stb_vorbis_get_info(decoder.get());
    const unsigned frames = stb_vorbis_stream_length_in_samples(decoder.get());
    if (info.channels < 1 || info.channels > 2 || !info.sample_rate ||
        info.sample_rate > static_cast<unsigned>((std::numeric_limits<int>::max)()) ||
        !frames || static_cast<size_t>(frames) > maxBytes / (sizeof(int16_t) * static_cast<size_t>(info.channels)))
        return false;
    const size_t totalSamples = static_cast<size_t>(frames) * static_cast<size_t>(info.channels);
    if (totalSamples > static_cast<size_t>((std::numeric_limits<int>::max)())) return false;
    if constexpr (std::is_same_v<SampleT, int16_t>) {
        out.resize(totalSamples);
    } else {
        out.resize(totalSamples * sizeof(int16_t));
    }
    const int decoded = stb_vorbis_get_samples_short_interleaved(
        decoder.get(), info.channels, reinterpret_cast<short*>(out.data()),
        static_cast<int>(totalSamples));
    if (decoded != static_cast<int>(frames)) {
        std::vector<SampleT>{}.swap(out);
        return false;
    }
    outInfo = {info.sample_rate, info.channels, frames};
    return true;
}

} // namespace player_common

#endif // MBAACC_PLAYER_COMMON_VORBIS_H
