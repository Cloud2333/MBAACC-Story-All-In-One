#pragma once
#include "gallery_input.h"
#include "gallery_image.h"
#include "glyph.h"
#include "../core/stockpac.h"
#include "../i18n/info.h"
#include <optional>

// Host menu/CSS skinning helpers: Special CSS route overrides and quad trimming,
// chain animation validation, native list layout/sound cues, VS portrait composition,
// native Information banner encoding, and the active Special submenu window state.
namespace expui::skin {

// --- CSS Route Override & Bracket Trimming ---
// Called by routeScene only while the local Special CCharaSelect owns the
// visit. Keep its resource scope separate from battle, scripts and BGM.
inline std::optional<i18n::Route> cssRoute(const i18n::LocaleSnapshot& snap, std::string_view path,
                                           i18n::Operation op) {
    using namespace i18n;
    constexpr std::string_view prefix = "grp/c_sel_aa/";
    if (!snap.catalog || resolveContext.forceStock || unsigned(snap.lang) >= std::size(locales) ||
        path.substr(0, prefix.size()) != prefix || path.size() >= MAX_PATH) {
        return {};
    }
    const auto& cat = *snap.catalog;
    const auto lang = locales[int(snap.lang)];
    if (auto match = matchNormalized(cat, "boss_rush", lang, path)) {
        return resolveMatch(cat, match, op);
    }
    constexpr std::string_view ebossPrefix = "eboss/";
    char ebossPath[ebossPrefix.size() + MAX_PATH];
    memcpy(ebossPath, ebossPrefix.data(), ebossPrefix.size());
    memcpy(ebossPath + ebossPrefix.size(), path.data(), path.size());
    if (auto match = matchNormalized(
            cat, "base", lang, std::string_view(ebossPath, ebossPrefix.size() + path.size()))) {
        return resolveMatch(cat, match, op);
    }
    return {}; // leave the ordinary localized/stock lookup intact
}

// Only these quads are hidden during Special's 07EC73 update/draw.
// Keep the title (0E0F71) and timer math: 0E1504 reuses EBX as a tint.
// Original ABI: ECX/EDX + 11 caller-cleaned dwords.
inline constexpr DWORD trimCalls[] = {
    0x0e0ebe, 0x0e0ef1,           // brackets
    0x0e102e, 0x0e105a,           // 1PLAYER SIDE, 2PLAYER SIDE
    0x0e13a5, 0x0e13e1, 0x0e1480, // TIME LIMIT, infinity, digit/decimal loop
    0x0e5c6f                      // 1P/2P tag only, after 0E5C2B's animated frame
};
inline constexpr DWORD trimTarget = mbaa::rva::d3d::kDrawQuad;
inline bool hideBrackets{};
inline const void* submitQuad = i18n::image + trimTarget;

struct CssDrawScope {
    const bool previous = hideBrackets;

    explicit CssDrawScope(bool owned) noexcept {
        hideBrackets = owned;
    }

    ~CssDrawScope() {
        hideBrackets = previous;
    }

