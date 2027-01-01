#pragma once
// Typed unaligned memory helpers, PE32 header checks, and hash-verified StockImage mapping.
#include "mbaa_rva.h"
#include "digest.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <vector>

namespace mbaa {
// --- Image Views & Typed Memory Access ---

struct ImageView {
    const BYTE* data;
    std::size_t size;
    bool valid() const noexcept {
        return data && size >= rva::image::kSize;
    }
};
struct MutableImage {
    BYTE* data;
    std::size_t size;
    ImageView view() const noexcept {
        return {data, size};
    }
};

// A displacement, packed field or instruction operand is not necessarily aligned.
template <class T> inline T load(const void* base, std::size_t offset = 0) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    T value;
    std::memcpy(&value, static_cast<const BYTE*>(base) + offset, sizeof(T));
    return value;
}
template <class T> inline void store(void* base, std::size_t offset, const T& value) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    std::memcpy(static_cast<BYTE*>(base) + offset, &value, sizeof(T));
}
// Only for correctly aligned host objects. Preserve cv qualification and write-through.
template <class T> inline T& ref(void* base, std::size_t offset) noexcept {
    return *reinterpret_cast<T*>(static_cast<BYTE*>(base) + offset);
}
// Pass the resolved address so the test host can dispatch to its own typed stubs.
template <class Sig> inline Sig fn(BYTE* address) noexcept {
    static_assert(std::is_pointer_v<Sig>);
    return reinterpret_cast<Sig>(address);
}
// --- PE Inspection & Hash-Verified Stock Image ---

inline const IMAGE_NT_HEADERS32* livePeHeaders(const void* imageBase) noexcept {
    if (!imageBase) {
        return nullptr;
    }
    const auto* bytes = static_cast<const BYTE*>(imageBase);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(bytes);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) ||
        static_cast<DWORD>(dos->e_lfanew) > 0x1000u - sizeof(IMAGE_NT_HEADERS32)) {
        return nullptr;
    }
    const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(bytes + dos->e_lfanew);
    if (pe->Signature != IMAGE_NT_SIGNATURE ||
        pe->FileHeader.SizeOfOptionalHeader < sizeof(IMAGE_OPTIONAL_HEADER32) ||
        pe->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        return nullptr;
    }
    return pe;
}
// Map a hash-verified *data copy*. No executable image is loaded by the installer.
struct StockImage {
    BYTE* const live;
    std::vector<BYTE> mapped;
    std::vector<DWORD> relocations;
    DWORD codeEnd{}, rdataEnd{};
    static constexpr char digest[] =
        "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46";

