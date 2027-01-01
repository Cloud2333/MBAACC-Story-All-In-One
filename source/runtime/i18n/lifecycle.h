#pragma once
// Locale bank startup/shutdown, GPU-fence retirement, live Options language
// switch orchestration, and D3D9 device loss/reset recovery.
#include "../contracts/mode_ports.h"
#include "options.h"
#include "resources.h"
#include "info.h"
#include "menu.h"
#include "d3dx.h"
#include <mutex>
#include "work/base_ui/trilang_tables.inc"

inline namespace mbaacc {
// --- Shared device/switch state & forward declarations ---
using i18n::AppLang;
using i18n::LocaleSnapshot;
using i18n::Snapshot;
i18n::Route routeScene(const Snapshot&, const std::wstring&, i18n::Operation);
void releaseCss() noexcept;
void retireModeDevices() noexcept;
void recoverModeDevices() noexcept;
bool modesAllowSwitch() noexcept;
bool exclusiveMenuActive() noexcept;

namespace expansion {
bool infoPending() noexcept;
void retireInfo(uint64_t) noexcept;
void localeChanged() noexcept;
}

std::atomic<bool> deviceLost{false};
// Lock discipline: localeDeviceMutex and overlayDeviceMutex are NEVER nested inside each other.
std::mutex localeDeviceMutex;

// Only the Options update thread can publish. Never block it on a resource worker.
// Reset runs on the window thread (039EE9), while Options and Present
// run on the 038CC0 worker. Never publish across a lost/reset transition.
enum class FontRecovery { Ready, NeedLost, NeedReset };
FontRecovery fontRecovery = FontRecovery::Ready;
bool recoveryPending = false;
std::atomic<bool> fontsLive{false};
i18n::d3dx::Font* preparedD3dx = nullptr;
IDirect3DQuery9* infoFence = nullptr;
uint64_t submittedFence = 0;
std::atomic<uint64_t> pendingFence{0};
std::atomic<uint64_t> resetRetiredFence{0};

// --- Option info verification & menu atlas loading ---
bool hasOptionKeys(void* p, const LocaleSnapshot&) {
    const auto first = i18n::field<uintptr_t>(p, 0xB0);
    const auto last = i18n::field<uintptr_t>(p, 0xB4);
    if (!first || last <= first || last - first > 0x30 * 512 || (last - first) % 0x30) {
        return i18n::localeFailure("info.rowLayout");
    }
    static constexpr std::string_view keys[] = {
        "ASPECT_RATIO",     "BgmVolume",  "CONTROLLER_SETTING", "ChangeScreen",   "CharaFilter",
        "DamageLevel",      "Default",    "Difficulty",         "Exit",           "FrameSkip",
        "KEYBOARD_SETTING", "ReplaySave", "Resolution",         "SCREEN_FILTER",  "SELECT_LANGUAGE",
        "SYSTEM_VOICE",     "ScreenMode", "SeVolume",           "StageAnimation", "TimeSpeed",
        "ViewFPS",          "Vsync",      "WinCount",           "WinCount(VS)"};
    static_assert(std::size(keys) < 32);
    static_assert(
        [] {
            for (size_t i = 1; i < std::size(keys); ++i) {
                if (keys[i - 1] >= keys[i]) {
                    return false;
                }
            }
            return true;
        }(),
        "Option keys must be sorted and unique");
    uint32_t missing = (1u << std::size(keys)) - 1u;
    for (auto row = first; row < last; row += 0x30) {
        auto* item = reinterpret_cast<void*>(row);
        if (!i18n::field<DWORD>(item, 0x28)) {
            continue;
        }
        const auto length = i18n::field<DWORD>(item, 0x10);
        const auto* data = i18n::stringData(item);
        if (!data || length > i18n::field<DWORD>(item, 0x14)) {
            continue;
        }
        const std::string_view key(data, length);
        const auto* it = std::lower_bound(std::begin(keys), std::end(keys), key);
        if (it != std::end(keys) && *it == key) {
            missing &= ~(1u << (it - keys));
            if (!missing) {
                return true;
            }
        }
    }
    for (size_t i = 0; i < std::size(keys); ++i) {
        if (!(missing & (1u << i))) {
            continue;
        }
        char message[96];
        sprintf_s(message, "info.missingKey=%.*s", static_cast<int>(keys[i].size()), keys[i].data());
        i18n::traceLocale(message);
        break;
    }
    return false;
}

i18n::OptionsInfo optionInfo({hasOptionKeys});

void freeAtlas(const i18n::MenuCatalog& menu) noexcept {
    void* seen[std::size(i18n::locales)]{};
    size_t count = 0;
    for (const auto& bank : menu.languages) {
        if (!bank.pages.empty()) {
            auto tex = bank.pages[0];
            if (tex && std::find(seen, seen + count, tex) == seen + count) {
                seen[count++] = tex;
                i18n::freeTexture(tex);
            }
        }
    }
}

constexpr const char* menuStems[] = {"grp/menu_atlas_jpn", "grp/menu_atlas_eng",
                                     "grp/menu_atlas_zh", "grp/menu_atlas_kor",
                                     "grp/menu_atlas_rus", "grp/menu_atlas_fra",
                                     "grp/menu_atlas_spa"};
static_assert(std::size(menuStems) == std::size(i18n::locales));

bool loadAtlases(const Snapshot& s, i18n::MenuCatalog& menuCatalog) {
    menuCatalog.deviceEpoch = s->deviceEpoch;
    for (size_t i = 0; i < std::size(i18n::locales); ++i) {
        const auto lang = AppLang(i);
        auto target = std::make_shared<LocaleSnapshot>(lang, s->epoch, s->deviceEpoch, s->catalog);
        i18n::ScopedResolveMode scope(target, "base");
        // 119DB0 appends .dds, .png, .bmp to the distinct extensionless cache keys.
        const auto request = std::string(menuStems[i]) + ".dds";
        const auto route = routeScene(target, i18n::wideAscii(request), i18n::Operation::PackCheck);
        if (route.action != i18n::Action::Override || !route.file ||
            route.file->lang != i18n::locales[i]) {
            return false;
        }
        auto tex = i18n::nativeTexture(menuStems[i], 0, 0);
        if (!tex) {
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if (menuCatalog.languages[j].pages[0] == tex) {
                return false;
            }
        }
        i18n::base_ui::bind(menuCatalog, lang, tex);
    }
    return true;
}

// --- Startup, shutdown & GPU fence retirement ---
const Snapshot kEmptyFallbackSnapshot = std::make_shared<LocaleSnapshot>(AppLang::Jpn);

void startupBanks() noexcept {
    using namespace i18n;
    if (fontsLive) {
        return;
    }
    const auto s = active();
    std::shared_ptr<MenuCatalog> menu;
    try {
        if (s) {
            menu = std::make_shared<MenuCatalog>();
            for (auto& bank : menu->languages) {
                bank.pages.reserve(1);
                bank.sprites.reserve(i18n::base_ui::count);
            }
            const auto ready =
                std::make_shared<LocaleSnapshot>(s->lang, s->epoch, s->deviceEpoch, s->catalog, menu);
            if (resources.prepare(s) && loadAtlases(s, *menu) && resources.bind(*ready)) {
                publish(ready);
                fontsLive = true;
                traceLocale("startup.banksReady");
                return;
            }
        }
    } catch (...) {
        report("Startup resource allocation failed");
    }
    if (menu) {
        freeAtlas(*menu);
    }
    resources.shutdown();
    report("Locale banks unavailable, restoring stock resources");
    options.initialize(kEmptyFallbackSnapshot, {});
    if (auto* settings = global<void*>(0x1BB170)) {
        projectSlot(settings);
        recalcFonts(0);
    }
}

void releaseFence() noexcept {
    if (infoFence) {
        infoFence->Release();
    }
    infoFence = nullptr;
}

void releasePreparedD3dx() noexcept {
    if (preparedD3dx) {
        preparedD3dx->Release();
        preparedD3dx = nullptr;
    }
}

void shutdownBanks() noexcept {
    std::lock_guard<std::mutex> device(localeDeviceMutex);
    const bool wasLive = fontsLive;
    fontsLive = false;
    recoveryPending = false;
    resetRetiredFence.store(0, std::memory_order_release);
    releaseFence();
    releasePreparedD3dx();
    optionInfo.shutdownAfterDrain();
    releaseCss();
    releaseTagBezels();
    releaseSurvivalTextures();
    const auto old = wasLive ? i18n::active() : Snapshot{};
    // Publish a menu-less snapshot BEFORE freeing atlas textures so no late
    // drawLabel/measureLabel call can dereference freed texture wrapper pointers.
    if (old) {
        try {
            i18n::publish(std::make_shared<LocaleSnapshot>(old->lang, old->epoch, old->deviceEpoch,
                                                           old->catalog, nullptr));
        } catch (...) {
            i18n::publish(kEmptyFallbackSnapshot);
        }
        if (old->menu) {
            freeAtlas(*old->menu);
        }
    }
    releaseMenuSprites();
}

void pollRetirement(IDirect3DDevice9* dev) noexcept {
    if (!dev || !fontsLive || deviceLost) {
        return;
    }
    if (const uint64_t resetFence = resetRetiredFence.exchange(0, std::memory_order_acq_rel)) {
        expansion::retireInfo(resetFence);
    }
    if (infoFence) {
        const HRESULT result = infoFence->GetData(nullptr, 0, 0);
        if (result == S_FALSE) {
            return;
        }
        if (result == S_OK) {
            optionInfo.retireThrough(submittedFence);
            expansion::retireInfo(submittedFence);
        }
        releaseFence();
    }
    // A failed query proves nothing about completion. Fence the outstanding
    // generations again, even when no newer swap advanced pendingFence.
    if (!optionInfo.hasRetired() && !expansion::infoPending()) {
        return;
    }
    if (FAILED(dev->CreateQuery(D3DQUERYTYPE_EVENT, &infoFence)) || !infoFence ||
        FAILED(infoFence->Issue(D3DISSUE_END))) {
        releaseFence();
        return;
    }
    submittedFence = pendingFence.load(std::memory_order_acquire);
}

// --- Live language switch transaction ---
bool switchAllowed() noexcept {
    using namespace i18n;
    const auto page = global<void*>(optionsPage);
    if (!options.onOptionsThread()) {
        return localeFailure("begin.optionsThread");
    }
    if (!fontsLive) {
        return localeFailure("begin.fontsLive");
    }
    if (deviceLost) {
        return localeFailure("begin.deviceLost");
    }
    if (!page) {
        return localeFailure("begin.page");
    }
    if (!rowCount(languageRow, std::size(i18n::locales))) {
        return localeFailure("begin.rowCount");
    }
    if (!optionsControl) {
        return localeFailure("begin.optionsControl");
    }
    if (!modesAllowSwitch()) {
        return false;
    }
    if (global<BYTE>(0x1BB5B7)) {
        return localeFailure("begin.resetPending.1BB5B7");
    }
    if (global<BYTE>(0x1BB5E1)) {
        return localeFailure("begin.fontBusy.1BB5E1");
    }
    if (field<void*>(page, 0xC0)) {
        return localeFailure("begin.page+C0");
    }
    if (field<void*>(page, 0xC4)) {
        return localeFailure("begin.page+C4");
    }
    if (!global<void*>(0x1BB170)) {
        return localeFailure("begin.settings");
    }
    if (global<void*>(netWords[1] + 4)) {
        return localeFailure("begin.network.1B6730");
    }
    return true;
}

bool beginSwitch() noexcept {
    using namespace i18n;
    if (exclusiveMenuActive()) {
        return false;
    }
    if (readDepth) {
        return localeFailure("begin.readDepth");
    }
    std::unique_lock<std::mutex> device(localeDeviceMutex, std::try_to_lock);
    if (!device) {
        return localeFailure("begin.deviceMutex");
    }
    if (!switchAllowed()) {
        return false;
    }
    if (!TryAcquireSRWLockExclusive(&publicationLock)) {
        return localeFailure("begin.publicationLock");
    }
    device.release(); // finishSwitch releases both locks, including on exceptions
    preparingLocale = true;
    return true;
}

bool prepareSwitch(const Snapshot& next) {
    using namespace i18n;
    if (!resources.prepare(next)) {
        return localeFailure("prepare.resources");
    }
    if (!optionInfo.prepare(next)) {
        return false;
    }
    releasePreparedD3dx();
    if (global<d3dx::Font*>(0x3CDAB0)) {
        auto device = global<void*>(mbaa::rva::d3d::kDevice);
        if (!device) {
            return localeFailure("prepare.device.3CDB08");
        }
        auto factory = d3dx::siblingFactory();
        if (!factory) {
            return localeFailure("prepare.D3DXCreateFontW");
        }
        if (FAILED(d3dx::createFont(factory, device, 12, 6, 400, 1, FALSE, 4, 0, 0,
                                    host<const char*>(0x185B08), &preparedD3dx))) {
            return localeFailure("prepare.d3dx.createFont");
        }
    }
    return true;
}

bool validateSwitch(const Snapshot& next) noexcept {
    using namespace i18n;
    const auto page = global<void*>(optionsPage);
    if (!page || global<BYTE>(0x1BB5B7) || global<BYTE>(0x1BB5E1) || field<void*>(page, 0xC0) ||
        field<void*>(page, 0xC4) || !global<void*>(0x1BB170) || global<void*>(netWords[1] + 4)) {
        return localeFailure("validate.hostState");
    }
    if (!next || !next->menu || next->menu->deviceEpoch != next->deviceEpoch) {
        return localeFailure("validate.menuEpoch");
    }
    if (static_cast<unsigned>(next->lang) >= std::size(next->menu->languages)) {
        return localeFailure("validate.atlas");
    }
    const auto& pages = next->menu->languages[int(next->lang)].pages;
    if (pages.empty() || !pages.front()) {
        return localeFailure("validate.atlas");
    }
    if (!resources.valid(next->deviceEpoch)) {
        return localeFailure("validate.resources");
    }
    if (!optionInfo.valid(next)) {
        return localeFailure("validate.optionInfo");
    }
    return true;
}

bool applySwitch(const Snapshot& next) noexcept {
    using namespace i18n;
    if (!resources.bind(*next)) {
        return localeFailure("apply.resources.bind");
    }
    const uint64_t nextFence = pendingFence.load(std::memory_order_relaxed) + 1;
    if (!optionInfo.swap(next, nextFence)) {
        if (!resources.bind(*active())) {
            localeFailure("rollback.resources.bind");
        }
        return false;
    }
    pendingFence.store(nextFence, std::memory_order_release);
    if (preparedD3dx) {
        auto& slot = global<d3dx::Font*>(0x3CDAB0);
        auto old = slot;
        slot = preparedD3dx;
        preparedD3dx = nullptr;
        if (old) {
            old->Release();
        }
    }
    resources.invalidateNetwork(true, nullptr);
    releaseCss();
    i18n::global<BYTE>(0x3B63D0) = 0;
    return true;
}

void finishSwitch(bool applied) noexcept {
    if (!applied) {
        optionInfo.cancel();
        releasePreparedD3dx();
        i18n::traceLocale("rollback");
    } else {
        expansion::localeChanged();
    }
    i18n::preparingLocale = false;
    ReleaseSRWLockExclusive(&i18n::publicationLock);
    localeDeviceMutex.unlock();
}

// --- D3D9 device loss & reset recovery ---
bool notifyFontLost() noexcept {
    if (fontRecovery != FontRecovery::NeedLost) {
        return true;
    }
    auto* font = i18n::global<i18n::d3dx::Font*>(0x3CDAB0);
    if (font && FAILED(font->OnLostDevice())) {
        i18n::report("D3DX font OnLostDevice failed");
        return false;
    }
    fontRecovery = FontRecovery::NeedReset;
    return true;
}

void lostLocaleDevice() noexcept {
    std::lock_guard<std::mutex> device(localeDeviceMutex);
    if (!deviceLost.exchange(true, std::memory_order_acq_rel)) {
        retireModeDevices();
    }
    recoveryPending = false;
    releaseFence();
    if (fontRecovery == FontRecovery::Ready) {
        fontRecovery = FontRecovery::NeedLost;
    }
    notifyFontLost();
}

// Only retry after a successful D3D Reset, with localeDeviceMutex held.
void recoverLocaleDevice() noexcept {
    using namespace i18n;
    if (!notifyFontLost()) {
        return;
    }
    if (fontRecovery == FontRecovery::NeedReset) {
        auto* font = global<d3dx::Font*>(0x3CDAB0);
        if (font && FAILED(font->OnResetDevice())) {
            report("D3DX font OnResetDevice failed");
            return;
        }
        fontRecovery = FontRecovery::Ready;
    }
    try {
        if (fontsLive) {
            const auto s = active();
            if (!s || !s->menu) {
                report("Missing menu catalog during reset");
                recoveryPending = false;
                return;
            }
            // Native 119D30 wrappers are managed by 10E7E0. Reset preserves the
            // manager handles. Rebind the immutable tables with a fresh device epoch.
            auto menu = std::make_shared<MenuCatalog>(*s->menu);
            ++menu->deviceEpoch;
            auto next = std::make_shared<LocaleSnapshot>(s->lang, s->epoch, menu->deviceEpoch,
                                                         s->catalog, menu);
            if (!resources.resetManaged(menu->deviceEpoch)) {
                report("Font wrapper identity changed during reset");
                recoveryPending = false;
                return;
            }
            const uint64_t curFence = pendingFence.load(std::memory_order_acquire);
            optionInfo.retireThrough(curFence);
            resetRetiredFence.store(curFence, std::memory_order_release);
            submittedFence = curFence;
            publish(std::move(next));
        }
        recoveryPending = false;
        recoverModeDevices();
        teamDeviceReset();
        deviceLost.store(false, std::memory_order_release);
    } catch (...) {
        report("Device epoch refresh failed");
    }
}

void __stdcall afterReset(HRESULT hr) noexcept {
    if (FAILED(hr)) {
        return;
    }
    std::lock_guard<std::mutex> device(localeDeviceMutex);
    recoveryPending = true;
    recoverLocaleDevice();
}

void __stdcall afterPresent(HRESULT hr, IDirect3DDevice9* dev) noexcept {
    if (hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICENOTRESET) {
        lostLocaleDevice();
    } else if (SUCCEEDED(hr)) {
        std::unique_lock<std::mutex> device(localeDeviceMutex, std::try_to_lock);
        if (!device) {
            return;
        }
        if (recoveryPending) {
            recoverLocaleDevice();
        }
        pollRetirement(dev);
    }
}
} // namespace mbaacc
