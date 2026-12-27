#pragma once
#include "overlay.h"
#include <new>

namespace i18n {
inline constexpr DWORD fontSlots = 0x1CA9A0, fontEx = 0x1C4490, fontExEng = 0x1BF854;
inline constexpr DWORD netWords[] = {0x1B5A64, 0x1B672C};
inline constexpr const char* fontPaths[] = {"fontl.fnt", "fonts.fnt", "font.fnt"};
inline constexpr const char* engFontPath = "fontl_eng.fnt";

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
    // 10DC00 divides the row width before the two signed 32-bit multiplies.
    if (w % group || (uint64_t(w) * h) % group) return false;
    const auto bitmapBytes = uint64_t(w / group) * h * count;
    if (bitmapBytes > INT32_MAX - bitmapOffset || bitmapOffset + bitmapBytes != bytes) return false;
    for (unsigned pos = 8; pos < bitmapOffset; pos += 2) {
        const unsigned id = raw[pos] | (raw[pos+1] << 8);
        if (id != 0xFFFF && id >= count) return false;
    }
    return true;
}

inline bool validExtendedBitmap(const void* data, uint64_t bytes) noexcept {
    constexpr uint64_t trailer = 24 + 0x7EFF;
    if (bytes < trailer || bytes > SIZE_MAX || !validBitmap(data, bytes - trailer)) return false;
    const auto* ext = static_cast<const BYTE*>(data) + static_cast<size_t>(bytes - trailer);
    return memcmp(ext, "FNT MAKE EX", 12) == 0 &&
           readUnaligned<uint32_t>(ext + 16) == 1u && readUnaligned<uint32_t>(ext + 20) == 24u;
}

inline constexpr size_t extendedAdvanceTableBytes = 0x7EFF;
inline constexpr size_t extendedAdvanceSlots = 0x10000;

// MBAA.exe 0x50DC00 reads advance_base[(code + 0x7F00) & 0xFFFF] before handling
// newlines (\r\n -> 0x0D0A -> slot 0x8C0A = 35850 >= 32511). Pad validated
// extended banks with a zeroed tail covering all 65,536 16-bit slots.
inline size_t extendedBitmapAllocSize(size_t fileSize) noexcept {
    if (fileSize < extendedAdvanceTableBytes) return fileSize;
    const size_t advanceTableOffset = fileSize - extendedAdvanceTableBytes;
    return std::max<size_t>(fileSize, advanceTableOffset + extendedAdvanceSlots);
}

// The startup audit and live switches must accept the same set of files.
struct FontFiles {
    const FileRecord* slots[std::size(fontPaths)]{};
    const char* encoding = nullptr;
    size_t count = 0;
    bool extended = false;
    bool validate(const void* data, uint64_t bytes) const noexcept {
        return extended ? validExtendedBitmap(data, bytes) : validBitmap(data, bytes);
    }
    bool resolveFor(const LocaleSnapshot& next) {
        if (!isLocalizedSpriteLang(next.lang) || !next.catalog) return false;
        const char* lang = locales[int(next.lang)];
        extended = next.lang == AppLang::Rus;
        encoding = extended ? "bitmap-rus" : next.lang == AppLang::Kor ? "bitmap-kor" : "bitmap-zh";
        count = extended ? 1 : std::size(fontPaths);
        for (size_t i = 0; i < count; ++i) {
            const auto r = resolve(next, "base", extended ? engFontPath : fontPaths[i], Operation::PackCheck);
            if (r.action != Action::Override || !r.file || r.file->lang != lang ||
                r.file->encoding != encoding || r.file->font_set_id.empty() ||
                (i && slots[0]->font_set_id != r.file->font_set_id)) return false;
            slots[i] = r.file;
        }
        const auto path = extended ? "grp/fontex00_eng.dds" : "grp/fontex00.dds";
        const auto tex = resolve(next, "base", path, Operation::PackCheck);
        return tex.action == Action::Override && tex.file && tex.file->lang == lang;
    }
};

