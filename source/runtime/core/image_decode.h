#pragma once
// Memory image decoder (DDS DXT1/3/4/5/BGRA plus PNG/BMP via WIC) and alpha unpremultiplication.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace mbaa::image {
// --- Decoded Surface Representation ---
using Bytes = std::vector<uint8_t>;
enum class Format { Png, Bmp, Bgra, Dxt1, Dxt3, Dxt4, Dxt5 };
struct Bitmap {
    Bytes pixels;
    uint32_t width{}, height{};
    Format format{};
    bool premultiplied{};
    bool allocate(uint32_t w, uint32_t h) {
        if (!w || !h || w > 8192 || h > 8192 || uint64_t(w) * h > 8u * 1024 * 1024) {
            return false;
        }
        pixels.resize(size_t(w) * size_t(h) * 4);
        width = w;
        height = h;
        return true;
    }
    size_t size() const noexcept {
        return pixels.size();
    }
};
// --- DDS & WIC Codecs ---

namespace codec {
inline uint32_t le(const BYTE* p) noexcept {
    uint32_t value;
    std::memcpy(&value, p, sizeof(value));
    return value;
}
inline BYTE product(unsigned a, unsigned b) noexcept {
    return BYTE((a * b + 127) / 255);
}
inline void rgb565(BYTE* dst, unsigned x) noexcept {
    dst[0] = BYTE(((x & 31) << 3) | ((x & 31) >> 2));
    dst[1] = BYTE(((x >> 5 & 63) << 2) | (x >> 9 & 3));
    dst[2] = BYTE((x >> 11 << 3) | (x >> 13));
    dst[3] = 255;
}
template <Format Fmt>
inline void decodeBlock(Bitmap& b, unsigned x, unsigned y, const BYTE* src) noexcept {
    if (x >= b.width || y >= b.height) {
        return;
    }
    constexpr size_t kRgbOffset = Fmt == Format::Dxt1 ? 0u : 8u;
    const BYTE* rgb = src + kRgbOffset;
    BYTE c[4][4]{};
    const uint32_t endpoints = le(rgb);
    const unsigned a = endpoints & 0xFFFFu, z = endpoints >> 16;
    rgb565(c[0], a);
    rgb565(c[1], z);
    const auto fillFourColor = [&]() noexcept {
        for (unsigned k = 0; k < 3; ++k) {
            c[2][k] = BYTE((2u * c[0][k] + c[1][k]) / 3u);
            c[3][k] = BYTE((c[0][k] + 2u * c[1][k]) / 3u);
        }
        c[2][3] = 255;
        c[3][3] = 255;
    };
    if constexpr (Fmt == Format::Dxt1) {
        if (a <= z) {
            for (unsigned k = 0; k < 3; ++k) {
                c[2][k] = BYTE((c[0][k] + c[1][k]) >> 1);
            }
            c[2][3] = 255;
        } else {
            fillFourColor();
        }
    } else {
        fillFourColor();
    }
    const unsigned rows = (std::min)(4u, b.height - y);
    const unsigned cols = (std::min)(4u, b.width - x);
    const size_t rowStride = size_t(b.width) * 4u;
    BYTE* rowDst = b.pixels.data() + size_t(y) * rowStride + size_t(x) * 4u;
    uint32_t color = le(rgb + 4);
    if constexpr (Fmt == Format::Dxt1) {
        for (unsigned j = 0; j < rows; ++j, rowDst += rowStride, color >>= 8) {
            uint32_t rowColor = color;
            BYTE* dst = rowDst;
            for (unsigned i = 0; i < cols; ++i, dst += 4, rowColor >>= 2) {
                std::memcpy(dst, c[rowColor & 3u], 4);
            }
        }
    } else if constexpr (Fmt == Format::Dxt3) {
        const uint32_t alphaWords[2] = {le(src), le(src + 4)};
        for (unsigned j = 0; j < rows; ++j, rowDst += rowStride, color >>= 8) {
            uint32_t rowColor = color;
            uint32_t rowAlpha = alphaWords[j >> 1] >> ((j & 1u) * 16u);
            BYTE* dst = rowDst;
            for (unsigned i = 0; i < cols; ++i, dst += 4, rowColor >>= 2, rowAlpha >>= 4) {
                std::memcpy(dst, c[rowColor & 3u], 4);
                dst[3] = BYTE((rowAlpha & 15u) * 17u);
            }
        }
    } else {
        BYTE alpha[8];
        const unsigned a0 = src[0], a1 = src[1];
        alpha[0] = BYTE(a0);
        alpha[1] = BYTE(a1);
        if (a0 > a1) {
            alpha[2] = BYTE((6u * a0 + 1u * a1) / 7u);
            alpha[3] = BYTE((5u * a0 + 2u * a1) / 7u);
            alpha[4] = BYTE((4u * a0 + 3u * a1) / 7u);
            alpha[5] = BYTE((3u * a0 + 4u * a1) / 7u);
            alpha[6] = BYTE((2u * a0 + 5u * a1) / 7u);
            alpha[7] = BYTE((1u * a0 + 6u * a1) / 7u);
        } else {
            alpha[2] = BYTE((4u * a0 + 1u * a1) / 5u);
            alpha[3] = BYTE((3u * a0 + 2u * a1) / 5u);
            alpha[4] = BYTE((2u * a0 + 3u * a1) / 5u);
            alpha[5] = BYTE((1u * a0 + 4u * a1) / 5u);
            alpha[6] = 0;
            alpha[7] = 255;
        }
        const uint32_t alphaHalves[2] = {
            uint32_t(src[2]) | (uint32_t(src[3]) << 8) | (uint32_t(src[4]) << 16),
            uint32_t(src[5]) | (uint32_t(src[6]) << 8) | (uint32_t(src[7]) << 16),
        };
        for (unsigned j = 0; j < rows; ++j, rowDst += rowStride, color >>= 8) {
            uint32_t rowColor = color;
            uint32_t rowAlpha = alphaHalves[j >> 1] >> ((j & 1u) * 12u);
            BYTE* dst = rowDst;
            for (unsigned i = 0; i < cols; ++i, dst += 4, rowColor >>= 2, rowAlpha >>= 3) {
                std::memcpy(dst, c[rowColor & 3u], 4);
                dst[3] = alpha[rowAlpha & 7u];
            }
        }
    }
}
inline void block(Bitmap& b, unsigned x, unsigned y, const BYTE* src) noexcept {
    if (b.format == Format::Dxt1) {
        decodeBlock<Format::Dxt1>(b, x, y, src);
    } else if (b.format == Format::Dxt3) {
        decodeBlock<Format::Dxt3>(b, x, y, src);
    } else {
        decodeBlock<Format::Dxt5>(b, x, y, src);
    }
}
template <Format Fmt> inline void decodeBlocks(Bitmap& b, const BYTE* p) noexcept {
    constexpr uint32_t step = Fmt == Format::Dxt1 ? 8u : 16u;
    for (unsigned y = 0; y < b.height; y += 4) {
        for (unsigned x = 0; x < b.width; x += 4, p += step) {
            decodeBlock<Fmt>(b, x, y, p);
        }
    }
}
inline bool dds(const Bytes& bytes, Bitmap& b) {
    b.premultiplied = false;
    const auto h = bytes.data();
    if (bytes.size() < 128 || le(h + 4) != 124 || le(h + 76) != 32 || (le(h + 112) & 0x20fe00)) {
        return false;
    }
    const uint32_t w = le(h + 16), height = le(h + 12), flags = le(h + 80);
    size_t left = bytes.size() - 128;
    auto p = h + 128;
    if (flags & 4) {
        switch (le(h + 84)) {
        case 0x31545844:
            b.format = Format::Dxt1;
            break;
        case 0x32545844:
            b.format = Format::Dxt3;
            b.premultiplied = true;
            break;
        case 0x33545844:
            b.format = Format::Dxt3;
            break;
        case 0x34545844:
            b.format = Format::Dxt4;
            b.premultiplied = true;
            break;
        case 0x35545844:
            b.format = Format::Dxt5;
            break;
        default:
            return false;
        }
        const uint32_t step = b.format == Format::Dxt1 ? 8 : 16;
        if (w > 8192 || height > 8192 ||
            uint64_t((w + 3) / 4) * ((height + 3) / 4) * step > left || !b.allocate(w, height)) {
            return false;
        }
        if (b.format == Format::Dxt1) {
            decodeBlocks<Format::Dxt1>(b, p);
        } else if (b.format == Format::Dxt3) {
            decodeBlocks<Format::Dxt3>(b, p);
        } else {
            decodeBlocks<Format::Dxt5>(b, p);
        }
    } else {
        const uint32_t alphaMask = le(h + 104);
        if (!(flags & 0x40) || le(h + 88) != 32 || le(h + 92) != 0xff0000 || le(h + 96) != 0xff00 ||
            le(h + 100) != 0xff || (alphaMask && alphaMask != 0xff000000)) {
            return false;
        }
        const uint64_t rowBytes = uint64_t(w) * 4;
        const uint64_t pitch = (le(h + 8) & 8) ? uint64_t(le(h + 20)) : rowBytes;
        if (w > 8192 || height > 8192 || pitch < rowBytes || pitch * height > left ||
            !b.allocate(w, height)) {
            return false;
        }
        b.format = Format::Bgra;
        const bool opaque = !alphaMask;
        if (pitch == rowBytes) {
            std::memcpy(b.pixels.data(), p, b.size());
            if (opaque) {
                for (size_t i = 3; i < b.size(); i += 4) {
                    b.pixels[i] = 255;
                }
            }
        } else {
            for (unsigned y = 0; y < height; ++y) {
                BYTE* dstRow = b.pixels.data() + size_t(rowBytes) * y;
                std::memcpy(dstRow, p + size_t(pitch) * y, size_t(rowBytes));
                if (opaque) {
                    for (size_t x = 3; x < size_t(rowBytes); x += 4) {
                        dstRow[x] = 255;
                    }
                }
            }
        }
    }
    return true;
}
inline bool wic(const Bytes& bytes, Bitmap& b) {
    if (bytes.empty()) {
        return false;
    }
    if constexpr (sizeof(size_t) > sizeof(DWORD)) {
        if (bytes.size() > MAXDWORD) {
            return false;
        }
    }
    using Microsoft::WRL::ComPtr;
    struct Apartment {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~Apartment() {
            if (SUCCEEDED(hr)) {
                CoUninitialize();
            }
        }
    } init;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> reader;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> conv;
    UINT w{}, h{};
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&factory))) &&
           SUCCEEDED(factory->CreateStream(&stream)) &&
           SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()),
                                                  DWORD(bytes.size()))) &&
           SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(), nullptr,
                                                      WICDecodeMetadataCacheOnDemand, &reader)) &&
           SUCCEEDED(reader->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) &&
           b.allocate(w, h) && SUCCEEDED(factory->CreateFormatConverter(&conv)) &&
           SUCCEEDED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA,
                                      WICBitmapDitherTypeNone, nullptr, 0,
                                      WICBitmapPaletteTypeCustom)) &&
           SUCCEEDED(conv->CopyPixels(nullptr, 4 * w, UINT(b.size()), b.pixels.data()));
}
} // namespace codec
// --- Public Decode & Alpha Unpremultiplication ---

