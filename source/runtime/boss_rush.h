#pragma once

#include <string_view>

namespace boss_rush {

constexpr int edition = 3;
constexpr unsigned shikiId = 7;
constexpr unsigned gAkihaId = 16;
constexpr unsigned ryougiId = 33;
constexpr char action[] = "ARCADE_BOSS_RUSH";

inline int cpuStyle(unsigned actor) {
    switch (actor) {
    case 53: return 8;
    case gAkihaId: case 58: case 59: case 72: case 73: case 85: return 9;
    default: return -1;
    }
}

inline const wchar_t* opening(unsigned actor) {
    // SLPM-55184 opening selector at 0x29D5C0.
    switch (actor) {
    case shikiId: return L"shiki_boss_start.txt";
    // The PS2 opening with Ryougi is triggered by either Neco fighter.
    case 20: case 25: return L"boss_rash_start02.txt";
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 8:
    case 14: case 17: case 18: case 19: case 22: case 29: case 30:
    case ryougiId: case 34: case 35: case 51: return L"boss_rash_start00.txt";
    default: return L"boss_rash_start01.txt";
    }
}

inline const wchar_t* script(std::wstring_view leaf, unsigned player) {
    const auto endsWith = [&](std::wstring_view suffix) {
        return leaf.size() >= suffix.size() && leaf.substr(leaf.size() - suffix.size()) == suffix;
    };
    if (endsWith(L"_table.txt"))
        return player == shikiId ? L"shiki_boss_table.txt" : L"boss_rash_table.txt";
    if (endsWith(L"_start.txt"))
        return opening(player);
    if (player != shikiId) return nullptr;
    if (endsWith(L"_ending.txt"))
        return L"shiki_boss_end.txt";
    if (leaf.substr(0, 7) == L"shikiex") leaf.remove_prefix(7);
    else if (leaf.substr(0, 5) == L"shiki") leaf.remove_prefix(5);
    else return nullptr;
    if (leaf == L"01.txt") return L"shiki_boss_rash01.txt";
    if (leaf == L"03.txt") return L"shiki_boss_rash03.txt";
    if (leaf == L"05.txt") return L"shiki_boss_rash05.txt";
    if (leaf == L"07.txt") return L"shiki_boss_rash07.txt";
    if (leaf == L"08.txt") return L"shiki_boss_rash08.txt";
    return nullptr;
}

}
