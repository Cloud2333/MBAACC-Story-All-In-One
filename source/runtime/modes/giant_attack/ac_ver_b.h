#pragma once
#include <cstdint>

// MBACPC Ver.B / 702666cc1371a981e03953f423c912e8b95c76f7713aea6443888c86132a25f4
// Reassemble the three x86 calculations with pointers in place of AC's
// absolute globals. No donor EXE, code injection or per-frame score model.
namespace giant_attack::ac_ver_b {

// 455096 -> 451A10. Signed raw attack power, not scaled HP loss. The
// upper limits at VA 49416C are exclusive. EAX also returns the award.
constexpr int32_t hitTable[][2] = {
    {1,100}, {2,200}, {4,300}, {8,500}, {10,700}, {15,900}, {20,1000},
    {30,1200}, {50,1500}, {80,2000}
};

__declspec(naked) inline int __cdecl hit(uint32_t* /*units*/, int /*power*/) {
    __asm {
        mov edx, [esp + 8]
        xor eax, eax
        xor ecx, ecx
    band:
        cmp dword ptr [hitTable + ecx * 8 + 4], edx
        jle next_band
        mov eax, dword ptr [hitTable + ecx * 8]
        mov ecx, 10
    next_band:
        inc ecx
        cmp ecx, 10
        jl band
        test eax, eax
        jne credit
        mov eax, 100
    credit:
        mov ecx, [esp + 4]
        add dword ptr [ecx], eax
        ret
    }
}

struct Bonus {
    int life, time, perfect, total;
};

static_assert(sizeof(Bonus) == 16);

// 45318E -> 450620, arithmetic block 45066A..4506DE. Preserve signed
// truncation, including the one-unit floor at time over. For a solo
// match AC's 443710 returns [883900] (the current maximum HP).
__declspec(naked) inline void __cdecl bonus(Bonus* /*out*/, int /*hp*/, int /*maximum*/, int /*frames*/) {
    __asm {
        push esi
        mov esi, [esp + 8]
        mov ecx, [esp + 12]
        mov eax, 51EB851Fh
        imul ecx
        sar edx, 5
        mov eax, edx
        shr eax, 31
        add eax, edx
        mov [esi], eax
        mov edx, [esp + 12]
        xor ecx, ecx
        cmp edx, [esp + 16]
        setne cl
        mov eax, 66666667h
        dec ecx
        and ecx, 12Ch
        mov [esi + 8], ecx
        mov ecx, 1770h
        sub ecx, [esp + 20]
        imul ecx
        sar edx, 2
        mov eax, edx
        shr eax, 31
        add eax, edx
        cmp eax, 1
        jge add_total
        mov eax, 1
    add_total:
        mov [esi + 4], eax
        add eax, [esi]
        add eax, [esi + 8]
        mov [esi + 12], eax
        pop esi
        ret
    }
}

// 41EADD..41EB00 / 41EB79..41EB94. AC stores hundreds at 790F04 and
// the continue count at 790F24. It does not add the 790F20 join count
// for name entry. In this single match both counters start and stay zero.
__declspec(naked) inline uint64_t __cdecl ranking(uint32_t /*units*/, uint32_t /*continues*/) {
    __asm {
        mov eax, [esp + 4]
        mov edx, 100
        mul edx
        add eax, [esp + 8]
        adc edx, 0
        ret
    }
}

} // namespace giant_attack::ac_ver_b
