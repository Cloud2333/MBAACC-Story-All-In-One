#pragma once
// Screen 8 4-slot descriptor loader, CPF/pattern initialization, and round-init hooks for TAG BATTLE.
#include "css.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Screen 8 Partner Descriptor & CPF Load Hooks
// ---------------------------------------------------------------------------

void __fastcall tagLoadPartnerSlotHook(void* loader, void*, DWORD side, DWORD* outDesc) {
    if (isTeamBattleActive() && side < 2) {
        return teamDescriptor(side + 2, outDesc);
    }
    if (!isTagBattleActive() || side >= 2u) {
        reinterpret_cast<void(__thiscall*)(void*, DWORD, DWORD*)>(
            gameImage + kTagLoadPartnerSlotTarget)(loader, side, outDesc);
        prebattleDescriptor(loader, side, outDesc);
        return;
    }
    // 0x0A015B..0x0A0163 already zeroed outDesc; populate partner slot 2/3 with File1 solo (sub_idx=0).
    const auto& partner = g_tag.session.picks[side][1];
    // Worker: consume only the published, immutable per-seat CPU mask.
    const auto match = online().activeMatchSetup();
    outDesc[0] =
        match ? ((match->tagCpuMask >> (2 * side + 1)) & 1u) : DWORD(activeTagSideIsCpu(side));
    outDesc[1] = partner.color;
    outDesc[2] = partner.charId;
    outDesc[4] = side;
    outDesc[5] = partner.moon;
    outDesc[7] = 100u;
    prebattleDescriptor(loader, side, outDesc);
}

void __fastcall tagLoadCpfHook(DWORD slot) {
    prebattleCpf(slot);
    if (isTeamBattleActive()) {
        return teamLoadCpf(slot);
    }
    const auto orig = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + kTagLoadCpfTarget);
    if (!isTagBattleActive() || slot >= 4u) {
        orig(slot);
        return;
    }

    BYTE* slotPtr = tagFighterSlot(slot);
    BYTE* body = slotPtr + 4;
    const uint32_t cid = body[1];

    // 1. Restore true per-slot Moon Style before LoadCpf reads fighter[slot].moon (0x4A7429).
    *reinterpret_cast<int16_t*>(body + 0x08) = static_cast<int16_t>(tagSlotMoon(slot));

    // 2. Initialize uninitialized cmdData+0x28 (TagInPat) & cmdData+0x2C (TagOutPat).
    if (BYTE* cmdData = *reinterpret_cast<BYTE**>(slotPtr + 0x33C)) {
        const auto pats = tag::tagPatternsForChar(cid);
        *reinterpret_cast<DWORD*>(cmdData + 0x28) = pats.tagIn;
        *reinterpret_cast<DWORD*>(cmdData + 0x2C) = pats.tagOut;
    }

    // 3. Bypass File2 check inside LoadCpf (0x4A7464) for 051 Archetype: Earth so slots 2/3 load p_arc.cpf!
    BYTE* file2Byte = nullptr;
    BYTE savedFile2 = 0;

    if (cid == 51u) {
        struct CharaTableHdr {
            DWORD indirect;
            BYTE* records;
            DWORD stride;
            DWORD count;
        };

        if (const auto* tbl = *reinterpret_cast<const CharaTableHdr* const*>(gameImage + 0x1C5144);
            tbl && tbl->records && cid < tbl->count) {
            BYTE* rec = tbl->indirect ? reinterpret_cast<BYTE* const*>(tbl->records)[cid]
                                      : (tbl->records + cid * tbl->stride);
            if (rec && rec[0x54] != '0') {
                file2Byte = rec + 0x54;
                savedFile2 = *file2Byte;
                *file2Byte = '0';
            }
        }
    }

    orig(slot);
    if (file2Byte) {
        *file2Byte = savedFile2;
    }
}

// ---------------------------------------------------------------------------
// Match Init, HUD Snap & Round Init Hooks
// ---------------------------------------------------------------------------

void __cdecl tagInitMatchHook() {
    if (isTeamBattleActive()) {
        return teamInitMatch();
    }
    applyTagBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagInitMatchTarget)();
}

void snapTagHudSlot(uint32_t team) noexcept {
    const uint32_t activeSlot = tagTeamInfo(team)[0] & 3u;
    const BYTE* body = tagFighterBody(activeSlot);
    const int rawMax = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int capHp = rawMax > 0 ? rawMax : tag::kTagMaxHp;
    const float hpRatio = std::clamp(
        static_cast<float>(*reinterpret_cast<const int32_t*>(body + 0xB8)) / capHp, 0.0f, 1.0f);
    const float redRatio = std::clamp(
        static_cast<float>(*reinterpret_cast<const int32_t*>(body + 0xBC)) / capHp, 0.0f, 1.0f);
    BYTE* hud = gameImage + 0x1CB3C0 + team * 0x5C;
    *reinterpret_cast<float*>(hud + 0x04) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x08) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x10) = redRatio;
    *reinterpret_cast<float*>(hud + 0x14) = redRatio;
    *reinterpret_cast<float*>(hud + 0x1C) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x20) = hpRatio;
    *reinterpret_cast<DWORD*>(hud + 0x48) = tagSlotColor(activeSlot);
}