    CssDrawScope(const CssDrawScope&) = delete;
    CssDrawScope& operator=(const CssDrawScope&) = delete;
};

__declspec(naked) inline void submitBrackets() {
    __asm {
        cmp byte ptr [hideBrackets], 0
        jne hidden
        jmp dword ptr [submitQuad]
    hidden:
        ret
    }
}

// --- CCharaSelect Chain Animation & Host Validation ---

// 0E1650 allocates seven records before the grid, owned until 0824D9.
// The narrow chain at index 5 has normal travel. Three matching records
// have a half-pixel limit which always truncates to zero at 0E1D59.
// Borrow just that limit during a Special visit. The stock animator keeps
// its own phases, directions, pause timers, angular placement and speeds.
inline constexpr DWORD chainBank = 0x41e930, chainStride = 0x2c;

inline bool enableChainTravel(BYTE* records) noexcept {
    if (!records) {
        return false;
    }
    const auto limit = [records](unsigned i) {
        return records + i * chainStride + 0x20;
    };
    const float travel = i18n::readUnaligned<float>(limit(5));
    if (travel != 110.f) {
        return false;
    }
    for (unsigned i : {3u, 4u, 5u, 6u}) {
        if (i18n::readUnaligned<DWORD>(records + i * chainStride + 0x14) != 1) {
            return false;
        }
        const auto prior = i18n::readUnaligned<float>(limit(i));
        if (prior != .5f && prior != travel) {
            return false;
        }
    }
    for (unsigned i : {3u, 4u, 6u}) {
        memcpy(limit(i), &travel, sizeof(travel));
    }
    return true;
}

// Preserve both halves of the stock CCharaSelect animation. 082540 ticks
// the moving planes, seven independent chains, rings and disks. 0825E0
// renders them, including the stock chain UVs and rotation at 0E1DBA.
inline bool animationSites(const BYTE* base) noexcept {
    if (!base) {
        return false;
    }

    struct Site {
        DWORD from, to;
    };

    constexpr Site sites[] = {
        {0x07ebcc, 0x0e1650}, {0x0824d9, 0x0e1590}, {0x07f018, 0x082540}, {0x07f048, 0x0825e0},
        {0x082559, 0x0e0bb0}, {0x082586, 0x0e1bb0}, {0x08258e, 0x0e1f00}, {0x08259f, 0x0e6ee0},
        {0x0825f9, 0x0e0d70}, {0x082603, 0x0e1ce0}, {0x08260e, 0x0e2250}, {0x08261a, 0x0e5930},
        {0x08262b, 0x0e7090}, {0x0e1dba, 0x06c370}, {0x0e5ba9, 0x06c370}, {0x0e5c2b, trimTarget}};
    const auto call = [base](DWORD from, DWORD to) {
        return base[from] == 0xe8 && from + 5 + i18n::readUnaligned<DWORD>(base + from + 1) == to;
    };
    for (auto s : sites) {
        if (!call(s.from, s.to)) {
            return false;
        }
    }
    for (auto from : trimCalls) {
        if (!call(from, trimTarget)) {
            return false;
        }
    }
    return !memcmp(base + 0x0e1666, "\x68\x34\x01\x00\x00", 5) &&
           !memcmp(base + 0x0803ed, "\x85\xc0\x0f\x88\x82\x01\x00\x00", 8) &&
           !memcmp(base + 0x0e43cf, "\x83\x78\xec\x00\x7d\x18", 6) &&
           !memcmp(base + 0x0e5ae0, "\x81\x7f\xf4\xf0\xd8\xff\xff\x0f\x84\x90\x01\x00\x00", 13) &&
           !memcmp(base + 0x0e1d59, "\xf3\x0f\x2c\x07", 4);
}

// 084EF6 calls 128EA0, which reads +44 (not the generic widget's +38).
// 084F1F calls 11EBE0: center=420, height=72, heading at y=374.
// Scope only the original page draw call. Never retain a menu across 0858DF.
inline constexpr int menuX = 64, portraitX = 384, portraitBottom = 480, portraitLayer = 0x103;
// The first non-white mask01 sample in y=80..368 is at screen x=433.
// Keep the full row, including the shadow and selection bounce, to its left.
inline constexpr int portraitLabelWidth = portraitX - menuX;

inline bool validate(const BYTE* image) noexcept {
    return animationSites(image) && !memcmp(image + 0x1292a3, "\xff\x52\x24", 3) &&
           !memcmp(image + 0x128d6d, "\xba\x3c\x32\xe6\x00", 5) &&
           !memcmp(image + 0x128e78, "\xe8\x63\x31\xf4\xff", 5) &&
           !memcmp(image + 0x08a782, "\xe8\xc9\x71\x09\x00", 5) &&
           !memcmp(image + 0x12196a, "\xe8\xf1\x52\xf4\xff", 5) &&
           !memcmp(image + 0x084ef6, "\xe8\xa5\x3f\x0a\x00", 5) &&
           !memcmp(image + 0x084f1f, "\xe8\xbc\x9c\x09\x00", 5) &&
           !memcmp(image + 0x08483a, "\xc7\x46\x44\x40\x00\x00\x00", 7) &&
           !memcmp(image + 0x08491b, "\xc7\x80\xf0\x00\x00\x00\xa4\x01\x00\x00", 10) &&
           !memcmp(image + 0x0858df, "\x8b\x0d", 2) &&
           !memcmp(image + 0x0858e5, "\x85\xc9\x74\x10\x8b\x01\x6a\x01\xff\x10\xc7\x05", 12) &&
           i18n::readUnaligned<DWORD>(image + 0x0858e1) ==
               i18n::readUnaligned<DWORD>(image + 0x0858f1) &&
           (i18n::readUnaligned<DWORD>(image + 0x0858e1) ==
                DWORD(i18n::image) + mbaa::rva::menu::kManager ||
            (image != i18n::image && i18n::readUnaligned<DWORD>(image + 0x0858e1) == 0x5cb5b0)) &&
           !i18n::readUnaligned<DWORD>(image + 0x0858f5);
}

// --- List Layout, Row Restoration & Sound Cues ---

// The stock main-menu red strip is the manager's virtual +24 (128D20).
// Keep its own gradient, bounce, fade and row timers. +9C=0 selects the
// original 640-wide variant. 08483A sets +44 to the native left margin.
struct ListLayout {
    int& x;
    int& half;
    int& highlight;
    const int prior, priorHalf, priorHighlight;

