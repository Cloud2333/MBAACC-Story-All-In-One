#pragma once
// GDI font & glyph localization hooks: multibyte character boundaries, per-locale
// fallback font chains, HFONT tracking, single-pass glyph outline resolution, and
// safe glyph bitmap reads.
#include "../core/utf8.h"
#include "../core/font_runtime.h"
#include "api.h"
#include <intrin.h>
#include <map>
#include <mutex>
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

namespace i18n {
// --- Multibyte boundaries & glyph decoding ---
inline unsigned charBytes(AppLang lang, const BYTE* p) noexcept {
    if (!p || !*p) return 0;
    if (isExtendedBitmapLang(lang)) return 1;
    if (lang == AppLang::Kor) {
        if (*p < 0x81 || *p > 0xFE) return 1;
        const BYTE t = p[1];
        return ((t >= 0x41 && t <= 0x5A) || (t >= 0x61 && t <= 0x7A) ||
                (t >= 0x81 && t <= 0xFE)) ? 2 : 1;
    }
    const bool gbk = lang == AppLang::Zh;
    const BYTE end = gbk ? 0xFE : 0xFC;
    if (*p < 0x81 || *p > end || (!gbk && *p >= 0xA0 && *p < 0xE0)) return 1;
    return p[1] >= 0x40 && p[1] != 0x7F && p[1] <= end ? 2 : 1;
}
inline unsigned __stdcall boundary(const BYTE* p) noexcept {
    if (p && p[0] == '\\' && !p[1]) return 3; // unmatched escape, render a replacement
    return charBytes(currentLang(), p);
}
inline bool decodeGlyph(AppLang lang, UINT u, wchar_t& glyph) {
    if (u < 0x80u) {
        glyph = static_cast<wchar_t>(u);
        return true;
    }
    const bool single = u <= 0xFF || (u & 0xFFFFFF00u) == 0xFFFFFF00u;
    if (!single && u > 0xFFFF) return false;
    const char bytes[] = {static_cast<char>(u >> 8), static_cast<char>(u)};
    return MultiByteToWideChar(codePage(lang), MB_ERR_INVALID_CHARS,
                               bytes + int(single), single ? 1 : 2, &glyph, 1) == 1;
}
using mbaa::text::wideText;

// --- Locale font chains & face discovery ---
struct Faces {
    BYTE charset;
    std::array<const wchar_t*, 4> family;
};
inline constexpr Faces faces(AppLang lang) noexcept {
    switch (lang) {
    case AppLang::Zh:
        return {GB2312_CHARSET, {L"Microsoft YaHei UI", L"Microsoft YaHei", L"SimHei", L"SimSun"}};
    case AppLang::Eng:
        return {DEFAULT_CHARSET, {L"Segoe UI", L"Yu Gothic UI", L"Yu Gothic", L"MS Gothic"}};
    case AppLang::Kor:
        return {HANGEUL_CHARSET, {L"Malgun Gothic", L"Gulim", L"Dotum", nullptr}};
    case AppLang::Rus:
        return {RUSSIAN_CHARSET, {L"Segoe UI", L"Arial", L"Tahoma", nullptr}};
    case AppLang::Fra:
    case AppLang::Spa:
        return {ANSI_CHARSET, {L"Segoe UI", L"Arial", L"Tahoma", nullptr}};
    default:
        return {SHIFTJIS_CHARSET, {L"Yu Gothic UI", L"Yu Gothic", L"MS Gothic", nullptr}};
    }
}
inline constexpr AppLang effectiveFaceLang(AppLang lang, bool unnamed) noexcept {
    // An unnamed outline DC is also used as a raw CP932 glyph-index source.
    // Its fallback face must cover Japanese even for English fullwidth text.
    return unnamed && lang == AppLang::Eng ? AppLang::Jpn : lang;
}
inline int CALLBACK foundFace(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) {
    *reinterpret_cast<bool*>(found) = true;
    return 0;
}
inline void setFaceName(LOGFONTW& font, const wchar_t* face) noexcept {
    ZeroMemory(font.lfFaceName, sizeof(font.lfFaceName));
    if (face) wcsncpy_s(font.lfFaceName, face, _TRUNCATE);
}
inline unsigned installedFacesMask(AppLang lang) noexcept {
    static std::atomic<unsigned> cached[std::size(locales)]{};
    const size_t idx = static_cast<unsigned>(lang) < std::size(locales) ? static_cast<size_t>(lang) : 0u;
    if (const unsigned hit = cached[idx].load(std::memory_order_acquire)) return hit;
    const auto choices = faces(lang);
    unsigned mask = 0x80u;
    if (HDC dc = GetDC(nullptr)) {
        LOGFONTW probe{};
        probe.lfCharSet = choices.charset;
        for (size_t i = 0; i < choices.family.size() && choices.family[i]; ++i) {
            setFaceName(probe, choices.family[i]);
            bool found = false;
            EnumFontFamiliesExW(dc, &probe, foundFace, reinterpret_cast<LPARAM>(&found), 0);
            if (found) mask |= (1u << i);
        }
        ReleaseDC(nullptr, dc);
        cached[idx].store(mask, std::memory_order_release);
    }
    return mask;
}
inline const wchar_t* preferredFace(AppLang lang) noexcept {
    const auto choices = faces(lang);
    const unsigned mask = installedFacesMask(lang);
    for (size_t i = 0; i < choices.family.size() && choices.family[i]; ++i)
        if (mask & (1u << i)) return choices.family[i];
    return choices.family.front();
}

inline void applyPreferredFace(LOGFONTW& font, AppLang faceLang) noexcept {
    font.lfCharSet = faces(faceLang).charset;
    setFaceName(font, preferredFace(faceLang));
}

inline mbaa::font::Face fontFace(AppLang lang) noexcept {
    static constexpr const wchar_t* tags[] = {L"ja-JP", L"en-US", L"zh-CN", L"ko-KR",
                                              L"ru-RU", L"fr-FR", L"es-ES"};
    static_assert(std::size(tags) == std::size(locales));
    const size_t idx = static_cast<unsigned>(lang) < std::size(tags) ? static_cast<size_t>(lang) : 0u;
    return {preferredFace(lang), faces(lang).charset, tags[idx]};
}

// --- GDI font tracking & GetTextMetricsA hook ---
struct FontRecord {
    AppLang lang;
    uint64_t generation;
    LOGFONTW font;
    bool unnamed = false;
};
struct PendingFont {
    HFONT handle = nullptr;
    uint64_t generation = 0;
};
inline std::mutex fontLock;
inline uint64_t nextFontGeneration = 1;
inline std::map<HFONT, FontRecord> fontRecords;
inline thread_local PendingFont pendingMetrics{};
inline bool lookupFont(HFONT handle, FontRecord& record) {
    std::lock_guard<std::mutex> lock(fontLock);
    auto it = fontRecords.find(handle);
    if (it == fontRecords.end()) return false;
    record = it->second;
    return true;
}
// A per-thread cache retains the same replacement/fallback font across calls.
// Never delete a font while it is selected into a host DC.
struct FallbackFont {
    LOGFONTW key{};
    HFONT handle{};
    FallbackFont() = default;
    FallbackFont(const FallbackFont&) = delete;
    FallbackFont& operator=(const FallbackFont&) = delete;
    ~FallbackFont() { if (handle) DeleteObject(handle); }
    HFONT get(const LOGFONTW& font) {
        if (!handle || memcmp(&key, &font, sizeof(key))) {
            if (handle) DeleteObject(handle);
            key = font;
            handle = CreateFontIndirectW(&key);
        }
        return handle;
    }
};
inline HFONT WINAPI hookedCreateFontIndirectA(const LOGFONTA* source) noexcept {
    if (!source) return nullptr;
    FontRecord record{currentLang(), 0, {}, source->lfFaceName[0] == '\0'};
    auto& font = record.font;
    static_assert(offsetof(LOGFONTW, lfFaceName) == offsetof(LOGFONTA, lfFaceName));
    memcpy(&font, source, offsetof(LOGFONTA, lfFaceName));
    const auto faceLang = effectiveFaceLang(record.lang, record.unnamed);
    applyPreferredFace(font, faceLang);
    HFONT handle = CreateFontIndirectW(&font);
    if (handle) {
        try {
            std::lock_guard<std::mutex> lock(fontLock);
            record.generation = nextFontGeneration++;
            fontRecords[handle] = record;
            pendingMetrics = {handle, record.generation};
        } catch (...) { DeleteObject(handle); return nullptr; }
    }
    return handle;
}
inline BOOL WINAPI hookedDeleteObject(HGDIOBJ object) {
    if (GetObjectType(object) != OBJ_FONT) return DeleteObject(object);
    std::lock_guard<std::mutex> lock(fontLock);
    if (!DeleteObject(object)) return FALSE;
    if (pendingMetrics.handle == object) pendingMetrics = {};
    fontRecords.erase(static_cast<HFONT>(object));
    return TRUE;
}
class SelectFont {
    HDC dc;
    HGDIOBJ saved;
public:
    SelectFont(HDC target, HFONT font) : dc(target), saved(font ? SelectObject(dc, font) : nullptr) {}
    SelectFont(HDC target, const PendingFont& pending) : dc(target), saved(nullptr) {
        if (!pending.handle) return;
        std::lock_guard<std::mutex> lock(fontLock);
        const auto it = fontRecords.find(pending.handle);
        if (it != fontRecords.end() && it->second.generation == pending.generation &&
            GetObjectType(pending.handle) == OBJ_FONT)
            saved = SelectObject(dc, pending.handle);
    }
    bool ok() const { return saved && saved != HGDI_ERROR; }
    SelectFont(const SelectFont&) = delete;
    SelectFont& operator=(const SelectFont&) = delete;
    ~SelectFont() { if (ok()) SelectObject(dc, saved); }
};
inline BYTE metricByte(UINT cp, WCHAR c, BYTE fallback) {
    char b{};
    BOOL substituted{};
    return WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, &c, 1, &b, 1, nullptr, &substituted) == 1 &&
           !substituted ? static_cast<BYTE>(b) : fallback;
}
inline BOOL WINAPI hookedGetTextMetricsA(HDC dc, TEXTMETRICA* out) {
    if (!out) return FALSE;
    PendingFont pending{};
    if (_ReturnAddress() == image + 0x0EF485) {
        pending = pendingMetrics;
        pendingMetrics = {};
    }
    SelectFont temporary(dc, pending);
    FontRecord record{};
    if (!lookupFont(static_cast<HFONT>(GetCurrentObject(dc, OBJ_FONT)), record))
        return GetTextMetricsA(dc, out);
    // A host DC may outlive a language switch. Match the family used by
    // glyph rendering for this snapshot without replacing the host's HFONT.
    const auto lang = currentLang();
    const auto faceLang = effectiveFaceLang(lang, record.unnamed);
    HFONT replacement = nullptr;
    if (effectiveFaceLang(record.lang, record.unnamed) != faceLang) {
        applyPreferredFace(record.font, faceLang);
        static thread_local FallbackFont metricsCache;
        replacement = metricsCache.get(record.font);
        if (!replacement) return FALSE;
    }
    SelectFont target(dc, replacement);
    if (replacement && !target.ok()) return FALSE;
    TEXTMETRICW m{};
    if (!GetTextMetricsW(dc, &m)) return FALSE;
    TEXTMETRICA a{};
    static_assert(offsetof(TEXTMETRICA, tmFirstChar) == offsetof(TEXTMETRICW, tmFirstChar));
    static_assert(sizeof(a) == 0x38);
    memcpy(&a, &m, offsetof(TEXTMETRICA, tmFirstChar));
    const auto cp = codePage(lang);
    a.tmFirstChar = metricByte(cp, m.tmFirstChar, 0);
    a.tmLastChar = metricByte(cp, m.tmLastChar, 0xFF);
    a.tmDefaultChar = metricByte(cp, m.tmDefaultChar, '?');
    a.tmBreakChar = metricByte(cp, m.tmBreakChar, ' ');
    a.tmItalic = m.tmItalic;
    a.tmUnderlined = m.tmUnderlined;
    a.tmStruckOut = m.tmStruckOut;
    a.tmPitchAndFamily = m.tmPitchAndFamily;
    a.tmCharSet = m.tmCharSet;
    *out = a;
    return TRUE;
}

