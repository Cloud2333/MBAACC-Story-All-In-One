// Keep the runtime in one translation unit. The exported proxy enters through
// the same buildBatch path that the offline stock-image and navigation tests use.
#include <cwchar>
#include <exception>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "modes/session.h"
#include "host/online_invites.h"
#include "host/ports.h"
#include "modes/arcade/edition_ui.h"
#include "platform/crash.h"
#include "modes/vn/preview.h"
#include "host/battle_context.h"
#include "modes/drama/host.h"
#include "platform/display.h"
#include "modes/heroine12/host.h"
#include "host/locale_adapter.h"
#include "modes/arcade/stage.h"
#include "modes/arcade/masks.h"
#include "host/menu_graph.h"

#include "modes/survival/host.h"
#include "modes/tag/host.h"
#include "modes/team/visuals.h"
#include "modes/team/replay_host.h"
#include "modes/voice/registration.h"
#include "modes/giant_attack/host.h"
#include "host/special_adapter.h"
#include "modes/tag/bind_sprite.h"
#include "host/battle_access.h"
#include "host/online_adapter.h"
#include "modes/prebattle/load.h"
#include "modes/boss_rush/host.h"
#include "host/battle_rules.h"
#include "modes/arcade/css_music.h"
#include "host/scene_router.h"
#include "host/local_selection.h"
#include "modes/arcade/dialogue.h"
#include "i18n/kor_metrics.h"
#include "modes/arcade/openings.h"
#include "host/frame_dispatch.h"
#include "host/registration/prebattle.h"
#include "modes/arcade/ending.h"

#include "host/rollback_runtime.h"
#include "host/rollback_diagnostic.h"
#include "host/registration/rollback.h"
#include "host/registration/sites.h"
#include "host/registration/expansion.h"
#include "host/registration/training.h"
#include "host/registration/catalog.h"