    explicit ListLayout(void* manager, bool portrait) noexcept
        : x(i18n::field<int>(manager, 0x44)), half(i18n::field<int>(manager, 0x9c)),
          highlight(i18n::field<int>(manager, 0xa0)), prior(x), priorHalf(half),
          priorHighlight(highlight) {
        if (portrait) {
            x = menuX;
        }
        half = 0;
        highlight = 1;
    }

    ~ListLayout() {
        x = prior;
        half = priorHalf;
        highlight = priorHighlight;
    }

    ListLayout(const ListLayout&) = delete;
    ListLayout& operator=(const ListLayout&) = delete;
};

// Rehydrate only after a page activation. Normal navigation stays in
// 0358F0 -> 035860, which advances +10/+14 and triggers the native sounds.
inline bool restoreRow(void* page, size_t selected) noexcept {
    if (!page) {
        return false;
    }
    const auto start = i18n::field<uintptr_t>(page, 0x40), end = i18n::field<uintptr_t>(page, 0x44);
    if (!start || end <= start || (end - start) % sizeof(void*)) {
        return false;
    }
    const size_t count = (end - start) / sizeof(void*);
    if (count > 64 || selected >= count) {
        return false;
    }
    auto rows = reinterpret_cast<void* const*>(start);
    for (size_t i = 0; i < count; ++i) {
        if (!rows[i]) {
            return false;
        }
    }
    if (!i18n::field<int>(rows[selected], 0xc)) {
        return false;
    }
    i18n::field<int>(page, 0x38) = int(selected);
    i18n::field<int>(page, 0x3c) = int(selected);
    for (size_t i = 0; i < count; ++i) {
        i18n::field<int>(rows[i], 8) = int(i == selected);
        i18n::field<int>(rows[i], 0x10) = 0;
        i18n::field<int>(rows[i], 0x14) = i == selected ? 0 : 16;
    }
    return true;
}
// 08A782 -> 121950 drains one byte per SE per frame. Only signal an
// intercepted edge. Stock moves at 084E29 / 08176F / 0817D8 already do so.
enum class Cue : DWORD { Pick = 151, Move = 152 };

inline bool signal(BYTE* base, Cue cue) noexcept {
    if (!base || (cue != Cue::Pick && cue != Cue::Move)) {
        return false;
    }
    BYTE& flag = base[0x3d47b0 + DWORD(cue)];
    if (flag) {
        return false;
    }
    flag = 1;
    return true;
}

// --- VS Portrait Composition & Queueing ---

inline std::string vsSource(int cid) {
    const char* scope = "stock:0003.p:";
    switch (cid) {
    case 26:
    case 27:
        scope = "release:common/mbac/";
        break;
    case 16:
    case 53:
    case 58:
    case 59:
    case 72:
    case 73:
    case 85:
        scope = "release:common/boss_rush/";
        break;
    default:
        if (cid < 0 || cid == 21 || cid == 24 || (cid > 35 && cid != 51)) {
            return {};
        }
    }
    char path[96]{};
    _snprintf_s(path, _TRUNCATE, "%sgrp/vsdemo_aa/vs_cut/vs_cut%02d.png", scope, cid);
    return path;
}

inline int vsTop(int cid) noexcept {
    return cid == 26 || cid == 27 ? 512 - portraitBottom : 0;
}

// 1045BB uses the same unflipped cutbg00 on both sides. Only the 2P
// fighter has reversed U (104635..104662). 10423A uses mask00/01 as-is.
// Keep the original 1P composition for CWinDemo's monochrome pair.
inline bool composeVs(int cid, special::gallery::Bitmap& cut, bool rightSide) noexcept {
    using special::gallery::Bitmap;
    if (cut.height != 512 || (cut.width != 256 && !(cid == 27 && cut.width == 512)) ||
        cut.size() != size_t(cut.width) * cut.height * 4 || cut.premultiplied) {
        return false;
    }
    try {
        struct DecodedStock {
            std::weak_ptr<const stockpac::detail::Bytes> key;
            Bitmap bitmap;
        };
        static std::mutex stockLock;
        static DecodedStock cachedBg, cachedMask0, cachedMask1;
        std::lock_guard<std::mutex> guard(stockLock);
        const auto load = [](const char* path, DecodedStock& slot) -> const Bitmap* {
            const auto raw = stockpac::readShared(3, path);
            if (!raw) {
                return nullptr;
            }
            if (auto locked = slot.key.lock(); locked && locked == raw) {
                return &slot.bitmap;
            }
            Bitmap decoded;
            if (!mbaa::image::decode(*raw, decoded) || decoded.width != 256 ||
                decoded.height != 512 || decoded.size() != 256u * 512u * 4u) {
                return nullptr;
            }
            slot.key = raw;
            slot.bitmap = std::move(decoded);
            return &slot.bitmap;
        };
        const Bitmap* bg = load("grp/vsdemo_aa/vs_cutbg00.png", cachedBg);
        if (!bg) {
            return false;
        }
        const Bitmap* mask =
            load(rightSide ? "grp/vsdemo_aa/vs_mask01.png" : "grp/vsdemo_aa/vs_mask00.png",
                 rightSide ? cachedMask1 : cachedMask0);
        if (!mask) {
            return false;
        }
        const unsigned left = (cut.width - 256) / 2;
        const int top = vsTop(cid);
        const auto blendPixel = [](BYTE* dst, const BYTE* fg, const BYTE* bgPx,
                                   BYTE maskB) noexcept {
            const unsigned alpha = fg[3];
            const unsigned inv = 255u - alpha;
            for (unsigned k = 0; k < 3; ++k) {
                dst[k] = BYTE((fg[k] * alpha + bgPx[k] * inv + 127u) / 255u);
            }
            dst[3] = BYTE(255u - maskB);
        };
        for (int y = 0; y < portraitBottom; ++y) {
            BYTE* line = cut.pixels.data() + 4 * (size_t(y + top) * cut.width + left);
            const BYTE* bgRow = bg->pixels.data() + 4 * size_t(y) * 256u;
            const BYTE* maskRow = mask->pixels.data() + 4 * size_t(y) * 256u;
            if (rightSide) {
                for (unsigned x = 0; x < 128; ++x) {
                    const unsigned mirrorX = 255u - x;
                    BYTE* lo = line + 4 * x;
                    BYTE* hi = line + 4 * mirrorX;
                    const BYTE origLo[4] = {lo[0], lo[1], lo[2], lo[3]};
                    const BYTE origHi[4] = {hi[0], hi[1], hi[2], hi[3]};
                    blendPixel(lo, origHi, bgRow + 4 * x, maskRow[4 * x]);
                    blendPixel(hi, origLo, bgRow + 4 * mirrorX, maskRow[4 * mirrorX]);
                }
            } else {
                for (unsigned x = 0; x < 256; ++x) {
                    BYTE* px = line + 4 * x;
                    blendPixel(px, px, bgRow + 4 * x, maskRow[4 * x]);
                }
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

// Submit the existing native VS texture to i18n::menuQuad. Use a 1:1
// full-height viewport under Information. Bottom-align the two MBAC cuts.
template <class Draw> inline bool queueVs(int cid, detail::NativeTexture** texture, Draw draw) {
    if (!texture) {
        return false;
    }
    const int top = vsTop(cid);
    const int box[] = {portraitX, 0,   256, portraitBottom, 0,           top,
                       256,       portraitBottom, -1, 0,    portraitLayer};
    draw(texture, box);
    return true;
}

// --- Native Information Banner & Submenu Window State ---

// Both screens use the native 104h Information object. +EC is a base
// layer. 11EBE0 and 0744E0 add 100h when enqueuing its sprites and text.
inline constexpr int infoLayer = 0x1c4, infoCenter = 420, infoHeight = 72;
// 08493B/08494B use .70/.90. Match the native 27px pitch (11EC52)
// and give the 24px font (11DF14) slightly wider glyphs. The second
// cell ends at 449, inside the 388..452 rules.
inline constexpr float infoScaleX = .80f, infoScaleY = .90f;
inline constexpr int infoPitch = int(30 * infoScaleY);
static_assert(infoPitch == 27 && 400 + infoPitch + 24 * infoScaleY <= 449);
inline constexpr int infoTop = infoCenter - infoHeight / 2, headingY = infoTop - 10;
static_assert(38 + 6 * 45 + 64 <= headingY && portraitLayer < infoLayer + 0x100);

// Both lines share +F8. Measure only changed long pairs, with the same
// face, height and weight as 11DF14 -> 0EF360 -> hookedCreateFontIndirectA.
// Keep 48px at both ends of the native 640px viewport.
inline float infoWidth(std::wstring_view a, std::wstring_view b, i18n::AppLang lang) {
    const auto longest = (std::max)(a.size(), b.size());
    if (longest <= 26 || unsigned(lang) >= std::size(i18n::locales)) {
        return infoScaleX;
    }

    struct MeasureCache {
        mbaa::font::NameDc canvas;
        std::optional<mbaa::font::NameDc::Font> font;
        i18n::AppLang fontLang{};
        std::wstring first, second;
        i18n::AppLang lang{};
        float scale = infoScaleX;
        bool hasCached = false;

        bool ensureFont(i18n::AppLang target) noexcept {
            if (!font || !font->ok() || fontLang != target) {
                font.reset();
                font.emplace(canvas, i18n::fontFace(target), 24, FW_NORMAL);
                fontLang = target;
            }
            return font && font->ok();
        }
    };

    static MeasureCache cache;
    if (cache.hasCached && cache.lang == lang && cache.first == a && cache.second == b) {
        return cache.scale;
    }
    int64_t width = int64_t((std::min)(longest, size_t(4096))) * 24;
    SIZE first{}, second{};
    const bool measured = a.size() <= 4096 && b.size() <= 4096 && cache.ensureFont(lang) &&
                          (a.empty() || cache.canvas.extent(a, first)) &&
                          (b.empty() || cache.canvas.extent(b, second));
    if (measured) {
        width = (std::max<int64_t>)(1, (std::max)(first.cx, second.cx));
    }
    const float scale = (std::min)(infoScaleX, 544.f / float(width + 4));
    if (measured) {
        cache.hasCached = false;
        cache.first.assign(a);
        cache.second.assign(b);
        cache.lang = lang;
        cache.scale = scale;
        cache.hasCached = true;
    }
    return scale;
}

inline void configureInfo(void* info, float width = infoScaleX) noexcept {
    if (!info) {
        return;
    }
    i18n::field<int>(info, 0xec) = infoLayer;
    i18n::field<int>(info, 0xf0) = infoCenter;
    i18n::field<int>(info, 0xf4) = infoHeight;
    i18n::field<float>(info, 0xf8) = width;
    i18n::field<float>(info, 0xfc) = infoScaleY;
}

inline std::string infoBytes(std::wstring_view line, i18n::AppLang lang) {
    if (line.empty() || line.size() > 4096 || unsigned(lang) >= std::size(i18n::locales)) {
        return {};
    }
    const UINT cp = i18n::codePage(lang);
    const auto normalizeChar = [cp](wchar_t c) noexcept -> wchar_t {
        if (c == L'\n' || c == L'\r' || c == L'\t') {
            return L' ';
        }
        if (cp == 932 && c == L'·') {
            return L'・';
        }
        if (((cp == 1251 || cp == 1252) && c == L'　') ||
            (cp == 1252 && (c == L'\u202F' || c == L'\u00A0'))) {
            return L' ';
        }
        return c;
    };
    std::wstring value;
    for (size_t i = 0; i < line.size(); ++i) {
        const wchar_t mapped = normalizeChar(line[i]);
        if (mapped != line[i]) {
            if (value.empty()) {
                value.assign(line);
            }
            value[i] = mapped;
        }
    }
    return mbaa::text::exactLegacy(value.empty() ? line : std::wstring_view(value), cp);
}

struct Information {
    std::string primary, secondary;
    float width = infoScaleX;
};

template <class Copy> inline bool applyInfo(void* info, const Information& text, Copy copy) {
    if (!info || !i18n::field<void*>(info, 0x84) || !i18n::field<void*>(info, 0x88)) {
        return false;
    }
    auto p = static_cast<BYTE*>(info);
    copy(p + 0x54, text.primary.c_str(), text.primary.size());
    copy(p + 0x6c, text.secondary.c_str(), text.secondary.size());
    configureInfo(info, text.width);
    i18n::field<int>(info, 0x50) = 1;
    return true;
}

// Screen 20 owns a separate nativeInfo, retired after the queue drains.
template <class Copy>
inline bool bindInfo(void* info, std::wstring_view primary, std::wstring_view secondary,
                     i18n::AppLang lang, Copy copy) noexcept {
    if (unsigned(lang) >= std::size(i18n::locales)) {
        return false;
    }
    try {
        Information text{infoBytes(primary, lang), infoBytes(secondary, lang)};
        if ((!primary.empty() && text.primary.empty()) ||
            (!secondary.empty() && text.secondary.empty())) {
            return false;
        }
        text.width = infoWidth(primary, secondary, lang);
        return applyInfo(info, text, copy);
    } catch (...) {
        i18n::report("Native Information unavailable");
        return false;
    }
}

inline bool drawCssInfo(void* info, std::wstring_view primary,
                        std::wstring_view secondary) noexcept {
    if (!bindInfo(info, primary, secondary, i18n::currentLang(), i18n::assign)) {
        return false;
    }
    i18n::updateInfo(info);
    i18n::host<void(__thiscall*)(void*)>(0x11ebe0)(info);
    return true;
}

// Rows live in the host's 0x68 submenu. Keep only the visible strings here,
// never a native row pointer or a texture that could survive a menu rebuild.
inline constexpr const char* tokens[] = {"\035SP0", "\035SP1", "\035SP2", "\035SP3", "\035SP4",
                                         "\035SP5", "\035SP6", "\035SP7", "\035SP8", "\035SP9"};

struct Window {
    std::wstring title, hint;

    struct Line {
        std::wstring text, context;
        bool enabled{};
        std::optional<Information> info;
    };

    std::optional<Information> fallback;

    std::array<Line, std::size(tokens)> lines;
    size_t first{}, used{}, selected{};
    bool right{}; // Right-side VS portrait active, including the list exit fade.
    i18n::AppLang language = i18n::currentLang();

    bool index(size_t row, size_t& result) const noexcept {
        if (row >= used || row >= lines.size() || !lines[row].enabled) {
            return false;
        }
        result = first + row;
        return true;
    }

    // Use the native two lines for context and selection. A current status
    // (playing track, quote text or error) may occupy the second line.
    std::wstring description(size_t row) const {
        if (row >= used || row >= lines.size() || hint.empty()) {
            return title;
        }
        const auto& line = lines[row].context.empty() ? lines[row].text : lines[row].context;
        return title.empty() ? line : title + L"  /  " + line;
    }

    std::wstring_view detailLine(size_t row) const noexcept {
        if (!hint.empty() || row >= used || row >= lines.size()) {
            return hint;
        }
        return lines[row].context.empty() ? lines[row].text : lines[row].context;
    }

    // Screen 25 rebinds the native strings each update. Cache only values,
    // never a host row, texture or Information pointer.
    void prepareInfo(size_t row, std::string encoded, const std::string* encodedHint = nullptr) {
        if (row >= lines.size()) {
            return;
        }
        auto& line = lines[row];
        const auto primary = description(row);
        const auto secondary = detailLine(row);
        Information text;
        if (hint.empty()) {
            if (!fallback) {
                return;
            }
            text.primary = fallback->primary;
            text.secondary = std::move(encoded);
        } else {
            text.primary = title.empty() ? std::move(encoded) : infoBytes(primary, language);
            text.secondary = encodedHint ? *encodedHint : infoBytes(secondary, language);
        }
        if ((!primary.empty() && text.primary.empty()) ||
            (!secondary.empty() && text.secondary.empty())) {
            return;
        }
        text.width = infoWidth(primary, secondary, language);
        line.info = std::move(text);
    }

    // 16x16 native draw, 3x supersampled. Reserve the full portrait column when active.
    Label label(size_t row, uint64_t epoch) const noexcept {
        if (row < used && row < lines.size() && detail::frame.epoch == epoch) {
            try {
                const int width = right ? 3 * portraitLabelWidth : 1632;
                if (auto g = detail::lookupCell(lines[row].text, width, 40, 48,
                                                mbaa::menu_font::defaultStyle(48), language)) {
                    return {&g->placement, &g->handle};
                }
            } catch (...) {
                i18n::report("Cannot prepare native menu row");
            }
        }
        return {};
    }

    // Invoke for this window's tokens before resolveLabel's stock byte path.
    // 12915E submits the row at 16x16. The host owns alpha and animation.
    std::optional<i18n::LabelResult> resolve(const i18n::LocaleSnapshot& snap,
                                             const char* key) const noexcept {
        if (!key || *key != '\035' || key[1] != 'S' || key[2] != 'P' || key[3] < '0' ||
            key[3] > '9' || key[4]) {
            return {};
        }
        const size_t row = key[3] - '0';
        if (row >= used) {
            return i18n::LabelResult{i18n::LabelKind::NativeBytes, ""};
        }
        if (language == snap.lang && snap.lang == i18n::currentLang()) {
            const auto sprite = label(row, snap.deviceEpoch);
            if (sprite.texture && sprite.placement) {
                return i18n::LabelResult{i18n::LabelKind::SpritePlacement, nullptr,
                                         sprite.placement, sprite.texture};
            }
        }
        return i18n::LabelResult{i18n::LabelKind::NativeBytes, "..."};
    }
};

inline Window menu;
} // namespace expui::skin
