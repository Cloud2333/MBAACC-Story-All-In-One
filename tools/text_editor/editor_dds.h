#pragma once

// Pure C++ DDS/BMP/WIC image codecs and zoomed viewport DIB renderer.

#include "editor_utf8.h"

#include <wincodec.h>
#include <objbase.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace loctool {

// --- Types & binary helpers ---

inline constexpr int kMaxImageDim = 32768;
inline constexpr uint64_t kMaxImagePixels = 64ULL * 1024ULL * 1024ULL; // 256 MB RGBA ceiling

inline bool isValidImageDims(int w, int h) noexcept {
    return w > 0 && h > 0 && w <= kMaxImageDim && h <= kMaxImageDim &&
           static_cast<uint64_t>(w) * static_cast<uint64_t>(h) <= kMaxImagePixels;
}

struct ImageRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba; // Straight alpha R, G, B, A (4 bytes/pixel)

    bool empty() const {
        if (!isValidImageDims(width, height)) return true;
        return rgba.size() != static_cast<size_t>(static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * 4ULL);
    }
};

enum class DdsKind {
    Unknown,
    A8R8G8B8,
    A8B8G8R8,
    DXT1,
    DXT2, // Premultiplied alpha + 4-bit explicit alpha
    DXT3, // Straight alpha + 4-bit explicit alpha
    DXT4, // Premultiplied alpha + 8-bit interpolated alpha
    DXT5, // Straight alpha + 8-bit interpolated alpha
};

struct ImageMeta {
    std::string format; // "PNG", "JPG", "BMP 24-bit", "BMP 32-bit", "DDS DXT5", etc.
    int width = 0;
    int height = 0;
    int bmpBpp = 32;
    DdsKind ddsKind = DdsKind::Unknown;
    uint32_t ddsPfFlags = 0;
    uint32_t ddsRgbBitCount = 0;
    uint32_t ddsRMask = 0, ddsGMask = 0, ddsBMask = 0, ddsAMask = 0;
};

inline uint32_t readLE32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline uint16_t readLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline void writeLE32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

inline void writeLE16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}

// --- DDS codec ---

inline const char* ddsKindName(DdsKind k) {
    switch (k) {
    case DdsKind::A8R8G8B8: return "DDS A8R8G8B8";
    case DdsKind::A8B8G8R8: return "DDS A8B8G8R8";
    case DdsKind::DXT1: return "DDS DXT1";
    case DdsKind::DXT2: return "DDS DXT2 (Premul)";
    case DdsKind::DXT3: return "DDS DXT3";
    case DdsKind::DXT4: return "DDS DXT4 (Premul)";
    case DdsKind::DXT5: return "DDS DXT5";
    default: return "DDS Unknown";
    }
}

inline bool inspectDdsHeader(const uint8_t* data, size_t size, ImageMeta& meta) {
    if (!data || size < 128 || std::memcmp(data, "DDS ", 4) != 0) return false;
    uint32_t hdrSize = readLE32(data + 4);
    if (hdrSize != 124) return false;
    uint32_t rawH = readLE32(data + 12);
    uint32_t rawW = readLE32(data + 16);
    if (rawW == 0 || rawH == 0 || rawW > static_cast<uint32_t>(kMaxImageDim) || rawH > static_cast<uint32_t>(kMaxImageDim))
        return false;
    meta.height = static_cast<int>(rawH);
    meta.width = static_cast<int>(rawW);
    if (!isValidImageDims(meta.width, meta.height)) return false;
    meta.ddsPfFlags = readLE32(data + 80);
    const uint8_t* fourcc = data + 84;
    meta.ddsRgbBitCount = readLE32(data + 88);
    meta.ddsRMask = readLE32(data + 92);
    meta.ddsGMask = readLE32(data + 96);
    meta.ddsBMask = readLE32(data + 100);
    meta.ddsAMask = readLE32(data + 104);
    meta.ddsKind = DdsKind::Unknown;

    if (meta.ddsPfFlags & 0x4u) { // DDPF_FOURCC
        if (std::memcmp(fourcc, "DXT1", 4) == 0) meta.ddsKind = DdsKind::DXT1;
        else if (std::memcmp(fourcc, "DXT2", 4) == 0) meta.ddsKind = DdsKind::DXT2;
        else if (std::memcmp(fourcc, "DXT3", 4) == 0) meta.ddsKind = DdsKind::DXT3;
        else if (std::memcmp(fourcc, "DXT4", 4) == 0) meta.ddsKind = DdsKind::DXT4;
        else if (std::memcmp(fourcc, "DXT5", 4) == 0) meta.ddsKind = DdsKind::DXT5;
        else meta.ddsKind = DdsKind::Unknown;
    } else if ((meta.ddsPfFlags & 0x40u) && meta.ddsRgbBitCount == 32) { // DDPF_RGB
        if (meta.ddsRMask == 0x00FF0000u && meta.ddsGMask == 0x0000FF00u && meta.ddsBMask == 0x000000FFu)
            meta.ddsKind = DdsKind::A8R8G8B8;
        else if (meta.ddsRMask == 0x000000FFu && meta.ddsGMask == 0x0000FF00u && meta.ddsBMask == 0x00FF0000u)
            meta.ddsKind = DdsKind::A8B8G8R8;
        else
            meta.ddsKind = DdsKind::Unknown;
    }
    meta.format = ddsKindName(meta.ddsKind);
    return meta.ddsKind != DdsKind::Unknown;
}