inline namespace mbaacc {

// --- Hook Batch Construction ---

// Build and check the whole write set against the stock image before installation.
// MBAACC_TEST_HOST can redirect native calls via i18n::hostAddress in either probe.
std::vector<i18n::Write> buildBatch(BYTE* base, const i18n::StockImage& stock) {
    using namespace i18n;
    require(stock.live == base && image == base && checkPatch(base),
            "Host instruction check failed");
    require(checkTeamPatch(base, stock), "TEAM instruction check failed");
    std::vector<Hook> hooks;
    const auto append = [&](const auto& entries) {
        hooks.insert(hooks.end(), std::begin(entries), std::end(entries));
    };
    mbaa::appendCalls(hooks, hostCalls);
    expansion::install(base, stock, hooks);
    training::install(base, stock, hooks);
    rollback_x86::install(base, stock, hooks);

    // Steam join callback and initial lobby dispatch share the same invitation router.
    stock.match(0x017DE0, 14);
    stock.match(0x01FCC0, 16);
    stock.operand(0x182F18, 0x01FCC0);
    stock.operand(0x01E685, 0x3D5D18);
    stock.operand(0x01E68A, 0x3D5D1C);
    hooks.push_back(pointer(0x182EBC, lobbyJoinRequested, 0x017DE0));
    hooks.push_back(
        {0x01E683, PatchKind::InlineCall, 11, 0, reinterpret_cast<const void*>(startupLobby)});

    append(overlayHooks);
    append(optionsHooks);
    append(resourceHooks);
    append(gameTextHooks);
    append(menuHooks);
    appendLabelHooks(stock, hooks);
    append(gdiHooks);
    append(d3dxHooks);
    append(windowsTextHooks);

    for (auto operand : {0x065572u, 0x119715u}) {
        stock.match(operand - 2, 6);
        require(stock.hasRelocation(operand), "Missing LOGFONT loop relocation");
    }
    stock.operand(0x1835B4 + 0x44, 0x034FA0);
    for (DWORD fieldRva : kStoryBaseDirRefs) {
        stock.operand(fieldRva, 0x185FA8);
    }
    for (DWORD fieldRva :
         {0x06E55Bu, 0x06E58Eu, 0x06E5DBu, 0x06E60Eu, 0x06E65Bu, 0x06E68Eu, 0x06E6DBu, 0x06E70Eu,
          0x06E75Du, 0x06E790u, 0x073AB7u, 0x073AC1u, 0x0DA86Eu, 0x0DA878u, 0x0DD288u}) {
        stock.operand(fieldRva, 0x185FD0);
    }
    DWORD failedOperand{};
    require(buildTextHooks(stock, hooks, failedOperand), "Text operand decoder rejected host");
    for (const auto& binding : ui::countedSites) {
        require(textBindings.returns[binding.index] == binding.callRva + 5 &&
                    rel32Target(binding.callRva) == binding.targetRva,
                "Generated text call map mismatch");
        stock.match(binding.operand - 3, 7);
    }

    gameImage = base;
    seasonal_menu::initialize(gameImage);
    installNativeSites(base, stock, hooks);
    intro::install(base, stock, hooks);
    installTeamHooks(base, hooks);
    return validateBatch(stock, std::move(hooks));
}

// --- Runtime Callbacks & Host Startup ---

// Registration precedes the first write. Undo the entire set on install failure.
void bindCallbacks() noexcept {
    using namespace i18n;
    sceneRoute = routeScene;
    tagBindSprite = resolveTagBindSprite;
    voiceCallbacks = {system_voice::appendRow, system_voice::onChange, system_voice::onDefault,
                      system_voice::onExit};
    voiceFolderSprite = system_voice::resolveFolder;
    specialSprite = expansion::resolveLabel;
    extraMenuSprite = expansion::resolveExtraMenuLabel;
    mediaOpened = mediaWasOpened;
    mediaAlias = opMovieAlias;
    afterFonts = startupBanks;
    beforeFontsReleased = shutdownTeamRuntime;
}

void unbindCallbacks() noexcept {
    using namespace i18n;
    sceneRoute = nullptr;
    tagBindSprite = nullptr;
    voiceCallbacks = {};
    voiceFolderSprite = nullptr;
    specialSprite = nullptr;
    extraMenuSprite = nullptr;
    mediaOpened = nullptr;
    mediaAlias = nullptr;
    afterFonts = nullptr;
    beforeFontsReleased = nullptr;
}

// The proxy can be loaded by other programs in the game directory.
bool locateGame() noexcept {
    const auto clear = []() noexcept {
        gameDirectory[0] = 0;
        modDirectory[0] = 0;
        return false;
    };
    const DWORD length = GetModuleFileNameW(nullptr, gameDirectory, MAX_PATH);
    if (!length || length >= MAX_PATH) {
        return clear();
    }
    wchar_t* name = wcsrchr(gameDirectory, L'\\');
    if (!name || _wcsicmp(name + 1, L"MBAA.exe")) {
        return clear();
    }
    name[1] = 0;
    if (!appendPath(modDirectory, gameDirectory, L"MBAACC_CN\\")) {
        return clear();
    }
    return true;
}

void validateHost(const BYTE* imageBase) {
    const auto* pe = mbaa::livePeHeaders(imageBase);
    i18n::require(pe && pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
                      pe->FileHeader.TimeDateStamp == kTimeStamp &&
                      pe->OptionalHeader.SizeOfImage == kImageSize &&
                      pe->OptionalHeader.AddressOfEntryPoint == kEntryPoint,
                  "Unsupported PE");
}

void initialize() noexcept {
    using namespace i18n;
    if (!locateGame()) {
        return;
    }
    try {
        validateHost(image);
        game_ime::disableProcess();
        ensureThreadStackGuarantee();
        mbaa::diagnostics::snapshotScene(mbaa::load<DWORD>(image, kVnCurrentScreen), g_storyEdition);
        installCrashLogging();

        std::string error;
        auto catalog = Catalog::load(gameDirectory, error);
        if (!catalog) {
            report(error.c_str());
            return;
        }
        const StockImage stock(readDocument(gameDirectory, L"MBAA.exe"), image);
        auto first = std::make_shared<LocaleSnapshot>(languageIni.read(gameDirectory, AppLang::Jpn),
                                                      1, 0, catalog);
        validateRelease(first);
        auto writes = buildBatch(image, stock);

        bindCallbacks();
        struct StartupRollback {
            bool armed = true;

            ~StartupRollback() {
                if (armed) {
                    special::shutdown();
                    unbindCallbacks();
                }
            }
        } rollback;
        options.initialize(first, {beginSwitch, prepareSwitch, validateSwitch,
                                   finishSwitch, setLanguageControl, applySwitch});
        if (!special::init(modDirectory) || !commitBatch(writes)) {
            throw std::runtime_error("Cannot install validated hooks");
        }
        rollback.armed = false;

        localeLog = [](const char* message) noexcept {
            logLine(message);
        };
        wchar_t exePath[MAX_PATH]{};
        if (!appendPath(exePath, gameDirectory, L"MBAA.exe") ||
            !online().init(gameImage, exePath, nullptr)) {
            report("Custom online disabled: gameplay identity unavailable");
        }
        rollback_host::enableDiagnostic();
        report("v2 catalog active");
        report(catalog->rev.c_str());
    } catch (const std::exception& e) {
        report(e.what());
    } catch (...) {
        report("Unexpected startup failure");
    }
}

// --- DirectInput8 Proxy Entry ---

using DirectInputCreate = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

DirectInputCreate loadSystemDirectInput() {
    constexpr wchar_t kSuffix[] = L"\\dinput8.dll";
    wchar_t path[MAX_PATH];
    const UINT length = GetSystemDirectoryW(path, MAX_PATH);
    if (!length || length + _countof(kSuffix) > MAX_PATH || wcscat_s(path, kSuffix) != 0) {
        return nullptr;
    }
    const HMODULE library = LoadLibraryW(path);
    if (!library) {
        return nullptr;
    }
    const auto create =
        reinterpret_cast<DirectInputCreate>(GetProcAddress(library, "DirectInput8Create"));
    if (!create) {
        FreeLibrary(library);
    }
    return create;
}
} // namespace mbaacc

extern "C" HRESULT WINAPI ForwardDirectInput8Create(HINSTANCE instance, DWORD version,
                                                    REFIID interfaceId, LPVOID* out,
                                                    LPUNKNOWN outer) {
    // 1194B7 -> [189FF8] -> 0EFEFC precedes archive registration and settings.
    static const bool initialized = (initialize(), true);
    (void)initialized;
    static const auto create = loadSystemDirectInput();
    return create ? create(instance, version, interfaceId, out, outer)
                  : HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
