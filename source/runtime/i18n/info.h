#pragma once
// Transactional OptionInfo.ini replacement for live Options-page language switches,
// with GPU-fence-gated retirement of superseded native info objects.
#include "overlay.h"

namespace i18n {
// --- Native OptionInfo host thunks ---
inline void* nativeInfo() {
    auto* storage = allocate(0x104);
    return storage ? host<void*(__thiscall*)(void*)>(0x11DFF0)(storage) : nullptr;
}
inline void destroyInfo(void* info) {
    host<void(__thiscall*)(void*)>(0x11E240)(info);
    host<void(__cdecl*)(void*)>(0x12C38E)(info);
}
inline void loadInfo(void* info, const char* path) {
    host<void(__thiscall*)(void*, const char*)>(0x11E740)(info, path);
}
inline void updateInfo(void* info) { host<void(__thiscall*)(void*)>(0x11EAA0)(info); }
struct InfoHost {
    // The integration supplies its required-key check for the target catalog.
    // 11E740 has no boolean result. Never infer success from its EAX.
    bool (*verifyKeys)(void*, const LocaleSnapshot&) = nullptr;
    decltype(&nativeInfo) create = nativeInfo;
    decltype(&destroyInfo) destroy = destroyInfo;
    decltype(&loadInfo) load = loadInfo;
    decltype(&assign) copy = assign;
    decltype(&updateInfo) update = updateInfo;
};
inline constexpr DWORD optionsPage = 0x41E970;

// --- Transactional OptionsInfo manager ---
class OptionsInfo {
    InfoHost fn;
    void* page = nullptr;
    void* old = nullptr;
    void* prepared = nullptr;
    Snapshot target;
    struct Retired { void* info; uint64_t fence; };
    std::vector<Retired> retired;

    static bool showingKeys(void* info) {
        return info && !field<int>(info, 0x50);
    }
    bool copyKey(DWORD offset) {
        void* s = static_cast<BYTE*>(old) + offset;
        auto n = field<size_t>(s, 0x10);
        if (n > field<size_t>(s, 0x14) || n >= 0x200) return false;
        auto data = stringData(s);
        if (!data || strnlen_s(data, n+1) != n) return false;
        void* dst = static_cast<BYTE*>(prepared) + offset;
        fn.copy(dst, data, n);
        const auto* dstData = stringData(dst);
        return field<size_t>(dst, 0x10) == n && dstData && (!n || memcmp(dstData, data, n) == 0);
    }
public:
    explicit OptionsInfo(InfoHost hostFunctions) : fn(hostFunctions) {}
    OptionsInfo(const OptionsInfo&) = delete;
    OptionsInfo& operator=(const OptionsInfo&) = delete;
    void cancel() noexcept {
        if (prepared) fn.destroy(prepared);
        page = old = prepared = nullptr;
        target.reset();
    }
    bool valid(const Snapshot& next) const noexcept {
        return prepared && next == target && global<void*>(optionsPage) == page &&
               field<void*>(page, 0xD8) == old && showingKeys(old);
    }
    bool prepare(const Snapshot& next) {
        cancel();
        page = global<void*>(optionsPage);
        if (!next || !page || !fn.verifyKeys) return localeFailure("info.pageOrVerifier");
        old = field<void*>(page, 0xD8);
        if (!old) return localeFailure("info.page+D8");
        if (!showingKeys(old)) return localeFailure("info.directText+50");
        ScopedResolveMode scope(next, "base");
        const char* path = next->nativeSlot == 1 ? ".\\Information\\eng\\OptionInfo.ini"
                                                       : ".\\Information\\jpn\\OptionInfo.ini";
        if (hostRoute(next, path, Operation::PackCheck).action != Action::Override)
            return localeFailure("info.OptionInfo.route");
        // A driver without working event queries must not pin unbounded
        // generations of GPU resources. Resume swaps after a drain or Reset.
        if (retired.size() >= 16) return localeFailure("info.retirementBacklog");
        retired.reserve(retired.size()+1);
        target = next;
        try {
            prepared = fn.create();
            if (!prepared) { cancel(); return localeFailure("info.create"); }
            field<DWORD>(prepared, 0xEC) = field<DWORD>(page, 0xA4);
            field<int>(prepared, 0xF0) = 0x1B8;
            field<int>(prepared, 0xF4) = 0x48;
            field<float>(prepared, 0xF8) = 0.7f;
            field<float>(prepared, 0xFC) = 0.9f;
            fn.load(prepared, path);
            const auto begin = field<uintptr_t>(prepared, 0xB0);
            const auto end = field<uintptr_t>(prepared, 0xB4);
            const auto reject = [this](const char* why) { cancel(); return localeFailure(why); };
            if (!begin || begin >= end) return reject("info.load.empty");
            if (!valid(next)) return reject("info.pageChanged");
            if (!copyKey(0x20)) return reject("info.primaryKey");
            if (!copyKey(0x38)) return reject("info.secondaryKey");
            if (!fn.verifyKeys(prepared, *next)) return reject("info.requiredKeys");
            // 11EAA0 advances the fade on every update. Preserve visibility and
            // exit phase, but keep the replacement's empty text/texture caches.
            for (DWORD offset : {0u, 4u, 0x100u})
                field<DWORD>(prepared, offset) = field<DWORD>(old, offset);
            return true;
        } catch (...) { cancel(); throw; }
    }
    // Called after page, direct-text state, device and load barrier rechecks.
    // reserve() in prepare guarantees no allocation between CAS and enqueue.
    bool swap(const Snapshot& next, uint64_t lastSubmittedFence) noexcept {
        if (!valid(next)) return localeFailure("info.swap.pageChanged");
        auto& slot = field<void*>(page, 0xD8);
        if (InterlockedCompareExchangePointer(&slot, prepared, old) != old) return localeFailure("info.swap.CAS");
        retired.push_back({old, lastSubmittedFence});
        auto* replacement = prepared;
        page = old = prepared = nullptr;
        target.reset();
        ScopedResolveMode scope(next, "base");
        fn.update(replacement);
        return true;
    }
    bool hasRetired() const noexcept { return !retired.empty(); }
    // Feed completed GPU fence values after Present, never a frame countdown.
    void retireThrough(uint64_t completed) noexcept {
        if (retired.empty()) return;
        retired.erase(std::remove_if(retired.begin(), retired.end(), [&](const Retired& object) {
            if (object.fence > completed) return false;
            fn.destroy(object.info);
            return true;
        }), retired.end());
    }
    void shutdownAfterDrain() noexcept { cancel(); retireThrough(UINT64_MAX); }
};
} // namespace i18n
