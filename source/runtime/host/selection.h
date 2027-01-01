#pragma once
// Special and online native character-select host bridge: grid suspension, preview parking, and CSS hooks.
#include "../modes/arcade/stage.h"
#include "menu_graph.h"
#include "../modes/giant_attack/host.h"
#include "../modes/team/replay_host.h"
#include "../modes/voice/registration.h"
#include "../modes/special/music/continuity.h"

inline namespace mbaacc {
namespace expansion {
namespace grid = expui::grid;
namespace skin = expui::skin;
namespace quotes = special::win_quotes;
namespace lists = special::lists;
namespace engine = special::engine;
using i18n::field;
using i18n::host;
using special::Page;
using special::session;

// --- Selection State, Grid Motion & Deferred Info Retirement ---
// Retain phase even when a reset or playback forces a cold return.
struct GridMotion {
    int frame{}, diskDelay{};
    BYTE chains[7 * skin::chainStride]{}, cursor[0x20]{}, sparks[0x140]{}, rings[0x50]{},
        disks[0x230]{};

    void transfer(bool save) noexcept {
        const auto sync = [save](DWORD rva, auto& data) {
            if (auto* bank = i18n::global<BYTE*>(rva)) {
                if (save) {
                    memcpy(data, bank, sizeof(data));
                } else {
                    memcpy(bank, data, sizeof(data));
                }
            }
        };
        sync(skin::chainBank, chains); // 0E1650 -> 0E1BB0
        sync(0x3D8CB4, cursor);        // 0E57A0 -> 0E58B1
        sync(0x3D8C78, sparks);        // 07EB31 -> 0E32F0
        sync(0x3D8C94, rings);         // 0E1E50 -> 0E1F00
        sync(0x3D8C90, disks);
        auto& delay = i18n::global<int>(0x3D8C9C);
        if (save) {
            diskDelay = delay;
        } else {
            delay = diskDelay;
        }
    }
};

struct Selection {
    grid::Visit visit{};
    grid::Saved saved{};
    grid::Slot choice{};
    grid::Outcome outcome{};
    size_t cursor{};
    uint64_t generation{};
    void* info{};
    DWORD lastCell{};
    bool failed{}, form{}, blocked{}, enteredOnce{}, settlePending{}, priming{};
    GridMotion motion{};
    struct InfoCache {
        void* info{};
        uint64_t generation{};
        Page page{};
        i18n::AppLang lang{};
        int row = -1;
        bool valid{};
        skin::Information text;
    } infoCache{};
};

Selection css;
std::atomic<bool> routeSelection{};

struct RetiredInfo {
    void* ptr;
    uint64_t fence;
};

std::vector<RetiredInfo> retired;

bool infoPending() noexcept {
    return !retired.empty();
}

void retireInfo(uint64_t completed) noexcept {
    retired.erase(std::remove_if(retired.begin(), retired.end(),
                                 [=](const RetiredInfo& old) {
                                     if (old.fence > completed) {
                                         return false;
                                     }
                                     i18n::destroyInfo(old.ptr);
                                     return true;
                                 }),
                  retired.end());
}

bool cssOwned() noexcept {
    return routeSelection.load(std::memory_order_acquire);
}

void retireGridInfo() noexcept {
    // One slot was reserved before this Information was constructed.
    css.infoCache.valid = false;
    if (css.info) {
        retired.push_back(
            {std::exchange(css.info, nullptr), pendingFence.fetch_add(1, std::memory_order_acq_rel) + 1});
    }
}

// --- Preview Worker Parking & Grid Suspension ---
// 08B481 uses a single static CCharaSelect. Its banks remain host-owned.
// Only a direct Special child may borrow that visit while screen 25 runs.
struct SuspendedGrid {
    void* owner{};
    TagCssCell* cells{};
    IDirect3DDevice9* device{};
    uint64_t epoch{}, deviceEpoch{};
};

SuspendedGrid suspended;
// 0E3870 is asynchronous. Restarting it for the same actor would leave
// both the cut and the sprite blank for several frames.
BYTE* parkedPreview{};

bool canResumeGrid() noexcept {
    if (!suspended.owner || deviceLost || suspended.device != teamHudDevice() ||
        css.generation != session.generation || suspended.cells != tagCssCells() ||
        !parkedPreview || parkedPreview != i18n::global<BYTE*>(0x3B433C)) {
        return false;
    }
    const auto snap = i18n::active();
    return snap && suspended.epoch == snap->epoch && suspended.deviceEpoch == snap->deviceEpoch;
}

void discardPreview() noexcept {
    auto* bank = std::exchange(parkedPreview, nullptr);
    if (suspended.owner) {
        // A replaced bank belongs to another visit. Never release it.
        if (suspended.cells == tagCssCells() && bank == i18n::global<BYTE*>(0x3B433C)) {
            // 082459 must not see the menu's restored network flag.
            auto& network = engine::word(0x3E9C4C);
            const DWORD prior = std::exchange(network, 0u);
            if (engine::screen() == 20) {
                engine::byte(0x1C9C96) = 1;
            }
            host<void(__thiscall*)(void*)>(0x082440)(suspended.owner);
            network = prior;
        }
        suspended = {};
        retireGridInfo();
        return;
    }
    if (bank && bank == i18n::global<BYTE*>(0x3B433C)) {
        host<void(__cdecl*)()>(0x0E3EF0)();
    }
}

void __cdecl initPreview() {
    css.priming = false;
    if (parkedPreview && cssOwned() && css.enteredOnce && css.generation == session.generation &&
        parkedPreview == i18n::global<BYTE*>(0x3B433C)) {
        parkedPreview = nullptr;
        return;
    }
    discardPreview();
    host<void(__cdecl*)()>(0x0E3BF0)();
}

void __cdecl finishPreview() {
    if (!suspended.owner && cssOwned() && css.outcome == grid::Outcome::Chosen &&
        css.generation == session.generation && engine::screen() == 25 && !deviceLost) {
        if (auto* bank = i18n::global<BYTE*>(0x3B433C)) {
            const auto* cursor = tagCssCursor(session.nav.port);
            auto* art = bank + session.nav.port * 0x1DC;
            // The worker may have finished (0E3B7D) between the last
            // 0E4360 and teardown. In that case the first resumed tick
            // publishes +10/+14 at 0E45AF..B7 before 0E460C draws.
            const bool ready = (field<int>(art, 0x10) && field<int>(art, 0x14)) ||
                               field<volatile int>(art, 0x18) == 2;
            if (ready && field<int>(art, 4) == css.choice.cid &&
                field<DWORD>(art, 0x16C) == cursor[5]) {
                parkedPreview = bank;
                return;
            }
        }
    }
    host<void(__cdecl*)()>(0x0E3EF0)();
}

// --- Special Selection Lifecycle & Cursor Management ---

bool victory() noexcept {
    return session.nav.page == Page::WinQuotes;
}

bool selecting() noexcept {
    return victory() ? quotes::cursor().level == quotes::Level::Characters && quotes::count()
                     : lists::picking(session.nav.page);
}

void releaseGrid() noexcept {
    // An interrupted preview must join its worker before restoring the
    // palette/cursor globals that 0E36C0 still reads.
    if (std::exchange(css.priming, false)) {
        discardPreview();
    }
    routeSelection.store(false, std::memory_order_release);
    css.saved.restore(gameImage);
    css.visit = {};
    if (!suspended.owner) {
        retireGridInfo();
    }
}

bool enterGrid() noexcept {
    if (!selecting() || (cssOwned() && !css.priming) || !offlineBattleContext() ||
        engine::screen() != 25) {
        return false;
    }
    if (css.priming && css.generation != session.generation) {
        return false;
    }
    const auto layout = victory() ? quotes::layout() : lists::model.grid;
    const auto cursor = victory() ? quotes::cursor().actor.index : session.nav.actor.index;
    if (!layout.used || !layout.connected() || layout.find(cursor) < 0) {
        return false;
    }
    if (css.generation != session.generation) {
        retireGridInfo();
        css = {};
    }
    css.generation = session.generation;
    css.settlePending = css.enteredOnce;
    css.visit.layout = layout;
    css.visit.port = session.nav.port;
    css.cursor = cursor;
    css.blocked = true;
    if (css.priming) {
        engine::byte(0x1C9C97) = BYTE(session.nav.port); // 0858D5 records the exiting pad
    } else if (!css.saved.prepare(gameImage, session.nav.port)) {
        return false;
    }
    routeSelection.store(true, std::memory_order_release);
    engine::enter(20);
    return true;
}

bool applyGrid() noexcept {
    if (!cssOwned()) {
        return false;
    }
    indexedCells = nullptr;
    css.failed = !css.visit.layout.apply(tagCssCells());
    // Animation parameters are optional. Only grid data can invalidate a pick here.
    skin::enableChainTravel(i18n::global<BYTE*>(skin::chainBank));
    if (css.failed) {
        css.visit.pending = grid::Outcome::Back;
    }
    return true;
}

void disableOtherCursor() noexcept {
    const auto other = css.visit.port ^ 1u;
    auto* cursor = tagCssCursor(other);
    // The negative pad skips preview selection at 0E43CF. Arcade's
    // sentinel also skips the enlarged tile and frame at 0E5AE0.
    cursor[2] = DWORD(-10000);
    // A negative cell skips the entire 0803E2..080577 update including
    // 082230, which still runs for a negative pad alone.
    cursor[4] = DWORD(-1);
    engine::word(0x3B44B0 + other * 4) = 0;
}

// A fast pick may have interrupted the original worker. Restart it as the
// child opens, since a direct return has no fade ticks to preload in.
// Keep the palette and Special routes until completion or CSS takeover.
void primeReturn() noexcept {
    if (!css.enteredOnce || parkedPreview || cssOwned() || deviceLost ||
        css.generation != session.generation || !offlineBattleContext() ||
        i18n::global<BYTE*>(0x3B433C) || !css.saved.prepare(gameImage, session.nav.port)) {
        return;
    }
    css.priming = true;
    routeSelection.store(true, std::memory_order_release);
    css.visit.port = session.nav.port;
    auto* cursor = tagCssCursor(css.visit.port);
    cursor[2] = css.visit.port;
    cursor[4] = css.lastCell;
    cursor[5] = DWORD(css.choice.cid);
    cursor[6] = cursor[7] = 0;
    disableOtherCursor();
    host<void(__cdecl*)()>(0x0E3BF0)();
    parkedPreview = i18n::global<BYTE*>(0x3B433C);
    if (parkedPreview) {
        host<int(__fastcall*)(int)>(0x0E4360)(1);
    } else {
        releaseGrid();
    }
}

void finishPriming() noexcept {
    if (!css.priming) {
        return;
    }
    if (parkedPreview && parkedPreview == i18n::global<BYTE*>(0x3B433C)) {
        // 0E3B7D publishes completion after the last palette read. Leave
        // the idle bank parked for 07EAD1, just as finishPreview does.
        if (field<volatile int>(parkedPreview + css.visit.port * 0x1DC, 0x18) != 2) {
            return;
        }
        css.priming = false;
    }
    releaseGrid();
}

bool restoreCursor() noexcept {
    if (!cssOwned()) {
        return false;
    }
    const auto side = css.visit.port;
    auto* cur = tagCssCursor(side);
    if (!css.visit.layout.restore(cur, css.cursor)) {
        css.failed = true;
        css.visit.pending = grid::Outcome::Back;
    }
    // 080451 skips a negative pad index. Bind the owner explicitly even
    // when a previous CSS visit left the second player inactive.
    cur[2] = side;
    engine::word(0x3B44B0 + side * 4) = 1;
    disableOtherCursor();
    if (css.settlePending && !css.failed) {
        if (auto* bank = i18n::global<BYTE*>(0x3B433C)) {
            auto* art = bank + side * 0x1DC;
            // If the pick outran the worker, start the native request now.
            // 0E44C4 resets the two ramps on change. Settle them AFTER it
            // and never manufacture the worker's ready flags or pointers.
            if (field<DWORD>(art, 0x16C) != cur[5]) {
                host<int(__fastcall*)(int)>(0x0E4360)(1);
            }
            field<float>(art, 0x20) = field<float>(art, 0x24) = 1.f;
            field<float>(art, 0x28) = 0.f;
        }
    }
    if (!css.info && !css.failed && retired.size() < 16) {
        try {
            retired.reserve(retired.size() + 1);
            css.info = i18n::nativeInfo();
            if (css.info) {
                i18n::loadInfo(css.info, i18n::nativeSlot(i18n::currentLang())
                                             ? ".\\Information\\eng\\GameMenuInfo.ini"
                                             : ".\\Information\\jpn\\GameMenuInfo.ini");
            }
        } catch (...) {
            i18n::report("Special selection Information unavailable");
        }
    }
    return true;
}

// --- Native CSS Hooks (Confirm, Grid Update, Info Overlay) ---

int gridEntry(DWORD index) noexcept {
    return index < grid::slots ? css.visit.layout.cell[index].cid : -1;
}

bool infoValid() noexcept {
    return css.info && field<void*>(css.info, 0x84) && field<void*>(css.info, 0x88);
}

int cssName(DWORD cid) noexcept {
    return infoValid() ? -1 : grid::tables(gameImage).name(cid);
}

void __fastcall confirm(void* self, void*, DWORD side, DWORD* timer, DWORD cid, DWORD* result) {
    if (online().onNativeCssConfirm(side, cid)) {
        return;
    }
    // Consume the pick before 0817F0 requests SE151 at 081834.
    if (cssOwned()) {
        if (!css.failed) {
            css.visit.confirm(side, cid);
        }
        return;
    }
    host<void(__thiscall*)(void*, DWORD, DWORD*, DWORD, DWORD*)>(grid::confirmTarget)(
        self, side, timer, cid, result);
}

int gridUpdate(void* self, DWORD side, DWORD pad, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    if (side != css.visit.port || pad != side || css.failed ||
        css.visit.pending != grid::Outcome::None) {
        return 1;
    }
    const auto input = expui::sample(side, false);
    const unsigned buttons = expui::Ok | expui::Cancel;
    if (!input.focused) {
        css.blocked = true;
        return 1;
    }
    // A new hardware edge already proves there was a release during the
    // screen transition. Do not swallow that first deliberate pick.
    if (css.blocked && (input.held & buttons) && !(input.edge & buttons)) {
        return 1;
    }
    css.blocked = false;
    const auto original = host<int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)>(
        kTagCssGridUpdateTarget);
    const int result = original(self, side, pad, a3, a4, a5, a6);
    return css.visit.afterGrid(side, result, reinterpret_cast<DWORD*>(a6));
}

void drawSelectionInfo() noexcept {
    if (!infoValid()) {
        return;
    }
    const DWORD at = tagCssCursor(css.visit.port)[4];
    if (at >= grid::slots) {
        return;
    }
    const int row = css.visit.layout.cell[at].index;
    if (row < 0) {
        return;
    }
    const auto lang = i18n::currentLang();
    if (unsigned(lang) >= std::size(i18n::locales)) {
        return;
    }
    try {
        auto& cache = css.infoCache;
        if (!cache.valid || cache.info != css.info || cache.generation != session.generation ||
            cache.page != session.nav.page || cache.lang != lang || cache.row != row) {
            cache.valid = false;
            std::wstring primary, secondary;
            if (victory()) {
                auto actor = quotes::row(size_t(row));
                primary = std::move(actor.label);
                secondary = std::move(actor.detail);
            } else if (!lists::actorInfo(size_t(row), primary, secondary)) {
                return;
            }
            skin::Information encoded{skin::infoBytes(primary, lang),
                                      skin::infoBytes(secondary, lang)};
            if ((!primary.empty() && encoded.primary.empty()) ||
                (!secondary.empty() && encoded.secondary.empty())) {
                return;
            }
            encoded.width = skin::infoWidth(primary, secondary, lang);
            cache.info = css.info;
            cache.generation = session.generation;
            cache.page = session.nav.page;
            cache.lang = lang;
            cache.row = row;
            cache.text = std::move(encoded);
            cache.valid = true;
        }
        if (skin::applyInfo(css.info, cache.text, i18n::assign)) {
            i18n::updateInfo(css.info);
            host<void(__thiscall*)(void*)>(0x11ebe0)(css.info);
        }
    } catch (...) {
        i18n::report("Special actor information failed");
    }
}

// 07EC17 resets +34 *after* the cursor hook. The first 07EC73 is the
// earliest point to restore it before both input (080444) and drawing.
void settleGrid(void* self) noexcept {
    auto* cells = tagCssCells();
    if (!cells || css.failed || css.generation != session.generation) {
        return;
    }
    for (int i = 0; i < grid::slots; ++i) {
        cells[i].animation = 0.f; // 0E5660
    }
    css.motion.transfer(false);
    // +34 drives ambient emissions every 40/60 frames. Advance by whole
    // periods past all 0E0BB0/0E1BB0 ramps without changing their cadence.
    int frame = css.motion.frame;
    if (frame < 301) {
        frame += 360;
    }
    field<int>(self, 0x34) = frame;
    engine::word(mbaa::rva::css::kGridFrame) = frame - 30; // 082593 starts 0E5870 at frame 30
    engine::word(mbaa::rva::css::kGridReady) = 1;          // 0E589C grid, input and cursor ready
    // 0E0BB0..0E0D0E: plane positions, brightness, overlay, brackets,
    // title opacity and tint, side banners. 0E1BB0: chain brightness.
    constexpr float settled[] = {160.f, 180.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    memcpy(gameImage + 0x3D8CF4, settled, sizeof(settled));
    i18n::global<float>(0x41E93C) = 1.f;
}

bool suspendGrid(void* self) noexcept {
    auto* cells = tagCssCells();
    if (deviceLost || engine::byte(0x1C9C96) || !cells || field<void*>(self, 0xB8)) {
        return false;
    }
    auto* bank = i18n::global<BYTE*>(0x3B433C);
    if (!bank) {
        return false;
    }
    const auto snap = i18n::active();
    if (!snap) {
        return false;
    }
    suspended = {self, cells, teamHudDevice(), snap->epoch, snap->deviceEpoch};
    auto* art = bank + session.nav.port * 0x1DC;
    if (field<int>(art, 4) == css.choice.cid && field<int>(art, 0x16C) == css.choice.cid) {
        parkedPreview = bank;
        // Keep an in-flight request and its palette until 0E3B7D or
        // let the next CSS update take it over, even on a fast return.
        css.priming = !field<int>(art, 0x10) && field<volatile int>(art, 0x18) != 2;
        css.visit.port = session.nav.port;
    }
    return true;
}

void resumeGrid(void* self) noexcept {
    if (self != suspended.owner || !css.settlePending || !canResumeGrid()) {
        return discardPreview();
    }
    suspended = {};
    parkedPreview = nullptr;
    // Keep 07EC73 and its normal input/draw. Skip only 07EC6C:
    // 07EAB0 reloads the grid and 0E24E0 scans 100 stage slots.
    // Rebind both players just as 07EC0A does. 085791 changed their
    // ready words, which the original 07E937 would clear on entry.
    css.priming = false;
    applyGrid();
    host<void(__fastcall*)(int)>(0x0E6800)(0);
    restoreCursor();
    engine::word(0x3B450C) = engine::word(0x3B4528) = 0;
    engine::word(0x41E928) = 0;
    engine::byte(0x1C9C96) = 0;
}

// --- Online Native CSS & WinDemo Dispatch ---
// Return the same all-picks-complete value as offline VS. 07F6C8 then
// enters CCharaSelect state 1 and 07F744 initializes the Random cursor.
int __fastcall onlineGridStep(void* self) {
    auto& coord = online();
    if (coord.nativeStageReady()) {
        return coord.enterNativeStage() ? 255 : 0;
    }
    const int result = host<int(__thiscall*)(void*)>(0x080300)(self);
    if (!coord.ownsNativeCss()) {
        return result;
    }
    coord.selection().afterNativeGrid();
    if (coord.nativeStageReady()) {
        return coord.enterNativeStage() ? 255 : 0;
    }
    return result == 254 || result == 255 ? 0 : result;
}

int __stdcall onlineStageStep(DWORD arg) {
    const auto step = host<int(__stdcall*)(DWORD)>(0x0E29E0);
    auto& coord = online();
    if (!coord.ownsNativeCss()) {
        return step(arg);
    }
    const auto port = coord.localPort();
    return coord.onNativeStageStep(expui::sample(port, false), [&](unsigned edge) {
        auto* input = i18n::global<BYTE*>(mbaa::rva::input::kManager);
        if (!input || port > 1) {
            return 0;
        }
        auto& dir = input[0x53a + port * 0x2c];
        const BYTE saved = dir;
        auto& a = engine::word(0x3B44B0);
        auto& b = engine::word(0x3B44B4);
        const DWORD first = a, second = b;
        a = port == 0;
        b = port == 1;
        dir = (edge & (expui::Up | expui::Left))      ? 0x88
              : (edge & (expui::Down | expui::Right)) ? 0x82
                                                      : 0;
        const int result = step(arg);
        dir = saved;
        a = first;
        b = second;
        return result;
    });
}

int __fastcall updateWinDemo(void* self) {
    if (quotes::native::live() && !deviceLost) {
        bindDevice();
    }
    const int result = host<int(__thiscall*)(void*)>(0x08A560)(self);
    online().dismissVictory(false); // before the native 094760 teardown
    return result;
}

int __fastcall updateSelection(void* self) {
    if (auto& coord = online(); coord.ownsNativeCss()) {
        bindDevice();
        const auto& rules = coord.selection().room().rules;
        static int cachedExtendedStage = -1;
        const int extendedStage = rules.allowExtendedStage ? 1 : 0;
        if (cachedExtendedStage != extendedStage) {
            cachedExtendedStage = extendedStage;
            for (unsigned i = 0; i < 100; ++i) {
                onlineStages[i] = netplay::wire::validStage(rules, i);
            }
        }
        // 08A560 updates the preview and draws the grid in the same dispatch.
        if (!coord.selection().beforeNativeUpdate()) {
            coord.onNativeCssCancel();
        }
        // 0E2910 additionally tests the live stage table for every neighbor.
        onlineCarousel = true;
        const int result = host<int(__thiscall*)(void*)>(grid::updateTarget)(self);
        onlineCarousel = false;
        coord.onNativeCssUpdated();
        return result;
    }
    const bool owned = cssOwned();
    if (owned) {
        if (std::exchange(css.settlePending, false)) {
            settleGrid(self);
        }
        disableOtherCursor();
        // A previously pinned preview (+18 == 1) bypasses the native
        // negative-pad clear at 0E43E0. Make 0E460C skip it as well.
        if (auto* art = i18n::global<BYTE*>(0x3B433C)) {
            field<int>(art, (css.visit.port ^ 1u) * 0x1DC + 4) = -1;
        }
    }
    skin::CssDrawScope scope(owned);
    const int result = host<int(__thiscall*)(void*)>(grid::updateTarget)(self);
    if (owned && engine::screen() == 20 && css.generation == session.generation) {
        drawSelectionInfo();
        css.outcome = css.visit.take(20, css.choice);
        if (css.outcome == grid::Outcome::Chosen) {
            css.enteredOnce = true;
            css.lastCell = tagCssCursor(session.nav.port)[4];
            css.motion.frame = field<int>(self, 0x34);
            css.motion.transfer(true);
            if (suspendGrid(self)) {
                return result;
            }
        }
        if (css.outcome != grid::Outcome::None) {
            engine::menu(css.failed);
        }
    }
    return result;
}

void __fastcall tickSelection(void* self) {
    if (auto& coord = online(); coord.ownsNativeCss()) {
        mbaa::diagnostics::cssSite.store(0x08B486, std::memory_order_relaxed);
        host<void(__thiscall*)(void*)>(0x07EC60)(self);
        if (coord.onNativeCssReleased()) {
            releaseOnlineCssHud();
        }
        return;
    }
    if (cssOwned() && suspended.owner) {
        resumeGrid(self);
    }
    host<void(__thiscall*)(void*)>(0x07EC60)(self);
    if (!cssOwned()) {
        return;
    }
    // Delaying 08B760 until here (same tick) makes 082440 take its
    // ordinary screen==20 && !init return. Back still tears down in place.
    if (suspended.owner) {
        engine::menu();
        if (!parkedPreview) {
            // The player confirmed a new tile while the worker was
            // still loading the previous actor. Restart that preview
            // only, before the child opens. Never resume stale art.
            host<void(__cdecl*)()>(0x0E3EF0)();
            releaseGrid();
            return primeReturn();
        }
    }
    if (engine::screen() != 20 && !css.priming) {
        releaseGrid();
    }
}

// --- Multi-Form Actor Selection ---

bool chooseActor(bool alternate) {
    const int index = alternate ? css.choice.alternate : css.choice.index;
    if (index < 0 || css.generation != session.generation) {
        return false;
    }
    if (!(victory() ? quotes::choose(index) : lists::selectActor(css.choice, alternate))) {
        return false;
    }
    css.cursor = size_t(index);
    css.form = false;
    return true;
}

int formPortrait() noexcept {
    if (victory()) {
        const auto& fighters = quotes::player.fighters;
        return css.cursor < fighters.size() ? fighters[css.cursor].cid : -1;
    }
    if (lists::actorFirst()) {
        const auto& actors = lists::model.stories;
        return css.cursor < actors.size() ? actors[css.cursor].cid : -1;
    }
    const auto& actors = special::catalog::library.characters;
    return css.cursor < actors.size() ? actors[css.cursor].cid : -1;
}

void bindForms() {
    std::array<expui::Row, 2> rows{};
    std::array<quotes::Row, 2> actors{};
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto index = i ? css.choice.alternate : css.choice.index;
        if (victory()) {
            actors[i] = quotes::row(index);
            rows[i] = {actors[i].label, actors[i].detail, actors[i].enabled};
        } else {
            rows[i] = lists::model.rows.at(index);
        }
    }
    expui::bindList(
        {victory() ? std::wstring_view(quotes::title()) : std::wstring_view(lists::model.title),
         {},
         rows.data(),
         rows.size(),
         0,
         size_t(css.cursor == size_t(css.choice.alternate))},
        true);
}
} // namespace expansion
} // namespace mbaacc
