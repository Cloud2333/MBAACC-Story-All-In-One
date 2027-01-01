#pragma once
// TRAINING DISPLAY pause-submenu row injection, config sync, and 7-language InformationWindow hints.

#include "sites.h"
#include "locale.h"
#include "../tag/menu.h"
#include "../../i18n/api.h"

#include <cstring>
#include <string>

namespace training {

namespace menu_detail {

// --- Native Row Lookup & Config Synchronization ---

inline void* findRow(void* list, const char* key) noexcept {
    if (!list || !key || !mbaacc::gameImage) {
        return nullptr;
    }
    return reinterpret_cast<void*(__thiscall*)(void*, const char*)>(
        mbaacc::gameImage + rva::kFindRowFn)(list, key);
}

inline int readRowValue(void* list, const char* key, int fallback) noexcept {
    void* row = findRow(list, key);
    if (!row) {
        return fallback;
    }
    auto* vtable = mbaa::load<void**>(row, 0);
    if (!vtable) {
        return fallback;
    }
    const auto getIdx = reinterpret_cast<int(__thiscall*)(void*)>(vtable[0x28 / 4]);
    const auto getVal = reinterpret_cast<int(__thiscall*)(void*, int)>(vtable[0x18 / 4]);
    if (!getIdx || !getVal) {
        return fallback;
    }
    const int idx = getIdx(row);
    return getVal(row, idx);
}

inline void* pageList(void* page) noexcept {
    if (!page) {
        return nullptr;
    }
    void** listSlot = mbaa::load<void**>(page, 0x0C);
    return listSlot ? *listSlot : nullptr;
}

inline void syncFromPage(void* page) noexcept {
    void* list = pageList(page);
    if (!list) {
        return;
    }
    const bool nextStockInput =
        readRowValue(list, "INPUT_DISPLAY", stockInputEnabled() ? 1 : 0) != 0;
    const bool nextDual = readRowValue(list, kActDual, g_config.dualInput ? 1 : 0) != 0;
    const bool nextBox = readRowValue(list, kActBox, g_config.hitboxViewer ? 1 : 0) != 0;
    const bool nextMeter = readRowValue(list, kActMeter, g_config.frameMeter ? 1 : 0) != 0;
    if (nextDual != g_config.dualInput) {
        g_config.dualInput = nextDual;
        g_config.dirty = true;
    }
    // Reset input histories whenever both live rows (native INPUT_DISPLAY and DUAL INPUT)
    // are OFF so pause-menu toggles neither leave ghost rows nor wipe live handoffs.
    if (!nextDual && !nextStockInput) {
        clearInputHistory();
    }
    if (nextBox != g_config.hitboxViewer) {
        g_config.hitboxViewer = nextBox;
        g_config.dirty = true;
        if (!nextBox) {
            g_session.collision.clear();
            g_session.hitstopHold[0].clear();
            g_session.hitstopHold[1].clear();
        }
    }
    if (nextMeter != g_config.frameMeter) {
        g_config.frameMeter = nextMeter;
        g_config.dirty = true;
        if (!nextMeter) {
            g_session.timeline.reset();
            g_session.deferred.clear();
        }
    }
}

inline void appendBoolRow(void* vector, const char* tokenLabel, const char* actionKey,
                          bool enabled) noexcept {
    if (!vector || !mbaacc::gameImage) {
        return;
    }
    // TRAINING DISPLAY native rows use valueOffsetX = 0xA0 (160 px).
    void* row = mbaacc::createTagOptionRow(tokenLabel, actionKey, enabled ? 1u : 0u, 0xA0);
    if (!row) {
        return;
    }
    mbaacc::appendTagOptionChoice(row, mbaacc::kTagTokOff, "OFF", 0);
    mbaacc::appendTagOptionChoice(row, mbaacc::kTagTokOn, "ON", 1);
    if (!i18n::rowCount(row, 2u)) {
        using Delete = void*(__thiscall*)(void*, unsigned);
        (*static_cast<Delete**>(row))[0](row, 1u);
        return;
    }
    reinterpret_cast<void(__thiscall*)(void*, void**)>(mbaacc::gameImage + rva::kMenuAppendTarget)(
        vector, &row);
}

// --- Native InformationWindow 7-Language Hint Injection ---

// Mirror MSVC8 std::string (0x18 bytes) and InformationWindow's (key, value) pair (0x30 bytes).
struct NativeInfoString {
    char buf[16]{};
    uint32_t len = 0;
    uint32_t cap = 15;
};
static_assert(sizeof(NativeInfoString) == 0x18);

struct NativeInfoEntry {
    NativeInfoString key;
    NativeInfoString val;
};
static_assert(sizeof(NativeInfoEntry) == 0x30);

inline void freeNativeInfoString(NativeInfoString& s) noexcept {
    if (s.cap >= 0x10u && mbaacc::gameImage) {
        void* ptr = nullptr;
        std::memcpy(&ptr, s.buf, sizeof(ptr));
        if (ptr) {
            reinterpret_cast<void(__cdecl*)(void*)>(mbaacc::gameImage + rva::kHostFreeFn)(ptr);
        }
    }
    s.buf[0] = '\0';
    s.len = 0;
    s.cap = 15;
}

struct ScopedInfoEntry {
    NativeInfoEntry entry{};
    ScopedInfoEntry() = default;
    ScopedInfoEntry(const ScopedInfoEntry&) = delete;
    ScopedInfoEntry& operator=(const ScopedInfoEntry&) = delete;
    ~ScopedInfoEntry() {
        freeNativeInfoString(entry.val);
        freeNativeInfoString(entry.key);
    }
};

inline bool encodeWideToCodePage(UINT cp, const wchar_t* wide, std::string& out) {
    out.clear();
    if (!wide || !*wide) {
        return false;
    }
    const DWORD flags = cp == CP_UTF8 ? 0u : WC_NO_BEST_FIT_CHARS;
    const int needed = WideCharToMultiByte(cp, flags, wide, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) {
        return false;
    }
    out.resize(static_cast<size_t>(needed));
    const int written =
        WideCharToMultiByte(cp, flags, wide, -1, out.data(), needed, nullptr, nullptr);
    if (written <= 1 || written > needed) {
        out.clear();
        return false;
    }
    out.resize(static_cast<size_t>(written - 1));
    return !out.empty();
}

inline void appendInfoEntry(void* info, const char* key, const std::string& value) {
    if (!info || !key || !*key || value.empty() || !mbaacc::gameImage) {
        return;
    }
    const auto assign = reinterpret_cast<void*(__thiscall*)(void*, const char*, size_t)>(
        mbaacc::gameImage + rva::kHostStringAssignFn);
    const auto pushBack = reinterpret_cast<void(__thiscall*)(void*, const NativeInfoEntry*)>(
        mbaacc::gameImage + rva::kInfoPushBackFn);
    ScopedInfoEntry scoped;
    assign(&scoped.entry.key, key, std::strlen(key));
    assign(&scoped.entry.val, value.data(), value.size());
    pushBack(static_cast<BYTE*>(info) + 0xB0, &scoped.entry);
}

inline void injectTrainingInfoHints(void* info) noexcept {
    if (!info || !mbaacc::gameImage) {
        return;
    }
    try {
        const auto lang = i18n::currentLang();
        const unsigned langIdx = static_cast<unsigned>(lang);
        const UINT cp = i18n::codePage(lang);
        std::string encoded;
        for (unsigned r = 0; r < kRowCount; ++r) {
            const auto row = static_cast<MenuRow>(r);
            for (unsigned slot = 0; slot < kHintSlotCount; ++slot) {
                const char* key = infoHintKey(row, slot);
                const wchar_t* wide = infoHintText(langIdx, row, slot);
                if (encodeWideToCodePage(cp, wide, encoded)) {
                    appendInfoEntry(info, key, encoded);
                }
            }
        }
    } catch (...) {
    }
}

} // namespace menu_detail

// ============================================================================
// TRAINING DISPLAY Menu Hook Callbacks
// ============================================================================

// Hooked at 0x0D7806 (CALL 0x11E740, __thiscall void(info, path), ret 4) in Training Pause Menu.
inline void __fastcall hookLoadTrainingInfo(void* info, void*, const char* path) {
    reinterpret_cast<void(__thiscall*)(void*, const char*)>(
        mbaacc::gameImage + rva::kMenuInfoLoadTarget)(info, path);
    if (eligible()) {
        menu_detail::injectTrainingInfoHints(info);
    }
}

// Hooked at 0x0DA3D0 (CALL 0x01F960, ret 4) right after INPUT DISPLAY is appended.
inline void __fastcall hookAppendRows(void* vector, void*, void** originalRow) {
    reinterpret_cast<void(__thiscall*)(void*, void**)>(mbaacc::gameImage + rva::kMenuAppendTarget)(
        vector, originalRow);
    if (!eligible()) {
        return;
    }
    ensureConfigLoaded();
    menu_detail::appendBoolRow(vector, kTokDual, kActDual, g_config.dualInput);
    menu_detail::appendBoolRow(vector, kTokBox, kActBox, g_config.hitboxViewer);
    menu_detail::appendBoolRow(vector, kTokMeter, kActMeter, g_config.frameMeter);
}

// Hooked at vtable 0x1890A8 (0x0DA710, __thiscall void(page)).
inline void __fastcall hookUpdatePage(void* page, void*) {
    reinterpret_cast<void(__thiscall*)(void*)>(mbaacc::gameImage + rva::kMenuUpdateTarget)(page);
    if (eligible()) {
        menu_detail::syncFromPage(page);
    }
}

// Hooked at 0x0DA7D0 (CALL 0x04C9B0, __thiscall void(list, key, val), ret 8) for DEFAULT.
inline void __fastcall hookDefaultRows(void* list, void*, const char* key, int val) {
    const auto nativeSet = reinterpret_cast<void(__thiscall*)(void*, const char*, int)>(
        mbaacc::gameImage + rva::kMenuDefaultTarget);
    nativeSet(list, key, val);
    if (!eligible()) {
        return;
    }
    nativeSet(list, kActDual, 0);
    nativeSet(list, kActBox, 0);
    nativeSet(list, kActMeter, 0);
    // DEFAULT resets native INPUT_DISPLAY as well as custom toggles.
    if (g_config.anyEnabled()) {
        g_config.dualInput = false;
        g_config.hitboxViewer = false;
        g_config.frameMeter = false;
        g_config.dirty = true;
        g_session.reset();
    } else {
        clearInputHistory();
    }
}

// Hooked at 0x0DA646 (CALL 0x0DA6B0) and vtable 0x1890B0 (0x0DA7E0 -> 0x0DA6B0).
inline void __fastcall hookApplyPage(void* page, void*) {
    reinterpret_cast<void(__thiscall*)(void*)>(mbaacc::gameImage + rva::kMenuDtorApplyTarget)(page);
    if (eligible()) {
        menu_detail::syncFromPage(page);
        saveConfigIfDirty();
    }
}

} // namespace training