// --- Single-pass glyph resolution & bitmap hooks ---
inline bool containsGlyph(HDC dc, wchar_t glyph) {
    WORD index{};
    return GetGlyphIndicesW(dc, &glyph, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == 1 &&
           index != 0xFFFF && index != 0;
}
// Single-pass DC + glyph resolution shared by GetGlyphOutlineA and readGlyphBitmap,
// eliminating duplicate snapshot/mutex/map/GetGlyphIndicesW work across size and fill passes.
class ScopedGlyphDc {
    HDC dc_ = nullptr;
    HGDIOBJ saved_ = nullptr;
    wchar_t glyph_ = 0;
    bool ok_ = false;
public:
    ScopedGlyphDc(HDC dc, AppLang lang, UINT u) : dc_(dc) {
        if (!dc) return;
        if (!decodeGlyph(lang, u, glyph_)) {
            report("Invalid UI glyph code");
            glyph_ = L'\xFFFD';
        }
        const auto selected = static_cast<HFONT>(GetCurrentObject(dc, OBJ_FONT));
        if (!selected) return;
        FontRecord record{};
        const bool knownFont = lookupFont(selected, record);
        const auto faceLang = knownFont ? effectiveFaceLang(lang, record.unnamed) : lang;
        bool checkedOriginal = !knownFont || effectiveFaceLang(record.lang, record.unnamed) == faceLang;
        if (checkedOriginal && containsGlyph(dc, glyph_)) {
            ok_ = true;
            return;
        }
        if (!knownFont && !GetObjectW(selected, sizeof(record.font), &record.font)) return;
        const auto chain = faces(faceLang);
        const unsigned mask = installedFacesMask(faceLang);
        const auto original = record.font;
        const bool sameCharset = original.lfCharSet == chain.charset;
        record.font.lfCharSet = chain.charset;
        static thread_local FallbackFont cache[4];
        for (size_t i = 0; i < chain.family.size() && chain.family[i]; ++i) {
            if ((mask & 0x0Fu) && !(mask & (1u << i))) continue;
            if (sameCharset && !_wcsnicmp(original.lfFaceName, chain.family[i], LF_FACESIZE)) {
                if (!checkedOriginal && containsGlyph(dc, glyph_)) {
                    ok_ = true;
                    return;
                }
                checkedOriginal = true;
                continue;
            }
            setFaceName(record.font, chain.family[i]);
            HFONT candidate = cache[i].get(record.font);
            if (!candidate) continue;
            HGDIOBJ prev = SelectObject(dc, candidate);
            if (!prev || prev == HGDI_ERROR) continue;
            if (containsGlyph(dc, glyph_)) {
                saved_ = prev;
                ok_ = true;
                return;
            }
            SelectObject(dc, prev);
        }
        if (!checkedOriginal && containsGlyph(dc, glyph_)) {
            ok_ = true;
            return;
        }
        report("Missing glyph in selected and fallback fonts");
        glyph_ = L'?';
        ok_ = true;
    }
    ~ScopedGlyphDc() {
        if (saved_) SelectObject(dc_, saved_);
    }
    ScopedGlyphDc(const ScopedGlyphDc&) = delete;
    ScopedGlyphDc& operator=(const ScopedGlyphDc&) = delete;
    bool ok() const noexcept { return ok_; }
    wchar_t glyph() const noexcept { return glyph_; }
};
inline DWORD WINAPI hookedGetGlyphOutlineA(HDC dc, UINT u, UINT format, GLYPHMETRICS* gm,
                                            DWORD size, void* buffer, const MAT2* matrix) {
    if (!gm) return GDI_ERROR;
    *gm = {};
    if (format & GGO_GLYPH_INDEX) return GetGlyphOutlineW(dc, u, format, gm, size, buffer, matrix);
    ScopedGlyphDc resolved(dc, currentLang(), u);
    if (!resolved.ok()) return GDI_ERROR;
    return GetGlyphOutlineW(dc, resolved.glyph(), format, gm, size, buffer, matrix);
}

using GlyphAllocate = void*(__cdecl*)(size_t);
using GlyphFree = void(__cdecl*)(void*);
inline DWORD readGlyphBitmap(void* font, UINT u, GLYPHMETRICS* gm, void** out,
                             GlyphAllocate alloc, GlyphFree release) {
    if (!out) return 0;
    *out = nullptr;
    if (!font || !gm || !alloc || !release) return 0;
    *gm = {};
    const UINT format = field<int>(font, 0x14) ? GGO_GRAY8_BITMAP : GGO_BITMAP;
    const auto dc = field<HDC>(font, 0x0C);
    const auto matrix = &field<MAT2>(font, 0x24);
    ScopedGlyphDc resolved(dc, currentLang(), u);
    if (!resolved.ok()) return 0;
    const DWORD bytes = GetGlyphOutlineW(dc, resolved.glyph(), format, gm, 0, nullptr, matrix);
    if (bytes == GDI_ERROR || !bytes || !gm->gmBlackBoxY || !gm->gmBlackBoxX ||
        bytes > 16 * 1024 * 1024 || gm->gmBlackBoxX > 16384) return 0;
    const DWORD stride = format == GGO_BITMAP ? (gm->gmBlackBoxX + 31) / 32 * 4 :
                                             (gm->gmBlackBoxX + 3) & ~3u;
    if (uint64_t(stride) * gm->gmBlackBoxY != bytes) return 0;
    void* bits = alloc(bytes);
    if (!bits) return 0;
    if (GetGlyphOutlineW(dc, resolved.glyph(), format, gm, bytes, bits, matrix) != bytes) {
        release(bits);
        return 0;
    }
    *out = bits;
    return bytes;
}
inline DWORD __fastcall safeGlyphBitmap(void* font, void*, UINT u, GLYPHMETRICS* gm, void** out) {
    return readGlyphBitmap(font, u, gm, out, host<GlyphAllocate>(0x12E9E0), host<GlyphFree>(0x12E979));
}
// --- Native x86 boundary trampolines & hook table ---
inline BYTE* drawOne = image + 0x0EF0BD;
inline BYTE* drawTwo = image + 0x0EF071;
inline BYTE* measureOne = image + 0x0EF4F6;
inline BYTE* measureTwo = image + 0x0EF4E3;
inline BYTE* skipBitmap = image + 0x0EF79D;
inline BYTE* monoBitmap = image + 0x0EF67E;
inline BYTE* grayBitmap = image + 0x0EF671;
__declspec(naked) inline void drawBoundary() {
    MBAACC_SAVE_STATE
    __asm push edx
    __asm call boundary
    __asm cmp eax, 3
    __asm jne regular
    __asm mov dword ptr [ebp+24], 3Fh
    __asm mov byte ptr [ebp+28], 3Fh
    __asm regular:
    __asm cmp eax, 2
    __asm je two
    MBAACC_RESTORE_STATE
    __asm jmp [drawOne]
    __asm two:
    MBAACC_RESTORE_STATE
    __asm jmp [drawTwo]
}
__declspec(naked) inline void measureBoundary() {
    MBAACC_SAVE_STATE
    __asm push ecx
    __asm call boundary
    __asm cmp eax, 3
    __asm jne regular
    __asm mov dword ptr [ebp+20], 3Fh
    __asm mov byte ptr [ebp+28], 3Fh
    __asm regular:
    __asm cmp eax, 2
    __asm je two
    MBAACC_RESTORE_STATE
    __asm jmp [measureOne]
    __asm two:
    MBAACC_RESTORE_STATE
    __asm jmp [measureTwo]
}
__declspec(naked) inline void bitmapGuard() {
    __asm {
        cmp dword ptr [ebp-20h], 0
        je skipEmptyOutline
        cmp dword ptr [ebp-14h], 0
        je skipEmptyOutline
        cmp dword ptr [esi+14h], 0
        je mono
        jmp [grayBitmap]
    mono:
        jmp [monoBitmap]
    skipEmptyOutline:
        jmp [skipBitmap]
    }
}
inline const Hook gdiHooks[] = {
    jump(0x0EF061, 16, drawBoundary), jump(0x0EF4D3, 16, measureBoundary),
    pointer(0x16B018, hookedCreateFontIndirectA), pointer(0x16B014, hookedGetTextMetricsA),
    pointer(0x16B01C, hookedGetGlyphOutlineA), pointer(0x16B028, hookedDeleteObject),
    jump(0x0EF7E0, 6, safeGlyphBitmap), jump(0x0EF66B, 6, bitmapGuard)
};
} // namespace i18n
