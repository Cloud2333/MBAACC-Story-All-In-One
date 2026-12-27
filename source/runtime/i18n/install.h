#pragma once
#include "catalog.h"

namespace i18n {
// Map a hash-verified *data copy*. No executable image is loaded by the installer.
struct StockImage {
    std::vector<BYTE> mapped;
    std::vector<DWORD> relocations;
    DWORD codeEnd{}, rdataEnd{};
    static constexpr char digest[] = "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46";

    StockImage(const std::string& bytes, BYTE* base) {
        require(sha256(bytes) == digest, "Unsupported MBAA.exe SHA-256");
        const auto src = reinterpret_cast<const BYTE*>(bytes.data());
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(src +
            reinterpret_cast<const IMAGE_DOS_HEADER*>(src)->e_lfanew);
        const auto& opt = pe->OptionalHeader;
        mapped.resize(opt.SizeOfImage);
        memcpy(mapped.data(), src, opt.SizeOfHeaders);
        auto section = IMAGE_FIRST_SECTION(pe);
        codeEnd = section[0].VirtualAddress + section[0].Misc.VirtualSize;
        rdataEnd = section[1].VirtualAddress + section[1].Misc.VirtualSize;
        for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i)
            memcpy(mapped.data() + section[i].VirtualAddress, src + section[i].PointerToRawData,
                   section[i].SizeOfRawData);
        const auto& dir = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        relocations.reserve(dir.Size / 2);
        for (DWORD off = 0; off < dir.Size;) {
            auto block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(mapped.data()+dir.VirtualAddress+off);
            const auto words = reinterpret_cast<const WORD*>(block+1);
            for (unsigned i = 0; i < (block->SizeOfBlock-sizeof(*block))/2; ++i) {
                if (words[i] >> 12 != IMAGE_REL_BASED_HIGHLOW) continue;
                const DWORD rva = block->VirtualAddress+(words[i]&4095);
                relocations.push_back(rva);
                DWORD relocated = readUnaligned<DWORD>(mapped.data() + rva) + (DWORD(base) - opt.ImageBase);
                memcpy(mapped.data() + rva, &relocated, sizeof(relocated));
            }
            off += block->SizeOfBlock;
        }
        std::sort(relocations.begin(), relocations.end());
    }
    void match(DWORD rva, DWORD size) const {
        require(size && rva >= 0x1000 && rva < rdataEnd && size <= rdataEnd-rva &&
                (rva >= 0x16B000 || rva+size <= codeEnd) &&
                memcmp(image+rva,mapped.data()+rva,size)==0, "Host signature mismatch");
    }
    bool hasRelocation(DWORD rva) const noexcept {
        return std::binary_search(relocations.begin(), relocations.end(), rva);
    }
    void operand(DWORD rva, DWORD target) const {
        match(rva,4);
        require(hasRelocation(rva) &&
                readUnaligned<BYTE*>(image + rva) == image + target, "Wrong relocated operand");
    }
};
struct Import { DWORD slot; const wchar_t* dll; const char* symbol; };
inline constexpr Import imports[] = {
    {0x16B014,L"gdi32.dll","GetTextMetricsA"}, {0x16B018,L"gdi32.dll","CreateFontIndirectA"},
    {0x16B01C,L"gdi32.dll","GetGlyphOutlineA"}, {0x16B028,L"gdi32.dll","DeleteObject"},
    {0x16B07C,L"kernel32.dll","CreateFileA"}, {0x16B124,L"kernel32.dll","GetFileAttributesA"},
    {0x16B1EC,L"kernel32.dll","CreateFileW"}, {0x16B11C,L"kernel32.dll","MultiByteToWideChar"},
    {0x16B284,L"user32.dll","MessageBoxA"}, {0x16B258,L"user32.dll","SetWindowTextA"},
    {0x16B2B8,L"user32.dll","SetDlgItemTextA"}, {0x16B3F4,L"d3dx9_36.dll","D3DXCreateFontA"}
};
inline void checkImport(DWORD slot) {
    for (const auto& entry : imports) if (entry.slot == slot) {
        const auto lib = GetModuleHandleW(entry.dll);
        const auto proc = lib ? GetProcAddress(lib, entry.symbol) : nullptr;
        require(proc && global<FARPROC>(slot) == proc, entry.symbol);
        return;
    }
    throw std::runtime_error("Unrecognized import");
}

