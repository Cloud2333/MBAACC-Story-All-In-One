#pragma once
// Snapshot/restore container for native host routes, stats, readiness banks, and transient words.
#include "../session.h"

inline namespace mbaacc {
namespace expansion {
template <DWORD Offset, size_t Size = sizeof(DWORD)> struct Field {
    BYTE bytes[Size]{};

    void save() noexcept {
        memcpy(bytes, gameImage + Offset, Size);
    }

    void restore() const noexcept {
        memcpy(gameImage + Offset, bytes, Size);
    }
};

struct HostState {
    Field<kArcadeRouteOffset, 2 * kArcadeRouteStride> routes;
    Field<mbaa::rva::battle::kStats, 2 * 0x20C> stats;
    Field<0x3B4370, 4 * 0x2C> slots;
    // Four 24h-byte cursors followed by four flags cleared together at 09EBC2.
    Field<0x3B4420, 4 * 0x24 + 4 * sizeof(DWORD)> cursors;
    // 0E85A0..0E8638 copies both 1Ch-byte readiness records to the prior bank.
    Field<0x3B44C0, 2 * 0x1C> previousReady;
    Field<0x3B4500, 2 * 0x1C> ready;
    Field<kVnMenuInitFlag + 1, 1> side;
    Field<kVnBattleWinner, 1> winner;
    Field<0x1C444E, 1> story;
    Field<0x1BB6A3, 1> special;
    Field<0x1CB64A, 1> stageByte;
    Field<0x1C513F, 1> roundState;
    Field<0x1C441F, 1> flash;
    Field<0x1BB7F1, 1> arcadeFlag;
    Field<0x3E9BC8, 13 * sizeof(DWORD)> replayHeader;
    Field<0x1BEFFC, 4> cameraMask;
    static constexpr DWORD words[] = {
        0x1BEF6C, 0x1C5148, 0x1C9C64, 0x1CA980, 0x1C5108, 0x1C9C78,
        mbaa::rva::battle::kMode, mbaa::rva::battle::kRecording, 0x3E9B90, 0x1BF840, 0x1BF844, 0x3E9C54,
        0x1BC324, 0x1BC35C, 0x1BC360, 0x1CB638, 0x3B6228, 0x1C9C58,
        0x1C9C84, 0x1C9C88,
        0x3E9C40, 0x3E9C48, 0x3E9C4C, 0x3E9C50, 0x1CB658, kArcadeDialoguePhase,
        0x3E9EA0, 0x3E9EA4, 0x3E9C64
    };
    DWORD values[std::size(words)]{};
    bool owned{};

    template <class Visit> void forEachField(Visit visit) {
        visit(routes);
        visit(stats);
        visit(slots);
        visit(cursors);
        visit(previousReady);
        visit(ready);
        visit(flash);
        visit(arcadeFlag);
        visit(replayHeader);
        visit(cameraMask);
        visit(side);
        visit(winner);
        visit(story);
        visit(special);
        visit(stageByte);
        visit(roundState);
    }

    void save() noexcept;
    void restore() noexcept;
};
} // namespace expansion
} // namespace mbaacc
