#pragma once
#include "overlay.h"

namespace i18n {
inline constexpr DWORD fontSlots = 0x1CA9A0, fontEx = 0x1C4490, fontExEng = 0x1BF854;
inline constexpr DWORD netWords[] = {0x1B5A64, 0x1B672C};
inline constexpr const char* fontPaths[] = {"fontl.fnt", "fonts.fnt", "font.fnt"};

// Same layout as BitmapFont in font_cn.py. Validate before 113690 can
// derive a bitmap pointer from the fixed 0x7EFF-word index.
inline bool validBitmap(const void* data, uint64_t bytes) noexcept {
    constexpr unsigned bitmapOffset = 8 + 2 * 0x7EFF;
    if (!data || bytes < bitmapOffset) return false;
    auto raw = static_cast<const BYTE*>(data);
    WORD header[3];
    memcpy(header, raw, sizeof(header));
    const auto count = header[0], w = header[1], h = header[2];
    const auto group = raw[6], shades = raw[7];
    if (!count || !w || !h || !((group == 2 && shades == 4) || (group == 8 && shades == 0))) return false;
    const auto pixels = uint64_t(w) * h;
    if (pixels % group || bitmapOffset + pixels/group * count != bytes) return false;
    for (unsigned pos = 8; pos < bitmapOffset; pos += 2) {
        const unsigned id = raw[pos] | (raw[pos+1] << 8);
        if (id != 0xFFFF && id >= count) return false;
    }
    return true;
}

inline void* nativeBitmap(const char* path) {
    return host<void*(__fastcall*)(const char*)>(0x0769C0)(path);
}
inline void* nativeTexture(const char* path, DWORD a, DWORD b) {
    const auto fn = host<BYTE*>(0x119D30);
    void* result;
    __asm {
        push b
        push a
        mov ecx, path
        call fn
        add esp, 8
        mov result, eax
    }
    return result;
}
inline void* __fastcall stockBitmap(const char* path) {
    ScopedForceStock stock;
    return nativeBitmap(path);
}
inline void* __stdcall stockTextureImpl(const char* path, DWORD a, DWORD b) {
    ScopedForceStock stock;
    return nativeTexture(path, a, b);
}
// 119D30 has a register argument but the caller owns both stack arguments.
__declspec(naked) inline void stockTexture() {
    __asm {
        push [esp+8]
        push [esp+8]
        push ecx
        call stockTextureImpl
        ret
    }
}
inline void freeBitmap(void* data) { host<void(__cdecl*)(void*)>(0x12CF2D)(data); }
inline void freeTexture(void* wrapper) { host<void(__thiscall*)(void*)>(0x10E590)(wrapper); }
inline void recalcFonts(int index) { host<void(__fastcall*)(int)>(0x113690)(index); }
inline void freeNetTable(void* table) {
    host<void(__thiscall*)(void*, void*)>(0x07A070)(table, table);
}

struct FontHost {
    decltype(&nativeBitmap) bitmap = nativeBitmap;
    decltype(&nativeTexture) texture = nativeTexture;
    decltype(&freeBitmap) releaseBitmap = freeBitmap;
    decltype(&freeTexture) releaseTexture = freeTexture;
    decltype(&recalcFonts) recalc = recalcFonts;
    decltype(&freeNetTable) releaseTable = freeNetTable;
};

// Kept until shutdown so every already-queued draw can finish. Stock slot 3
// (English), slot 4 (unrelated) and the separate guarded 1BB5E8 are never owned.
class Resources {
    FontHost fn;
    void* stock[4]{};
    void* zh[3]{};
    void* original = nullptr;
    void* english = nullptr;
    void* chinese = nullptr;
    uint64_t device = 0;
    std::string fontSet;
    bool boundZh = false;
    bool borrowed(void* p) const {
        return std::find(std::begin(stock), std::end(stock), p) != std::end(stock) ||
               p == original || p == english;
    }
    void releaseExtras() noexcept {
        if (chinese && !borrowed(chinese)) fn.releaseTexture(chinese);
        chinese = nullptr;
        for (size_t i = 0; i < std::size(zh); ++i)
            if (zh[i] && !borrowed(zh[i]) && std::find(zh, zh+i, zh[i]) == zh+i)
                fn.releaseBitmap(zh[i]);
        std::fill(std::begin(zh), std::end(zh), nullptr);
        fontSet.clear();
    }
public:
    explicit Resources(FontHost hostFunctions = {}) : fn(hostFunctions) {}
    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;
    bool capture(uint64_t deviceEpoch) noexcept {
        if (original) return valid(deviceEpoch);
        for (unsigned i = 0; i < 4; ++i) {
            stock[i] = global<void*>(fontSlots + i * 4);
            if (!stock[i]) return false;
        }
        english = global<void*>(fontExEng);
        if (!english) return false;
        original = global<void*>(fontEx);
        device = deviceEpoch;
        return original != nullptr;
    }
    bool valid(uint64_t deviceEpoch) const noexcept {
        if (!original || device != deviceEpoch || global<void*>(fontExEng) != english ||
            global<void*>(fontEx) != (boundZh ? chinese : original)) return false;
        for (unsigned i = 0; i < 4; ++i)
            if (global<void*>(fontSlots + i*4) != (boundZh && i < 3 ? zh[i] : stock[i])) return false;
        return true;
    }
    // Called by Reset integration after wrappers were replaced and the old
    // references retired by the manager. Never Release stale wrapper addresses.
    bool refreshWrappers(uint64_t epoch, void* jp, void* en, void* cn) noexcept {
        if (!original || !jp || !en || jp == en || (chinese && !cn) || cn == jp || cn == en ||
            global<void*>(fontEx) != (boundZh ? cn : jp) || global<void*>(fontExEng) != en) return false;
        original = jp;
        english = en;
        chinese = cn;
        device = epoch;
        return true;
    }
    bool resetManaged(uint64_t epoch) noexcept {
        if (!original) return true;
        if (!valid(device)) return false;
        return refreshWrappers(epoch, original, english, chinese);
    }
    bool prepare(const Snapshot& next) {
        if (!capture(next->deviceEpoch) || global<BYTE>(0x1BB5E1)) return false;
        if (next->lang != AppLang::Zh) return true;
        if (!next->catalog) return false;
        ScopedResolveMode scope(next, "base");
        std::string id;
        uint64_t lengths[3]{};
        unsigned index = 0;
        for (auto path : fontPaths) {
            const auto r = resolve(*next, "base", path, Operation::PackCheck);
            if (!r.file || r.action != Action::Override || r.file->lang != "zh" ||
                r.file->encoding != "bitmap-zh" || r.file->font_set_id.empty() ||
                (!id.empty() && id != r.file->font_set_id)) return false;
            id = r.file->font_set_id;
            lengths[index++] = r.file->bytes;
        }
        const auto tex = resolve(*next, "base", "grp/fontex00.dds", Operation::PackCheck);
        if (tex.action != Action::Override || tex.file->lang != "zh") return false;
        if (chinese) return fontSet == id;
        fontSet = std::move(id);
        try {
            for (unsigned i = 0; i < 3; ++i) {
                zh[i] = fn.bitmap(fontPaths[i]);
                if (!zh[i] || borrowed(zh[i]) || std::find(zh, zh+i, zh[i]) != zh+i ||
                    !validBitmap(zh[i], lengths[i])) {
                    releaseExtras();
                    return false;
                }
            }
            chinese = fn.texture(".\\grp\\FontEx00", 0, 0);
            if (!chinese || borrowed(chinese)) { releaseExtras(); return false; }
        } catch (...) { releaseExtras(); throw; }
        return true;
    }
    // Under the publication barrier only. 113690 reads slot as well as ECX.
    bool bind(const LocaleSnapshot& next) noexcept {
        auto settings = global<void*>(0x1BB170);
        if (!settings || !valid(next.deviceEpoch) || (next.lang == AppLang::Zh && !chinese)) return false;
        boundZh = next.lang == AppLang::Zh;
        field<int>(settings, 0x17C) = next.nativeSlot;
        for (unsigned i = 0; i < 3; ++i) global<void*>(fontSlots + i*4) = boundZh ? zh[i] : stock[i];
        global<void*>(fontEx) = boundZh ? chinese : original;
        fn.recalc(0);
        return true;
    }
    // The caller must have drained network readers. Observe both loaded table
    // identities before commit. An unowned second table may not be discarded.
    bool invalidateNetwork(bool idle, void* ownedSecond) noexcept {
        if (!idle) return false;
        auto& a = global<void*>(netWords[0]+4);
        auto& b = global<void*>(netWords[1]+4);
        if (b && b != ownedSecond) return false;
        void* first = a;
        void* second = b;
        a = b = nullptr; // 07A0D0 will repopulate under the new snapshot
        if (first) fn.releaseTable(first);
        if (second && second != first) fn.releaseTable(second);
        return true;
    }
    void shutdown() noexcept {
        if (!original) return;
        if (!valid(device)) {
            report("Unexpected wrapper replacement before font shutdown");
            return; // never free a live or unregistered manager object
        }
        for (unsigned i = 0; i < 4; ++i) global<void*>(fontSlots + 4*i) = stock[i];
        global<void*>(fontEx) = original;
        global<void*>(fontExEng) = english;
        if (boundZh) fn.recalc(0);
        boundZh = false;
        releaseExtras();
        original = english = nullptr;
    }
};
inline Resources resources;
inline void (*afterFonts)() noexcept = nullptr;
inline void (*beforeFontsReleased)() noexcept = nullptr;
inline void captureStartupFonts() noexcept {
    if (afterFonts) return afterFonts();
    try {
        const auto snapshot = current();
        if (!resources.prepare(snapshot) || !resources.bind(*snapshot))
            report("Startup font bank unavailable");
    } catch (...) { report("Startup font preparation failed"); }
}
inline void restoreStockFonts() noexcept {
    if (beforeFontsReleased) beforeFontsReleased();
    resources.shutdown();
}
inline BYTE* startupResume = image + 0x074FE6;
inline BYTE* apmOne = image + 0x1BC368;
inline BYTE* textureShutdownResume = image + 0x0750DE;
inline BYTE* bitmapShutdownResume = image + 0x075272;
inline BYTE* englishTextureSlot = image + fontExEng;
inline BYTE* bitmapBase = image + fontSlots;
__declspec(naked) inline void afterStockLoad() {
    MBAACC_SAVE_STATE
    __asm mov eax, [apmOne]
    __asm mov dword ptr [eax], 0
    __asm call captureStartupFonts
    MBAACC_RESTORE_STATE
    __asm jmp [startupResume]
}
__declspec(naked) inline void beforeTextureShutdown() {
    MBAACC_SAVE_STATE
    __asm call restoreStockFonts
    MBAACC_RESTORE_STATE
    __asm mov ecx, [englishTextureSlot]
    __asm mov ecx, [ecx]
    __asm jmp [textureShutdownResume]
}
__declspec(naked) inline void beforeBitmapShutdown() {
    MBAACC_SAVE_STATE
    __asm call restoreStockFonts
    MBAACC_RESTORE_STATE
    __asm mov esi, [bitmapBase]
    __asm jmp [bitmapShutdownResume]
}
inline const Hook resourceHooks[] = {
    call(0x074F2A, 0x0769C0, stockBitmap), call(0x074F39, 0x0769C0, stockBitmap),
    call(0x074F48, 0x0769C0, stockBitmap), call(0x074F57, 0x0769C0, stockBitmap),
    call(0x074F6D, 0x119D30, stockTexture), call(0x074F80, 0x119D30, stockTexture),
    jump(0x074FDC, 10, afterStockLoad), jump(0x0750D8, 6, beforeTextureShutdown),
    jump(0x07526D, 5, beforeBitmapShutdown)
};
} // namespace i18n
