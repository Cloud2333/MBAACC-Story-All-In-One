#pragma once
// Validated binary patch descriptors, call-site specs, IAT allowlist, and atomic batch commit.
#include "pe.h"
#include <array>
#include <cstring>
#include <map>

namespace mbaa {
// --- Patch Descriptors & Call Specs ---

// Integration consumes these descriptors in its single validated patch batch.
// Call = E8, Indirect = FF 15 replaced by E8 + NOP, Pointer = IAT/vtable.
// LiteralCall is a five-byte push/mov imm32 replaced by E8. Validate the
// original relocated operand at rva+1, not a relative call destination.
enum class PatchKind { Call, Jump, Indirect, Pointer, LiteralCall, Bytes, InlineCall };
struct Hook {
    DWORD rva;
    PatchKind kind;
    DWORD span;
    DWORD originalTarget; // RVA for direct calls, IAT operand or vtable entry
    const void* replacement;
};
template <class F> inline Hook call(DWORD site, DWORD original, F replacement) {
    return {site, PatchKind::Call, 5, original, reinterpret_cast<const void*>(replacement)};
}
template <class F> inline Hook jump(DWORD site, DWORD length, F replacement) {
    return {site, PatchKind::Jump, length, 0, reinterpret_cast<const void*>(replacement)};
}
template <class F> inline Hook pointer(DWORD site, F replacement, DWORD original = 0) {
    return {site, PatchKind::Pointer, 4, original, reinterpret_cast<const void*>(replacement)};
}
template <class F> inline Hook indirect(DWORD site, DWORD slot, F replacement) {
    return {site, PatchKind::Indirect, 6, slot, reinterpret_cast<const void*>(replacement)};
}

// The same table drives preflight and registration. A check-only call must stay native.
struct CheckOnly {};
struct CallSpec {
    const DWORD* sites;
    size_t count;
    DWORD original;
    const void* replacement;

    template <size_t N>
    constexpr CallSpec(const DWORD (&group)[N], DWORD target, CheckOnly) noexcept
        : sites(group), count(N), original(target), replacement(nullptr) {}
    template <size_t N, class F>
    CallSpec(const DWORD (&group)[N], DWORD target, F* callback) noexcept
        : sites(group), count(N), original(target),
          replacement(reinterpret_cast<const void*>(callback)) {}

