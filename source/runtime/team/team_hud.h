#pragma once
// Included inside hook.cpp after runtime_tag.h and the TEAM state/name tables.
// All addresses below are RVAs. The host owns the fighter bodies and gauge atlases.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

struct TeamHudRenderContext {
    IDirect3DDevice9* device;
    int lang;
    uint32_t deviceEpoch;
};

// 06D300 reads these fields through a pointer to the sprite pointer, synchronously.
struct TeamSpriteHandle {
    DWORD unused[2]{};
    IDirect3DTexture9* tex = nullptr;
    DWORD padding[7]{};
    DWORD w = 0, h = 0;
};
static_assert(sizeof(TeamSpriteHandle) == 0x30 && offsetof(TeamSpriteHandle, tex) == 0x08 &&
              offsetof(TeamSpriteHandle, w) == 0x28 && offsetof(TeamSpriteHandle, h) == 0x2C);

struct TeamHudState {
    // CSS and VS have no advancing round clock. Retry on HUD submissions instead.
    static constexpr uint64_t retryDelay = 30;
    uint64_t drawTick = 0;
    uint32_t takeoverStart[2]{};

    struct NativeAsset {
        void* handle = nullptr;
        uint64_t nextRetryTick = 0;

        void ensure(const char* path, uint64_t tick, bool stockOnly = true) noexcept {
            if (handle || tick < nextRetryTick) return;
            if (stockOnly) {
                i18n::ScopedForceStock stock;
                handle = i18n::nativeTexture(path, 0, 0);
            } else {
                // The local expanded icon atlases supply G666's color and gray tiles.
                handle = i18n::nativeTexture(path, 0, 0);
            }
            nextRetryTick = handle ? 0 : tick + retryDelay;
        }
        void release() noexcept {
            if (handle && gameImage) i18n::freeTexture(handle);
            *this = {};
        }
    } partnerIcons[2]{}, styleBanner{};
    IDirect3DDevice9* nativeDevice = nullptr; // identity only, native wrappers own their refs

    // Scene, dimensions and alignment are fixed per slot. Language selects the
    // font family/charset. A successful key also identifies the CPU copy on Reset.
    enum class Scene : uint8_t { Battle = 0, Css = 1, Vs = 2 };
    struct SceneSpec {
        int plateW, plateH, tip, maxSize;
        int bannerX, bannerY, bannerW, bannerH, bannerZ;
        int plateX, plateZ;
        bool cssStyle;
    };
    static constexpr SceneSpec kScenes[3] = {
        // Battle: top-outer corner ribbon above character eyes, 60% ribbon / 100% text.
        {132, 19, 5, 15,  1,  1, 152, 23, 0x2C5,  6, 0x2C6, false},
        // Css: over csel_Part00's curved border (0x1C8), under Stage Select (0x1F6).
        {178, 26, 6, 17, 14, 45, 200, 30, 0x1CA, 19, 0x1CB, true},
        // Vs: bannerY is offset by vsPartnerY(right) at draw time.
        {208, 24, 7, 16, 52, 14, 234, 28,  0x35, 58,  0x38, false},
    };
    static constexpr const SceneSpec& specFor(Scene s) noexcept {
        return kScenes[static_cast<size_t>(s)];
    }
    struct Key {
        uint32_t cidLo = UINT32_MAX, cidHi = UINT32_MAX;
        int lang = -1;
        static constexpr Key make(uint32_t a, uint32_t b, int l) noexcept {
            return a <= b ? Key{a, b, l} : Key{b, a, l};
        }
        bool operator==(const Key& other) const noexcept {
            return cidLo == other.cidLo && cidHi == other.cidHi && lang == other.lang;
        }
    };
    struct Plate {
        Scene scene;
        bool right;
        int width, height;
        Key key{}, failedKey{};
        uint64_t nextRetryTick = 0;
        std::vector<uint32_t> pixels;
        TeamSpriteHandle sprite{};
        IDirect3DDevice9* device = nullptr; // borrowed
        uint32_t epoch = 0;

        Plate(Scene s, bool rightSide) noexcept
            : scene(s), right(rightSide), width(specFor(s).plateW), height(specFor(s).plateH) {}
        // Only the destination quad is in game coordinates. Leave a clear texel
        // beyond the black outline on every side for bilinear sampling.
        static constexpr int scale = 2, stroke = 2, inset = stroke + 1;
        int texWidth() const noexcept { return width * scale; }
        int texHeight() const noexcept { return height * scale; }
        int inkWidth() const noexcept {
            // At the bottom of csel_style00 the opaque section ends at u=230.
            // Keep the filtered stroke inside that slope on the unanchored end.
            return texWidth() - 2 * inset - specFor(scene).tip;
        }
        int inkHeight() const noexcept { return texHeight() - 2 * inset; }
        void releaseTexture() noexcept {
            if (sprite.tex) sprite.tex->Release();
            sprite = {};
            device = nullptr;
            epoch = 0;
            nextRetryTick = 0;
        }
    } plates[3][2]{
        {{Scene::Battle, false}, {Scene::Battle, true}},
        {{Scene::Css,    false}, {Scene::Css,    true}},
        {{Scene::Vs,     false}, {Scene::Vs,     true}},
    };
};

inline void teamHudOnDeviceLost(TeamHudState& hud) noexcept {
    for (auto& pair : hud.plates)
        for (auto& plate : pair) plate.releaseTexture();
    // 119D30 wrappers use MANAGED storage and survive same-device Reset.
    for (auto& icon : hud.partnerIcons) icon.nextRetryTick = 0;
    hud.styleBanner.nextRetryTick = 0;
}

inline void teamHudReleaseAll(TeamHudState& hud) noexcept {
    teamHudOnDeviceLost(hud);
    for (auto& icon : hud.partnerIcons) icon.release();
    hud.styleBanner.release();
    hud = {};
}

inline IDirect3DDevice9* teamHudDevice() noexcept {
    // 1104D7 reads this slot for native allocations, including before the
    // first Present after Reset has republished the borrowed render device.
    return gameImage ? i18n::readUnaligned<IDirect3DDevice9*>(gameImage + 0x3CDB08) : nullptr;
}

inline void teamHudBindDevice(TeamHudState& hud, IDirect3DDevice9* device) noexcept {
    // 10E590 releases the surface and texture stored in the old wrapper.
    // Only DEFAULT assets use the host rebuild list (10DECC).
    if (hud.nativeDevice && hud.nativeDevice != device) teamHudReleaseAll(hud);
    hud.nativeDevice = device;
}