inline bool decode(const Bytes& bytes, Bitmap& out) noexcept {
    try {
        Bitmap b;
        if (bytes.size() < 8 || bytes.size() > 64u * 1024 * 1024) {
            return false;
        }
        if (!std::memcmp(bytes.data(), "DDS ", 4)) {
            if (!codec::dds(bytes, b)) {
                return false;
            }
        } else {
            if (!std::memcmp(bytes.data(), "\x89PNG\r\n\x1a\n", 8)) {
                b.format = Format::Png;
            } else if (!std::memcmp(bytes.data(), "BM", 2)) {
                b.format = Format::Bmp;
            } else {
                return false;
            }
            if (!codec::wic(bytes, b)) {
                return false;
            }
        }
        out = std::move(b);
        return true;
    } catch (...) {
        return false;
    }
}

enum class ZeroAlpha { Preserve, Clear };
inline void unpremultiply(BYTE* pixels, size_t count, ZeroAlpha zero) noexcept {
    if (!pixels || !count) {
        return;
    }
    const bool clearZero = zero == ZeroAlpha::Clear;
    for (size_t i = 0; i < count; ++i, pixels += 4) {
        const unsigned a = pixels[3];
        if (!a) {
            if (clearZero) {
                std::memset(pixels, 0, 4);
            }
        } else if (a < 255) {
            const unsigned half = a / 2;
            for (unsigned c = 0; c < 3; ++c) {
                pixels[c] = BYTE((std::min)(255u, (pixels[c] * 255u + half) / a));
            }
        }
    }
}
} // namespace mbaa::image
