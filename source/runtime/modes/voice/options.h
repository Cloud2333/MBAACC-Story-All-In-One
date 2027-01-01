#pragma once
// Options menu SYSTEM_VOICE row injection, custom folder sprite rendering, and layout patches.
#ifndef MBAACC_VOICE_TEST_BINDINGS
#include "../team/hud.h"
#include "../../ui/menu_font.h"
#endif
#include "hotload.h"

namespace system_voice {
constexpr char key[] = "SYSTEM_VOICE";
constexpr char customMarker = '\x1d';
inline void* optionRow = nullptr;
using Append = void(__thiscall*)(void*, void**);

// The page owns its choices and strings. Keep custom IDs short even when the
// directory contains 255 UTF-16 units. No player text enters the host formatter.
inline void* makeRow() {
    using Construct = void*(__thiscall*)(void*, const char*, const char*, int);
    using AddChoice = void(__thiscall*)(void*, void*);
    using namespace i18n;
    void* storage = allocate(0x64);
    if (!storage) {
        return nullptr;
    }
    // Mirror the SELECT LANGUAGE constructor at 088384..0883CE.
    void* row = host<Construct>(0x035100)(storage, menuTokens[labelBase].data(), key, 0);
    field<void*>(row, 0) = image + 0x1835B4;
    field<int>(row, 4) = field<int>(row, 0x0c) = 1;
    field<unsigned>(row, 0x50) = static_cast<unsigned>(selected);
    field<int>(row, 0x54) = 320; // host's Options value-column X
    std::memset(static_cast<BYTE*>(row) + 0x58, 0, 12);
    HostObject guard(row);
    const auto add = global<AddChoice>(0x1835B4 + 0x44);
    for (size_t i = 0; i < voices.size(); ++i) {
        void* node = allocate(0x34);
        if (!node) {
            return nullptr;
        }
        char token[16]{};
        const char* label = nullptr;
        if (voices[i].builtin) {
            label = menuTokens[labelBase + 1 + i].data();
        } else {
            sprintf_s(token, "%c%u", customMarker, unsigned(i));
            label = token;
        }
        const auto choice = host<Construct>(0x034DB0)(node, label, key, int(i));
        add(row, choice);
    }
    return rowCount(row, unsigned(voices.size())) ? guard.release() : nullptr;
}

// Called with the Options row vector at the existing language append hook.
// Host push_back may relocate its storage, so retain an index, never an iterator.
inline void appendRow(void* vector) noexcept {
    using namespace i18n;
    optionRow = nullptr;
    const auto snap = current();
    if (!vector || !snap || !snap->menu || !refresh()) {
        return;
    }
    try {
        auto first = field<void**>(vector, 0);
        auto last = field<void**>(vector, 4);
        if (!first || !last || last <= first || last > field<void**>(vector, 8)) {
            return;
        }
        const auto found = std::find_if(first, last, [](void* item) {
            return item && !strcmp(stringData(static_cast<BYTE*>(item) + 0x38), "SeVolume");
        });
        if (found == last || found + 1 == last || !found[1] ||
            field<BYTE*>(found[1], 0) != image + 0x184820) {
            return report("Missing Options audio separator");
        }
        const auto insertion = (found - first) + 1;
        HostObject pending(makeRow());
        if (!pending) {
            return report("Cannot allocate system voice option");
        }
        auto row = pending.get();
        host<Append>(0x01F960)(vector, &row);
        pending.release();
        first = field<void**>(vector, 0);
        last = field<void**>(vector, 4);
        std::rotate(first + insertion, last - 1, last);
        optionRow = row;
    } catch (...) {
        report("Cannot insert system voice option");
    }
}

inline void onChange() noexcept {
    if (!optionRow || !i18n::rowCount(optionRow, unsigned(voices.size()))) {
        return;
    }
    auto& index = i18n::field<unsigned>(optionRow, 0x50);
    if (index != selected && !apply(index, true)) {
        index = unsigned(selected);
    }
}

inline void onDefault() noexcept {
    if (!optionRow) {
        return;
    }
    i18n::field<unsigned>(optionRow, 0x50) = 0;
    apply(0, false);
}

inline void onExit(bool save) noexcept {
    if (!optionRow) {
        return;
    }
    if (save) {
        onChange();
    }
    stopPreview();
    optionRow = nullptr;
    if (save) {
        try {
            if (saveSelection()) {
                return;
            }
        } catch (...) {
        }
        i18n::report("Could not persist SystemVoice, restoring entry selection");
    }
    if (!apply(entry, false)) {
        apply(0, false);
    }
}

// One live menu value, one stable sprite handle. Reuse the TAG renderer's
// antialiased GDI canvas and managed D3D9 upload, including its Reset lock.
struct FolderSprite {
    TeamHudState::Plate plate{TeamHudState::Scene::Battle, false};
    TeamSpriteHandle* handle = &plate.sprite;
    i18n::SpritePlacement cell{};
    std::wstring name;
    DWORD started{};
    int overflow{};

    static i18n::AppLang face(std::wstring_view text) noexcept {
        using i18n::AppLang;
        bool han = false, cyrillic = false;
        for (const wchar_t c : text) {
            if (c >= 0xac00 && c <= 0xd7af) {
                return AppLang::Kor;
            }
            if (c >= 0x3040 && c <= 0x30ff) {
                return AppLang::Jpn;
            }
            if (c >= 0x3400 && c <= 0x9fff) {
                han = true;
            }
            if (c >= 0x0400 && c <= 0x052f) {
                cyrillic = true;
            }
        }
        return han ? AppLang::Zh : cyrillic ? AppLang::Rus : AppLang::Eng;
    }