inline void teamHudEnsureIcons(TeamHudState& hud) noexcept {
    auto* device = teamHudDevice();
    if (!device) return;
    teamHudBindDevice(hud, device);
    hud.partnerIcons[0].ensure(".\\grp\\c_sel_AA\\csel_icon00", hud.drawTick, false);
    hud.partnerIcons[1].ensure(".\\grp\\c_sel_AA\\csel_icon01", hud.drawTick, false);
}

namespace team_hud_detail {

inline bool beginNameDraw(TeamHudState& hud, const TeamHudRenderContext& ctx) noexcept {
    if (!ctx.device || ctx.device != teamHudDevice()) return false;
    teamHudBindDevice(hud, ctx.device);
    ++hud.drawTick;
    return true;
}

inline bool beginDraw(TeamHudState& hud, const TeamHudRenderContext& ctx) noexcept {
    // Present may still refer to the previous device for one frame. Never
    // upload to it or combine it with wrappers created on a different one.
    if (!beginNameDraw(hud, ctx)) return false;
    hud.partnerIcons[0].ensure(".\\grp\\c_sel_AA\\csel_icon00", hud.drawTick, false);
    hud.partnerIcons[1].ensure(".\\grp\\c_sel_AA\\csel_icon01", hud.drawTick, false);
    return true;
}

template<class T> inline T read(const BYTE* base, size_t offset) noexcept {
    return i18n::readUnaligned<T>(base + offset);
}
inline void* atlas(size_t rva) noexcept { return read<void*>(gameImage, rva); }
// CSS owns its live style atlas. Screen 8 has already unloaded it.
inline void* styleTexture(TeamHudState& hud, bool css) noexcept {
    if (css) {
        if (auto* live = atlas(0x3D8C8C)) return live;
    }
    hud.styleBanner.ensure(".\\grp\\c_sel_AA\\csel_style00", hud.drawTick);
    return hud.styleBanner.handle;
}
inline float unit(float v) noexcept { return v > 0.f ? (std::min)(v, 1.f) : 0.f; }
inline float ratio(float n, float d) noexcept { return d > 0.f ? unit(n / d) : 0.f; }
inline int mirrored(bool right, int x, int w) noexcept { return right ? 640 - x - w : x; }
inline DWORD fade(DWORD color, DWORD alpha) noexcept {
    return (color & 0x00FFFFFFu) | ((((color >> 24) * alpha + 127u) / 255u) << 24);
}

inline void rect(int x, int y, int w, int h, DWORD color, int z) noexcept {
    tagSolidRect(x, y, w, h, color, z);
}
inline void frame(int x, int y, int w, int h, DWORD color, int z) noexcept {
    rect(x, y, w, 1, color, z);
    rect(x, y + h - 1, w, 1, color, z);
    rect(x, y + 1, 1, h - 2, color, z);
    rect(x + w - 1, y + 1, 1, h - 2, color, z);
}

using Plate = TeamHudState::Plate;
using NameKey = TeamHudState::Key;
using Scene = TeamHudState::Scene;

struct Ink {
    int x{}, y{}, w{}, h{};
};

// Scan the actual grayscale ink, including GDI font substitution and overhang.
// The DIB high byte is undefined. Keep the canvas and selected objects local.
struct NameDc {
    int width = 0, height = 0;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = nullptr;
    HGDIOBJ saved = nullptr;
    void* bits = nullptr;

    NameDc() = default;
    NameDc(const NameDc&) = delete;
    NameDc& operator=(const NameDc&) = delete;

    void restore(HGDIOBJ old) noexcept {
        if (!dc || !old || old == HGDI_ERROR) return;
        const auto result = SelectObject(dc, old);
        if (!result || result == HGDI_ERROR) {
            // Tear down the selection before releasing either owned object.
            DeleteDC(dc);
            dc = nullptr;
        }
    }
    ~NameDc() {
        restore(saved);
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
    }

    struct Font {
        NameDc& canvas;
        HFONT handle;
        HGDIOBJ old;

        Font(NameDc& target, i18n::AppLang lang, int size) noexcept
            : canvas(target),
              handle(CreateFontW(-size, 0, 0, 0, FW_SEMIBOLD,
                                 FALSE, FALSE, FALSE,
                                 i18n::faces(lang).charset, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY, DEFAULT_PITCH, i18n::preferredFace(lang))),
              old(handle ? SelectObject(canvas.dc, handle) : nullptr) {}
        Font(const Font&) = delete;
        Font& operator=(const Font&) = delete;
        bool ok() const noexcept { return old && old != HGDI_ERROR; }
        ~Font() {
            canvas.restore(old);
            if (handle) DeleteObject(handle);
        }
    };

    bool init(const Plate& plate) noexcept {
        if (!dc) return false;
        width = plate.texWidth();
        height = plate.texHeight();
        BITMAPINFO info{};
        auto& header = info.bmiHeader;
        header.biSize = sizeof(header);
        header.biWidth = width;
        header.biHeight = -height;
        header.biPlanes = 1;
        header.biBitCount = 32;
        header.biCompression = BI_RGB;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap || !bits) return false;
        saved = SelectObject(dc, bitmap);
        return saved && saved != HGDI_ERROR && SetBkMode(dc, TRANSPARENT) &&
               SetTextColor(dc, RGB(255, 255, 255)) != CLR_INVALID;
    }

    bool extent(std::wstring_view text, SIZE& size) const noexcept {
        return dc && GetTextExtentPoint32W(dc, text.data(), static_cast<int>(text.size()), &size) &&
               size.cx > 0 && size.cy > 0;
    }

