#pragma once
// Online character/stage selection synchronization, native CSS overlay painting,
// private seat-label texture marks, and screen-20 lifecycle lease.
#include "lobby_ui.h"
#include "../../ui/char_grid.h"
#include <atomic>
#include "protocol.h"
#include "battle_bridge.h"
#include "../prebattle/intros.h"
// runtime_team.h includes its state, names, config and replay headers in
// the host's unnamed namespace. Keep their "team" namespace unified.
namespace {
#include "../team/names.h"
}

namespace netplay {
namespace menu = custom_online;

// --- Fighter roster, legality rules & stage table ---
namespace css {
using menu::ui::Lang;
using menu::ui::Words;
using wire::Id;
constexpr uint8_t randomCid = 99;
inline constexpr uint8_t kRosterIds[] = {
    0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17,
    18, 19, 20, 22, 23, 25, 27, 28, 29, 30, 31, 32, 33, 34, 35, 51, randomCid};
inline constexpr Words chooseStage{
    {L"ステージ選択", L"Stage Select", L"选择场地", L"스테이지 선택", L"Выбор арены",
     L"Choix de l'arène", L"Elegir escenario"}};
inline constexpr Words watching{
    {L"ホストが選択中", L"Host is choosing", L"等待房主选图", L"방장 선택 중", L"Хозяин выбирает",
     L"L'hôte choisit l'arène", L"El anfitrión está eligiendo"}};
inline constexpr Words watchingCaptain{
    {L"ステージ選択中", L"Selecting stage", L"等待选图", L"스테이지 선택 중", L"Выбор арены",
     L"Choix de l'arène", L"Eligiendo escenario"}};
inline unsigned initialMoon(const wire::Rules& r, unsigned cid) noexcept {
    return r.allowEMoon ? tag::defaultMoonForChar(cid) : 0;
}
inline constexpr bool playable(const wire::Rules& r, unsigned cid) noexcept {
    if (cid == randomCid) {
        return true;
    }
    if (tag::isDisallowedDuoChar(cid)) {
        return r.mode == wire::NetMode::Vs1v1;
    }
    if (tag::isGiantBossChar(cid)) {
        return r.allowHiddenBoss && (cid != 16 || r.allowEMoon);
    }
    return tag::isRandomEligibleChar(cid);
}
inline constexpr bool legal(const wire::Rules& r, unsigned id, unsigned moon,
                            unsigned color) noexcept {
    return playable(r, id) && color < 36 && (!tag::isGiantBossChar(id) || !color) &&
           (moon != 9 || r.allowEMoon) && tag::isAllowedMoonForChar(id == randomCid ? 0 : id, moon);
}
// 104D44..104EE4 populates this sparse table from Bg_NNN sections and
// usable DataFile entries. Stock has 52 selection views. The release adds
// seven missing AACC cards plus 68..84. Zero is only the RANDOM cursor.
inline bool candidate(const wire::Rules& r, unsigned id) noexcept {
    return id != 0 && wire::validStage(r, id);
}
struct Stages {
    uint8_t ids[85]{};
    unsigned count{};
    Stages(const wire::Rules& rules, const BYTE* image) noexcept {
        if (!image) {
            return;
        }
        const unsigned maxId = rules.allowExtendedStage ? 84u : 59u;
        for (unsigned id = 1; id <= maxId; ++id) {
            if (candidate(rules, id) && bridge::readWord(image + 0x3B6230 + 4 * id)) {
                ids[++count] = uint8_t(id);
            }
        }
    }
    unsigned index(unsigned id) const noexcept {
        for (unsigned i = 0; i <= count; ++i) {
            if (ids[i] == id) {
                return i;
            }
        }
        return count + 1;
    }
    bool contains(unsigned id) const noexcept {
        return index(id) <= count;
    }
    unsigned move(unsigned id, int step) const noexcept {
        const int size = int(count) + 1;
        return ids[(int(index(id)) + step % size + size) % size];
    }
};
inline Id captain(const wire::Room& r, unsigned seat, Id host) noexcept {
    if (!wire::available(r.rules.mode, seat)) {
        return 0;
    }
    const auto& s = r.seats[seat];
    const auto& partner = r.seats[seat ^ 1];
    if (s.role == wire::SeatRole::Human) {
        return s.member;
    }
    if (partner.role == wire::SeatRole::Human) {
        return partner.member;
    }
    return s.role == wire::SeatRole::Cpu && partner.role == wire::SeatRole::Cpu ? host : 0;
}
inline bool allLocked(const wire::Room& r) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        if (wire::available(r.rules.mode, i) && !r.seats[i].committed) {
            return false;
        }
    }
    return true;
}
inline bool valid(const wire::Room& r) noexcept {
    return wire::validRoom(r, true) && r.rules.matchSeed64 &&
           (!r.rules.stageId || allLocked(r));
}
inline void initRaidBossSeats(wire::Room& r, prebattle::IntroSelector* rng = nullptr) noexcept {
    auto& boss = r.seats[wire::kLeadB];
    boss.role = wire::SeatRole::Cpu;
    boss.committed = 1;
    boss.color = 0;
    if (r.rules.bossChoice < wire::kRaidBossCount) {
        boss.character = wire::kRaidBossCid[r.rules.bossChoice];
        boss.moon = wire::kRaidBossMoon[r.rules.bossChoice];
    } else if (!rng) {
        boss.character = randomCid;
        boss.moon = 0;
    } else if (boss.character == randomCid || !boss.character) {
        const unsigned pick = rng->uniform(wire::kRaidBossCount);
        boss.character = wire::kRaidBossCid[pick];
        boss.moon = wire::kRaidBossMoon[pick];
    }
    // Slot 3 is unused in BossRaid 2v1 (no physical fighter is loaded in engine slot 3).
    auto& unused = r.seats[wire::kPartnerB];
    unused.role = wire::SeatRole::Cpu;
    unused.committed = 1;
    unused.character = 0;
    unused.moon = 0;
    unused.color = 0;
}
inline bool resolve(wire::Room& r, const Stages& stages) noexcept {
    if (!valid(r) || !allLocked(r) || !stages.count || !stages.contains(r.rules.stageId)) {
        return false;
    }
    prebattle::IntroSelector rng(wire::syncMatchId(r.rules.matchSeed64));
    if (!r.rules.stageId) {
        r.rules.stageId = stages.ids[1 + rng.uniform(stages.count)];
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (!wire::available(r.rules.mode, i)) {
            continue;
        }
        auto& s = r.seats[i];
        if (s.character == randomCid) {
            uint8_t ids[std::size(kRosterIds)]{};
            unsigned count = 0;
            for (const uint8_t id : kRosterIds) {
                if (id != randomCid && legal(r.rules, id, s.moon, 0)) {
                    ids[count++] = id;
                }
            }
            if (!count) {
                return false;
            }
            s.character = ids[rng.uniform(count)];
            if (tag::isGiantBossChar(s.character)) {
                s.color = 0;
            }
        }
        if (tag::isGiantBossChar(s.character)) {
            continue;
        }
        uint64_t taken = 0;
        for (unsigned j = 0; j < i; ++j) {
            if (wire::available(r.rules.mode, j) && s.character == r.seats[j].character) {
                taken |= uint64_t{1} << r.seats[j].color;
            }
        }
        while (taken & (uint64_t{1} << s.color)) {
            s.color = uint8_t((s.color + 1) % 36);
        }
    }
    if (r.rules.mode == wire::NetMode::BossRaid) {
        initRaidBossSeats(r, &rng);
    }
    return true;
}
} // namespace css