inline void rgb565ToRgb888(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    uint8_t r5 = static_cast<uint8_t>((c >> 11) & 31u);
    uint8_t g6 = static_cast<uint8_t>((c >> 5) & 63u);
    uint8_t b5 = static_cast<uint8_t>(c & 31u);
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

inline uint16_t rgb888ToRgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

inline void buildDxt5AlphaPalette(uint8_t a0, uint8_t a1, uint8_t pal[8]) {
    pal[0] = a0;
    pal[1] = a1;
    if (a0 > a1) {
        for (int k = 1; k <= 6; ++k)
            pal[k + 1] = static_cast<uint8_t>(((7 - k) * a0 + k * a1 + 3) / 7);
    } else {
        for (int k = 1; k <= 4; ++k)
            pal[k + 1] = static_cast<uint8_t>(((5 - k) * a0 + k * a1 + 2) / 5);
        pal[6] = 0;
        pal[7] = 255;
    }
}

inline void decodeDxtColorBlock(const uint8_t* blk, bool isDxt1, uint8_t outRgba[16][4]) {
    uint16_t c0 = readLE16(blk);
    uint16_t c1 = readLE16(blk + 2);
    uint32_t bits = readLE32(blk + 4);
    uint8_t pal[4][4]{};
    rgb565ToRgb888(c0, pal[0][0], pal[0][1], pal[0][2]);
    pal[0][3] = 255;
    rgb565ToRgb888(c1, pal[1][0], pal[1][1], pal[1][2]);
    pal[1][3] = 255;
    if (!isDxt1 || c0 > c1) {
        for (int i = 0; i < 3; ++i) {
            pal[2][i] = static_cast<uint8_t>((2 * pal[0][i] + pal[1][i] + 1) / 3);
            pal[3][i] = static_cast<uint8_t>((pal[0][i] + 2 * pal[1][i] + 1) / 3);
        }
        pal[2][3] = 255;
        pal[3][3] = 255;
    } else {
        for (int i = 0; i < 3; ++i) {
            pal[2][i] = static_cast<uint8_t>((pal[0][i] + pal[1][i]) / 2);
            pal[3][i] = 0;
        }
        pal[2][3] = 255;
        pal[3][3] = 0;
    }
    for (int i = 0; i < 16; ++i) {
        uint32_t idx = (bits >> (2 * i)) & 3u;
        outRgba[i][0] = pal[idx][0];
        outRgba[i][1] = pal[idx][1];
        outRgba[i][2] = pal[idx][2];
        if (isDxt1) outRgba[i][3] = pal[idx][3];
    }
}

inline bool decodeDdsBytes(const uint8_t* data, size_t size, ImageRGBA& img, ImageMeta& meta, std::string& err) {
    img = ImageRGBA{};
    if (!inspectDdsHeader(data, size, meta)) {
        err = "不支持的 DDS 格式或文件头损坏";
        return false;
    }
    const int w = meta.width;
    const int h = meta.height;
    const uint64_t pixelCount = static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
    const uint8_t* src = data + 128;
    const size_t avail = size - 128;

    if (meta.ddsKind == DdsKind::A8R8G8B8 || meta.ddsKind == DdsKind::A8B8G8R8) {
        const uint64_t need = pixelCount * 4ULL;
        if (avail < need) {
            err = "DDS 像素数据长度不足";
            return false;
        }
        img.width = w;
        img.height = h;
        img.rgba.resize(static_cast<size_t>(need));
        const bool hasAlpha = (meta.ddsAMask != 0);
        const size_t nPixels = static_cast<size_t>(pixelCount);
        if (meta.ddsKind == DdsKind::A8B8G8R8 && hasAlpha) {
            std::memcpy(img.rgba.data(), src, static_cast<size_t>(need));
        } else if (meta.ddsKind == DdsKind::A8R8G8B8) {
            for (size_t i = 0; i < nPixels; ++i) {
                const uint8_t* p = src + i * 4;
                uint8_t* d = img.rgba.data() + i * 4;
                d[0] = p[2]; d[1] = p[1]; d[2] = p[0]; d[3] = hasAlpha ? p[3] : 255;
            }
        } else {
            for (size_t i = 0; i < nPixels; ++i) {
                const uint8_t* p = src + i * 4;
                uint8_t* d = img.rgba.data() + i * 4;
                d[0] = p[0]; d[1] = p[1]; d[2] = p[2]; d[3] = 255;
            }
        }
        return true;
    }

    const int bw = (w + 3) / 4;
    const int bh = (h + 3) / 4;
    const size_t blockBytes = (meta.ddsKind == DdsKind::DXT1) ? 8u : 16u;
    const uint64_t needCompressed = static_cast<uint64_t>(bw) * static_cast<uint64_t>(bh) * static_cast<uint64_t>(blockBytes);
    if (static_cast<uint64_t>(avail) < needCompressed) {
        err = "DDS 压缩块数据长度不足";
        return false;
    }
    img.width = w;
    img.height = h;
    img.rgba.assign(static_cast<size_t>(pixelCount * 4ULL), 0);

    const bool premul = (meta.ddsKind == DdsKind::DXT2 || meta.ddsKind == DdsKind::DXT4);
    for (int by = 0; by < bh; ++by) {
        for (int bx = 0; bx < bw; ++bx) {
            const uint8_t* blk = src + (static_cast<size_t>(by) * bw + bx) * blockBytes;
            uint8_t pix[16][4]{};
            if (meta.ddsKind == DdsKind::DXT1) {
                decodeDxtColorBlock(blk, true, pix);
            } else if (meta.ddsKind == DdsKind::DXT2 || meta.ddsKind == DdsKind::DXT3) {
                decodeDxtColorBlock(blk + 8, false, pix);
                for (int i = 0; i < 16; ++i) {
                    uint8_t b = blk[i / 2];
                    uint8_t a4 = (i & 1) ? (b >> 4) : (b & 0x0Fu);
                    pix[i][3] = static_cast<uint8_t>((a4 << 4) | a4);
                }
            } else { // DXT4 / DXT5
                decodeDxtColorBlock(blk + 8, false, pix);
                uint8_t a[8]{};
                buildDxt5AlphaPalette(blk[0], blk[1], a);
                uint64_t abits = 0;
                for (int k = 0; k < 6; ++k) abits |= static_cast<uint64_t>(blk[2 + k]) << (8 * k);
                for (int i = 0; i < 16; ++i) {
                    pix[i][3] = a[(abits >> (3 * i)) & 7u];
                }
            }
            for (int py = 0; py < 4; ++py) {
                int y = by * 4 + py;
                if (y >= h) continue;
                for (int px = 0; px < 4; ++px) {
                    int x = bx * 4 + px;
                    if (x >= w) continue;
                    const uint8_t* p = pix[py * 4 + px];
                    uint8_t* d = img.rgba.data() + (static_cast<size_t>(y) * w + x) * 4;
                    if (premul && p[3] > 0 && p[3] < 255) {
                        d[0] = static_cast<uint8_t>(std::min(255, (static_cast<int>(p[0]) * 255 + p[3] / 2) / p[3]));
                        d[1] = static_cast<uint8_t>(std::min(255, (static_cast<int>(p[1]) * 255 + p[3] / 2) / p[3]));
                        d[2] = static_cast<uint8_t>(std::min(255, (static_cast<int>(p[2]) * 255 + p[3] / 2) / p[3]));
                    } else {
                        d[0] = p[0]; d[1] = p[1]; d[2] = p[2];
                    }
                    d[3] = p[3];
                }
            }
        }
    }
    return true;
}

inline void encodeDxtColorBlock(const uint8_t rgb[16][3], uint8_t out[8], const uint8_t* dxt1Alpha = nullptr) {
    bool useTransparentMode = false;
    int minR = 255, minG = 255, minB = 255;
    int maxR = 0, maxG = 0, maxB = 0;
    int opaqueCount = 0;
    for (int i = 0; i < 16; ++i) {
        if (dxt1Alpha && dxt1Alpha[i] < 128) {
            useTransparentMode = true;
            continue;
        }
        ++opaqueCount;
        minR = (std::min)(minR, int{rgb[i][0]}); maxR = (std::max)(maxR, int{rgb[i][0]});
        minG = (std::min)(minG, int{rgb[i][1]}); maxG = (std::max)(maxG, int{rgb[i][1]});
        minB = (std::min)(minB, int{rgb[i][2]}); maxB = (std::max)(maxB, int{rgb[i][2]});
    }
    if (useTransparentMode && opaqueCount == 0) {
        writeLE16(out, 0);
        writeLE16(out + 2, 0);
        writeLE32(out + 4, 0xFFFFFFFFu); // all index 3 = transparent
        return;
    }

    int insR = (maxR - minR) >> 4;
    int insG = (maxG - minG) >> 4;
    int insB = (maxB - minB) >> 4;
    uint8_t hiR = static_cast<uint8_t>(std::clamp(maxR - insR, 0, 255));
    uint8_t hiG = static_cast<uint8_t>(std::clamp(maxG - insG, 0, 255));
    uint8_t hiB = static_cast<uint8_t>(std::clamp(maxB - insB, 0, 255));
    uint8_t loR = static_cast<uint8_t>(std::clamp(minR + insR, 0, 255));
    uint8_t loG = static_cast<uint8_t>(std::clamp(minG + insG, 0, 255));
    uint8_t loB = static_cast<uint8_t>(std::clamp(minB + insB, 0, 255));

    uint16_t c0 = rgb888ToRgb565(hiR, hiG, hiB);
    uint16_t c1 = rgb888ToRgb565(loR, loG, loB);
    if (useTransparentMode) {
        if (c0 > c1) std::swap(c0, c1); // c0 <= c1 selects 3-color + 1-bit alpha mode
    } else {
        if (c0 < c1) std::swap(c0, c1);
    }

    uint8_t pal[4][3]{};
    rgb565ToRgb888(c0, pal[0][0], pal[0][1], pal[0][2]);
    rgb565ToRgb888(c1, pal[1][0], pal[1][1], pal[1][2]);
    int palCount = 4;
    if (useTransparentMode) {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = static_cast<uint8_t>((pal[0][k] + pal[1][k]) / 2);
        }
        palCount = (c0 == c1) ? 1 : 3;
    } else {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = static_cast<uint8_t>((2 * pal[0][k] + pal[1][k] + 1) / 3);
            pal[3][k] = static_cast<uint8_t>((pal[0][k] + 2 * pal[1][k] + 1) / 3);
        }
        palCount = (c0 == c1) ? 1 : 4;
    }

    uint32_t indices = 0;
    for (int i = 0; i < 16; ++i) {
        int bestIdx = 0;
        if (useTransparentMode && dxt1Alpha[i] < 128) {
            bestIdx = 3;
        } else {
            int bestErr = 0x7FFFFFFF;
            for (int p = 0; p < palCount; ++p) {
                int dr = static_cast<int>(rgb[i][0]) - pal[p][0];
                int dg = static_cast<int>(rgb[i][1]) - pal[p][1];
                int db = static_cast<int>(rgb[i][2]) - pal[p][2];
                int e = dr * dr + dg * dg + db * db;
                if (e < bestErr) {
                    bestErr = e;
                    bestIdx = p;
                    if (e == 0) break;
                }
            }
        }
        indices |= (static_cast<uint32_t>(bestIdx) << (2 * i));
    }
    writeLE16(out, c0);
    writeLE16(out + 2, c1);
    writeLE32(out + 4, indices);
}