    // An empty result is a size miss. Never use clipped ink to measure a line.
    bool scan(std::wstring_view text, Ink& ink, const SIZE* knownSize = nullptr) noexcept {
        ink = {};
        SIZE size{};
        if (knownSize) size = *knownSize;
        else if (!extent(text, size)) return false;
        if (size.cx > width - 2 || size.cy > height - 2) return true;
        std::memset(bits, 0, width * height * sizeof(uint32_t));
        if (!TextOutW(dc, (width - size.cx) / 2, (height - size.cy) / 2,
                      text.data(), static_cast<int>(text.size())) || !GdiFlush()) return false;
        const auto* src = static_cast<const uint32_t*>(bits);
        int l = width, r = -1, top = height, bottom = -1;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (!(src[y * width + x] & 255u)) continue;
                l = (std::min)(l, x);
                r = (std::max)(r, x);
                top = (std::min)(top, y);
                bottom = y;
            }
        }
        if (r < l) return false;
        if (!l || !top || r == width - 1 || bottom == height - 1) return true;
        ink = {l, top, r - l + 1, bottom - top + 1};
        return true;
    }

    void paint(const Ink& ink, const Plate& plate, int y, uint32_t* mask) const noexcept {
        const bool alignRight = plate.right;
        const int x = alignRight ? width - Plate::inset - ink.w : Plate::inset;
        const auto* src = static_cast<const uint32_t*>(bits) + ink.y * width + ink.x;
        for (int j = 0; j < ink.h; ++j) {
            auto* dst = mask + (y + j) * width + x;
            for (int i = 0; i < ink.w; ++i) dst[i] = src[j * width + i] & 255u;
        }
    }
};

struct Lines {
    std::wstring_view first, second;
    Ink a{}, b{};
};

inline bool space(wchar_t c) noexcept { return c == L' ' || c == L'　'; }
inline bool alnumAscii(wchar_t c) noexcept {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9');
}

inline bool legalBreak(std::wstring_view text, size_t i, bool wordWrap,
                       std::wstring_view& left, std::wstring_view& right) noexcept {
    constexpr std::wstring_view opening = L"([{（［｛「『〈《【〔〖〘〚“‘«";
    constexpr std::wstring_view closing = L")]}）］｝」』〉》】〕〗〙〛”’»、。，．：；？！・·ー…‥!?.,:;／"
                                          L"ぁぃぅぇぉっゃゅょゎゕゖァィゥェォッャュョヮヵヶヽヾゝゞ々";
    constexpr std::wstring_view dashes = L"-‐–—";
    if (space(text[i - 1])) return false;
    left = text.substr(0, i);
    right = text.substr(i);
    while (!right.empty() && space(right.front())) right.remove_prefix(1);
    if (right.empty() || opening.find(left.back()) != opening.npos ||
        closing.find(right.front()) != closing.npos || dashes.find(right.front()) != dashes.npos)
        return false;
    auto allEllipsis = [](std::wstring_view s) noexcept {
        for (wchar_t c : s) {
            if (c != L'…' && c != L'‥' && c != L'.' && !space(c)) return false;
        }
        return !s.empty();
    };
    if (allEllipsis(left) || allEllipsis(right)) return false;
    if (space(text[i]) || dashes.find(left.back()) != dashes.npos) return true;
    return !wordWrap && !(alnumAscii(left.back()) && alnumAscii(right.front()));
}

inline bool clauseBreakChar(wchar_t c) noexcept {
    constexpr std::wstring_view preferred = L"・·，、：；—–×！？）」』】〉》)]}»";
    return preferred.find(c) != preferred.npos;
}

// All sizes, ink bounds and line spacing are in texture pixels. Prefer a single
// line down to the two-line size, then balance legal breaks at each smaller size.
inline bool layout(NameDc& canvas, const Plate& plate, std::wstring_view text, i18n::AppLang lang,
                   int size, Lines& lines) noexcept {
    const bool wordWrap = lang == i18n::AppLang::Eng || lang == i18n::AppLang::Rus;
    lines = {};
    SIZE fullSize{};
    if (!canvas.extent(text, fullSize)) return false;
    Ink a, b;
    if (!canvas.scan(text, a, &fullSize)) return false;
    if (a.w && a.w <= plate.inkWidth() && a.h <= plate.inkHeight()) {
        lines = {text, {}, a, {}};
        return true;
    }
    if (size > plate.height || fullSize.cx > 2 * plate.texWidth() + size) return true;
    bool korHasBreak = false;
    if (lang == i18n::AppLang::Kor) {
        for (size_t i = 1; i < text.size(); ++i) {
            if (space(text[i]) || clauseBreakChar(text[i - 1])) {
                korHasBreak = true;
                break;
            }
        }
    }
    int bestRank = INT_MAX, score = INT_MAX, imbalance = INT_MAX;
    for (size_t i = 1; i < text.size(); ++i) {
        std::wstring_view left, right;
        if (!legalBreak(text, i, wordWrap, left, right)) continue;
        if (korHasBreak && !space(text[i]) && !clauseBreakChar(left.back())) continue;
        SIZE leftSize{}, rightSize{};
        if (!canvas.extent(left, leftSize) || !canvas.extent(right, rightSize)) return false;
        if (leftSize.cx > canvas.width - 2 || leftSize.cy > canvas.height - 2 ||
            rightSize.cx > canvas.width - 2 || rightSize.cy > canvas.height - 2) continue;
        if (!canvas.scan(left, a, &leftSize)) return false;
        if (!a.w || a.w > plate.inkWidth()) continue;
        if (!canvas.scan(right, b, &rightSize)) return false;
        if (!b.w || b.w > plate.inkWidth() || a.h + b.h + 2 * Plate::stroke > plate.inkHeight()) continue;
        const int cost = (std::max)(a.w, b.w), diff = std::abs(a.w - b.w);
        const int shorter = (std::min)(a.w, b.w);
        // Keep Latin and Cyrillic words intact. Korean can also break at a
        // syllable when no space or clause boundary fits the available width.
        const bool lopsided = shorter * 3 < cost;
        if (lopsided && size > 6 * Plate::scale) continue;
        const bool preferred = (!wordWrap && clauseBreakChar(left.back())) ||
                               (lang == i18n::AppLang::Kor && space(text[i]));
        const int rank = preferred ? 0 : (lopsided ? 2 : 1);
        if (rank < bestRank ||
            (rank == bestRank && (cost < score || (cost == score && diff < imbalance)))) {
            lines = {left, right, a, b};
            bestRank = rank;
            score = cost;
            imbalance = diff;
        }
    }
    return true;
}