class NativeCss;

// --- CSS state synchronization & overlay drawing ---
// All drafts stay in side-major order. Only the host publishes authoritative
// snapshots. A guest keeps its own in-flight cursor while applying peer edits.
class CssSync {
    wire::Room room_{};
    wire::Id local_{}, host_{};
    uint8_t seat_{}, mine_{};
    NativeCss* screen_{}; // Optional game-thread lease, owned by the same Coordinator.
    unsigned next(wire::Id owner, unsigned own) const noexcept {
        if (own >= 4) {
            return own;
        }
        if (!room_.seats[own].committed) {
            return own;
        }
        for (unsigned j : {own ^ 1u, 0u, 1u, 2u, 3u}) {
            if (!room_.seats[j].committed && css::captain(room_, j, host_) == owner) {
                return j;
            }
        }
        return own;
    }
    void focus() noexcept {
        seat_ = mine_ < 4 ? uint8_t(next(local_, mine_)) : wire::kSpectatorSeat;
    }

public:
    const wire::Room& room() const noexcept {
        return room_;
    }
    unsigned seat() const noexcept {
        return seat_;
    }
    unsigned mine() const noexcept {
        return mine_;
    }
    bool spectator() const noexcept {
        return mine_ >= 4;
    }
    wire::Id stageOwner() const noexcept {
        return wire::matchCaptain(room_, host_);
    }
    unsigned side() const noexcept {
        return seat_ < 4 ? (seat_ >> 1) : 0u;
    }
    bool waiting() const noexcept {
        return seat_ >= 4 || !!room_.seats[seat_].committed;
    }
    bool beforeNativeUpdate() const noexcept;
    void afterNativeGrid() const noexcept;
    // This mapping is strictly for presentation. Never feed it to Plan, Ready or input.
    unsigned shown(unsigned team, unsigned secondary = 0) const noexcept {
        const unsigned lead = team * 2;
        if (room_.rules.mode == wire::NetMode::Vs1v1 ||
            (room_.rules.mode == wire::NetMode::BossRaid && team == 1)) {
            return lead ^ secondary;
        }
        unsigned primary = lead;
        if (seat_ < 4 && team == side()) {
            primary = seat_;
        } else if (!room_.seats[lead].member && room_.seats[lead + 1].member) {
            ++primary;
        }
        // A waiting player can follow the other pick without transferring input.
        if (room_.seats[primary].committed && !room_.seats[primary ^ 1].committed) {
            primary ^= 1;
        }
        return primary ^ secondary;
    }
    bool stage(unsigned id, const css::Stages& stages) noexcept {
        const wire::Id chooser = stageOwner();
        if ((local_ != host_ && local_ != chooser) || !css::allLocked(room_) ||
            !stages.contains(id) || room_.rules.stageId == id) {
            return false;
        }
        room_.rules.stageId = uint16_t(id);
        return true;
    }
    bool setStageFromCaptain(unsigned id, const css::Stages& stages) noexcept {
        if (local_ != host_ || !css::allLocked(room_) || !stages.contains(id)) {
            return false;
        }
        room_.rules.stageId = uint16_t(id);
        return true;
    }
    void syncSpectators(const menu::Room& live) noexcept {
        for (unsigned i = 0; i < wire::kSpectators; ++i) {
            room_.spectators[i] = live.spectators[i].id;
        }
    }
    bool begin(const wire::Room& r, wire::Id self, wire::Id owner,
               NativeCss* screen = nullptr) noexcept {
        if (!css::valid(r) || !self || !owner) {
            return false;
        }
        room_ = r;
        local_ = self;
        host_ = owner;
        screen_ = screen;
        for (mine_ = 0; mine_ < 4 && !wire::owns(room_, self, mine_); ++mine_) {
        }
        if (mine_ >= 4) {
            if (!wire::isSpectator(room_, self)) {
                return false;
            }
            mine_ = wire::kSpectatorSeat;
            screen_ = nullptr;
        }
        focus();
        return true;
    }
    bool snapshot(const wire::Room& r) noexcept {
        if (!css::valid(r) || r.revision != room_.revision || r.serial <= room_.serial ||
            r.rules.matchSeed64 != room_.rules.matchSeed64) {
            return false;
        }
        for (unsigned i = 0; i < 4; ++i) {
            if (r.seats[i].role != room_.seats[i].role ||
                r.seats[i].member != room_.seats[i].member) {
                return false;
            }
            if (spectator() || css::captain(r, i, host_) != local_) {
                room_.seats[i] = r.seats[i];
            }
        }
        room_.serial = r.serial;
        std::memcpy(room_.spectators, r.spectators, sizeof(room_.spectators));
        // Preserve the delegated captain's in-flight local stage cursor while choosing stage.
        if (!(local_ != host_ && local_ == stageOwner() && css::allLocked(room_))) {
            room_.rules.stageId = r.rules.stageId;
        }
        return true;
    }
    bool apply(wire::Id from, const wire::Selection& s, bool commit) noexcept {
        if (!from || s.revision != room_.revision || css::captain(room_, s.seat, host_) != from ||
            !css::legal(room_.rules, s.character, s.moon, s.color)) {
            return false;
        }
        unsigned own = 0;
        while (own < 4 && !wire::owns(room_, from, own)) {
            ++own;
        }
        if (own >= 4 || next(from, own) != s.seat) {
            return false;
        }
        auto& p = room_.seats[s.seat];
        if (p.committed) {
            return false;
        }
        p.character = s.character;
        p.moon = s.moon;
        p.color = s.color;
        p.committed = commit;
        if (commit && from == local_) {
            focus();
        }
        return true;
    }
    // Match applyLocalGrid in the host, including the seventh 1v1 row.
    static constexpr int gridY(bool duel, int at) noexcept {
        return duel ? 30 + (at / 9) * 42 : 38 + (at / 9) * 45;
    }
    using TeamBanner = void (*)(unsigned side, unsigned first, unsigned second,
                                uint8_t alpha) noexcept;
    static constexpr unsigned icon = 0x3D8CC0, wheel = 0x3D8C8C, cursor = 0x1B5A58,
                              parts = 0x1B5A60;
    // 06D309 permits a null handle for solid fills, but 06D344 loads
    // *handle and 06D358 reads its width without a second null check.
    static bool drawable(void* handle) noexcept {
        return i18n::drawableTexture(handle);
    }
    struct NativeDraw : menu::ui::NativePaint {
        BYTE* image;
        mbaa::NativeTexture* tags{};
        static void quadLit(void* handle, int x, int y, int w, int h, art::UV uv, DWORD diffuse,
                            DWORD specular, int z) {
            if (drawable(handle)) {
                const mbaa::Quad box{x, y, w, h, uv.u, uv.v, uv.w, uv.h, int(diffuse),
                                     int(specular), z};
                i18n::menuQuad(handle, box);
            }
        }
        int tile(unsigned cid) const noexcept {
            return expui::grid::tables(image).tile(int(cid));
        }
        void sprite(unsigned rva, int x, int y, int w, int h, int u, int v, int sw, int sh,
                    DWORD tint, int z) const {
            auto* handle = i18n::readUnaligned<void*>(image + rva);
            if (drawable(handle)) {
                quad(handle, x, y, w, h, {u, v, sw, sh}, tint, z);
            }
        }
    };
    // Fixed symmetric CSS seat cards on both sides: [160..316) on the left, [324..480) on the right.
    static constexpr int kStripMargin = 160;
    static constexpr int kStripWidth = 156;
    static constexpr int kStripHeight = 32;
    static constexpr int kStripStepY = 35; // 32px card + 3px gap