inline void* nativeBitmap(const char* path) {
    return host<void*(__fastcall*)(const char*)>(0x0769C0)(path);
}
__declspec(noinline) inline void* nativeTexture(const char* path, DWORD a, DWORD b) {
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
// Only the extra localized banks are allocated here. Stock banks stay host-owned.
inline void* allocateBitmap(size_t bytes) { return new (std::nothrow) uint8_t[bytes](); }
inline void freeBitmap(void* data) { delete[] static_cast<uint8_t*>(data); }
inline void freeTexture(void* wrapper) { host<void(__thiscall*)(void*)>(0x10E590)(wrapper); }
inline void recalcFonts(int index) { host<void(__fastcall*)(int)>(0x113690)(index); }
inline void freeNetTable(void* table) {
    host<void(__thiscall*)(void*, void*)>(0x07A070)(table, table);
}

struct FontHost {
    decltype(&allocateBitmap) allocate = allocateBitmap;
    decltype(&nativeTexture) texture = nativeTexture;
    decltype(&freeBitmap) releaseBitmap = freeBitmap;
    decltype(&freeTexture) releaseTexture = freeTexture;
    decltype(&recalcFonts) recalc = recalcFonts;
    decltype(&freeNetTable) releaseTable = freeNetTable;
};

// Keep localized banks until shutdown so queued draws can finish. The host
// retains ownership of the four stock bitmaps and both stock texture wrappers.
class Resources {
    FontHost fn;
    void* stock[4]{};
    void* original = nullptr;
    void* english = nullptr;
    void* zh[3]{};
    void* chinese = nullptr;
    void* kor[3]{};
    void* korean = nullptr;
    void* rus = nullptr;
    void* russian = nullptr;
    std::shared_ptr<const Catalog> zhCatalog, korCatalog, rusCatalog;
    uint64_t device = 0;
    AppLang boundLang = AppLang::Jpn;

    struct Bank {
        void** slots;
        size_t count;
        void*& texture;
        std::shared_ptr<const Catalog>& catalog;
    };
    Bank bank(AppLang lang) noexcept {
        if (lang == AppLang::Rus) return {&rus, 1, russian, rusCatalog};
        if (lang == AppLang::Kor) return {kor, std::size(kor), korean, korCatalog};
        return {zh, std::size(zh), chinese, zhCatalog};
    }
    void* bitmap(AppLang lang, unsigned i) const noexcept {
        if (i == 3) return lang == AppLang::Rus ? rus : stock[3];
        return lang == AppLang::Zh ? zh[i] : lang == AppLang::Kor ? kor[i] : stock[i];
    }
    void* cjkTexture(AppLang lang) const noexcept {
        return lang == AppLang::Zh ? chinese : lang == AppLang::Kor ? korean : original;
    }
    void* extendedTexture(AppLang lang) const noexcept {
        return lang == AppLang::Rus ? russian : english;
    }
    bool borrowedOrOwned(void* p) const noexcept {
        return p == original || p == english || p == chinese || p == korean || p == russian || p == rus ||
               std::find(std::begin(stock), std::end(stock), p) != std::end(stock) ||
               std::find(std::begin(zh), std::end(zh), p) != std::end(zh) ||
               std::find(std::begin(kor), std::end(kor), p) != std::end(kor);
    }
    void releaseBank(Bank b) noexcept {
        if (b.texture) fn.releaseTexture(b.texture);
        b.texture = nullptr;
        for (size_t i = 0; i < b.count; ++i) {
            if (b.slots[i]) fn.releaseBitmap(b.slots[i]);
            b.slots[i] = nullptr;
        }
        b.catalog.reset();
    }
    // 113690 skips the extended descriptor at 3CE49C unless the native slot is 1.
    // Refresh it while slot 3 still has a live owner, then restore slot-0 metrics.
    void recalcExtendedSlot(void* settings, int finalSlot) noexcept {
        auto& slot = field<int>(settings, 0x17C);
        slot = 1;
        fn.recalc(0);
        slot = finalSlot;
        if (slot == 0) fn.recalc(0);
    }
    void releaseExtras() noexcept {
        for (auto lang : {AppLang::Zh, AppLang::Kor, AppLang::Rus}) releaseBank(bank(lang));
    }
    bool loadBank(Bank b, const FontFiles& files) {
        if (b.count != files.count) return false;
        for (size_t i = 0; i < b.count; ++i) {
            // Validate exactly what will be bound. Never adopt an aliased pointer,
            // even transiently, since failure cleanup owns every populated slot.
            const auto& record = *files.slots[i];
            FileHandle file{CreateFileW(record.physical.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
            LARGE_INTEGER size{};
            if (!GetFileSizeEx(file.value, &size) || size.QuadPart <= 0 || size.HighPart ||
                size.LowPart != record.bytes) return false;
            const size_t fileSize = size.LowPart;
            if (files.extended) {
                std::vector<uint8_t> raw(fileSize);
                DWORD bytes = 0;
                if (!ReadFile(file.value, raw.data(), size.LowPart, &bytes, nullptr) ||
                    bytes != size.LowPart || !files.validate(raw.data(), bytes)) return false;
                const size_t allocSize = extendedBitmapAllocSize(fileSize);
                void* data = fn.allocate(allocSize);
                if (!data || borrowedOrOwned(data)) return false;
                b.slots[i] = data;
                memcpy(data, raw.data(), fileSize);
                if (allocSize > fileSize)
                    memset(static_cast<uint8_t*>(data) + fileSize, 0, allocSize - fileSize);
            } else {
                void* data = fn.allocate(fileSize);
                if (!data || borrowedOrOwned(data)) return false;
                b.slots[i] = data;
                DWORD bytes = 0;
                if (!ReadFile(file.value, data, size.LowPart, &bytes, nullptr) ||
                    bytes != size.LowPart || !files.validate(data, bytes)) return false;
            }
        }
        void* tex = fn.texture(files.extended ? ".\\grp\\FontEx00_eng" : ".\\grp\\FontEx00", 0, 0);
        if (!tex || borrowedOrOwned(tex)) return false;
        b.texture = tex;
        return true;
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
        if (!original || device != deviceEpoch || global<void*>(fontEx) != cjkTexture(boundLang) ||
            global<void*>(fontExEng) != extendedTexture(boundLang)) return false;
        for (unsigned i = 0; i < std::size(stock); ++i)
            if (global<void*>(fontSlots + i * 4) != bitmap(boundLang, i)) return false;
        return true;
    }
    bool resetManaged(uint64_t epoch) noexcept {
        if (!original) return true;
        if (!valid(device)) return false;
        void* textures[] = {original, english, chinese, korean, russian};
        for (auto it = std::begin(textures); it != std::end(textures); ++it)
            if (*it && std::find(textures, it, *it) != it) return false;
        device = epoch;
        return true;
    }
    bool prepare(const Snapshot& next) {
        if (!next || !capture(next->deviceEpoch) || global<BYTE>(0x1BB5E1)) return false;
        if (!isLocalizedSpriteLang(next->lang)) return true;
        if (!next->catalog) return false;
        ScopedResolveMode scope(next, "base");
        auto b = bank(next->lang);
        // Pin the immutable catalog whose entire bitmap set and texture were validated.
        if (b.texture) return b.catalog == next->catalog;
        FontFiles files;
        if (!files.resolveFor(*next)) return false;
        try {
            if (loadBank(b, files)) {
                b.catalog = next->catalog;
                return true;
            }
        } catch (...) { releaseBank(b); throw; }
        releaseBank(b);
        return false;
    }
    // Under the publication barrier only. Recalculate after both banks and
    // the native slot have changed, including same-slot switches (Eng/Rus).
    bool bind(const LocaleSnapshot& next) noexcept {
        auto settings = global<void*>(0x1BB170);
        if (!settings || !valid(next.deviceEpoch)) return false;
        if (isLocalizedSpriteLang(next.lang)) {
            const auto b = bank(next.lang);
            if (!b.texture || b.catalog != next.catalog) return false;
        }
        const bool leavingRus = boundLang == AppLang::Rus && next.nativeSlot == 0;
        boundLang = next.lang;
        for (unsigned i = 0; i < std::size(stock); ++i)
            global<void*>(fontSlots + i * 4) = bitmap(boundLang, i);
        global<void*>(fontEx) = cjkTexture(boundLang);
        global<void*>(fontExEng) = extendedTexture(boundLang);
        if (leavingRus) recalcExtendedSlot(settings, next.nativeSlot);
        else {
            field<int>(settings, 0x17C) = next.nativeSlot;
            fn.recalc(0);
        }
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
        auto* settings = global<void*>(0x1BB170);
        const int prevSlot = settings ? field<int>(settings, 0x17C) : 0;
        for (unsigned i = 0; i < 4; ++i) global<void*>(fontSlots + 4*i) = stock[i];
        global<void*>(fontEx) = original;
        global<void*>(fontExEng) = english;
        if (rus && !settings) {
            // Late teardown cannot call 113690 without settings. Rebuild its
            // extended descriptor directly from the stock header and index.
            auto* raw = static_cast<BYTE*>(stock[3]);
            memcpy(image + 0x3CE49C, raw, 8);
            global<BYTE*>(0x3CE4A4) = raw + 8;
            global<BYTE*>(0x3CE4A8) = raw + 8 + 2 * 0x7EFF;
        } else if (rus) recalcExtendedSlot(settings, prevSlot);
        else if (settings && isLocalizedSpriteLang(boundLang)) fn.recalc(0);
        boundLang = AppLang::Jpn;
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