inline void outline(Plate& plate, const std::vector<uint32_t>& mask) {
    const int w = plate.texWidth(), h = plate.texHeight();
    plate.pixels.assign(mask.size(), 0);
    // Dilate grayscale coverage by two texels, rounding off the four corners.
    // Every source pixel has room for the entire stroke and a transparent guard.
    constexpr int r = Plate::stroke;
    for (int y = Plate::inset; y < h - Plate::inset; ++y) {
        for (int x = Plate::inset; x < w - Plate::inset; ++x) {
            const uint32_t a = mask[y * w + x];
            if (!a) continue;
            for (int j = -r; j <= r; ++j) {
                const int span = std::abs(j) == r ? r - 1 : r;
                auto* dst = plate.pixels.data() + (y + j) * w + x;
                for (int i = -span; i <= span; ++i) dst[i] = (std::max)(a, dst[i]);
            }
        }
    }
    // Straight alpha for the native sprite blend. The halo is pure black.
    for (size_t p = 0; p < mask.size(); ++p) {
        const uint32_t a = plate.pixels[p];
        if (a) plate.pixels[p] = (a << 24) | (((mask[p] * 255u + a/2) / a) * 0x010101u);
    }
}

inline bool rasterize(Plate& plate, const team::TeamComboName& combo, int langCode) {
    const auto name = team::localizedTeamComboName(combo, langCode);
    const auto text = i18n::wideText(name.data(), static_cast<int>(name.size()), CP_UTF8);
    const auto lang = static_cast<i18n::AppLang>(langCode);
    NameDc canvas;
    if (text.empty() || !canvas.init(plate)) return false;
    const int maxSize = TeamHudState::specFor(plate.scene).maxSize;
    for (int size = maxSize * Plate::scale; size >= 4 * Plate::scale; --size) {
        NameDc::Font font(canvas, lang, size);
        Lines lines{};
        if (!font.ok() || !layout(canvas, plate, text, lang, size, lines))
            return false;
        if (lines.first.empty()) continue;
        std::vector<uint32_t> mask(plate.texWidth() * plate.texHeight());
        const bool wrapped = !lines.second.empty();
        const int gap = wrapped ? 2 * Plate::stroke : 0;
        const int spare = plate.inkHeight() - lines.a.h - gap - lines.b.h;
        const int y = Plate::inset + spare / 2;
        // A single line is still on the DIB. The wrap search reused it for candidate pairs.
        if (wrapped && (!canvas.scan(lines.first, lines.a) || !lines.a.w)) return false;
        canvas.paint(lines.a, plate, y, mask.data());
        if (wrapped) {
            if (!canvas.scan(lines.second, lines.b) || !lines.b.w) return false;
            canvas.paint(lines.b, plate, y + lines.a.h + gap, mask.data());
        }
        outline(plate, mask);
        return true;
    }
    return false;
}

inline bool upload(Plate& plate, IDirect3DDevice9* device) noexcept {
    IDirect3DTexture9* tex = nullptr;
    const int w = plate.texWidth(), h = plate.texHeight();
    const int bytes = w * sizeof(uint32_t);
    D3DLOCKED_RECT lock{};
    if (SUCCEEDED(device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8,
                                        D3DPOOL_MANAGED, &tex, nullptr)) && tex &&
        SUCCEEDED(tex->LockRect(0, &lock, nullptr, 0))) {
        const bool valid = lock.pBits && lock.Pitch >= bytes;
        if (valid) {
            for (int y = 0; y < h; ++y)
                std::memcpy(static_cast<BYTE*>(lock.pBits) + y * lock.Pitch,
                            plate.pixels.data() + y * w, bytes);
        }
        if (SUCCEEDED(tex->UnlockRect(0)) && valid) {
            plate.sprite.tex = tex;
            plate.sprite.w = static_cast<DWORD>(w);
            plate.sprite.h = static_cast<DWORD>(h);
            return true;
        }
    }
    if (tex) tex->Release();
    return false;
}

inline bool prepare(Plate& plate, const team::TeamComboName& combo, const NameKey& key,
                    const TeamHudRenderContext& ctx, uint64_t tick) noexcept {
    if (!ctx.device) return false;
    const bool cached = plate.key == key && !plate.pixels.empty();
    if (cached && plate.sprite.tex && plate.device == ctx.device && plate.epoch == ctx.deviceEpoch)
        return true;
    if (tick < plate.nextRetryTick && plate.failedKey == key) return false;
    plate.releaseTexture();
    bool hasPixels = cached;
    try {
        if (!hasPixels) {
            plate.key = {};
            plate.pixels.clear();
            if (rasterize(plate, combo, key.lang)) {
                plate.key = key;
                hasPixels = true;
            }
        }
        if (hasPixels && upload(plate, ctx.device)) {
            plate.device = ctx.device;
            plate.epoch = ctx.deviceEpoch;
            return true;
        }
    } catch (...) {
        // A failed allocation must not unwind through the native draw routine.
        if (!hasPixels) { plate.key = {}; plate.pixels.clear(); }
    }
    plate.failedKey = key;
    plate.nextRetryTick = tick + TeamHudState::retryDelay;
    return false;
}

inline void drawPlate(Plate& plate, int x, int y, int z, DWORD alpha = 255) noexcept {
    if (!plate.sprite.tex) return;
    // 06D420 snapshots the filter for deferred drawing. 111970 applies it to
    // both MIN and MAG. 1106F0 sets U/V to D3DTADDRESS_CLAMP and 06D300
    // starts UVs at the first texel center. The final texel is also transparent.
    i18n::ScopedSpriteState linear(gameImage, D3DTEXF_LINEAR, 1);
    auto* handle = &plate.sprite;
    tagUiQuad(&handle, x, y, plate.width, plate.height, 0, 0, plate.texWidth(), plate.texHeight(),
              fade(0xFFFFFFFFu, alpha), z);
}

inline void banner(void* texture, bool right, int x, int y, int w, int h, int z, DWORD alpha) noexcept {
    i18n::ScopedSpriteState linear(gameImage, D3DTEXF_LINEAR, 1);
    tagUiQuad(texture, x, y, w, h, right ? 256 : 0, 0, 256, 32, fade(0xFFFFFFFFu, alpha), z);
}

inline Plate* prepareName(TeamHudState& hud, const TeamHudRenderContext& ctx,
                          uint32_t side, uint32_t cid0, uint32_t cid1, Scene scene) noexcept {
    if (side >= 2 || !ctx.device) return nullptr;
    const auto* combo = team::findTeamComboName(cid0, cid1);
    if (!combo) return nullptr;
    auto& plate = hud.plates[static_cast<size_t>(scene)][side];
    return prepare(plate, *combo, NameKey::make(cid0, cid1, ctx.lang), ctx, hud.drawTick) ? &plate : nullptr;
}