    static mbaa::font::Face fontFaceFor(i18n::AppLang lang) noexcept {
#ifdef MBAACC_VOICE_TEST_BINDINGS
        return i18n::fontFace(lang);
#else
        return mbaa::menu_font::gdiFace(lang);
#endif
    }

    bool create(IDirect3DDevice9* device, std::wstring_view text) {
        using namespace team_hud_detail;
        plate.releaseTexture();
        constexpr int cellHeight = 48, viewport = 540; // 180 design px at the atlas 3x scale
        const auto lang = face(text);
        const auto fontFace = fontFaceFor(lang);
        int pixels = 36;
        SIZE extent{};
        NameDc measure;
        for (; pixels >= 27; pixels -= 3) {
            NameDc::Font font(measure, fontFace, -pixels, FW_BOLD, true);
            if (!font.ok() || !measure.extent(text, extent)) {
                return false;
            }
            if (extent.cx <= viewport - 2 * Plate::inset || pixels == 27) {
                break;
            }
        }
        if (extent.cx <= 0 || extent.cx > 0x7FFFFFFF - 32) {
            return false;
        }
        plate.width = (extent.cx + 32) / 2;
        plate.height = 40;
        NameDc dc;
        if (!dc.init(plate.texWidth(), plate.texHeight())) {
            return false;
        }
        NameDc::Font font(dc, fontFace, -pixels, FW_BOLD, true);
        Ink ink{};
        if (!font.ok() || !dc.scan(text, ink) || !ink.w || !ink.h ||
            ink.w + 2 * Plate::inset > dc.width || ink.h > cellHeight) {
            return false;
        }
        dc.whitePlate(ink, Plate::inset, plate.pixels);
        const bool uploaded = upload(plate, device);
        std::vector<uint32_t>{}.swap(plate.pixels);
        if (!uploaded) {
            return false;
        }
        name.assign(text);
        plate.device = device;
        const int full = ink.w + 2 * Plate::inset, visible = (std::min)(full, viewport);
        cell = {0, 0, (dc.height - cellHeight) / 2, visible, cellHeight, 0, (visible + 2) / 3};
        overflow = full - visible;
        started = GetTickCount();
        return true;
    }

    bool prepare(IDirect3DDevice9* device, std::wstring_view text) {
        if ((!plate.sprite.texture || device != plate.device || text != name) &&
            !create(device, text)) {
            return false;
        }
        if (overflow) {
            // Show the complete folder name even for long paths. Scroll the source
            // rect only, with a one-second hold at each end and no per-frame uploads.
            constexpr int speed = 90; // source texels per second
            const int span = overflow + speed;
            const int t = int(((GetTickCount() - started) / 11) % (2 * span));
            cell.x = std::clamp((t < span ? t : 2 * span - t) - speed / 2, 0, overflow);
        }
        return true;
    }
};

inline FolderSprite folderSprite;

inline void releaseSprite() noexcept {
    folderSprite.plate.releaseTexture();
}

inline i18n::LabelResult resolveFolder(const char* token) noexcept {
    using namespace i18n;
    constexpr LabelResult fallback{LabelKind::NativeBytes, "CUSTOM"};
    if (!token || *token++ != customMarker || !*token) {
        return fallback;
    }
    unsigned id = 0;
    for (; *token; ++token) {
        if (*token < '0' || *token > '9' || id > (UINT_MAX - 9) / 10) {
            return fallback;
        }
        id = id * 10 + unsigned(*token - '0');
    }
    if (id >= voices.size() || voices[id].builtin) {
        return fallback;
    }
    try {
        std::unique_lock<std::mutex> lock(localeDeviceMutex, std::try_to_lock);
        if (!lock || !fontsLive || deviceLost) {
            return fallback;
        }
        if (auto device = teamHudDevice();
            device && folderSprite.prepare(device, voices[id].folder())) {
            return {LabelKind::SpritePlacement, nullptr, &folderSprite.cell, &folderSprite.handle};
        }
    } catch (...) {
        report("System voice folder sprite unavailable");
    }
    return fallback;
}

// Only the low byte of each little-endian imm32 changes. StockImage already
// verifies the PE digest. Check the complete MOV as a guard against collisions.
inline void layoutHooks(const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    constexpr DWORD spacers[] = {0x0874F1, 0x08798A, 0x088247, 0x088559, 0x08897F};
    constexpr BYTE spacerMov[] = {0xc7, 0x46, 0x18, 6, 0, 0, 0};
    constexpr BYTE topMov[] = {0xc7, 0x47, 0x3c, 56, 0, 0, 0};
    static constexpr BYTE gap = 4, top = 52;
    static_assert(top + 23 * 14 + std::size(spacers) * gap == 394);
    const auto edit = [&](DWORD site, const BYTE* expected, const BYTE* value) {
        stock.match(site, 7);
        i18n::require(!memcmp(i18n::image + site, expected, 7), "Option row geometry differs");
        hooks.push_back({site + 3, i18n::PatchKind::Bytes, 1, 0, value});
    };
    for (DWORD site : spacers) {
        edit(site, spacerMov, &gap);
    }
    edit(0x088B57, topMov, &top);

    // The install entry point already calls this once, before the global
    // span/target checks. Verify the index register as well as the E8 target.
    stock.match(0x121956, 0x19);
    hooks.push_back(i18n::call(0x12196A, 0x066C60, queuedPlayHook));
}
} // namespace system_voice