inline void encodeDxt5AlphaBlock(const uint8_t alpha[16], uint8_t out[8]) {
    uint8_t minA = 255, maxA = 0;
    uint8_t minMid = 255, maxMid = 0;
    bool hasExtreme = false;
    bool hasMid = false;
    for (int i = 0; i < 16; ++i) {
        minA = std::min(minA, alpha[i]);
        maxA = std::max(maxA, alpha[i]);
        if (alpha[i] == 0 || alpha[i] == 255) {
            hasExtreme = true;
        } else {
            hasMid = true;
            minMid = std::min(minMid, alpha[i]);
            maxMid = std::max(maxMid, alpha[i]);
        }
    }

    auto evalMode = [&](uint8_t a0, uint8_t a1, uint64_t& outBits) -> int {
        uint8_t pal[8]{};
        buildDxt5AlphaPalette(a0, a1, pal);
        int totalErr = 0;
        outBits = 0;
        for (int i = 0; i < 16; ++i) {
            int bestIdx = 0, bestErr = 100000;
            for (int p = 0; p < 8; ++p) {
                int d = static_cast<int>(alpha[i]) - pal[p];
                int e = d * d;
                if (e < bestErr) {
                    bestErr = e;
                    bestIdx = p;
                    if (e == 0) break;
                }
            }
            totalErr += bestErr;
            outBits |= (static_cast<uint64_t>(bestIdx) << (3 * i));
        }
        return totalErr;
    };

    uint64_t bestBits = 0;
    uint8_t bestA0 = maxA, bestA1 = minA;
    if (bestA0 == bestA1) {
        out[0] = bestA0;
        out[1] = bestA1;
        std::memset(out + 2, 0, 6);
        return;
    }
    int bestErr = evalMode(bestA0, bestA1, bestBits);
    if (hasExtreme && hasMid && minMid <= maxMid) {
        uint64_t altBits = 0;
        int altErr = evalMode(minMid, maxMid, altBits);
        if (altErr < bestErr) {
            bestA0 = minMid;
            bestA1 = maxMid;
            bestBits = altBits;
        }
    }
    out[0] = bestA0;
    out[1] = bestA1;
    for (int k = 0; k < 6; ++k) out[2 + k] = static_cast<uint8_t>((bestBits >> (8 * k)) & 0xFFu);
}