    StockImage(const std::string& bytes, BYTE* base) : live(base) {
        require(live != nullptr, "Missing host image");
        require(sha256(bytes) == digest, "Unsupported MBAA.exe SHA-256");
        require(bytes.size() >= sizeof(IMAGE_DOS_HEADER) + sizeof(IMAGE_NT_HEADERS32),
                "Invalid PE image");
        const auto src = reinterpret_cast<const BYTE*>(bytes.data());
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(src);
        require(dos->e_magic == IMAGE_DOS_SIGNATURE &&
                    dos->e_lfanew >= static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) &&
                    static_cast<size_t>(dos->e_lfanew) <= bytes.size() - sizeof(IMAGE_NT_HEADERS32),
                "Invalid PE image");
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(src + dos->e_lfanew);
        const auto& opt = pe->OptionalHeader;
        const size_t sectionOffset = static_cast<size_t>(dos->e_lfanew) +
                                     offsetof(IMAGE_NT_HEADERS32, OptionalHeader) +
                                     pe->FileHeader.SizeOfOptionalHeader;
        require(pe->Signature == IMAGE_NT_SIGNATURE &&
                    pe->FileHeader.SizeOfOptionalHeader >= sizeof(IMAGE_OPTIONAL_HEADER32) &&
                    opt.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
                    pe->FileHeader.NumberOfSections >= 2 && sectionOffset <= bytes.size() &&
                    size_t(pe->FileHeader.NumberOfSections) * sizeof(IMAGE_SECTION_HEADER) <=
                        bytes.size() - sectionOffset &&
                    opt.SizeOfImage >= 0x1000 && opt.SizeOfHeaders <= opt.SizeOfImage &&
                    opt.SizeOfHeaders <= bytes.size(),
                "Invalid PE headers");
        mapped.resize(opt.SizeOfImage);
        std::memcpy(mapped.data(), src, opt.SizeOfHeaders);
        auto section = IMAGE_FIRST_SECTION(pe);
        for (unsigned i = 0; i < pe->FileHeader.NumberOfSections; ++i) {
            require(section[i].PointerToRawData <= bytes.size() &&
                        section[i].SizeOfRawData <= bytes.size() - section[i].PointerToRawData &&
                        section[i].VirtualAddress <= mapped.size() &&
                        section[i].SizeOfRawData <= mapped.size() - section[i].VirtualAddress,
                    "Invalid PE section");
            if (section[i].SizeOfRawData) {
                std::memcpy(mapped.data() + section[i].VirtualAddress,
                            src + section[i].PointerToRawData, section[i].SizeOfRawData);
            }
        }
        require(section[0].Misc.VirtualSize <= mapped.size() - section[0].VirtualAddress &&
                    section[1].Misc.VirtualSize <= mapped.size() - section[1].VirtualAddress,
                "Invalid PE section bounds");
        codeEnd = section[0].VirtualAddress + section[0].Misc.VirtualSize;
        rdataEnd = section[1].VirtualAddress + section[1].Misc.VirtualSize;
        const auto& dir = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        require(dir.VirtualAddress <= mapped.size() &&
                    dir.Size <= mapped.size() - dir.VirtualAddress,
                "Invalid PE relocation directory");
        const DWORD delta =
            static_cast<DWORD>(reinterpret_cast<uintptr_t>(base)) - opt.ImageBase;
        relocations.reserve(dir.Size / 2);
        for (DWORD off = 0; off < dir.Size;) {
            require(sizeof(IMAGE_BASE_RELOCATION) <= dir.Size - off, "Truncated relocation block");
            auto block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(mapped.data() +
                                                                        dir.VirtualAddress + off);
            require(block->SizeOfBlock >= sizeof(*block) && block->SizeOfBlock <= dir.Size - off &&
                        block->VirtualAddress <= mapped.size(),
                    "Invalid relocation block");
            const auto words = reinterpret_cast<const WORD*>(block + 1);
            for (unsigned i = 0; i < (block->SizeOfBlock - sizeof(*block)) / 2; ++i) {
                if (words[i] >> 12 != IMAGE_REL_BASED_HIGHLOW) {
                    continue;
                }
                const uint64_t rva64 = uint64_t(block->VirtualAddress) + (words[i] & 4095u);
                require(rva64 + 4 <= mapped.size(), "Invalid relocation target");
                const auto rva = static_cast<DWORD>(rva64);
                relocations.push_back(rva);
                store(mapped.data(), rva, load<DWORD>(mapped.data() + rva) + delta);
            }
            off += block->SizeOfBlock;
        }
        std::sort(relocations.begin(), relocations.end());
    }
    void match(DWORD rva, DWORD size) const {
        require(size && rva >= 0x1000 && rva < rdataEnd && size <= rdataEnd - rva &&
                    (rva >= rva::image::kRdata || rva + size <= codeEnd) &&
                    std::memcmp(live + rva, mapped.data() + rva, size) == 0,
                "Host signature mismatch");
    }
    bool hasRelocation(DWORD rva) const noexcept {
        return std::binary_search(relocations.begin(), relocations.end(), rva);
    }
    void checkRelocation(DWORD rva, DWORD target) const {
        require(hasRelocation(rva) && target < mapped.size() &&
                    load<BYTE*>(live + rva) == live + target,
                "Wrong relocated operand");
    }
    void operand(DWORD rva, DWORD target) const {
        match(rva, 4);
        checkRelocation(rva, target);
    }
};
} // namespace mbaa