struct Write {
    Hook hook;
    std::array<BYTE,16> before{}, after{};
};
inline std::vector<Write> validateBatch(const StockImage& stock, std::vector<Hook> hooks) {
    std::sort(hooks.begin(),hooks.end(),[](const Hook& a, const Hook& b){ return a.rva < b.rva; });
    std::vector<Write> result;
    DWORD end = 0;
    for (const auto& h : hooks) {
        const auto site = h.rva;
        require(site >= end && h.span && h.span <= 16 && h.replacement, "Overlapping or invalid patches");
        end = site + h.span;
        Write w{h};
        if (h.kind == PatchKind::Pointer && !h.originalTarget) checkImport(site);
        else stock.match(site,h.span);
        auto p = image + site;
        memcpy(w.before.data(),p,h.span);
        if (h.kind == PatchKind::Bytes) {
            memcpy(w.after.data(),h.replacement,h.span);
        } else if (h.kind == PatchKind::Pointer) {
            require(h.span == 4, "Invalid pointer width");
            if (h.originalTarget) stock.operand(site,h.originalTarget);
            memcpy(w.after.data(), &h.replacement,4);
        } else {
            require(h.span >= 5 && end <= stock.codeEnd, "Bad instruction span");
            switch (h.kind) {
            case PatchKind::Call:
                require(*p==0xE8 && site+5+readUnaligned<DWORD>(p + 1)==h.originalTarget,"Wrong E8 target");
                break;
            case PatchKind::Indirect:
                require(*p==0xFF && p[1]==0x15 && h.span==6,"Wrong indirect call");
                stock.operand(site+2,h.originalTarget);
                checkImport(h.originalTarget);
                break;
            case PatchKind::LiteralCall: stock.operand(site+1,h.originalTarget); break;
            case PatchKind::InlineCall: case PatchKind::Jump: break;
            default: throw std::runtime_error("Invalid branch type");
            }
            w.after.fill(0x90);
            w.after[0] = h.kind == PatchKind::Jump ? 0xE9 : 0xE8;
            const DWORD displacement = DWORD(h.replacement) - DWORD(p+5);
            memcpy(w.after.data()+1,&displacement,4);
        }
        result.push_back(w);
    }
    return result;
}

// All allocations, decoding and validation finish before the first protection change.
inline bool commitBatch(const std::vector<Write>& writes) {
    std::map<DWORD,DWORD> pages;
    for (const auto& w : writes) {
        pages.emplace(w.hook.rva & ~4095u,0);
        pages.emplace((w.hook.rva+w.hook.span-1) & ~4095u,0);
    }
    auto restore = [&] {
        bool ok = true;
        for (auto& page : pages) if (page.second) {
            DWORD ignored;
            if (!VirtualProtect(image+page.first,4096,page.second,&ignored)) ok = false;
        }
        return ok;
    };
    auto unlock = [&] {
        for (auto& page : pages) {
            DWORD old;
            if (!VirtualProtect(image+page.first,4096,PAGE_EXECUTE_READWRITE,&old)) return false;
            if (!page.second) page.second = old;
        }
        return true;
    };
    if (!unlock()) { restore(); return false; }
    for (const auto& w : writes) if (memcmp(image+w.hook.rva,w.before.data(),w.hook.span)) {
        restore();
        return false;
    }
    for (const auto& w : writes) memcpy(image+w.hook.rva,w.after.data(),w.hook.span);
    if (FlushInstructionCache(GetCurrentProcess(),image,0x16B000) && restore()) return true;
    if (unlock()) {
        for (auto it = writes.rbegin(); it != writes.rend(); ++it)
            memcpy(image+it->hook.rva,it->before.data(),it->hook.span);
        FlushInstructionCache(GetCurrentProcess(),image,0x16B000);
    } else report("Cannot reacquire patch pages for rollback");
    restore();
    return false;
}
} // namespace i18n