inline bool encodeDdsBytes(const ImageRGBA& img, const ImageMeta& targetMeta, std::string& outBytes, std::string& err) {
    if (img.empty()) {
        err = "源图像为空";
        return false;
    }
    DdsKind kind = targetMeta.ddsKind == DdsKind::Unknown ? DdsKind::DXT5 : targetMeta.ddsKind;
    const int w = img.width;
    const int h = img.height;

    uint8_t hdr[128]{};
    std::memcpy(hdr, "DDS ", 4);
    writeLE32(hdr + 4, 124); // dwSize
    uint32_t flags = 0x1u | 0x2u | 0x4u | 0x1000u; // CAPS | HEIGHT | WIDTH | PIXELFORMAT
    const bool compressed = (kind != DdsKind::A8R8G8B8 && kind != DdsKind::A8B8G8R8);
    flags |= compressed ? 0x80000u : 0x8u; // LINEARSIZE or PITCH
    writeLE32(hdr + 8, flags);
    writeLE32(hdr + 12, static_cast<uint32_t>(h));
    writeLE32(hdr + 16, static_cast<uint32_t>(w));

    const int bw = (w + 3) / 4;
    const int bh = (h + 3) / 4;
    const size_t blockBytes = (kind == DdsKind::DXT1) ? 8u : 16u;
    const uint32_t pitchOrLinear = compressed
        ? static_cast<uint32_t>(static_cast<size_t>(bw) * bh * blockBytes)
        : static_cast<uint32_t>(w * 4);
    writeLE32(hdr + 20, pitchOrLinear);
    writeLE32(hdr + 76, 32); // ddspf.dwSize

    if (compressed) {
        writeLE32(hdr + 80, 0x4u); // DDPF_FOURCC
        const char* fcc = "DXT5";
        if (kind == DdsKind::DXT1) fcc = "DXT1";
        else if (kind == DdsKind::DXT2) fcc = "DXT2";
        else if (kind == DdsKind::DXT3) fcc = "DXT3";
        else if (kind == DdsKind::DXT4) fcc = "DXT4";
        std::memcpy(hdr + 84, fcc, 4);
        writeLE32(hdr + 88, targetMeta.ddsRgbBitCount);
    } else {
        writeLE32(hdr + 80, 0x41u); // DDPF_RGB | DDPF_ALPHAPIXELS
        writeLE32(hdr + 88, 32);
        if (kind == DdsKind::A8R8G8B8) {
            writeLE32(hdr + 92, 0x00FF0000u);
            writeLE32(hdr + 96, 0x0000FF00u);
            writeLE32(hdr + 100, 0x000000FFu);
            writeLE32(hdr + 104, 0xFF000000u);
        } else {
            writeLE32(hdr + 92, 0x000000FFu);
            writeLE32(hdr + 96, 0x0000FF00u);
            writeLE32(hdr + 100, 0x00FF0000u);
            writeLE32(hdr + 104, 0xFF000000u);
        }
    }
    writeLE32(hdr + 108, 0x1000u); // DDSCAPS_TEXTURE

    const size_t payloadBytes = compressed
        ? static_cast<size_t>(bw) * bh * blockBytes
        : static_cast<size_t>(w) * h * 4;
    outBytes.resize(128 + payloadBytes);
    std::memcpy(outBytes.data(), hdr, 128);
    auto* payload = reinterpret_cast<uint8_t*>(outBytes.data() + 128);

    if (!compressed) {
        if (kind == DdsKind::A8B8G8R8) {
            std::memcpy(payload, img.rgba.data(), payloadBytes);
        } else {
            const size_t pixelCount = static_cast<size_t>(w) * static_cast<size_t>(h);
            for (size_t i = 0; i < pixelCount; ++i) {
                const uint8_t* s = img.rgba.data() + i * 4;
                uint8_t* d = payload + i * 4;
                d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = s[3];
            }
        }
        return true;
    }

    const bool premul = (kind == DdsKind::DXT2 || kind == DdsKind::DXT4);
    for (int by = 0; by < bh; ++by) {
        for (int bx = 0; bx < bw; ++bx) {
            uint8_t rgb[16][3]{};
            uint8_t alpha[16]{};
            for (int py = 0; py < 4; ++py) {
                int y = (std::min)(h - 1, by * 4 + py);
                for (int px = 0; px < 4; ++px) {
                    int x = (std::min)(w - 1, bx * 4 + px);
                    const uint8_t* p = img.rgba.data() + (static_cast<size_t>(y) * w + x) * 4;
                    int idx = py * 4 + px;
                    alpha[idx] = p[3];
                    if (premul) {
                        rgb[idx][0] = static_cast<uint8_t>((static_cast<int>(p[0]) * p[3] + 127) / 255);
                        rgb[idx][1] = static_cast<uint8_t>((static_cast<int>(p[1]) * p[3] + 127) / 255);
                        rgb[idx][2] = static_cast<uint8_t>((static_cast<int>(p[2]) * p[3] + 127) / 255);
                    } else {
                        rgb[idx][0] = p[0];
                        rgb[idx][1] = p[1];
                        rgb[idx][2] = p[2];
                    }
                }
            }
            uint8_t* dst = payload + (static_cast<size_t>(by) * bw + bx) * blockBytes;
            if (kind == DdsKind::DXT1) {
                encodeDxtColorBlock(rgb, dst, alpha);
            } else if (kind == DdsKind::DXT2 || kind == DdsKind::DXT3) {
                for (int i = 0; i < 8; ++i) {
                    uint8_t a0 = static_cast<uint8_t>((alpha[2 * i] * 15 + 127) / 255);
                    uint8_t a1 = static_cast<uint8_t>((alpha[2 * i + 1] * 15 + 127) / 255);
                    dst[i] = static_cast<uint8_t>((a0 & 0x0Fu) | ((a1 & 0x0Fu) << 4));
                }
                encodeDxtColorBlock(rgb, dst + 8);
            } else { // DXT4 / DXT5
                encodeDxt5AlphaBlock(alpha, dst);
                encodeDxtColorBlock(rgb, dst + 8);
            }
        }
    }
    return true;
}

// --- BMP codec ---