    static constexpr int barY(bool duel, bool singleOppositePair, unsigned rank) noexcept {
        // Final native tile ends at 346 in VS, 327 in Tag/Team/BossRaid. Names start at 400.
        if (duel) {
            return 357;
        }
        if (singleOppositePair) {
            // Vertically center one 32px card against the 2-card opposite stack (329..396, h=67).
            return 329 + kStripStepY / 2;
        }
        return 329 + kStripStepY * int(rank);
    }
    template <class Draw>
    static void drawBarBox(Draw& q, unsigned side, int x, int y, int w, int h,
                           bool active = false) {
        using namespace menu::ui;
        // Sample only the interior gradient (1..318 x 1..28) and draw explicit 1px borders
        // on all four sides so horizontal downscaling never drops the right edge.
        q.art(na::sideBar(side), x + 1, y + 1, w - 2, h - 2, {1, 1, 318, 28}, 1);
        const DWORD border = active ? gold : (side ? 0xffb4daff : 0xffffc5be);
        q.rect(x, y, w, 1, border, 6);
        q.rect(x, y + h - 1, w, 1, border, 6);
        q.rect(x, y, 1, h, border, 6);
        q.rect(x + w - 1, y, 1, h, border, 6);
    }
    template <class Draw>
    static void drawIconTile(Draw& q, unsigned cid, int x, int y, int w, int h, DWORD tint, int z) {
        const int tile = cid == css::randomCid ? 29 : q.tile(cid);
        if (tile >= 0 && tile <= 36) {
            q.sprite(icon, x, y, w, h, 48 * (tile % 10), 256 + 64 * (tile / 10), 48, 64, tint, z);
        }
    }
    template <class Draw>
    void strip(const menu::ui::View& v, Draw& q, unsigned index, bool duel,
               bool singleOppositePair) const {
        using namespace menu::ui;
        const auto& pick = room_.seats[index];
        const auto side = index / 2;
        const bool cpu = pick.role == wire::SeatRole::Cpu;
        const auto& user = v.room.seats[pick.role == wire::SeatRole::Shared ? index ^ 1 : index];
        const bool active = index == seat_ && !pick.committed;
        const int x = side ? 324 : kStripMargin;
        const int y = barY(duel, singleOppositePair, index & 1);
        const int w = kStripWidth;
        drawBarBox(q, side, x, y, w, kStripHeight, active);
        // Keep all 48x64 source pixels and the 3:4 aspect, including RANDOM.
        drawIconTile(q, pick.character, x + 1, y, 24, kStripHeight, white, q.layer + 4);
        q.rect(x + 25, y + 1, 1, kStripHeight - 2, active ? gold : accent(side), 5);
        q.sprite(wheel, x + 51, y, 16, 16, 272 + 32 * int(tag::moonDisplayIndex(pick.moon)), 128,
                 32, 32, 0xffffffff, q.layer + 5);
        q.text(x + 27, y, 22, 15, 12, active ? gold : white, Align::Center, seatTag(index));
        q.art(na::Net, x + w - 30, y, 27, 16, pick.committed ? na::ok : na::wait, 5);
        const int labelX = 29, width = w - labelX - 4;
        if (cpu) {
            q.art(na::Cursor, x + labelX, y + 15, 24, 16, na::cpu[side], 5);
        } else {
            const auto& label = q.skin.names[index].player(user, v.lang, width, 13, 15);
            q.text(x + labelX, y + 16, width, 15, 13, white, Align::Left, label);
        }
    }
    // 0E2C30 renders the entire carousel. Show who owns the turn with the
    // room's own identity and net_vs_UI status, never a stock network object.
    template <class Draw>
    void stageStatus(const menu::ui::View& v, Draw& q) const {
        using namespace menu::ui;
        const wire::Id chooserId = stageOwner();
        const auto chooserSeat = menu::findSeat(v.room, chooserId);
        if (chooserSeat < 0 || chooserSeat >= 4) {
            return;
        }
        const bool launching = v.phase == menu::Phase::LaunchingMatch;
        const bool guest = local_ != chooserId;
        const auto& user = v.room.seats[chooserSeat];
        const auto& label = q.skin.names[chooserSeat].player(user, v.lang, 196, 15, 24);
        drawBarBox(q, unsigned(chooserSeat) / 2, 364, 149, 228, 26);
        const auto& waitLabel = chooserId == host_ ? css::watching : css::watchingCaptain;
        q.text(369, 150, 218, 23, 15, white, Align::Center,
               launching ? message(menu::Status::Launching, v.lang)
                         : (guest ? waitLabel : css::chooseStage)[v.lang]);
        q.rect(364, 175, 228, 26, 0xd5080a1c, 0);
        if (guest || launching) {
            q.art(na::Net, 369, 180, 25, 15, launching ? na::ok : na::wait, 3);
        }
        q.text(guest || launching ? 395 : 380, 176, 196, 24, 15, gold, Align::Center, label);
    }
    // The 36x50 pair occupies unused space below the stock cursor, CPU and moon UVs.
    // Crop to the partner alone unless both cursors occupy the same cell.
    static constexpr art::UV partnerTag(unsigned side, bool shared = false) noexcept {
        return {16 + int(side) * 48, 448 + (side && !shared ? 34 : 0), 36, shared ? 50 : 16};
    }
    template <class Draw>
    void partnerCursor(unsigned lead, const expui::grid::Layout& grid, Draw& q) const {
        const auto& pick = room_.seats[lead ^ 1];
        if (pick.role != wire::SeatRole::Human) {
            return; // A shared or CPU pick has no independent controller.
        }
        const int at = grid.find(pick.character);
        if (at < 0) {
            return;
        }
        const unsigned side = lead / 2;
        const auto* cells = i18n::readUnaligned<const BYTE*>(q.image + 0x3D8CA4);
        const auto* cell = cells ? cells + at * 0x18 : nullptr;
        const int x = cell ? i18n::readUnaligned<int>(cell + 0x0C) : 136 + at % 9 * 40;
        const int y = cell ? i18n::readUnaligned<int>(cell + 0x10) : gridY(false, at);
        // 0E58B1 advances both records. Sample the host clock without advancing it again.
        const auto* bank = i18n::readUnaligned<const BYTE*>(q.image + 0x3D8CB4);
        const auto* anim = bank ? bank + side * 0x10 : nullptr;
        const unsigned tick = unsigned(q.time);
        const unsigned frame = anim ? i18n::readUnaligned<DWORD>(anim + 4) : tick / 2;
        const int f = int(side * 10 + frame % 10);
        const unsigned p = (anim ? i18n::readUnaligned<DWORD>(anim + 12) : tick * 18) & 511;
        const DWORD light = pick.committed ? 0 : (std::min)(p, 511u - p) * 0x010101u;
        if (!pick.committed) {
            drawIconTile(q, pick.character, x, y, 48, 64, 0xffffffff, 0x165);
        }
        // NativeMarks::scene has restored the original cursor handle. Frames 0..19
        // never sample the lead labels at 20/21, even if both seats pick RANDOM.
        q.quadLit(i18n::readUnaligned<void*>(q.image + cursor), x - 8, y, 64, 64,
                  {64 * (f % 8), 64 * (f / 8), 64, 64}, 0xffffffff, light, 0x166);
        // The native lead may already have moved this frame, before submitCursor().
        const auto* cur = q.image + expui::grid::cursorRva + side * expui::grid::cursorStride;
        const bool shared = cells ? i18n::readUnaligned<DWORD>(cur + 16) == DWORD(at)
                                  : room_.seats[lead].character == pick.character;
        const auto uv = partnerTag(side, shared);
        q.quadLit(&q.tags, x + (side ? 20 : -8), y + (side || shared ? 7 : 41), uv.w, uv.h,
                  uv, 0xffffffff, 0, 0x167);
    }
    template <class Draw>
    void supplements(const menu::ui::View& v, const expui::grid::Layout& grid, Draw& q,
                     unsigned wheels = 0, bool choosingColor = false,
                     TeamBanner teamBanner = nullptr) const {
        using namespace menu::ui;
        const bool duel = room_.rules.mode == wire::NetMode::Vs1v1;
        const bool hideStrips = wheels != 0 || choosingColor;
        if (duel && hideStrips) {
            return;
        }
        const bool raid = room_.rules.mode == wire::NetMode::BossRaid;
        for (unsigned side = 0; side < 2; ++side) {
            const bool raidBossSide = raid && side == 1;
            const bool multiSide = !duel && !raidBossSide;
            if (multiSide) {
                partnerCursor(shown(side), grid, q);
                if (teamBanner) {
                    const auto& a = room_.seats[side * 2];
                    const auto& b = room_.seats[side * 2 + 1];
                    if (team::findTeamComboName(a.character, b.character)) {
                        teamBanner(side, a.character, b.character,
                                   a.committed && b.committed ? 255 : 224);
                    }
                }
            }
            // Only the order strips yield to the native moon/colour chooser.
            if (hideStrips) {
                continue;
            }
            const unsigned ranks = (duel || raidBossSide) ? 1u : 2u;
            for (unsigned rank = 0; rank < ranks; ++rank) {
                strip(v, q, side * 2 + rank, duel, raidBossSide);
            }
        }
    }
};