void onTagRoundInitBefore() noexcept {
    if (!isTagBattleActive()) {
        return;
    }
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    syncTagSuddenDeathFlag();
    applyTagBattleRules();
}

inline void tagParkOffscreen(BYTE* body) noexcept;

void onTagRoundInitAfter() noexcept {
    if (!isTagBattleActive()) {
        return;
    }
    const auto clearReverseBeat = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080);
    const bool onlineBattle = online().ownsBattle();
    const auto* onlinePorts = onlineBattle ? &online().battle().ports() : nullptr;
    const uint32_t activeSlots[2] = {tagTeamInfo(0u)[0] & 3u, tagTeamInfo(1u)[0] & 3u};

    for (uint32_t s = 0; s < 4u; ++s) {
        BYTE* slotPtr = tagFighterSlot(s);
        if (!slotPtr[0]) {
            continue;
        }
        BYTE* body = slotPtr + 4;
        const uint32_t moon = tagSlotMoon(s);
        // Restore true per-slot Moon Style (overwritten by 0x47346A & 0x4735DA) and Guard Max.
        *reinterpret_cast<int16_t*>(body + 0x08) = static_cast<int16_t>(moon);
        *reinterpret_cast<float*>(body + 0xC0) = tagMoonGuardMax(moon);
        clearReverseBeat(body);
        // Round init assigns stage coordinates even to reserves (0x07DF6D).
        if (s != activeSlots[s & 1u] && !body[0x1B2]) {
            tagParkOffscreen(body);
        }
        // Normalize 051 Archetype: Earth's 100% Training All-Guard sentinel on CPU slots only.
        if (onlinePorts) {
            body[3] = BYTE(onlinePorts->slotPort[s] < 0);
        }
        if (tagSlotChar(s) == 51u && (onlineBattle ? body[3] != 0 : activeTagSideIsCpu(s & 1u))) {
            auto& cpuGuardRate = *reinterpret_cast<int32_t*>(gameImage + 0x1CBA50 +
                                                             static_cast<size_t>(s) * 0x2E3CC);
            if (cpuGuardRate == 100) {
                cpuGuardRate = 40;
            }
        }
    }

    g_tag.resetBattleInput();
    const uint32_t roundIdx = mbaa::load<DWORD>(gameImage, 0x1BC324);
    const bool carryRound = roundIdx != 0u;
    const bool replaySeek =
        g_tag.replay.playbackOwned && std::exchange(g_tag.replay.seekPending, false);
    if (!g_tag.replay.playbackOwned && roundIdx == 0u) {
        g_tag.replay.recordedReserves = {};
    }
    for (uint32_t t = 0; t < 2u; ++t) {
        auto& bank = g_tag.session.meter[t];
        int32_t savedReserve = 0;
        if (replaySeek) {
            savedReserve = (roundIdx < tag::kTagReplayMaxReserveRounds &&
                            g_tag.replay.roundStartRecorded[roundIdx])
                               ? g_tag.replay.roundStartReserve[roundIdx][t]
                               : 0;
        } else {
            savedReserve = carryRound ? bank.sharedReserve : 0;
            if (roundIdx < tag::kTagReplayMaxReserveRounds) {
                if (g_tag.replay.playbackOwned) {
                    g_tag.replay.roundStartReserve[roundIdx][t] = savedReserve;
                } else {
                    g_tag.replay.recordedReserves.values[roundIdx][t] = static_cast<uint16_t>(
                        std::clamp(savedReserve, 0, tag::kTeamCircuitMax));
                }
            }
        }
        if (!carryRound) {
            bank.resetForRound(t);
        } else {
            const uint32_t activeSlot = activeSlots[t];
            BYTE* activeBody = tagFighterBody(activeSlot);
            bank.resetForRound(activeSlot);
            bank.lastCircuitState = activeBody[0xE4];
            if (savedReserve > 0) {
                if (tagBodyMoon(activeBody) == 2u) {
                    bank.sharedReserve = savedReserve;
                } else {
                    auto& circuit = *reinterpret_cast<int32_t*>(activeBody + 0xDC);
                    circuit = static_cast<int32_t>(std::clamp<int64_t>(
                        static_cast<int64_t>(circuit) + savedReserve, 0, tag::kTeamCircuitMax));
                }
            }
        }
        snapTagHudSlot(t);
    }
    if (roundIdx < tag::kTagReplayMaxReserveRounds) {
        if (!g_tag.replay.playbackOwned) {
            g_tag.replay.recordedReserves.count =
                (std::max)(g_tag.replay.recordedReserves.count, roundIdx + 1u);
        } else if (!replaySeek) {
            g_tag.replay.roundStartRecorded[roundIdx] = true;
        }
    }
}
} // namespace mbaacc