inline bool encodeBmpBytes(const ImageRGBA& img, int bpp, std::string& outBytes, std::string& err) {
    if (img.empty()) {
        err = "源图像为空";
        return false;
    }
    if (bpp != 24 && bpp != 32) bpp = 32;
    const int w = img.width;
    const int h = img.height;
    const uint64_t bytesPerPx = static_cast<uint64_t>(bpp / 8);
    const uint64_t stride = ((static_cast<uint64_t>(w) * bytesPerPx) + 3ULL) & ~3ULL;
    const uint64_t imgBytes64 = stride * static_cast<uint64_t>(h);
    const uint64_t fileBytes64 = 54ULL + imgBytes64;
    if (fileBytes64 > static_cast<uint64_t>((std::numeric_limits<uint32_t>::max)()) ||
        fileBytes64 > static_cast<uint64_t>((std::numeric_limits<size_t>::max)())) {
        err = "BMP 图像尺寸过大";
        return false;
    }
    const uint32_t imgBytes = static_cast<uint32_t>(imgBytes64);
    const uint32_t fileBytes = static_cast<uint32_t>(fileBytes64);

    outBytes.assign(fileBytes, '\0');
    auto* p = reinterpret_cast<uint8_t*>(outBytes.data());
    p[0] = 'B'; p[1] = 'M';
    writeLE32(p + 2, fileBytes);
    writeLE32(p + 10, 54);
    writeLE32(p + 14, 40);
    writeLE32(p + 18, static_cast<uint32_t>(w));
    writeLE32(p + 22, static_cast<uint32_t>(h)); // bottom-up matching game BMPs
    writeLE16(p + 26, 1);
    writeLE16(p + 28, static_cast<uint16_t>(bpp));
    writeLE32(p + 30, 0); // BI_RGB
    writeLE32(p + 34, imgBytes);

    for (int y = 0; y < h; ++y) {
        uint8_t* dstRow = p + 54 + static_cast<size_t>(h - 1 - y) * static_cast<size_t>(stride);
        const uint8_t* srcRow = img.rgba.data() + static_cast<size_t>(y) * static_cast<size_t>(w) * 4;
        for (int x = 0; x < w; ++x) {
            const size_t dx = static_cast<size_t>(x) * static_cast<size_t>(bytesPerPx);
            const size_t sx = static_cast<size_t>(x) * 4;
            dstRow[dx + 0] = srcRow[sx + 2]; // B
            dstRow[dx + 1] = srcRow[sx + 1]; // G
            dstRow[dx + 2] = srcRow[sx + 0]; // R
            if (bytesPerPx == 4) dstRow[dx + 3] = srcRow[sx + 3]; // A
        }
    }
    return true;
}

// --- WIC PNG/JPG codec ---

inline IWICImagingFactory*& wicFactorySlot() {
    static IWICImagingFactory* factory = nullptr;
    return factory;
}

inline bool& wicCoInitOwned() {
    static bool owned = false;
    return owned;
}

inline IWICImagingFactory* getWicFactory() {
    IWICImagingFactory*& factory = wicFactorySlot();
    if (!factory) {
        HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&factory));
        if (hr == CO_E_NOTINITIALIZED) {
            HRESULT chr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (SUCCEEDED(chr)) {
                wicCoInitOwned() = true;
                CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&factory));
            }
        }
    }
    return factory;
}

inline void shutdownWicFactory() {
    IWICImagingFactory*& factory = wicFactorySlot();
    if (factory) {
        factory->Release();
        factory = nullptr;
    }
    if (wicCoInitOwned()) {
        CoUninitialize();
        wicCoInitOwned() = false;
    }
}

inline bool encodeWicBytes(const ImageRGBA& img, REFGUID containerFormat, std::string& outBytes, std::string& err) {
    outBytes.clear();
    if (img.empty()) {
        err = "源图像为空";
        return false;
    }
    IWICImagingFactory* fac = getWicFactory();
    if (!fac) {
        err = "无法初始化 Windows WIC 图像组件";
        return false;
    }
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || !stream) {
        err = "创建内存流失败";
        return false;
    }
    IWICBitmapEncoder* enc = nullptr;
    HRESULT hr = fac->CreateEncoder(containerFormat, nullptr, &enc);
    if (SUCCEEDED(hr) && enc) hr = enc->Initialize(stream, WICBitmapEncoderNoCache);
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    if (SUCCEEDED(hr) && enc) hr = enc->CreateNewFrame(&frame, &props);
    if (SUCCEEDED(hr) && containerFormat == GUID_ContainerFormatJpeg && props) {
        PROPBAG2 opt{};
        opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
        VARIANT var{};
        VariantInit(&var);
        var.vt = VT_R4;
        var.fltVal = 0.95f;
        props->Write(1, &opt, &var);
    }
    if (SUCCEEDED(hr) && frame) hr = frame->Initialize(props);
    if (SUCCEEDED(hr) && frame) hr = frame->SetSize(static_cast<UINT>(img.width), static_cast<UINT>(img.height));

    WICPixelFormatGUID pf = (containerFormat == GUID_ContainerFormatJpeg)
        ? GUID_WICPixelFormat24bppBGR
        : GUID_WICPixelFormat32bppBGRA;
    if (SUCCEEDED(hr) && frame) hr = frame->SetPixelFormat(&pf);

    if (SUCCEEDED(hr) && frame) {
        const size_t pixelCount = static_cast<size_t>(img.width) * static_cast<size_t>(img.height);
        if (pf == GUID_WICPixelFormat24bppBGR) {
            std::vector<uint8_t> bgr(pixelCount * 3);
            for (size_t i = 0; i < pixelCount; ++i) {
                bgr[i * 3 + 0] = img.rgba[i * 4 + 2];
                bgr[i * 3 + 1] = img.rgba[i * 4 + 1];
                bgr[i * 3 + 2] = img.rgba[i * 4 + 0];
            }
            hr = frame->WritePixels(static_cast<UINT>(img.height), static_cast<UINT>(img.width) * 3u,
                                    static_cast<UINT>(bgr.size()), bgr.data());
        } else if (pf == GUID_WICPixelFormat32bppBGRA) {
            std::vector<uint8_t> bgra(img.rgba.size());
            for (size_t i = 0; i < pixelCount; ++i) {
                bgra[i * 4 + 0] = img.rgba[i * 4 + 2];
                bgra[i * 4 + 1] = img.rgba[i * 4 + 1];
                bgra[i * 4 + 2] = img.rgba[i * 4 + 0];
                bgra[i * 4 + 3] = img.rgba[i * 4 + 3];
            }
            hr = frame->WritePixels(static_cast<UINT>(img.height), static_cast<UINT>(img.width) * 4u,
                                    static_cast<UINT>(bgra.size()), bgra.data());
        } else if (pf == GUID_WICPixelFormat32bppRGBA) {
            hr = frame->WritePixels(static_cast<UINT>(img.height), static_cast<UINT>(img.width) * 4u,
                                    static_cast<UINT>(img.rgba.size()),
                                    const_cast<BYTE*>(img.rgba.data()));
        } else {
            hr = WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
        }
    }
    if (SUCCEEDED(hr) && frame) hr = frame->Commit();
    if (SUCCEEDED(hr) && enc) hr = enc->Commit();

    if (props) props->Release();
    if (frame) frame->Release();
    if (enc) enc->Release();

    if (FAILED(hr)) {
        stream->Release();
        err = "WIC 图像编码失败";
        return false;
    }

    HGLOBAL hMem = nullptr;
    STATSTG st{};
    if (FAILED(GetHGlobalFromStream(stream, &hMem)) || !hMem || FAILED(stream->Stat(&st, STATFLAG_NONAME))) {
        stream->Release();
        err = "WIC 读取输出缓冲失败";
        return false;
    }
    const size_t maxSz = static_cast<size_t>(GlobalSize(hMem));
    const size_t sz = static_cast<size_t>(std::min<uint64_t>(st.cbSize.QuadPart, maxSz));
    void* ptr = GlobalLock(hMem);
    if (ptr) {
        if (sz > 0) outBytes.assign(static_cast<const char*>(ptr), sz);
        GlobalUnlock(hMem);
    }
    stream->Release();
    if (outBytes.empty()) {
        err = "WIC 输出为空";
        return false;
    }
    return true;
}

