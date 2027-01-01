#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <mmsystem.h>
#include <dsound.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include "boss_rush/state.h"
#include "vn/player.h"
#include "drama/player.h"
#include "heroine12/player.h"
#include "../i18n/api.h"
#include "../i18n/catalog.h"
#include "../i18n/language.h"
#include "../i18n/overlay.h"
#include "../i18n/options.h"
#include "../i18n/resources.h"
#include "../i18n/info.h"
#include "../i18n/gametext.h"
#include "../i18n/gdi.h"
#include "../i18n/d3dx.h"
#include "../i18n/menu.h"
#include "../i18n/windows_text.h"
#include "../i18n/install.h"
#include "../i18n/lifecycle.h"
#include "prebattle/intros.h"
#include "tag/config.h"
#include "tag/replay.h"
#include "special/module.h"
#include "seasonal/host.h"
#include "../platform/ime.h"
#include "team/names.h"
#include "netplay/coordinator.h"
#include "../platform/process.h"
#include "prebattle/sidecar.h"
#include "../contracts/mode_ports.h"

inline namespace mbaacc {
std::atomic<bool> customBound{};

namespace expansion {
void bindDevice() noexcept;
}

netplay::Coordinator& online();
extern DWORD storyVecPushAddr, storyCtxGlobalAddr, gameDrawQuad;
namespace ui = i18n::base_ui;
static_assert(ui::count == 382 && ui::MENU_CUSTOM_ONLINEId == 379 &&
                  ui::FRENCHId == 380 && ui::SPANISHId == 381 &&
                  std::size(ui::strings[0].value) == std::size(i18n::locales) &&
                  std::size(ui::sprites) == std::size(i18n::locales),
              "Regenerate the seven-language UI tables");
namespace fs = std::filesystem;

constexpr const auto& menuItem(unsigned id) {
    return ui::items[2 + id - ui::MENU_STORYId];
}

bool vsSelected = false;
// The legacy VS routing bit also covers network and auto spectate. Only these
// specific local menu actions can authorize an expanded native selection.
enum class LocalBossOwner { None, Player, Cpu, CpuPair, Training, Replay };
std::atomic<LocalBossOwner> g_localBossOwner{LocalBossOwner::None};
using IntroId = prebattle::IntroVariantId;
prebattle::IntroSession g_prebattle; // Owns the independent selector across matches.
void resetPrebattle() noexcept;
boss_rush::BossRushRun g_bossRush;
boss_rush::GAkihaIntroState g_bossIntro;
boss_rush::Progress g_bossProgress{};
uint32_t g_bossRoundStamp = 0;
bool g_bossOwnsIntrusion = false;
bool g_bossAbortPending = false;
void resetBossRush() noexcept;
void beginBossSelection();
void captureBossResult(unsigned winner, int result) noexcept;
void commitBossResult(DWORD screen) noexcept;
void applyBossRoundRules() noexcept;
void checkBossStage() noexcept;
bool g_resetArcadeRouteOnNextSelect = false;
wchar_t g_opMoviePath[MAX_PATH]{};
DWORD g_rngState = 0;
std::unordered_map<uint32_t, int> g_lastArcadeTable;

struct DialogueBloomDraw {
    int pass;
    int x, y, width, height;
    float blurRadius, opacity;
    void* texture;
    int sourceX, sourceY, sourceWidth, sourceHeight;
    DWORD color;
    void* drawContext;
    int layer;
};

static_assert(sizeof(DialogueBloomDraw) == 0x3C && offsetof(DialogueBloomDraw, texture) == 0x1C &&
              offsetof(DialogueBloomDraw, drawContext) == 0x34 &&
              offsetof(DialogueBloomDraw, layer) == 0x38);
using DialogueBloom = int(__fastcall*)(const DialogueBloomDraw*);
DialogueBloom originalDialogueBloom = nullptr;
std::mutex overlayDeviceMutex;
bool dialogueMaskLogged = false;
bool victoryMaskLogged = false;
bool endingMaskLogged = false;
bool continueMaskLogged = false;

__declspec(noinline) void drawQuad(void* texture, const int* arguments) {
    i18n::drawHostQuad(gameImage, texture, arguments);
}

struct PlayerRoots {
    fs::path common, localized;
    const char* localeCode;
};

PlayerRoots playerRoots(const Snapshot& s, const char* mode) {
    const auto code = i18n::locales[int(s->lang)];
    const auto root = fs::path(s->catalog->gameDirectory + s->catalog->release);
    return {root / "common" / mode, root / code / mode, code};
}

bool hasAsset(const Snapshot& s, std::string_view key) {
    return s && s->catalog && s->catalog->listed(key) != nullptr;
}

bool hasLocalized(const Snapshot& s, const std::string& key) {
    if (!s || !s->catalog || static_cast<unsigned>(s->lang) >= std::size(i18n::locales)) {
        return false;
    }
    const std::string_view locale = i18n::locales[static_cast<size_t>(s->lang)];
    char buf[128];
    if (locale.size() < sizeof(buf) && key.size() <= sizeof(buf) - 1u - locale.size()) {
        std::memcpy(buf, locale.data(), locale.size());
        buf[locale.size()] = '/';
        std::memcpy(buf + locale.size() + 1u, key.data(), key.size());
        return s->catalog->listed({buf, locale.size() + 1u + key.size()}) != nullptr;
    }
    std::string path;
    path.reserve(locale.size() + 1u + key.size());
    path.append(locale).push_back('/');
    path.append(key);
    return s->catalog->listed(path) != nullptr;
}

bool bossAvailable(const Snapshot& s) {
    if (!hasAsset(s, "common/boss_rush/routes/boss_rash_table.txt") ||
        !hasAsset(s, "common/boss_rush/routes/shiki_boss_table.txt")) {
        return false;
    }
    const auto& catalog = *s->catalog;
    static constexpr std::string_view kMid = "/boss_rush/scripts/";
    static constexpr std::string_view kExt = ".txt";
    static constexpr std::string_view kKeys[] = {
        "boss_rash_start00", "boss_rash_start01", "boss_rash_start02", "shiki_boss_start",
        "shiki_boss_rash01", "shiki_boss_rash03", "shiki_boss_rash05", "shiki_boss_rash07",
        "shiki_boss_rash08", "shiki_boss_end", "shiki_win",
    };
    char path[64];
    for (const std::string_view code : i18n::locales) {
        const size_t prefixLen = code.size() + kMid.size();
        if (prefixLen >= sizeof(path)) {
            return false;
        }
        std::memcpy(path, code.data(), code.size());
        std::memcpy(path + code.size(), kMid.data(), kMid.size());
        for (const std::string_view key : kKeys) {
            const size_t total = prefixLen + key.size() + kExt.size();
            if (total > sizeof(path)) {
                return false;
            }
            std::memcpy(path + prefixLen, key.data(), key.size());
            std::memcpy(path + prefixLen + key.size(), kExt.data(), kExt.size());
            if (!catalog.listed({path, total})) {
                return false;
            }
        }
    }
    return true;
}

unsigned arcadePlayerSide() {
    return gameImage[kVnMenuInitFlag + 1] == 1 ? 1 : 0;
}

DWORD* arcadeFighter(unsigned side) {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4370) + side * 11;
}

const DWORD* arcadeRoute(unsigned side) {
    return reinterpret_cast<const DWORD*>(gameImage + kArcadeRouteOffset +
                                          side * kArcadeRouteStride);
}

bool endsWith(std::string_view path, std::string_view suffix) {
    return path.size() >= suffix.size() && path.substr(path.size() - suffix.size()) == suffix;
}

namespace menu_keys {
constexpr unsigned kConfirmBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Confirm);
constexpr unsigned kBackBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Back);
constexpr unsigned kUpBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Up);
constexpr unsigned kDownBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Down);
constexpr unsigned kLeftBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Left);
constexpr unsigned kRightBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Right);
constexpr unsigned kVertBits = kUpBit | kDownBit;
constexpr unsigned kHorizBits = kLeftBit | kRightBit;
constexpr unsigned kAllBits = kConfirmBit | kBackBit | kVertBits | kHorizBits;
} // namespace menu_keys
} // namespace mbaacc

namespace online_host {
bool legalIntro(const netplay::bridge::MatchSetup&) noexcept;
}

void tickCustomOnline();
void shutdownCustomOnline() noexcept;
void customApplyRules() noexcept;
void releaseOnlineCssHud() noexcept;
