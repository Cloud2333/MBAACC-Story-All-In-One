#pragma once
#include "gdi.h"

namespace i18n {
enum class TextUse { Counted, CString, Prompt, ReplayError, Format, Caption, Title, Error };
struct TextSite {
    DWORD operand, literal;
    TextUse use;
    unsigned stockLength;
    const char* eng;
    const char* zh;
};
// Sorted by relocation operand. The two LOGFONT byte loops are deliberately absent.
inline constexpr TextSite textSites[] = {
    {0x005A45, 0x181F1C, TextUse::Format, 0, "%s\n\nContinue?", "\x25\x73\x0A\x0A\xCA\xC7\xB7\xF1\xBC\xCC\xD0\xF8\xA3\xBF"},
    {0x005A69, 0x181F30, TextUse::Caption, 0, "Error", "\xB4\xED\xCE\xF3"},
    {0x05EF36, 0x185654, TextUse::Counted, 12, "Matching", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4"},
    {0x05EF42, 0x185644, TextUse::Counted, 14, "Matching.", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E"},
    {0x05EF54, 0x185630, TextUse::Counted, 16, "Matching..", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E"},
    {0x05EF66, 0x185670, TextUse::Counted, 18, "Matching...", "\xD5\xFD\xD4\xDA\xC6\xA5\xC5\xE4\x2E\x2E\x2E"},
    {0x07E9DD, 0x1865B8, TextUse::Counted, 56, "Checking connection with opponent. Please wait", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2"},
    {0x07E9E9, 0x1865F4, TextUse::Counted, 58, "Checking connection with opponent. Please wait.", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E"},
    {0x07E9F8, 0x186630, TextUse::Counted, 60, "Checking connection with opponent. Please wait..", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E"},
    {0x07EA0A, 0x186670, TextUse::Counted, 62, "Checking connection with opponent. Please wait...", "\xD5\xFD\xD4\xDA\xC8\xB7\xC8\xCF\xD3\xEB\xB6\xD4\xCA\xD6\xB5\xC4\xCD\xA8\xD0\xC5\xD7\xB4\xCC\xAC\xA3\xAC\xC7\xEB\xC9\xD4\xBA\xF2\x2E\x2E\x2E"},
    {0x085084, 0x1869A8, TextUse::Prompt, 0, "Quit the game?", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"},
    {0x0850A7, 0x186930, TextUse::Prompt, 0, "Return to the title screen?", "\xC8\xB7\xB6\xA8\xD2\xAA\xB7\xB5\xBB\xD8\xB1\xEA\xCC\xE2\xBB\xAD\xC3\xE6\xC2\xF0\xA3\xBF"},
    {0x089B30, 0x186EEC, TextUse::Prompt, 0, "Restart the game to apply the V-Sync change?", "\xCE\xAA\xCA\xB9\xB4\xB9\xD6\xB1\xCD\xAC\xB2\xBD\xC9\xE8\xD6\xC3\xC9\xFA\xD0\xA7\xA3\xAC\xCA\xC7\xB7\xF1\xD6\xD8\xC6\xF4\xD3\xCE\xCF\xB7\xA3\xBF"},
    {0x091499, 0x1869A8, TextUse::Prompt, 0, "Quit the game?", "\xC8\xB7\xB6\xA8\xD2\xAA\xCD\xCB\xB3\xF6\xD3\xCE\xCF\xB7\xC2\xF0\xA3\xBF"},
    {0x096962, 0x187450, TextUse::Counted, 27, " [Folder not found]", "\x20\xA1\xB8\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9"},
    {0x096970, 0x187404, TextUse::Counted, 35, " [Replay file not found]", "\x20\xA1\xB8\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xA1\xB9"},
    {0x096AFF, 0x18742C, TextUse::Counted, 6, "Sion", "\xD7\xCF\xD4\xB7"},
    {0x096B64, 0x1874AC, TextUse::Counted, 12, "Arcueid", "\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"},
    {0x096BC6, 0x1874A4, TextUse::Counted, 6, "Ciel", "\xCF\xA3\xD2\xAE\xB6\xFB"},
    {0x096C28, 0x1874BC, TextUse::Counted, 8, "Akiha Tohno", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6"},
    {0x096C8A, 0x18747C, TextUse::Counted, 4, "Hisui", "\xF4\xE4\xB4\xE4"},
    {0x096CEC, 0x187474, TextUse::Counted, 4, "Kohaku", "\xE7\xFA\xE7\xEA"},
    {0x096D4E, 0x187484, TextUse::Counted, 10, "Hisui & Kohaku", "\xF4\xE4\xB4\xE4\xA3\xA6\xE7\xFA\xE7\xEA"},
    {0x096DB0, 0x187500, TextUse::Counted, 8, "Shiki Tohno", "\xD4\xB6\xD2\xB0\xD6\xBE\xB9\xF3"},
    {0x096E12, 0x187514, TextUse::Counted, 8, "Miyako Arima", "\xD3\xD0\xBC\xE4\xB6\xBC\xB9\xC5"},
    {0x096E74, 0x1874D0, TextUse::Counted, 12, "Wallachia", "\xCD\xDF\xC0\xAD\xC6\xEB\xD1\xC7\xD6\xAE\xD2\xB9"},
    {0x096ED6, 0x1874E8, TextUse::Counted, 12, "Nrvnqsr Chaos", "\xC4\xE1\xC2\xBB\xA1\xA4\xBF\xA8\xB0\xC2\xCB\xB9"},
    {0x096F38, 0x187554, TextUse::Counted, 12, "Vampire Sion", "\xCE\xFC\xD1\xAA\xB9\xED\xD7\xCF\xD4\xB7"},
    {0x096F9A, 0x18756C, TextUse::Counted, 16, "Red Arcueid", "\xB1\xA9\xD7\xDF\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"},
    {0x096FFC, 0x187528, TextUse::Counted, 8, "Vermilion Akiha", "\xB3\xE0\xD6\xF7\xC7\xEF\xD2\xB6"},
    {0x09705E, 0x187540, TextUse::Counted, 10, "Mech-Hisui", "\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"},
    {0x0970C0, 0x1875B0, TextUse::Counted, 8, "Shiki Nanaya", "\xC6\xDF\xD2\xB9\xD6\xBE\xB9\xF3"},
    {0x097116, 0x1875C4, TextUse::CString, 0, "Satsuki Yumizuka", "\xB9\xAD\xDA\xA3\xCE\xE5\xD4\xC2"},
    {0x09713E, 0x187590, TextUse::CString, 0, "Len", "\xC1\xAB"},
    {0x097166, 0x1875A0, TextUse::CString, 0, "Powered Ciel", "\xCD\xEA\xC8\xAB\xCE\xE4\xD7\xB0\xCF\xA3\xD2\xAE\xB6\xFB"},
    {0x09718E, 0x18760C, TextUse::CString, 0, "Neco-Arc", "\xC3\xA8\xBC\xA7"},
    {0x0971B6, 0x187620, TextUse::CString, 0, "Aoko Aozaki", "\xB2\xD4\xC6\xE9\xC7\xE0\xD7\xD3"},
    {0x0971DE, 0x1875E0, TextUse::CString, 0, "White Len", "\xB0\xD7\xC1\xAB"},
    {0x097206, 0x1875F0, TextUse::CString, 0, "Neco-Arc Chaos", "\xBB\xEC\xE3\xE7\xC3\xA8\xBC\xA7"},
    {0x09722E, 0x187660, TextUse::CString, 0, "Kouma Kishima", "\xD4\xFE\xBC\xE4\xBA\xEC\xC4\xA6"},
    {0x097256, 0x187674, TextUse::CString, 0, "Akiha Tohno (Uniform)", "\xD4\xB6\xD2\xB0\xC7\xEF\xD2\xB6\xA3\xA8\xD6\xC6\xB7\xFE\xA3\xA9"},
    {0x09727E, 0x187630, TextUse::CString, 0, "Riesbyfe", "\xC0\xF2\xD7\xC8\xB0\xDD\xEC\xB3"},
    {0x0972A6, 0x187650, TextUse::CString, 0, "Roa", "\xC2\xDE\xD1\xC7"},
    {0x0972CE, 0x1876D0, TextUse::CString, 0, "Neco & Mech-Hisui", "\xC3\xA8\xBC\xA7\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"},
    {0x0972F6, 0x1876EC, TextUse::CString, 0, "Kohaku & Mech-Hisui", "\xE7\xFA\xE7\xEA\xA3\xA6\xBB\xFA\xD0\xB5\xF4\xE4\xB4\xE4"},
    {0x09731E, 0x187690, TextUse::CString, 0, "Shiki Ryougi", "\xC1\xBD\xD2\xC7\xCA\xBD"},
    {0x097343, 0x1876AC, TextUse::CString, 0, "Archetype: Earth", "\xD5\xE6\xD7\xE6\xB0\xAE\xB6\xFB\xBF\xFC\xCC\xD8"},
    {0x097365, 0x187698, TextUse::CString, 0, "Unknown character", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB"},
    {0x097865, 0x187698, TextUse::CString, 0, "Unknown character", "\xCE\xB4\xD6\xAA\xBD\xC7\xC9\xAB"},
    {0x097E13, 0x187830, TextUse::ReplayError, 255, "Incompatible replay version", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xB0\xE6\xB1\xBE\xB2\xBB\xC6\xA5\xC5\xE4"},
    {0x097E3E, 0x187890, TextUse::ReplayError, 0, "Parent folder not found. Close the file menu first.", "\xC9\xCF\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA\xA3\xAC\xC7\xEB\xCF\xC8\xB9\xD8\xB1\xD5\xCE\xC4\xBC\xFE\xB2\xCB\xB5\xA5"},
    {0x097E45, 0x187870, TextUse::ReplayError, 0, "Folder not found", "\xCE\xC4\xBC\xFE\xBC\xD0\xB2\xBB\xB4\xE6\xD4\xDA"},
    {0x097E52, 0x1877E0, TextUse::ReplayError, 255, "Missing or unrecognized file", "\xCE\xC4\xBC\xFE\xB2\xBB\xB4\xE6\xD4\xDA\xBB\xF2\xCE\xAA\xCE\xB4\xD6\xAA\xCE\xC4\xBC\xFE"},
    {0x098862, 0x187900, TextUse::ReplayError, 0, "Go up one folder", "\xB7\xB5\xBB\xD8\xC9\xCF\xD2\xBB\xBC\xB6\xCE\xC4\xBC\xFE\xBC\xD0"},
    {0x09DE23, 0x187AE4, TextUse::ReplayError, 0, "Replay file too large", "\xC2\xBC\xCF\xF1\xCE\xC4\xBC\xFE\xCC\xE5\xBB\xFD\xB9\xFD\xB4\xF3"},
    {0x0F0A7D, 0x18A0A4, TextUse::Title, 13, " Startup Menu", "\x20\xC6\xF4\xB6\xAF\xB2\xCB\xB5\xA5"},
    {0x107786, 0x18AF08, TextUse::Error, 0, "Could not unpack background data. It may be out of date.", "\xCE\xDE\xB7\xA8\xD5\xFD\xB3\xA3\xD5\xB9\xBF\xAA\xB1\xB3\xBE\xB0\xCA\xFD\xBE\xDD\xA3\xAC\xCA\xFD\xBE\xDD\xB0\xE6\xB1\xBE\xBF\xC9\xC4\xDC\xB9\xFD\xBE\xC9"},
    {0x10EAE6, 0x18B14C, TextUse::Error, 0, "Could not create a Direct3D object.", "\xCE\xDE\xB7\xA8\xB4\xB4\xBD\xA8\x20\x44\x69\x72\x65\x63\x74\x33\x44\x20\xB6\xD4\xCF\xF3"},
    {0x10EC57, 0x18B178, TextUse::Error, 0, "Could not retrieve display adapter information.", "\xCE\xDE\xB7\xA8\xBB\xF1\xC8\xA1\xCF\xD4\xCA\xBE\xCA\xCA\xC5\xE4\xC6\xF7\xD0\xC5\xCF\xA2"},
    {0x10ED1E, 0x18B1A4, TextUse::Error, 0, "Direct3D is unavailable on this system.", "\xB5\xB1\xC7\xB0\xBB\xB7\xBE\xB3\xCE\xDE\xB7\xA8\xCA\xB9\xD3\xC3\x20\x44\x69\x72\x65\x63\x74\x33\x44"},
};

static_assert(std::size(textSites) == 60);
inline const TextSite* textSite(DWORD operand) {
    auto it = std::lower_bound(std::begin(textSites), std::end(textSites), operand,
                               [](const TextSite& site, DWORD key) { return site.operand < key; });
    return it != std::end(textSites) && it->operand == operand ? it : nullptr;
}
inline std::string_view selectText(const TextSite& site, AppLang lang, const char* original) {
    return lang == AppLang::Zh ? site.zh : lang == AppLang::Eng ? site.eng : original;
}
inline DWORD callerRva(const void* ret) {
    return DWORD(reinterpret_cast<uintptr_t>(ret) - reinterpret_cast<uintptr_t>(image));
}
struct TextBindings {
    // One per operand, not one per call. Several pushes reach the same tail.
    DWORD returns[std::size(textSites)]{};
    BYTE opcodes[std::size(textSites)]{};
    struct CountedSite { DWORD ret; const TextSite* site; };
    std::vector<CountedSite> counted;
};
inline TextBindings textBindings;

inline std::string_view countedText(DWORD ret, const char* bytes, size_t n, AppLang lang) {
    const auto& index = textBindings.counted;
    auto it = std::lower_bound(index.begin(), index.end(), ret,
        [](const TextBindings::CountedSite& entry, DWORD key) { return entry.ret < key; });
    for (; it != index.end() && it->ret == ret; ++it) {
        const auto& s = *it->site;
        if (bytes == host<const char*>(s.literal) && n == s.stockLength)
            return selectText(s, lang, bytes);
    }
    return {bytes, n};
}
inline void* __fastcall assignText(void* out, void*, const char* bytes, size_t n) {
    auto value = countedText(callerRva(_ReturnAddress()), bytes, n, current()->lang);
    return assign(out, value.data(), value.size());
}
inline void* __fastcall appendText(void* out, void*, const char* bytes, size_t n) {
    auto value = countedText(callerRva(_ReturnAddress()), bytes, n, current()->lang);
    return reinterpret_cast<void*(__thiscall*)(void*, const char*, size_t)>(image + 0x052140)(
        out, value.data(), value.size());
}
// Both E8 and E9 encode a rel32 after their one-byte opcode.
inline DWORD rel32Target(DWORD pc) {
    return pc + 5 + readUnaligned<DWORD>(image + pc + 1);
}
// Run only after the host image, section, HIGHLOW and original byte checks.
// Decode the small set of straight-line instructions between a counted push
// and 003F50 (assign) or 052140 (append). Follow unconditional branch tails, never scan inside immediates.
inline DWORD findAssignment(DWORD pc) {
    for (int i = 0; i < 16 && pc >= 0x1000 && pc < 0x160000; ++i) {
        const auto p = image + pc;
        const BYTE op = *p;
        if (op == 0xE8) {
            const DWORD target = rel32Target(pc);
            return (target == 0x003F50 || target == 0x052140) ? pc : 0;
        }
        if (op == 0xEB) { pc = pc+2+static_cast<signed char>(p[1]); continue; }
        if (op == 0xE9) { pc = rel32Target(pc); continue; }
        if (op == 0x90 || (op >= 0x50 && op <= 0x57)) { ++pc; continue; }
        if (op == 0x6A) { pc += 2; continue; }
        if (op == 0x68 || (op >= 0xB8 && op <= 0xBF)) { pc += 5; continue; }
        if (op != 0x8B && op != 0x89 && op != 0x8D && op != 0xC6 && op != 0xC7) return 0;
        const BYTE mod = p[1] >> 6, rm = p[1]&7;
        const bool sib = rm == 4 && mod != 3;
        const bool absolute = !mod && (rm == 5 || (sib && (p[2]&7) == 5));
        pc += 2 + int(sib) + (absolute || mod == 2 ? 4 : mod == 1 ? 1 : 0)
            + (op == 0xC7 ? 4 : op == 0xC6 ? 1 : 0);
    }
    return 0;
}
// pushad layout at EBP: EDI, ESI, EBP, ignored ESP, EBX, EDX, ECX,
// EAX, flags, return. A push adapter leaves one more DWORD after ret.
inline void __stdcall replaceOperand(DWORD* saved) noexcept {
    const auto* site = textSite(saved[9] - DWORD(image) - 4);
    if (!site) return;
    const BYTE opcode = textBindings.opcodes[site-textSites];
    const auto* stock = host<const char*>(site->literal);
    const auto value = selectText(*site, current()->lang, stock);
    if (opcode == 0x68) {
        saved[10] = DWORD(value.data());
        if (site->use == TextUse::Title && saved[11] == site->stockLength)
            saved[11] = DWORD(value.size());
    } else saved[7-(opcode-0xB8)] = DWORD(value.data());
}
__declspec(naked) inline void pushText() {
    __asm push [esp]
    MBAACC_SAVE_STATE
    __asm push ebp
    __asm call replaceOperand
    MBAACC_RESTORE_STATE
    __asm ret
}
__declspec(naked) inline void movText() {
    MBAACC_SAVE_STATE
    __asm push ebp
    __asm call replaceOperand
    MBAACC_RESTORE_STATE
    __asm ret
}
inline bool buildTextHooks(std::vector<Hook>& hooks, DWORD& failedOperand) {
    std::vector<Hook> batch;
    TextBindings bindings{};
    for (size_t i = 0; i < std::size(textSites); ++i) {
        const auto& s = textSites[i];
        failedOperand = s.operand;
        const auto op = image[s.operand-1];
        if (readUnaligned<BYTE*>(image + s.operand) != image+s.literal) return false;
        if (s.use == TextUse::Counted || s.use == TextUse::Title) {
            if (op != 0x68 || image[s.operand-3] != 0x6A || image[s.operand-2] != s.stockLength ||
                strlen(host<const char*>(s.literal)) != s.stockLength) return false;
            if (s.use == TextUse::Counted) {
                const auto pc = findAssignment(s.operand+4);
                if (!pc) return false;
                const DWORD target = rel32Target(pc);
                bindings.returns[i] = pc+5;
                bindings.counted.push_back({pc+5, &s});
                if (std::none_of(batch.begin(), batch.end(), [pc](const Hook& h) { return h.rva == pc; }))
                    batch.push_back(call(pc, target, target == 0x052140 ? appendText : assignText));
                continue;
            }
        }
        // Keep the stock format and buffer untouched. The W bridge replaces
        // only the known suffix after the host has formatted its argument.
        if (s.use == TextUse::Format) continue;
        if (op != 0x68 && (op < 0xB8 || op > 0xBF || op == 0xBC)) return false;
        bindings.opcodes[i] = op;
        batch.push_back({s.operand-1, PatchKind::LiteralCall, 5, s.literal,
                         reinterpret_cast<const void*>(op == 0x68 ? pushText : movText)});
    }
    std::stable_sort(bindings.counted.begin(), bindings.counted.end(),
        [](const auto& a, const auto& b) { return a.ret < b.ret; });
    hooks.insert(hooks.end(), batch.begin(), batch.end());
    textBindings = std::move(bindings);
    failedOperand = 0;
    return true;
}

// Unrecognized controls, filenames, player/Steam data and OS errors retain A.
inline bool decodeWindowString(DWORD ret, const char* bytes, AppLang lang, std::wstring& result) {
    if (!bytes) return false;
    const auto n = strnlen_s(bytes, 32768);
    if (n >= 32768) return false;
    UINT cp = 0;
    for (const auto& s : textSites) {
        if (bytes == s.zh) { cp = 936; break; }
        if (bytes == host<const char*>(s.literal) || bytes == s.eng) { cp = 932; break; }
    }
    const std::string_view src(bytes, n);
    if (ret == 0x005A76 || ret == 0x0F0AA0) {
        const bool prompt = ret == 0x005A76;
        const auto& site = *textSite(prompt ? 0x005A45 : 0x0F0A7D);
        const char* original = host<const char*>(site.literal);
        auto localized = selectText(site, lang, original);
        auto suffix = prompt ? std::string_view(original+2) : localized;
        if (!suffix.empty() && n >= suffix.size() && src.substr(n-suffix.size()) == suffix) {
            const auto prefix = src.substr(0, n-suffix.size());
            if (!cp) for (unsigned char c : prefix) if (c >= 0x80) return false;
            result = wideText(bytes, int(prefix.size()), cp ? cp : 932);
            if (result.empty() && !prefix.empty()) return false;
            if (prompt) localized.remove_prefix(2);
            result += wideText(localized.data(), int(localized.size()), codePage(lang));
            return true;
        }
    }
    if (!cp) for (unsigned char c : src) if (c >= 0x80) return false;
    result = wideText(bytes, int(n), cp ? cp : 932);
    return !n || !result.empty();
}
template<size_t N> inline bool knownWindowCall(const DWORD (&operands)[N], DWORD ret) {
    return std::find(std::begin(operands), std::end(operands), ret-4) != std::end(operands);
}
inline int WINAPI messageBox(HWND hwnd, LPCSTR text, LPCSTR caption, UINT flags) noexcept {
    constexpr DWORD sites[] = {0x005A72,0x005D8B,0x0278F1,0x0296E3,0x0F3292,0x119507,0x11954D,0x1195AC};
    const DWORD ret = callerRva(_ReturnAddress());
    try {
        const auto lang = current()->lang;
        std::wstring body, title;
        if (knownWindowCall(sites,ret) && (!text || decodeWindowString(ret,text,lang,body)) &&
            (!caption || decodeWindowString(ret,caption,lang,title)))
            return MessageBoxW(hwnd, text ? body.c_str() : nullptr, caption ? title.c_str() : nullptr, flags);
    } catch (...) { report("Message conversion failed"); }
    return MessageBoxA(hwnd,text,caption,flags);
}
inline BOOL setControlText(HWND hwnd, const std::wstring& w) {
    const auto ok = SetWindowTextW(hwnd,w.c_str());
    if (ok && !IsWindowUnicode(hwnd)) {
        std::vector<wchar_t> readback(w.size()+1);
        GetWindowTextW(hwnd,readback.data(),int(readback.size()));
        if (w != readback.data()) report("ANSI control did not preserve Unicode text");
    }
    return ok;
}
inline BOOL WINAPI setWindowText(HWND hwnd, LPCSTR text) noexcept {
    constexpr DWORD sites[] = {0x038FBD,0x0F0A9C};
    const auto ret = callerRva(_ReturnAddress());
    try {
        std::wstring w;
        if (knownWindowCall(sites,ret) && decodeWindowString(ret,text,current()->lang,w))
            return setControlText(hwnd,w);
    } catch (...) { report("Window title conversion failed"); }
    return SetWindowTextA(hwnd,text);
}
inline BOOL WINAPI setDlgItemText(HWND hwnd, int id, LPCSTR text) noexcept {
    constexpr DWORD sites[] = {0x0F0ED9,0x0F14DB,0x127A69,0x128222,0x128318};
    const auto ret = callerRva(_ReturnAddress());
    try {
        std::wstring w;
        if (knownWindowCall(sites,ret) && decodeWindowString(ret,text,current()->lang,w))
            return setControlText(GetDlgItem(hwnd,id),w);
    } catch (...) { report("Dialog conversion failed"); }
    return SetDlgItemTextA(hwnd,id,text);
}
using MediaAlias = const wchar_t*(*)(const char* path) noexcept;
inline MediaAlias mediaAlias = nullptr;
inline int WINAPI mediaPath(UINT, DWORD, LPCSTR path, int count, LPWSTR out, int capacity) noexcept {
    if (!path || !out || count != -1 || capacity <= 0 || capacity > MAX_PATH) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    *out = 0;
    if (const auto* wide = mediaAlias ? mediaAlias(path) : nullptr) {
        const auto n = wcsnlen_s(wide, capacity);
        if (n == size_t(capacity)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
        wmemcpy(out,wide,n+1);
        return int(n+1);
    }
    const int n = MultiByteToWideChar(932,MB_ERR_INVALID_CHARS,path,-1,out,capacity);
    if (!n) *out = 0;
    return n;
}
inline const Hook windowsTextHooks[] = {
    pointer(0x16B284, messageBox), pointer(0x16B258, setWindowText), pointer(0x16B2B8, setDlgItemText),
    indirect(0x06A003, 0x16B11C, mediaPath)
};
} // namespace i18n