inline bool decodeWicFromBytes(const uint8_t* data, size_t size, ImageRGBA& img, ImageMeta& meta, std::string& err) {
    img = ImageRGBA{};
    if (!data || size == 0) {
        err = "图像数据为空";
        return false;
    }
    IWICImagingFactory* fac = getWicFactory();
    if (!fac) {
        err = "WIC init failed";
        return false;
    }
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!hMem) {
        err = "GlobalAlloc failed";
        return false;
    }
    void* ptr = GlobalLock(hMem);
    if (!ptr) {
        GlobalFree(hMem);
        err = "GlobalLock failed";
        return false;
    }
    std::memcpy(ptr, data, size);
    GlobalUnlock(hMem);

    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(hMem, TRUE, &stream)) || !stream) {
        GlobalFree(hMem);
        err = "CreateStreamOnHGlobal failed";
        return false;
    }
    IWICBitmapDecoder* dec = nullptr;
    HRESULT hr = fac->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &dec);
    if (FAILED(hr) || !dec) {
        stream->Release();
        err = "WIC decode stream failed";
        return false;
    }
    IWICBitmapFrameDecode* frame = nullptr;
    hr = dec->GetFrame(0, &frame);
    if (FAILED(hr) || !frame) {
        dec->Release();
        stream->Release();
        err = "WIC GetFrame failed";
        return false;
    }
    UINT w = 0, h = 0;
    hr = frame->GetSize(&w, &h);
    if (FAILED(hr) || w == 0 || h == 0 ||
        w > static_cast<UINT>(kMaxImageDim) || h > static_cast<UINT>(kMaxImageDim) ||
        !isValidImageDims(static_cast<int>(w), static_cast<int>(h))) {
        frame->Release();
        dec->Release();
        stream->Release();
        err = "WIC 图像尺寸无效或过大";
        return false;
    }
    IWICFormatConverter* conv = nullptr;
    hr = fac->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr) && conv) {
        hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                              WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    }
    if (FAILED(hr) || !conv) {
        if (conv) conv->Release();
        frame->Release();
        dec->Release();
        stream->Release();
        err = "WIC format convert failed";
        return false;
    }
    const uint64_t bufBytes = static_cast<uint64_t>(w) * static_cast<uint64_t>(h) * 4ULL;
    img.width = static_cast<int>(w);
    img.height = static_cast<int>(h);
    img.rgba.resize(static_cast<size_t>(bufBytes));
    hr = conv->CopyPixels(nullptr, w * 4u, static_cast<UINT>(bufBytes), img.rgba.data());
    conv->Release();
    frame->Release();
    dec->Release();
    stream->Release();
    if (FAILED(hr)) {
        img = ImageRGBA{};
        err = "WIC CopyPixels failed";
        return false;
    }
    meta.width = img.width;
    meta.height = img.height;
    return true;
}

// --- Unified image inspection, loading & encoding ---

inline std::string formatLabelFromExt(std::string_view ext) {
    if (ext == ".jpg" || ext == ".jpeg") return "JPG";
    if (ext == ".png") return "PNG";
    if (ext == ".bmp") return "BMP";
    return std::string(ext);
}

inline bool encodeImageByExt(const ImageRGBA& img,
                             const ImageMeta& meta,
                             std::string_view ext,
                             std::string& outBytes,
                             std::string& err) {
    if (ext == ".png") return encodeWicBytes(img, GUID_ContainerFormatPng, outBytes, err);
    if (ext == ".jpg" || ext == ".jpeg") return encodeWicBytes(img, GUID_ContainerFormatJpeg, outBytes, err);
    if (ext == ".bmp") return encodeBmpBytes(img, meta.bmpBpp, outBytes, err);
    if (ext == ".dds") return encodeDdsBytes(img, meta, outBytes, err);
    err = "Unsupported target format: " + std::string(ext);
    return false;
}

inline bool inspectImageMeta(const fs::path& path, ImageMeta& meta, std::string& err) {
    meta = ImageMeta{};
    std::string ext = toLowerAscii(toUtf8(path.extension().wstring()));
    if (ext == ".dds" || ext == ".bmp" || ext == ".png") {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            err = "无法打开文件: " + toUtf8(path.wstring());
            return false;
        }
        uint8_t hdr[128]{};
        in.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
        const size_t n = static_cast<size_t>(in.gcount());
        if (ext == ".dds") {
            if (!inspectDdsHeader(hdr, n, meta)) {
                err = "DDS 头部无效";
                return false;
            }
            return true;
        }
        if (ext == ".bmp" && n >= 54 && hdr[0] == 'B' && hdr[1] == 'M' && readLE32(hdr + 14) >= 40) {
            int32_t w = static_cast<int32_t>(readLE32(hdr + 18));
            int32_t rawH = static_cast<int32_t>(readLE32(hdr + 22));
            if (w > 0 && rawH != 0 && rawH != INT32_MIN) {
                int h = (rawH < 0) ? -rawH : rawH;
                if (isValidImageDims(w, h)) {
                    meta.width = w;
                    meta.height = h;
                    meta.bmpBpp = static_cast<int>(readLE16(hdr + 28));
                    meta.format = "BMP " + std::to_string(meta.bmpBpp) + "-bit";
                    return true;
                }
            }
        }
        if (ext == ".png" && n >= 24 &&
            std::memcmp(hdr, "\x89PNG\r\n\x1a\n", 8) == 0 &&
            std::memcmp(hdr + 12, "IHDR", 4) == 0) {
            uint32_t w = (static_cast<uint32_t>(hdr[16]) << 24) | (static_cast<uint32_t>(hdr[17]) << 16) |
                         (static_cast<uint32_t>(hdr[18]) << 8) | hdr[19];
            uint32_t h = (static_cast<uint32_t>(hdr[20]) << 24) | (static_cast<uint32_t>(hdr[21]) << 16) |
                         (static_cast<uint32_t>(hdr[22]) << 8) | hdr[23];
            if (w > 0 && h > 0 && w <= static_cast<uint32_t>(kMaxImageDim) && h <= static_cast<uint32_t>(kMaxImageDim) &&
                isValidImageDims(static_cast<int>(w), static_cast<int>(h))) {
                meta.width = static_cast<int>(w);
                meta.height = static_cast<int>(h);
                meta.format = "PNG";
                return true;
            }
        }
    }
    // Fallback to WIC metadata (JPG / unusual PNG / BMP)
    std::string bytes;
    if (!readAllBytes(path, bytes, err)) return false;
    ImageRGBA tmp;
    if (!decodeWicFromBytes(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), tmp, meta, err)) return false;
    meta.format = formatLabelFromExt(ext);
    return true;
}