// --- Native CSS texture marks (seat tags & actor guards) ---
// Preserve the native 2v2 side captions and identify each active cursor.
// Stamp only the relevant UVs in private copies.
// Both the preview fixture and the live draw scope consume these same deltas.
class NativeMarks {
    using Texture = expui::detail::Texture;
    using Wrapper = expui::detail::NativeTexture;
    struct Sheet {
        Texture pixels{};
        Wrapper wrapper{};
        Wrapper* handle{};
        IDirect3DTexture9* source{};
        unsigned key{};
    } sheets_[2]{};
    mbaa::DeviceView device_{};
    std::vector<Texture> retired_;
    struct DrawWord {
        DWORD* address{};
        DWORD saved{};
        void replace(BYTE* at, DWORD value) noexcept {
            address = reinterpret_cast<DWORD*>(at);
            saved = std::exchange(*address, value);
        }
        ~DrawWord() {
            if (address) {
                *address = saved;
            }
        }
    };
    static bool stamp(DWORD* dst, int x, int y, int w, int h, std::wstring label,
                      menu::ui::Lang lang, DWORD tint) {
        if (!dst || x < 0 || y < 0 || w <= 4 || w > 512 || x > 512 - w || h <= 0 || h > 16) {
            return false;
        }
        expui::detail::Glyph glyph{std::move(label), 1024, 39, 0, 48, lang};
        std::vector<uint32_t> mask;
        if (!expui::detail::raster(glyph, mask)) {
            return false;
        }
        const int width = (std::min)(w - 4, (glyph.width + 2) / 3);
        if (glyph.width <= 0 || width <= 0 || size_t(h) * 3u * size_t(glyph.width) > mask.size()) {
            return false;
        }
        const int start = (w - width) / 2;
        std::vector<uint8_t> sampled(size_t(w) * size_t(h), 0u);
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < width; ++i) {
                const int x0 = i * glyph.width / width;
                const int x1 = (i + 1) * glyph.width / width;
                unsigned sum = 0;
                for (int line = 0; line < 3; ++line) {
                    const size_t rowBase = size_t(j * 3 + line) * size_t(glyph.width);
                    for (int k = x0; k < x1; ++k) {
                        sum += mask[rowBase + size_t(k)] >> 24;
                    }
                }
                sampled[size_t(j) * size_t(w) + size_t(start + i)] =
                    uint8_t(sum / unsigned(3 * (x1 - x0)));
            }
        }
        const unsigned tintB = tint & 255u;
        const unsigned tintG = (tint >> 8) & 255u;
        const unsigned tintR = (tint >> 16) & 255u;
        for (int j = 0; j < h; ++j) {
            const int nyLo = (std::max)(0, j - 1);
            const int nyHi = (std::min)(h - 1, j + 1);
            for (int i = 0; i < w; ++i) {
                const unsigned a = sampled[size_t(j) * size_t(w) + size_t(i)];
                const int nxLo = (std::max)(0, i - 1);
                const int nxHi = (std::min)(w - 1, i + 1);
                unsigned outline = a;
                for (int ny = nyLo; ny <= nyHi; ++ny) {
                    const size_t rowBase = size_t(ny) * size_t(w);
                    for (int nx = nxLo; nx <= nxHi; ++nx) {
                        outline = (std::max)(outline, unsigned(sampled[rowBase + size_t(nx)]));
                    }
                }
                DWORD pixel = outline << 24;
                if (outline) {
                    const unsigned fg = a * 255u;
                    const unsigned diff = outline - a;
                    pixel |= ((fg + diff * tintB) / outline) |
                             (((fg + diff * tintG) / outline) << 8) |
                             (((fg + diff * tintR) / outline) << 16);
                }
                dst[(j + y) * 512 + x + i] = pixel;
            }
        }
        return true;
    }