inline void drawNameRibbon(TeamHudState& hud, const TeamHudRenderContext& ctx, uint32_t side,
                           uint32_t cid0, uint32_t cid1, Scene scene, uint8_t bannerAlpha,
                           uint8_t textAlpha, int dx = 0, int yOffset = 0) noexcept {
    if (!bannerAlpha && !textAlpha) return;
    auto* plate = prepareName(hud, ctx, side, cid0, cid1, scene);
    if (!plate) return;
    const auto& spec = TeamHudState::specFor(scene);
    const bool right = side != 0;
    const int bx = mirrored(right, spec.bannerX, spec.bannerW) + dx;
    const int by = spec.bannerY + yOffset;
    const int px = mirrored(right, spec.plateX, spec.plateW) + dx;
    banner(styleTexture(hud, spec.cssStyle), right, bx, by, spec.bannerW, spec.bannerH, spec.bannerZ, bannerAlpha);
    drawPlate(*plate, px, by + 2, spec.plateZ, textAlpha);
}

inline void portrait(void* icons, uint32_t cid, bool mirror, int x, int y, int w, int h,
                     DWORD color, int z) noexcept {
    if (!icons || (!team::isTeamPlayableChar(cid) && cid != 99u)) return;
    const int tile = tagFindCssTileIndex(cid);
    if (tile < 0 || tile > 36) return;
    const int u = (tile % 10) * 48 + 1, v = (tile / 10) * 64 + 261;
    // 06D300 biases only the first U by half a texel.
    tagUiQuad(icons, x, y, w, h, mirror ? u + 45 : u, v, mirror ? -45 : 46, 54, color, z);
}

inline void moonBadge(int x, int y, int size, uint32_t rawMoon, DWORD tint, int z,
                      void* fallbackStyle = nullptr) noexcept {
    const auto idx = team::moonDisplayIndex(rawMoon);
    if (idx >= team::kDisplayMoonCount) return;
    const int tile = static_cast<int>(idx);
    auto* gauge = atlas(0x1BC348);
    if (!gauge && !fallbackStyle) return;
    tagUiQuad(atlas(0x1BC350), x, y, size, size, 112, 80, 80, 80, tint, z);
    if (gauge)
        tagUiQuad(gauge, x + 1, y + 1, size - 2, size - 2, tile * 48, 0, 48, 48, tint, z + 1);
    else
        tagUiQuad(fallbackStyle, x, y, size, size, 272 + tile * 32, 128, 32, 32, tint, z + 1);
}

inline DWORD controlColor(const team::SlotControl& control) noexcept {
    static constexpr DWORD colors[] = {0xFFE02C4Fu, 0xFF235ED8u, 0xFF078962u, 0xFFCE7909u};
    const int port = control.humanPort;
    return control.cpu || port < 0 || port > 3 ? 0xFF475972u : colors[port];
}

inline void badge(const team::SlotControl& control, int x, int y, int w, int h, int z,
                  DWORD alpha = 255) noexcept {
    const std::string_view label = team::slotControlLabel(control);
    const int labelW = static_cast<int>(label.size()) * 7 + 1;
    rect(x, y, w, h, fade(controlColor(control), alpha), z - 1);
    tagDrawGauge01Text(x + (w - labelW) / 2, y, label, 8, h, 7, fade(0xFFFFFFFFu, alpha), z);
}

inline const BYTE* fighter(int slot) noexcept {
    const BYTE* record = gameImage + 0x1BC370 + slot * 0xAFC;
    return record[0] ? record + 4 : nullptr;
}
inline int moonIndex(const BYTE* body) noexcept {
    return static_cast<int>(team::moonDisplayIndex(read<uint16_t>(body, 8)));
}
inline const BYTE* styleForRaw(uint32_t rawMoon) noexcept {
    const uint32_t slot = rawMoon < team::kMoonCount || rawMoon == team::kEclipseRawMoon ? rawMoon : 0u;
    return gameImage + 0x3D4E00 + slot * 0xA4;
}
inline const BYTE* style(int displayIndex) noexcept {
    // The native guard/circuit parameters live in Type_9, not display row 3.
    const auto raw = team::displayIndexToRawMoon(static_cast<uint32_t>(displayIndex));
    return styleForRaw(raw == 0xFFu ? 0u : raw);
}