inline bool loadAnyImageFromBytes(const uint8_t* data, size_t size, std::string_view extHint,
                                  ImageRGBA& img, ImageMeta& meta, std::string& err) {
    img = ImageRGBA{};
    meta = ImageMeta{};
    if (!data || size == 0) {
        err = "图像数据为空";
        return false;
    }
    std::string ext = toLowerAscii(extHint);
    if (ext == ".dds" || (size >= 4 && std::memcmp(data, "DDS ", 4) == 0)) {
        return decodeDdsBytes(data, size, img, meta, err);
    }
    if (ext == ".bmp" || (size >= 54 && data[0] == 'B' && data[1] == 'M')) {
        if (size >= 54 && data[0] == 'B' && data[1] == 'M' && readLE32(data + 14) >= 40 && readLE32(data + 30) == 0) {
            int32_t w = static_cast<int32_t>(readLE32(data + 18));
            int32_t rawH = static_cast<int32_t>(readLE32(data + 22));
            int bpp = static_cast<int>(readLE16(data + 28));
            uint32_t off = readLE32(data + 10);
            if ((bpp == 24 || bpp == 32) && w > 0 && rawH != 0 && rawH != INT32_MIN) {
                bool topDown = rawH < 0;
                int h = topDown ? -rawH : rawH;
                if (isValidImageDims(w, h)) {
                    const uint64_t bpx = static_cast<uint64_t>(bpp / 8);
                    const uint64_t stride = ((static_cast<uint64_t>(w) * bpx) + 3ULL) & ~3ULL;
                    const uint64_t needBytes = static_cast<uint64_t>(off) + stride * static_cast<uint64_t>(h);
                    if (needBytes <= static_cast<uint64_t>(size)) {
                        img.width = w;
                        img.height = h;
                        img.rgba.resize(static_cast<size_t>(static_cast<uint64_t>(w) * static_cast<uint64_t>(h) * 4ULL));
                        for (int y = 0; y < h; ++y) {
                            int srcY = topDown ? y : (h - 1 - y);
                            const uint8_t* row = data + off + static_cast<size_t>(srcY) * static_cast<size_t>(stride);
                            uint8_t* dst = img.rgba.data() + static_cast<size_t>(y) * static_cast<size_t>(w) * 4;
                            for (int x = 0; x < w; ++x) {
                                const size_t sx = static_cast<size_t>(x) * static_cast<size_t>(bpx);
                                const size_t dx = static_cast<size_t>(x) * 4;
                                dst[dx + 0] = row[sx + 2];
                                dst[dx + 1] = row[sx + 1];
                                dst[dx + 2] = row[sx + 0];
                                dst[dx + 3] = (bpx == 4) ? row[sx + 3] : 255;
                            }
                        }
                        meta.width = w;
                        meta.height = h;
                        meta.bmpBpp = bpp;
                        meta.format = "BMP " + std::to_string(bpp) + "-bit";
                        return true;
                    }
                }
            }
        }
    }
    if (!decodeWicFromBytes(data, size, img, meta, err)) return false;
    meta.format = formatLabelFromExt(ext);
    return true;
}

inline bool loadAnyImage(const fs::path& path, ImageRGBA& img, ImageMeta& meta, std::string& err) {
    std::string bytes;
    if (!readAllBytes(path, bytes, err)) return false;
    std::string ext = toLowerAscii(toUtf8(path.extension().wstring()));
    return loadAnyImageFromBytes(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), ext, img, meta, err);
}

// --- Viewport DIB renderer ---