public:
    Wrapper* tags() const noexcept {
        return sheets_[1].handle;
    }
    static bool apply(DWORD* pixels, unsigned id, const CssSync& css, menu::ui::Lang lang) {
        if (!pixels || (id != CssSync::parts && id != CssSync::cursor)) {
            return false;
        }
        const auto mode = css.room().rules.mode;
        if (id == CssSync::parts) {
            // Only the untimed grid leases this copy. The online order bars
            // occupy the offline infinity readout. Stage Select uses the
            // unmodified atlas and 0E13A5/0E1480's real countdown.
            for (int y = 64; y < 80; ++y) {
                std::fill_n(pixels + 512 * y + 304, 96, 0u);
            }
            for (int y = 128; y < 160; ++y) {
                std::fill_n(pixels + 512 * y + 288, 48, 0u);
            }
            // Preserve the stock 1PLAYER SIDE / 2PLAYER SIDE on the offline 2v2 layout.
            if (mode != wire::NetMode::Vs1v1) {
                return true;
            }
            for (unsigned team = 0; team < 2; ++team) {
                const unsigned seat = css.shown(team);
                const DWORD tint = team ? 0x0000ff : 0xe00000;
                auto title =
                    std::wstring(menu::ui::teams[team][lang]) + L"   " + menu::ui::seatTag(seat);
                if (!stamp(pixels, 304, team ? 32 : 16, 112, 16, std::move(title), lang, tint)) {
                    return false;
                }
            }
            return true;
        }
        for (unsigned team = 0; team < 2; ++team) {
            const unsigned seat = css.shown(team);
            const DWORD tint = team ? 0x0000ff : 0xe00000;
            const int x = team ? 348 : 256, y = team ? 135 : 169;
            if (!stamp(pixels, x, y, 36, 16, menu::ui::seatTag(seat), lang, tint)) {
                return false;
            }
            if (mode == wire::NetMode::Vs1v1 ||
                css.room().seats[seat ^ 1].role != wire::SeatRole::Human) {
                continue;
            }
            // The native flash can wash the lead's outline completely white.
            // Keep both outlines solid at peak brightness in the shared-cell quad.
            const auto pair = CssSync::partnerTag(team, true);
            const int leadY = pair.v + (team ? 0 : 34);
            for (int i = 0; i < 16; ++i) {
                std::copy_n(pixels + 512 * (y + i) + x, 36, pixels + 512 * (leadY + i) + pair.u);
            }
            for (int i = 16; i < 34; ++i) {
                std::fill_n(pixels + 512 * (pair.v + i) + pair.u, 36, 0u);
            }
            const auto uv = CssSync::partnerTag(team);
            if (!stamp(pixels, uv.u, uv.v, uv.w, uv.h, menu::ui::seatTag(seat ^ 1), lang, tint)) {
                return false;
            }
        }
        return true;
    }
    // The original texture handles are restored before 0825E0 returns to its
    // caller. 06D40B consumes raw D3D pointers, so keep all copies until Present.
    void retire() noexcept {
        retired_.clear();
        for (auto& sheet : sheets_) {
            sheet = {};
        }
        device_ = {};
    }
    void presented(bool live) noexcept {
        if (!live) {
            retire();
        } else {
            retired_.clear();
        }
    }

