#pragma once
#include "api.h"
#include <cwctype>

namespace i18n {
inline bool parseLanguage(std::wstring_view value, AppLang& out) {
    while (!value.empty() && iswspace(value.front())) value.remove_prefix(1);
    while (!value.empty() && iswspace(value.back())) value.remove_suffix(1);
    if (value.size() != 1 || value[0] < L'0' || value[0] > L'4') return false;
    out = static_cast<AppLang>(value[0] - L'0');
    return true;
}

class LanguageIni {
    wchar_t path[MAX_PATH]{};
    bool loaded = false;
public:
    bool unsaved = false;
    AppLang read(const wchar_t* gameDirectory, AppLang lastGood) {
        if (loaded) return lastGood;
        const size_t n = wcslen(gameDirectory);
        if (!n || n + _countof(L"\\System\\_App.ini") > _countof(path) ||
            swprintf_s(path, L"%s%sSystem\\_App.ini", gameDirectory,
            gameDirectory[n-1] == L'\\' || gameDirectory[n-1] == L'/' ? L"" : L"\\") < 0) return lastGood;
        wchar_t value[64]{};
        const DWORD count = GetPrivateProfileStringW(L"System", L"Language", L"\x1", value,
                                                     _countof(value), path);
        loaded = true;
        if (count == 1 && value[0] == 1) return AppLang::Jpn;
        if (count == _countof(value) - 1 || !parseLanguage(value, lastGood)) {
            report("Invalid System/Language; using default Japanese");
            return AppLang::Jpn;
        }
        return lastGood;
    }
    bool save(AppLang committed) {
        if (!loaded) return false;
        const wchar_t value[] = {static_cast<wchar_t>(L'0' + int(committed)), 0};
        unsaved = !WritePrivateProfileStringW(L"System", L"Language", value, path);
        if (unsaved) traceLocale("save.WritePrivateProfileStringW failed", int(committed));
        return !unsaved;
    }
};
inline LanguageIni languageIni;

// All mutations run on the game thread. begin() excludes new localized jobs
// and fails without waiting if there are readers. Only prepare() may fail
// after entry. apply() runs with the publication barrier held.
struct SwitchCallbacks {
    bool (*begin)() noexcept;
    bool (*prepare)(const Snapshot&);
    bool (*valid)(const Snapshot&) noexcept;
    void (*apply)(const Snapshot&) noexcept;
    void (*finish)(bool applied) noexcept;
    void (*restoreControl)(AppLang) noexcept;
    bool (*tryApply)(const Snapshot&) noexcept = nullptr;
};

class Options {
    SwitchCallbacks callbacks{};
    AppLang entry = AppLang::Jpn;
    DWORD owner = 0;
    bool entered = false, switching = false;
public:
    AppLang committed = AppLang::Jpn, requested = AppLang::Jpn;
    void initialize(Snapshot first, SwitchCallbacks ops) {
        callbacks = ops;
        committed = requested = entry = first->lang;
        entered = switching = false;
        owner = 0;
        publish(std::move(first));
    }
    bool open() const { return entered; }
    bool onOptionsThread() const noexcept { return owner == GetCurrentThreadId(); }
    void onEnterOptions() {
        if (entered) return;
        // 038D90 creates the game worker AFTER 074FDC. 088F5D and 08A206
        // run on that worker. Bind once per page, never on a settings write.
        owner = GetCurrentThreadId();
        lastLocaleGuard = nullptr;
        entry = committed;
        requested = active()->lang;
        entered = true;
    }
    bool onSelectionChanged(int value) {
        if (!entered) return localeFailure("selection.optionsClosed");
        if (!onOptionsThread()) return localeFailure("selection.optionsThread");
        if (switching) return localeFailure("selection.reentrant");
        if (value < 0 || value > 4) return localeFailure("selection.value");
        if (int(requested) != value) {
            lastLocaleGuard = nullptr;
            traceLocale("request", value);
        }
        requested = static_cast<AppLang>(value);
        return true;
    }
    void rollback() noexcept {
        requested = active()->lang;
        if (callbacks.restoreControl) callbacks.restoreControl(requested);
    }
    bool commitPendingIfSafe() noexcept {
        const auto old = active();
        if (requested == old->lang) return true;
        if (!entered) return localeFailure("begin.optionsClosed");
        if (!onOptionsThread()) return localeFailure("begin.optionsThread");
        if (switching) return localeFailure("begin.reentrant");
        if (!callbacks.begin || !callbacks.prepare || !callbacks.valid ||
            (!callbacks.apply && !callbacks.tryApply) || !callbacks.finish) return localeFailure("begin.callbacks");
        if (!callbacks.begin()) return false;
        switching = true;
        bool ok = false;
        try {
            Snapshot next = std::make_shared<LocaleSnapshot>(requested, old->epoch + 1,
                                                             old->deviceEpoch, old->catalog, old->menu);
            ScopedResolveMode scope(next, "base");
            if (callbacks.prepare(next) && (active() == old || localeFailure("validate.snapshot")) &&
                callbacks.valid(next) &&
                (!callbacks.tryApply || callbacks.tryApply(next))) {
                if (!callbacks.tryApply) callbacks.apply(next);
                publish(next);
                ok = true;
            }
        } catch (...) { localeFailure("prepare.exception"); }
        callbacks.finish(ok);
        if (!ok) rollback();
        else {
            lastLocaleGuard = nullptr;
            traceLocale("published", int(requested));
        }
        switching = false;
        return ok;
    }
    bool onExitOptions(bool saved) noexcept {
        if (!entered) return true;
        if (!saved) requested = entry;
        if (!commitPendingIfSafe()) return false;
        if (saved) committed = active()->lang;
        entered = false;
        owner = 0;
        return true;
    }
};
inline Options options;
inline bool saveLanguageIni() { return languageIni.save(options.committed); }
} // namespace i18n