inline DWORD guardColor(const BYTE* body, const BYTE* table) noexcept {
    if (read<int32_t>(body, 0xC8) == 2) return 0xFF767676u;
    const float t = ratio(read<float>(body, 0xD4), read<float>(table, 0x88));
    // 111000 truncates each weighted channel before adding the two colors.
    const auto r = static_cast<DWORD>(230.f * t);
    const auto g = static_cast<DWORD>(190.f * (1.f - t)) + static_cast<DWORD>(10.f * t);
    const auto b = static_cast<DWORD>(230.f * (1.f - t)) + static_cast<DWORD>(10.f * t);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

inline DWORD takeoverFlash(TeamHudState& hud, const team::TeamSession& session, int side) noexcept {
    // Only the first 45 ticks pulse, including when the countdown lasts 180.
    const auto ticks = session.takeoverBannerTicks[side];
    auto& start = hud.takeoverStart[side];
    if (!ticks || ticks > start) start = ticks;
    const auto elapsed = start - ticks;
    if (!ticks || elapsed >= 45u) return 0;
    const int pulse = 7 - std::abs(static_cast<int>(elapsed % 14u) - 7);
    return 0xFFFFBE37u + static_cast<DWORD>(pulse) * 0x0000091Cu;
}

// Track, recoverable health, HP and frame must all follow the rotating
// gauge08 ring (0x2C2). Its tips reach into the last few pixels near y=23..28.
constexpr int partnerWidth = 84, partnerTrackZ = 0x2C3;
inline int partnerTrackX(bool right, int dx) noexcept { return mirrored(right, 189, partnerWidth) + dx; }

// TAG and TEAM share the face, moon, short name and HP frame. Each mode
// supplies its own label and the three-pixel meter beneath the frame.
inline void drawPartnerVitals(TeamHudState& hud, const BYTE* body, unsigned side, int dx,
                              int cap, bool ready, DWORD flash) noexcept {
    const bool right = side != 0, ko = body[0x1B2] != 0;
    const int faceX = mirrored(right, 156, 30) + dx, x = partnerTrackX(right, dx);
    const bool gray = ko && hud.partnerIcons[1].handle;
    portrait(hud.partnerIcons[gray ? 1 : 0].handle, body[1], right, faceX, 1, 30, 35,
             ko && !gray ? 0xFF675D68u : ready || gray ? 0xFFFFFFFFu : 0xFFA7AFBFu, 0x2BD);
    if (flash) frame(faceX, 1, 30, 35, flash, 0x2BE);
    moonBadge(mirrored(right, 153, 14) + dx, 22, 14, read<uint16_t>(body, 8),
              ko ? 0xFF827884u : ready ? 0xFFFFFFFFu : 0xFFC0C5D0u, 0x2BE,
              atlas(0x1BC348) ? nullptr : styleTexture(hud, false));
    // Seven name glyphs (50px) and WAIT (29px) leave at least five clear pixels.
    tagDrawGauge01Text(x + (right ? partnerWidth : 0), 3, team::teamCharShortName(body[1]),
                       8, 12, 7, ko ? 0xFFADB0B8u : 0xFFFFFFFFu, 0x2BF, right);

    const int hp = ko ? 0 : std::clamp(read<int32_t>(body, 0xB8), 0, cap);
    const int red = ko ? 0 : std::clamp(read<int32_t>(body, 0xBC), hp, cap);
    void* gauge = atlas(0x1BC330);
    frame(x - 1, 16, partnerWidth + 2, 8, 0xFFFFFFFFu, partnerTrackZ + 3);
    rect(x, 17, partnerWidth, 6, 0xFF16121Au, partnerTrackZ);
    const auto fill = [=](int life, bool recoverable) noexcept {
        if (!life) return;
        const auto scaled = [=](int full) noexcept {
            return (std::max)(1, static_cast<int>((int64_t(life) * full + cap / 2) / cap));
        };
        const int pixels = scaled(partnerWidth), source = recoverable ? scaled(212) : 212;
        tagUiQuad(gauge, x + (right ? 0 : partnerWidth - pixels), 17, pixels, 6,
                  right ? 0 : 212 - source, (right ? 406 : 374) + (recoverable ? 16 : 0),
                  source, 10, recoverable ? 0xFFDCDCDCu : 0xFFFFFFFFu, partnerTrackZ + (recoverable ? 1 : 2));
    };
    fill(red, true);
    fill(hp, false);
}

inline void drawPartner(TeamHudState& hud, const BYTE* body, const team::SlotControl& control,
                        int side, int dx, int cap, DWORD flash) noexcept {
    const bool right = side != 0;
    drawPartnerVitals(hud, body, side, dx, cap, true, flash);
    const int x = partnerTrackX(right, dx);
    const std::string_view label = control.cpu ? "C" : team::slotControlLabel(control);
    const int labelW = static_cast<int>(label.size()) * 7 + 1;
    rect(x + (right ? 0 : partnerWidth - labelW), 3, labelW, 12, controlColor(control), 0x2BE);
    tagDrawGauge01Text(x + (right ? 0 : partnerWidth), 3, label, 8, 12, 7, 0xFFFFFFFFu, 0x2BF, !right);

    // 07C810 samples the three tiers of gauge00 over 18 visible rows.
    // Keep the native fill direction, quality tint and guard-break graphic.
    const int v = right ? 105 : 73;
    void* gauge = atlas(0x1BC330);
    tagUiQuad(gauge, x, 26, partnerWidth, 3, 320, v, 116, 18, 0xFF101624u, partnerTrackZ);
    if (body[0x1B2]) return;
    const auto* table = styleForRaw(read<uint16_t>(body, 8));
    const float fraction = ratio(read<float>(body, 0xC0), read<float>(table, 0x8C));
    const int source = static_cast<int>(116.f * fraction);
    const int pixels = (source * partnerWidth + 58) / 116;
    if (read<int>(body, 0xC8) == 2)
        tagUiQuad(gauge, x, 26, partnerWidth, 3, right ? 144 : 0, 344, 144, 24, 0xFFFFFFFFu, partnerTrackZ + 1);
    tagUiQuad(gauge, x + (right ? 0 : partnerWidth - pixels), 26, pixels, 3,
              right ? 320 : 436 - source, v, source, 18, guardColor(body, table), partnerTrackZ + 2);
}

struct Circuit {
    float fill;
    int tenths;
    DWORD color;
    std::string_view label;
};

inline Circuit circuit(const BYTE* body, int moon) noexcept {
    if (body[0x1B2]) return {0.f, 0, 0xFF767676u, "KO"};
    // Timed states display remaining time as a percentage of their own duration.
    const auto timed = [](int left, int duration, DWORD color, std::string_view label) noexcept {
        const int n = duration > 0 ? std::clamp(left, 0, duration) : 0;
        return Circuit{ratio(static_cast<float>(n), static_cast<float>(duration)),
                       duration > 0 ? n * 1000 / duration : 0, color, label};
    };
    const int broken = read<int16_t>(body, 0xFC);
    if (broken && !read<int16_t>(body, 0x100))
        return timed(broken, read<int16_t>(body, 0xFE), 0xFFBE64C8u, "BREAK");
    const int remaining = read<int32_t>(body, 0xE0), duration = read<int16_t>(body, 0xEA);
    switch (body[0xE4]) {
        case 1: return timed(remaining, duration, 0xFF5A5AE6u, "HEAT");
        case 2: return timed(remaining, duration, 0xFFFAA000u, "MAX");
        case 3: return timed(remaining, duration, 0xFFB4B4B4u, "B.HEAT");
        case 5: return {1.f, moon == 2 ? 2000 : 3000, 0xFF3296FFu, "UNLIM"};
        default: break;
    }
    const int maximum = read<int32_t>(style(moon), 4);
    const int n = maximum > 0 ? std::clamp(read<int32_t>(body, 0xDC), 0, maximum) : 0;
    return {ratio(static_cast<float>(n), static_cast<float>(maximum)), n / 10,
            n < 10000 ? 0xFFC80000u : n < 20000 ? 0xFFC8C800u : 0xFF00C800u, {}};
}

inline void drawCircuit(const BYTE* body, const team::SlotControl& control, int side,
                        int dy, DWORD flash) noexcept {
    const bool right = side != 0, ko = body[0x1B2] != 0;
    const int moon = moonIndex(body), segments = moon == 2 ? 2 : 3;
    const auto meter = circuit(body, moon);
    const int x = right ? 410 : 132, y = 417 + dy;
    const DWORD white = 0xFFFFFFFFu, gray = 0xFFADB0B8u;
    tagDrawGauge01Text(right ? 508 : 132, y, team::teamCharShortName(body[1]),
                       7, 10, 6, ko ? gray : white, 0x2BF, right);

    const int badgeX = right ? 454 : 176;
    const char symbol = ko ? 'X' : team::slotControlLabel(control)[0];
    rect(badgeX, y, 10, 10, flash ? flash : ko ? 0xFF343446u : controlColor(control), 0x2BE);
    tagDrawGauge01Text(badgeX, y, {&symbol, 1}, 10, 10, 9, ko ? gray : white, 0x2BF);

    char percent[7]{};
    auto label = meter.label;
    if (label.empty()) {
        const int tenths = std::clamp(meter.tenths, 0, segments * 1000);
        sprintf_s(percent, "%d.%d%%", tenths / 10, tenths % 10);
        label = percent;
    }
    tagDrawGauge01Text(right ? 410 : 230, y, label, 8, 10, 7, white, 0x2BF, !right);

    // The inner walls share x=229 / 410 with the native circuit. No shift
    // for Reduce! or Circuit Break!!; both notifications clear this slot.
    frame(x, y + 10, 98, 7, white, 0x2BF);
    rect(x + 1, y + 11, 96, 5, 0xFF11182Bu, 0x2BC);
    const int p = static_cast<int>(96.f * meter.fill + .5f);
    const int fillX = right ? 507 - p : 133;
    constexpr DWORD moonColors[] = {0xFF7CD9FFu, 0xFFFFDE89u, 0xFFD0ABFFu, 0xFFB888FFu};
    static_assert(std::size(moonColors) == team::kDisplayMoonCount);
    const int highlight = meter.label.empty() && static_cast<unsigned>(moon) < std::size(moonColors) ? 1 : 0;
    if (highlight) rect(fillX, y + 11, p, 1, moonColors[moon], 0x2BD);
    rect(fillX, y + 11 + highlight, p, 5 - highlight, meter.color, 0x2BD);
    for (int i = 1; i < segments; ++i)
        rect(mirrored(right, 133 + 96 * i / segments, 1), y + 11, 1, 5, 0xFFE6F4FFu, 0x2BE);
}

// 102B60 gates the foreground in seconds. 102A20 eases its exit over
// [90%,95%] of the window. 104A50 fades the screen at 0.25s and 8.05s.
inline DWORD vsAlpha(float elapsed, float duration, float clock, int* slide = nullptr) noexcept {
    if (!(elapsed >= 0.f && elapsed < duration && clock > .25f && clock < 8.55f)) return 0;
    const float out = 1.f - unit((elapsed / duration - .9f) / .05f);
    // During exit 102B03 sends the native name across the opposite panel.
    // Travel with it, so the header and ribbon retain their clearance while fading.
    const float eased = 1.f - out * out;
    if (slide) *slide = static_cast<int>(360.f * eased);
    const float visibility = (std::min)(unit((clock - .25f) * 2.f), unit((8.55f - clock) * 2.f));
    const int nativeAlpha = 255 - static_cast<int>(255.f * eased);
    return static_cast<DWORD>(nativeAlpha * visibility + .5f);
}

// Match the opposite native character block, above the logo for 1P and below it for 2P.
inline int vsPartnerY(bool right) noexcept { return right ? 334 : 42; }

inline void drawVsPartner(TeamHudState& hud, bool right, uint32_t cid, uint32_t moon, DWORD alpha,
                          const team::SlotControl& control, int dx) noexcept {
    const int y = vsPartnerY(right);
    const DWORD tint = fade(0xFFFFFFFFu, alpha);
    portrait(hud.partnerIcons[0].handle, cid, right, mirrored(right, 12, 36) + dx, y, 36, 42, tint, 0x35);
    badge(control, mirrored(right, 52, 24) + dx, y, 24, 12, 0x38, alpha);
    const std::string_view name = team::teamCharShortName(cid);
    tagDrawGauge01Text((right ? 560 : 80) + dx, y, name, 9, 12, 8, tint, 0x38, right);
    const int moonX = 80 + static_cast<int>(name.size()) * 8 + 1 + 4;
    moonBadge(mirrored(right, moonX, 14) + dx, y - 1, 14, moon, tint, 0x36, styleTexture(hud, false));
}

inline team::TeamPick hover(int side) noexcept {
    const auto* cursor = gameImage + 0x3B4420 + side * 0x24;
    if (read<uint32_t>(cursor, 8) == UINT32_MAX) return {};
    uint32_t cid = read<uint32_t>(cursor, 0x14);
    uint32_t moon = read<uint32_t>(cursor, 0x18);
    if (!read<uint32_t>(cursor, 4)) {
        // Grid state: cur[5] can still contain the last Random roll.
        const auto index = read<uint32_t>(cursor, 0x10);
        const auto* cells = read<const BYTE*>(gameImage, 0x3D8CA4);
        if (!cells || index >= 63u) return {};
        cid = read<uint32_t>(cells, index * 24 + 8);
        moon = UINT32_MAX;
    }
    return {cid, moon, 0, cid == 99u || team::isTeamPlayableChar(cid)};
}

inline void cssPortrait(void* icons, const team::TeamPick& pick, bool locked, int side, int order,
                        const team::SlotControl& control, void* styleTex = nullptr) noexcept {
    const int x = side ? 364 - order * 40 : 240 + order * 40;
    portrait(icons, pick.charId, false, x, 407, 36, 42, locked ? 0xFFFFFFFFu : 0xCCFFFFFFu, 0x1C4);
    void* digits = atlas(0x1BC33C);
    tagUiQuad(digits ? digits : atlas(0x1B5A60), x - 4, 436, 14, 14,
              16 * (order + 1), digits ? (side ? 80 : 32) : 96, 16, 16, 0xFFFFFFFFu, 0x1C5);
    const auto idx = team::moonDisplayIndex(pick.moon);
    if (idx < team::kDisplayMoonCount) {
        const int moon = static_cast<int>(idx);
        if (styleTex) {
            tagUiQuad(styleTex, x + 24, 404, 16, 16, 272 + moon * 32, 128, 32, 32, 0xFFFFFFFFu, 0x1C6);
        } else if (idx < team::kMoonCount) {
            constexpr int u[] = {112, 0, 224};
            tagUiQuad(atlas(0x1B5A58), x + 24, 404, 16, 16, u[moon], 288, 56, 56, 0xFFFFFFFFu, 0x1C6);
        } else {
            // csel_cursor00 has only C/F/H.
            tagUiQuad(atlas(0x1BC348), x + 24, 404, 16, 16, moon * 48, 0, 48, 48, 0xFFFFFFFFu, 0x1C6);
        }
    }
    badge(control, x + 12, 437, 22, 12, 0x1C6);
}
} // namespace team_hud_detail