private:
    void* replacement(Sheet& sheet, void* handle, unsigned id, const CssSync& css) {
        const mbaa::DeviceView& frame = expui::detail::frame;
        if (!handle || !frame.dev) {
            return nullptr;
        }
        if (!device_.matches(frame)) {
            retire();
            device_ = frame;
        }
        auto* wrapper = i18n::readUnaligned<Wrapper*>(handle);
        if (!wrapper || !wrapper->texture) {
            return nullptr;
        }
        auto* source = wrapper->texture;
        const auto lang = i18n::currentLang();
        const auto mode = css.room().rules.mode;
        unsigned key = 0;
        if (id == CssSync::parts && mode != wire::NetMode::Vs1v1) {
            // Non-1v1 parts only clears static timer/infinity regions; avoid re-locking and
            // re-uploading the 512x256 texture when seats lock or swap focus.
            key = unsigned(mode) << 8;
        } else {
            const unsigned s0 = css.shown(0), s1 = css.shown(1);
            const unsigned partnerMask =
                (id == CssSync::cursor && mode != wire::NetMode::Vs1v1)
                    ? ((css.room().seats[s0 ^ 1].role == wire::SeatRole::Human ? 1u : 0u) |
                       (css.room().seats[s1 ^ 1].role == wire::SeatRole::Human ? 2u : 0u))
                    : 0u;
            key = (partnerMask << 10) | (unsigned(mode) << 8) | (unsigned(lang) << 4) | (s0 << 2) |
                  s1;
        }
        if (sheet.source == source && sheet.key == key && sheet.pixels) {
            return &sheet.handle;
        }
        D3DSURFACE_DESC desc{};
        if (FAILED(source->GetLevelDesc(0, &desc)) || desc.Width != 512 ||
            desc.Height != (id == CssSync::parts ? 256u : 512u) ||
            (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_A4R4G4B4)) {
            return nullptr;
        }
        std::vector<DWORD> copy(desc.Width * desc.Height);
        D3DLOCKED_RECT lock{};
        if (FAILED(source->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) {
            return nullptr;
        }
        const bool packed = desc.Format == D3DFMT_A4R4G4B4;
        const bool ok = lock.pBits && lock.Pitch >= (packed ? 1024 : 2048);
        if (ok) {
            for (unsigned y = 0; y < desc.Height; ++y) {
                auto* row = static_cast<BYTE*>(lock.pBits) + lock.Pitch * y;
                if (!packed) {
                    std::memcpy(copy.data() + 512 * y, row, 2048);
                } else {
                    for (unsigned x = 0; x < 512; ++x) {
                        const DWORD v = i18n::readUnaligned<WORD>(row + 2 * x);
                        copy[y * 512 + x] =
                            ((v & 15) | (v & 240) << 4 | (v & 3840) << 8 | (v & 61440) << 12) * 17;
                    }
                }
            }
        }
        if (FAILED(source->UnlockRect(0)) || !ok || !apply(copy.data(), id, css, lang)) {
            return nullptr;
        }
        auto pixels = expui::detail::upload({reinterpret_cast<BYTE*>(copy.data()), 512, desc.Height,
                                             2048, 0, copy.size() * sizeof(copy[0])});
        if (!pixels) {
            return nullptr;
        }
        if (sheet.pixels) {
            retired_.push_back(std::move(sheet.pixels));
        }
        sheet.pixels = std::move(pixels);
        sheet.wrapper.texture = sheet.pixels.Get();
        sheet.wrapper.w = 512;
        sheet.wrapper.h = desc.Height;
        sheet.handle = &sheet.wrapper;
        sheet.source = source;
        sheet.key = key;
        return &sheet.handle;
    }

public:
    // 0E497B gates the pixel actor separately from the portrait and both
    // names (+14). Giant bosses have no actor, just a redundant 128px copy
    // over their names. Omit that copy on both the grid and the stage backdrop.
    template <class Draw>
    static void drawActors(BYTE* base, Draw original) {
        DrawWord actors[2]{};
        if (auto* records = i18n::readUnaligned<BYTE*>(base + 0x3B433C)) {
            for (unsigned side = 0; side < 2; ++side) {
                auto* record = records + side * 0x1dc;
                if (!tag::isGiantBossChar(i18n::readUnaligned<DWORD>(record + 4))) {
                    continue;
                }
                actors[side].replace(record + 0x10, 0);
            }
        }
        original();
    }
    static bool drawable(BYTE* base) noexcept {
        for (const auto at : {CssSync::parts, CssSync::cursor, CssSync::icon, CssSync::wheel,
                              0x3D8C7Cu, 0x3D8CD4u, 0x3D8CE4u, 0x3D8C98u}) {
            auto* handle = i18n::readUnaligned<void*>(base + at);
            if (handle && !CssSync::drawable(handle)) {
                return false;
            }
        }
        return true;
    }
    template <class Draw>
    bool scene(BYTE* base, const CssSync& css, Draw original) {
        if (!drawable(base)) {
            return false;
        }
        struct Bind {
            void** slot;
            void* previous;
            ~Bind() {
                *slot = previous;
            }
        };
        auto** part = reinterpret_cast<void**>(base + CssSync::parts);
        auto** cursor = reinterpret_cast<void**>(base + CssSync::cursor);
        Bind a{part, *part}, b{cursor, *cursor};
        void *p{}, *c{};
        try {
            p = replacement(sheets_[0], *part, CssSync::parts, css);
            c = replacement(sheets_[1], *cursor, CssSync::cursor, css);
        } catch (...) {
            i18n::report("CSS identity marks unavailable");
        }
        if (p) {
            *part = p;
        }
        if (c) {
            *cursor = c;
        }
        // 0E5BBE tests cursor[1] for the selecting pulse. Never feed state 5 to
        // the live input/lock state machine until the stage transition.
        DrawWord locked[2]{};
        for (unsigned side = 0; side < 2; ++side) {
            if (css.room().seats[css.shown(side)].committed) {
                auto* cur = base + expui::grid::cursorRva + side * expui::grid::cursorStride;
                locked[side].replace(cur + 4, 5);
            }
        }
        drawActors(base, original);
        return p && c;
    }
};