    bool matches(const BYTE* base) const noexcept {
        for (size_t i = 0; i < count; ++i) {
            const auto pc = sites[i];
            if (base[pc] != 0xE8 || pc + 5 + load<DWORD>(base, pc + 1) != original) {
                return false;
            }
        }
        return true;
    }
};
template <size_t N> inline bool checkCalls(const BYTE* base, const CallSpec (&specs)[N]) noexcept {
    for (const auto& spec : specs) {
        if (!spec.matches(base)) {
            return false;
        }
    }
    return true;
}
template <size_t N> inline void appendCalls(std::vector<Hook>& hooks, const CallSpec (&specs)[N]) {
    for (const auto& spec : specs) {
        if (spec.replacement) {
            for (size_t i = 0; i < spec.count; ++i) {
                hooks.push_back(call(spec.sites[i], spec.original, spec.replacement));
            }
        }
    }
}

// --- Allowed Import Slots ---

struct Import {
    DWORD slot;
    const wchar_t* dll;
    const char* symbol;
};
inline constexpr Import imports[] = {{0x16B014, L"gdi32.dll", "GetTextMetricsA"},
                                     {0x16B018, L"gdi32.dll", "CreateFontIndirectA"},
                                     {0x16B01C, L"gdi32.dll", "GetGlyphOutlineA"},
                                     {0x16B028, L"gdi32.dll", "DeleteObject"},
                                     {0x16B07C, L"kernel32.dll", "CreateFileA"},
                                     {0x16B124, L"kernel32.dll", "GetFileAttributesA"},
                                     {0x16B1EC, L"kernel32.dll", "CreateFileW"},
                                     {0x16B11C, L"kernel32.dll", "MultiByteToWideChar"},
                                     {0x16B284, L"user32.dll", "MessageBoxA"},
                                     {0x16B258, L"user32.dll", "SetWindowTextA"},
                                     {0x16B2B8, L"user32.dll", "SetDlgItemTextA"},
                                     {0x16B3F4, L"d3dx9_36.dll", "D3DXCreateFontA"}};

// Only these exact, aligned IAT slots can be redirected.
inline constexpr auto importSlots = [] {
    std::array<const Import*, (0x16B3F4 - rva::image::kRdata) / 4 + 1> slots{};
    for (const auto& entry : imports) {
        slots[(entry.slot - rva::image::kRdata) / 4] = &entry;
    }
    return slots;
}();
inline void checkImport(const BYTE* live, DWORD slot) {
    require(live != nullptr && slot >= rva::image::kRdata && !(slot & 3), "Unrecognized import");
    const auto index = (slot - rva::image::kRdata) / 4;
    require(index < importSlots.size() && importSlots[index], "Unrecognized import");
    const auto& entry = *importSlots[index];
    const auto lib = GetModuleHandleW(entry.dll);
    const auto proc = lib ? GetProcAddress(lib, entry.symbol) : nullptr;
    require(proc && load<FARPROC>(live, slot) == proc, entry.symbol);
}
// --- Batch Validation & Atomic Commit ---

struct Write {
    Hook hook;
    std::array<BYTE, 16> before{}, after{};
};

inline void sortHooks(std::vector<Hook>& hooks) {
    std::sort(hooks.begin(), hooks.end(),
              [](const Hook& a, const Hook& b) { return a.rva < b.rva; });
}
inline uint64_t checkSpan(const Hook& hook, uint64_t previousEnd, DWORD limit) {
    const uint64_t end = uint64_t(hook.rva) + hook.span;
    require(hook.rva >= previousEnd && hook.span && hook.span <= 16 && end <= limit &&
                hook.replacement,
            "Overlapping or invalid patches");
    return end;
}
inline std::vector<Write> validateBatch(const StockImage& stock, std::vector<Hook> hooks) {
    sortHooks(hooks);
    std::vector<Write> result;
    result.reserve(hooks.size());
    uint64_t end = 0;
    for (const auto& h : hooks) {
        end = checkSpan(h, end, stock.rdataEnd);
        const auto site = h.rva;
        Write w{h};
        if (h.kind == PatchKind::Pointer) {
            require(h.span == 4, "Invalid pointer width");
        }
        if (h.kind == PatchKind::Pointer && !h.originalTarget) {
            checkImport(stock.live, site);
        } else {
            stock.match(site, h.span);
        }
        const auto p = stock.live + site;
        std::memcpy(w.before.data(), p, h.span);
        if (h.kind == PatchKind::Bytes) {
            std::memcpy(w.after.data(), h.replacement, h.span);
        } else if (h.kind == PatchKind::Pointer) {
            if (h.originalTarget) {
                stock.checkRelocation(site, h.originalTarget);
            }
            std::memcpy(w.after.data(), &h.replacement, 4);
        } else {
            require(h.span >= 5 && end <= stock.codeEnd, "Bad instruction span");
            switch (h.kind) {
            case PatchKind::Call:
                require(h.span == 5 && *p == 0xE8 &&
                            site + 5 + load<DWORD>(p + 1) == h.originalTarget,
                        "Wrong E8 target");
                break;
            case PatchKind::Indirect:
                require(*p == 0xFF && p[1] == 0x15 && h.span == 6, "Wrong indirect call");
                stock.checkRelocation(site + 2, h.originalTarget);
                checkImport(stock.live, h.originalTarget);
                break;
            case PatchKind::LiteralCall:
                stock.checkRelocation(site + 1, h.originalTarget);
                break;
            case PatchKind::InlineCall:
            case PatchKind::Jump:
                break;
            default:
                throw std::runtime_error("Invalid branch type");
            }
            w.after.fill(0x90);
            w.after[0] = h.kind == PatchKind::Jump ? 0xE9 : 0xE8;
            const DWORD displacement = DWORD(h.replacement) - DWORD(p + 5);
            store(w.after.data(), 1, displacement);
        }
        result.push_back(w);
    }
    return result;
}
// All allocations, decoding and validation finish before the first protection change.
inline bool commitBatch(BYTE* image, const std::vector<Write>& writes,
                        void (*report)(const char*) noexcept) {
    if (!image) {
        return false;
    }
    if (writes.empty()) {
        return true;
    }
    std::map<DWORD, DWORD> pages;
    for (const auto& w : writes) {
        if (!w.hook.span || w.hook.span > w.before.size() ||
            w.hook.rva > ~DWORD{0} - (w.hook.span - 1)) {
            return false;
        }
        const DWORD firstPage = w.hook.rva & ~4095u;
        const DWORD lastPage = (w.hook.rva + w.hook.span - 1) & ~4095u;
        pages.emplace(firstPage, 0);
        if (lastPage != firstPage) {
            pages.emplace(lastPage, 0);
        }
    }
    auto restore = [&] {
        bool ok = true;
        for (auto& page : pages) {
            if (page.second) {
                DWORD ignored;
                if (!VirtualProtect(image + page.first, 4096, page.second, &ignored)) {
                    ok = false;
                }
            }
        }
        return ok;
    };
    auto unlock = [&] {
        for (auto& page : pages) {
            DWORD old;
            if (!VirtualProtect(image + page.first, 4096, PAGE_EXECUTE_READWRITE, &old)) {
                return false;
            }
            if (!page.second) {
                page.second = old;
            }
        }
        return true;
    };
    if (!unlock()) {
        restore();
        return false;
    }
    for (const auto& w : writes) {
        if (std::memcmp(image + w.hook.rva, w.before.data(), w.hook.span)) {
            restore();
            return false;
        }
    }
    for (const auto& w : writes) {
        std::memcpy(image + w.hook.rva, w.after.data(), w.hook.span);
    }
    const bool flushed =
        FlushInstructionCache(GetCurrentProcess(), image, rva::image::kRdata) != FALSE;
    if (flushed && restore()) {
        return true;
    }
    if (!flushed || unlock()) {
        for (auto it = writes.rbegin(); it != writes.rend(); ++it) {
            std::memcpy(image + it->hook.rva, it->before.data(), it->hook.span);
        }
        FlushInstructionCache(GetCurrentProcess(), image, rva::image::kRdata);
    } else if (report) {
        report("Cannot reacquire patch pages for rollback");
    }
    restore();
    return false;
}
} // namespace mbaa