// Each mode owns a TeamHudState. Call teamHudOnDeviceLost on Reset and
// teamHudReleaseAll when leaving the mode, before the game image is detached.
namespace team_hud {
inline void drawTeamNameCssBanner(TeamHudState& hud, const TeamHudRenderContext& ctx, uint32_t side,
                                  uint32_t cid0, uint32_t cid1, uint8_t alpha) noexcept {
    team_hud_detail::drawNameRibbon(hud, ctx, side, cid0, cid1, TeamHudState::Scene::Css, alpha, alpha);
}

inline void drawTeamNameVsBanner(TeamHudState& hud, const TeamHudRenderContext& ctx, uint32_t side,
                                 uint32_t cid0, uint32_t cid1, uint8_t alpha, int dx = 0) noexcept {
    team_hud_detail::drawNameRibbon(hud, ctx, side, cid0, cid1, TeamHudState::Scene::Vs, alpha, alpha,
                                    dx, team_hud_detail::vsPartnerY(side != 0));
}

inline void drawTeamNameBattleTop(TeamHudState& hud, const TeamHudRenderContext& ctx, uint32_t side,
                                  uint32_t cid0, uint32_t cid1, int dx) noexcept {
    team_hud_detail::drawNameRibbon(hud, ctx, side, cid0, cid1, TeamHudState::Scene::Battle, 153, 255, dx);
}
} // namespace team_hud