// --- Native CSS screen-20 lifecycle lease ---
// Main-thread lease on the actual native screen. The only cross-thread
// observation is the route bit, retained through 082440 and worker join.
class NativeCss {
    std::atomic<bool> owned_{false};
    BYTE* base_{};
    bridge::detail::HostState saved_{};
    DWORD previous_{}, fade_{}, timers_[5]{};
    bool staging_{};
    unsigned port_{};
    bool ready_{}, leaving_{}, blocked_{};
    bool handoffPending_{};
    unsigned handoffSide_{};
    expui::grid::Layout grid_{};
    void put(unsigned at, DWORD value) noexcept {
        mbaa::store(base_, at, value);
    }
    void enter(unsigned id) noexcept {
        put(bridge::detail::screen, id);
        base_[bridge::detail::pulse] = 1;
    }
    // 0E24E0 builds 100 cards. The native draw indexes this vector unchecked.
    static constexpr unsigned cardCount = 100;
    const BYTE* const* stageCards() const noexcept {
        const auto first = bridge::readWord(base_ + 0x41E940);
        const auto end = bridge::readWord(base_ + 0x41E944);
        return end >= first && end - first == cardCount * sizeof(void*)
                   ? reinterpret_cast<const BYTE* const*>(first)
                   : nullptr;
    }
    static bool drawableCard(const BYTE* card) noexcept {
        if (!card) {
            return false;
        }
        const auto title = i18n::readUnaligned<void*>(card);
        return (!title || CssSync::drawable(title)) &&
               CssSync::drawable(i18n::readUnaligned<void*>(card + 4)) &&
               CssSync::drawable(i18n::readUnaligned<void*>(card + 8));
    }

public:
    bool owned() const noexcept {
        return owned_.load(std::memory_order_acquire);
    }
    bool ready() const noexcept {
        return ready_ && !leaving_;
    }
    bool leaving() const noexcept {
        return leaving_;
    }
    void close() noexcept {
        if (owned()) {
            leaving_ = true;
        }
    }
    const expui::grid::Layout& grid() const noexcept {
        return grid_;
    }
    static expui::grid::Layout layout(const wire::Rules& rules) noexcept {
        expui::grid::Layout out{};
        const auto order =
            rules.mode == wire::NetMode::Vs1v1 ? tag::kVsBossGrid : tag::kTagTeamBossGrid;
        for (int i = 0; i < expui::grid::slots; ++i) {
            const auto id = order[i];
            if (id < 0 || !css::playable(rules, id)) {
                continue;
            }
            out.cell[i] = {id, id, -1};
            ++out.used;
        }
        return out;
    }
    bool open(BYTE* image, unsigned port, const CssSync& css) noexcept {
        if (!image || owned() || port >= 2 || !bridge::detail::isolated(image) ||
            bridge::readWord(image + bridge::detail::screen) != 25 ||
            bridge::readWord(image + mbaa::rva::battle::kRecording) ||
            bridge::readWord(image + 0x3E9B90)) {
            return false;
        }
        grid_ = layout(css.room().rules);
        if (!grid_.connected() || grid_.find(css::randomCid) < 0) {
            return false;
        }
        base_ = image;
        port_ = port;
        saved_.transfer(base_, false);
        previous_ = bridge::readWord(base_ + 0x3B40A4);
        fade_ = bridge::readWord(base_ + 0x41E928);
        std::memcpy(timers_, base_ + mbaa::rva::css::kStageClock, sizeof(timers_));
        staging_ = false;
        ready_ = leaving_ = handoffPending_ = false;
        blocked_ = true;
        base_[0x1C9C97] = BYTE(port);
        base_[0x1C444E] = base_[0x1BB6A3] = base_[0x1BB7F1] = 0;
        put(mbaa::rva::battle::kMode,
            1); // local VS, no stock menu, recorder or network initialization
        put(0x1BF844, 0);
        put(0x3E9C54, port);
        for (const auto at : {0x1C9C78, 0x3E9C48, 0x3E9EA0, 0x3E9EA4}) {
            put(at, 0);
        }
        put(0x3B4508, 1);
        put(0x3B4524, 1);
        owned_.store(true, std::memory_order_release);
        enter(20);
        return true;
    }
    DWORD* cursor(unsigned side) const noexcept {
        return reinterpret_cast<DWORD*>(base_ + expui::grid::cursorRva +
                                        side * expui::grid::cursorStride);
    }
    int entry(DWORD at) const noexcept {
        return at < expui::grid::slots ? grid_.cell[at].cid : -1;
    }
    bool project(const CssSync& css, unsigned side) noexcept {
        auto* p = cursor(side);
        const auto& pick = css.room().seats[css.shown(side)];
        if (!grid_.restore(p, pick.character)) {
            if (css.room().rules.mode != wire::NetMode::BossRaid || side != 1 ||
                !grid_.restore(p, css::randomCid)) {
                return false;
            }
        }
        p[2] = side == css.side() ? port_ : port_ ^ 1;
        p[6] = pick.moon;
        p[7] = pick.color;
        put(0x3B44B0 + side * 4, 1);
        return true;
    }
    bool start(const CssSync& css) noexcept {
        ready_ = owned() && project(css, 0) && project(css, 1);
        return ready_;
    }
    bool staging() const noexcept {
        return ready() && staging_;
    }
    bool stageDrawable() const noexcept {
        if (!staging()) {
            return false;
        }
        const auto* cards = stageCards();
        const auto current = bridge::readWord(base_ + 0x3B6228);
        const auto previous = bridge::readWord(base_ + 0x41E958);
        return cards && current < cardCount && previous < cardCount &&
               drawableCard(cards[current]) &&
               (previous == current || drawableCard(cards[previous]));
    }
    bool startStage(const CssSync& css) noexcept {
        if (!ready() || !css::allLocked(css.room())) {
            return false;
        }
        if (staging_) {
            return true;
        }
        const css::Stages stages(css.room().rules, base_);
        if (!stages.count || !stages.contains(css.room().rules.stageId)) {
            return false;
        }
        const auto* cards = stageCards();
        if (!cards) {
            return false;
        }
        for (unsigned i = 0; i <= stages.count; ++i) {
            if (!drawableCard(cards[stages.ids[i]])) {
                return false;
            }
        }
        for (unsigned side = 0; side < 2; ++side) {
            if (!project(css, side)) {
                return false;
            }
            cursor(side)[1] = 5;            // 0823E0, no selecting cursor flash
            put(0x3B450C + side * 0x1c, 1); // 0823FF and 082409
        }
        put(0x41E958, 0); // previous card, never inherit a stale stage
        put(0x41E950, 0);
        // The offline visit starts untimed. Lease the actual visible clock,
        // updated by 082579 and drawn by 0E13A5/0E1480. No Steam watchdogs.
        put(mbaa::rva::css::kStageClock, 0x41a00000); // 20.0f, 07F710
        staging_ = true;
        return true;
    }
    bool expired() const noexcept {
        return staging() && !bridge::readWord(base_ + mbaa::rva::css::kStageClock);
    }
    bool exitFadeReady() const noexcept {
        // 0800FA advances the native white curtain by 1/30. Relinquish
        // screen 20 after frame 29, before 080119 can commit a local match.
        return staging() && i18n::readUnaligned<float>(base_ + 0x41E928) >= .95f;
    }
    bool accepts(const CssSync& css, unsigned side, unsigned pad, const expui::Input& in) noexcept {
        if (!ready() || css.waiting() || side != css.side() || pad != port_) {
            return false;
        }
        if (!in.focused) {
            blocked_ = true;
            return false;
        }
        if (blocked_ && (in.held & (expui::Ok | expui::Cancel)) &&
            !(in.edge & (expui::Ok | expui::Cancel))) {
            return false;
        }
        blocked_ = false;
        return true;
    }
    void reset(const CssSync& css, unsigned side) noexcept {
        put(0x3B4370 + side * 0x2C + 24, 0);
        if (auto* bank = i18n::readUnaligned<BYTE*>(base_ + 0x3D8C80)) {
            std::memset(bank + side * 0x38, 0, 0x30);
        }
        blocked_ = true;
        project(css, side);
        project(css, side ^ 1);
    }
    bool handoffPending() const noexcept {
        return handoffPending_;
    }
    void deferHandoff(unsigned side) noexcept {
        handoffSide_ = side;
        handoffPending_ = true;
    }
    void finishGrid(const CssSync& css) noexcept {
        // 0807FC returns through 080552 -> 080567. Only after 080300 returns
        // can we overwrite 08223C's saved cell and reassign the two pads.
        if (ready() && handoffPending_ && handoffSide_ < 2) {
            reset(css, std::exchange(handoffSide_, 2u));
        }
    }
    bool takeHandoff(const CssSync& css) noexcept {
        finishGrid(css); // Also covers update callers without an outer grid hook.
        return std::exchange(handoffPending_, false);
    }
    // Only after 08A560 returns. Keep all native pointers alive until 082440.
    void afterUpdate(bool launching) noexcept {
        // 082440 skips cleanup only for screen 20 with a zero init pulse.
        // Arm teardown after 08A560, leaving every CSS-owned pointer intact.
        if (ready() && launching) {
            base_[bridge::detail::pulse] = 1;
        }
        if (owned() && leaving_ && bridge::readWord(base_ + bridge::detail::screen) == 20) {
            enter(25);
        }
    }
    bool release(bool launching) noexcept {
        if (!owned() || (!launching && bridge::readWord(base_ + bridge::detail::screen) == 20)) {
            return false;
        }
        saved_.transfer(base_, true);
        put(0x3B40A4, previous_);
        put(0x41E928, fade_);
        std::memcpy(base_ + mbaa::rva::css::kStageClock, timers_, sizeof(timers_));
        ready_ = leaving_ = staging_ = handoffPending_ = false;
        handoffSide_ = 0;
        base_ = nullptr;
        mbaa::diagnostics::clearCss();
        owned_.store(false, std::memory_order_release);
        return true;
    }
};

inline bool CssSync::beforeNativeUpdate() const noexcept {
    return !screen_ || !screen_->ready() || screen_->staging() ||
           (screen_->project(*this, side() ^ 1) && (!waiting() || screen_->project(*this, side())));
}

inline void CssSync::afterNativeGrid() const noexcept {
    if (screen_) {
        screen_->finishGrid(*this);
    }
}
} // namespace netplay