// Render zoomed/panned view of ImageRGBA directly onto a viewport-sized DIB (crisp nearest >= 100%, bilinear < 100%).
inline HBITMAP renderViewportBitmap(const ImageRGBA& img,
                                    int viewW, int viewH,
                                    double zoom, double panX, double panY,
                                    bool lightChecker,
                                    double& outEffectiveZoom) {
    outEffectiveZoom = 1.0;
    if (img.empty() || viewW <= 0 || viewH <= 0) return nullptr;

    double fitScale = (std::min)(static_cast<double>(viewW - 12) / img.width,
                                 static_cast<double>(viewH - 12) / img.height);
    if (!std::isfinite(fitScale) || fitScale <= 0.0) fitScale = 1.0;
    if (fitScale > 4.0) fitScale = 4.0;
    double scale = (!std::isfinite(zoom) || zoom <= 0.0) ? fitScale : std::clamp(zoom, 0.01, 64.0);
    outEffectiveZoom = scale;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = viewW;
    bmi.bmiHeader.biHeight = -viewH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hbmp = CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hbmp || !bits) {
        if (hbmp) DeleteObject(hbmp);
        return nullptr;
    }

    auto* dst = static_cast<uint8_t*>(bits);
    const uint8_t b0 = lightChecker ? 242u : 38u;
    const uint8_t g0 = lightChecker ? 238u : 34u;
    const uint8_t r0 = lightChecker ? 236u : 32u;
    const uint32_t bgPixel = static_cast<uint32_t>(b0) |
                             (static_cast<uint32_t>(g0) << 8) |
                             (static_cast<uint32_t>(r0) << 16) |
                             0xFF000000u;
    std::fill_n(reinterpret_cast<uint32_t*>(dst),
                static_cast<size_t>(viewW) * static_cast<size_t>(viewH),
                bgPixel);

    const double drawW = img.width * scale;
    const double drawH = img.height * scale;
    const double orgX = (viewW - drawW) * 0.5 + panX;
    const double orgY = (viewH - drawH) * 0.5 + panY;

    const int xStart = (std::max)(0, static_cast<int>(std::floor(orgX)));
    const int xEnd = (std::min)(viewW, static_cast<int>(std::ceil(orgX + drawW)));
    const int yStart = (std::max)(0, static_cast<int>(std::floor(orgY)));
    const int yEnd = (std::min)(viewH, static_cast<int>(std::ceil(orgY + drawH)));

    const double invScale = 1.0 / scale;
    const double ckA = lightChecker ? 224.0 : 62.0;
    const double ckB = lightChecker ? 196.0 : 44.0;
    const uint8_t ckAByte = static_cast<uint8_t>(ckA);
    const uint8_t ckBByte = static_cast<uint8_t>(ckB);
    constexpr double kInv255 = 1.0 / 255.0;
    const uint8_t* srcData = img.rgba.data();
    const int imgW = img.width;
    const int imgH = img.height;

    int xLo = xStart;
    while (xLo < xEnd && ((xLo - orgX + 0.5) * invScale - 0.5) < -0.5) ++xLo;
    int xHi = xEnd;
    while (xHi > xLo && (((xHi - 1) - orgX + 0.5) * invScale - 0.5) > imgW - 0.5) --xHi;

    int yLo = yStart;
    while (yLo < yEnd && ((yLo - orgY + 0.5) * invScale - 0.5) < -0.5) ++yLo;
    int yHi = yEnd;
    while (yHi > yLo && (((yHi - 1) - orgY + 0.5) * invScale - 0.5) > imgH - 0.5) --yHi;

    if (xLo >= xHi || yLo >= yHi) return hbmp;

    const size_t xCount = static_cast<size_t>(xHi - xLo);
    if (scale >= 1.0) {
        std::vector<size_t> srcXOff(xCount);
        for (int x = xLo; x < xHi; ++x) {
            int nx = std::clamp(static_cast<int>(std::floor((x - orgX) * invScale)), 0, imgW - 1);
            srcXOff[static_cast<size_t>(x - xLo)] = static_cast<size_t>(nx) * 4u;
        }
        for (int y = yLo; y < yHi; ++y) {
            int ny = std::clamp(static_cast<int>(std::floor((y - orgY) * invScale)), 0, imgH - 1);
            const uint8_t* srcRow = srcData + static_cast<size_t>(ny) * imgW * 4;
            uint8_t* dstRow = dst + static_cast<size_t>(y) * viewW * 4;
            const int yCk = (y >> 3) & 1;

            for (int x = xLo; x < xHi; ++x) {
                const uint8_t* p = srcRow + srcXOff[static_cast<size_t>(x - xLo)];
                uint8_t* o = dstRow + static_cast<size_t>(x) * 4;
                const uint8_t alpha = p[3];
                if (alpha == 255) {
                    o[0] = p[2];
                    o[1] = p[1];
                    o[2] = p[0];
                    o[3] = 255;
                } else if (alpha == 0) {
                    const uint8_t bg = (((x >> 3) & 1) == yCk) ? ckAByte : ckBByte;
                    o[0] = bg;
                    o[1] = bg;
                    o[2] = bg;
                    o[3] = 255;
                } else {
                    const double bg = (((x >> 3) & 1) == yCk) ? ckA : ckB;
                    const double a = alpha * kInv255;
                    const double invA = 1.0 - a;
                    o[0] = static_cast<uint8_t>(std::clamp(p[2] * a + bg * invA, 0.0, 255.0));
                    o[1] = static_cast<uint8_t>(std::clamp(p[1] * a + bg * invA, 0.0, 255.0));
                    o[2] = static_cast<uint8_t>(std::clamp(p[0] * a + bg * invA, 0.0, 255.0));
                    o[3] = 255;
                }
            }
        }
    } else {
        struct XSample {
            size_t off0;
            size_t off1;
            double wx;
            double invWx;
        };
        std::vector<XSample> xSamples(xCount);
        for (int x = xLo; x < xHi; ++x) {
            double fx = (x - orgX + 0.5) * invScale - 0.5;
            int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, imgW - 1);
            int x1 = (std::min)(imgW - 1, x0 + 1);
            double wx = std::clamp(fx - x0, 0.0, 1.0);
            xSamples[static_cast<size_t>(x - xLo)] = {
                static_cast<size_t>(x0) * 4u,
                static_cast<size_t>(x1) * 4u,
                wx,
                1.0 - wx
            };
        }
        for (int y = yLo; y < yHi; ++y) {
            double fy = (y - orgY + 0.5) * invScale - 0.5;
            int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, imgH - 1);
            int y1 = (std::min)(imgH - 1, y0 + 1);
            double wy = std::clamp(fy - y0, 0.0, 1.0);
            double invWy = 1.0 - wy;
            const uint8_t* row0 = srcData + static_cast<size_t>(y0) * imgW * 4;
            const uint8_t* row1 = srcData + static_cast<size_t>(y1) * imgW * 4;
            uint8_t* dstRow = dst + static_cast<size_t>(y) * viewW * 4;
            const int yCk = (y >> 3) & 1;

            for (int x = xLo; x < xHi; ++x) {
                const XSample& xs = xSamples[static_cast<size_t>(x - xLo)];
                const uint8_t* p00 = row0 + xs.off0;
                const uint8_t* p10 = row0 + xs.off1;
                const uint8_t* p01 = row1 + xs.off0;
                const uint8_t* p11 = row1 + xs.off1;
                double rgba[4];
                for (int c = 0; c < 4; ++c) {
                    double top = p00[c] * xs.invWx + p10[c] * xs.wx;
                    double bot = p01[c] * xs.invWx + p11[c] * xs.wx;
                    rgba[c] = top * invWy + bot * wy;
                }
                double bg = (((x >> 3) & 1) == yCk) ? ckA : ckB;
                double a = rgba[3] * kInv255;
                double invA = 1.0 - a;
                uint8_t* o = dstRow + static_cast<size_t>(x) * 4;
                o[0] = static_cast<uint8_t>(std::clamp(rgba[2] * a + bg * invA, 0.0, 255.0));
                o[1] = static_cast<uint8_t>(std::clamp(rgba[1] * a + bg * invA, 0.0, 255.0));
                o[2] = static_cast<uint8_t>(std::clamp(rgba[0] * a + bg * invA, 0.0, 255.0));
                o[3] = 255;
            }
        }
    }
    return hbmp;
}

} // namespace loctool