inline void drawTeamBattleHud(TeamHudState& hud, const team::TeamSession& session,
                              const TeamHudRenderContext& ctx) noexcept {
    using namespace team_hud_detail;
    if (!gameImage || !ctx.device) return;
    const float t = unit(read<float>(gameImage, 0x1C5124));
    if (t >= 1.f) return;
    if (!beginDraw(hud, ctx)) return;
    const int dy = static_cast<int>(96.f * t);
    const int hp = read<int32_t>(gameImage, 0x1C5108);
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (int side = 0; side < 2; ++side) {
        const BYTE* partner = fighter(side + 2);
        if (!partner) continue;
        const bool right = side != 0;
        const int dx = static_cast<int>((right ? 320.f : -320.f) * t);
        const DWORD flash = takeoverFlash(hud, session, side);
        drawPartner(hud, partner, session.roundControls[side + 2], side, dx,
                    hp > 0 ? hp : team::kTeamMaxHp, flash);
        const auto* main = fighter(side);
        const auto& picks = session.picks[side];
        const auto first = picks[0].valid ? picks[0].charId : main ? main[1] : UINT32_MAX;
        const auto second = picks[1].valid ? picks[1].charId : partner[1];
        team_hud::drawTeamNameBattleTop(hud, ctx, side, first, second, dx);
        drawCircuit(partner, session.roundControls[side + 2], side, dy, flash);
    }
}

inline void drawTeamVsScreenOverlay(TeamHudState& hud, const team::TeamSession& session,
                                    const TeamHudRenderContext& ctx) noexcept {
    using namespace team_hud_detail;
    if (!gameImage || !ctx.device) return;
    int slide = 0;
    const DWORD alpha = vsAlpha(read<float>(gameImage, 0x3B60D4), read<float>(gameImage, 0x3B60E0),
                                read<float>(gameImage, 0x3B61E8), &slide);
    if (!alpha) return;
    if (!beginDraw(hud, ctx)) return;
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (int side = 0; side < 2; ++side) {
        const auto& pair = session.picks[side];
        const auto& partner = pair[1];
        if (!partner.isReady()) continue;
        const int dx = side ? slide : -slide;
        drawVsPartner(hud, side != 0, partner.charId, partner.moon, alpha, session.baseControls[side + 2], dx);
        if (!pair[0].isReady()) continue;
        team_hud::drawTeamNameVsBanner(hud, ctx, side, pair[0].charId, partner.charId,
                                        static_cast<uint8_t>(alpha), dx);
    }
}

inline void drawTeamCssOrderOverlay(TeamHudState& hud, const team::TeamSession& session,
                                    const TeamHudRenderContext& ctx, const BYTE* css) noexcept {
    using namespace team_hud_detail;
    if (!gameImage || !ctx.device || !css || !session.isCssActive() || !atlas(0x3D8CB0) ||
        !(read<float>(gameImage, 0x41E954) >= 1.f)) return;
    if (!beginDraw(hud, ctx)) return;
    const auto* wheel = read<const BYTE*>(gameImage, 0x3D8C80);
    const bool showOrder = !wheel || (read<float>(wheel, 0x18) <= 0.f && read<float>(wheel, 0x50) <= 0.f);
    void* icons = atlas(0x3D8CC0);
    if (!icons) icons = hud.partnerIcons[0].handle;
    void* styleTex = showOrder ? styleTexture(hud, true) : nullptr;
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (int side = 0; side < 2; ++side) {
        const uint32_t step = session.cssStep[side];
        team::TeamPick pair[2]{};
        for (uint32_t order = 0; order < 2 && order <= step; ++order) {
            const bool locked = order < step;
            auto& pick = pair[order];
            pick = locked ? session.picks[side][order] : hover(side);
            if (showOrder && pick.valid)
                cssPortrait(icons, pick, locked, side, static_cast<int>(order),
                            session.baseControls[side + order * 2], styleTex);
        }
        // Wheel visibility only affects order icons. Revalidate the live
        // cursor each frame, even if a previous combination is still cached.
        if (!step || !pair[0].valid || !pair[1].valid) continue;
        team_hud::drawTeamNameCssBanner(hud, ctx, side, pair[0].charId, pair[1].charId,
                                         step == 1 ? 224 : 255);
    }
}
