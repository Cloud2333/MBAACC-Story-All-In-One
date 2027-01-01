#pragma once
#include "../../platform/crash_context.h"
#include "../../core/utf8.h"
#include "input_codec.h"
#include "transport_policy.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

// Main-thread session model. No Steam types, native menu pointers or wire structs.
// One owner serializes peer events. The transport must supply the authenticated
// sender separately from the request and preserve reliable control-channel order.
namespace custom_online {
// --- Session types, rules & room model ---
using Id = uint64_t;
using netplay::rollback::AudioPolicy;
using netplay::rollback::SyncMode;
using netplay::transport::TransportPolicy;
using netplay::transport::LinkRoute;
enum class Phase : uint8_t {
    Idle,
    EntryMenu,
    JoinCodeInput,
    CreatingLobby,
    JoiningLobby,
    InLobby,
    SyncingCss,
    LaunchingMatch,
    InMatch,
    PostMatchMenu,
    Leaving
};
enum class Mode : uint8_t { Duel, Tag, Team, BossRaid };
inline constexpr unsigned kSpectators = 4, kSpectatorSeat = 4;
inline constexpr uint8_t kRaidBossRandom = 3;
enum class Status : uint8_t {
    None,
    Creating,
    Joining,
    InvalidCode,
    Busy,
    Failed,
    Full,
    SeatTaken,
    HostOnly,
    SettingsChanged,
    PlayerJoined,
    PlayerLeft,
    HostLeft,
    Mismatch,
    WaitA,
    WaitB,
    WaitPlayers,
    WaitReady,
    AllReady,
    Copied,
    CopyFailed,
    InviteFailed,
    Invited,
    Pasted,
    Syncing,
    Launching,
    Waiting,
    Lost,
    Desync,
    PostVote,
    Returned,
    Leaving,
    NegotiatingRoute,
    ProbingP2P,
    P2PUnavailable,
    TransportMismatch,
    Count
};
enum class Choice : uint8_t { None, Rematch, Change, Lobby };
enum class Op : uint8_t {
    CreateFriendsOnly,
    Join,
    Leave,
    Invite,
    Seat,
    Ready,
    Rules,
    Start,
    Vote,
    Publish,
    BeginCss,
    Launch,
    Stop,
    Back,
    Abort
};
struct Code {
    char text[33];
};
struct Rules {
    Mode mode;
    bool cpu, bossMoon, stages, intros;
    uint8_t delay; // menu index: Auto, 0F, 1F, 2F, 3F, 4F
    SyncMode syncMode;
    AudioPolicy audioPolicy;
    uint8_t bossChoice; // 0..2 specific giant boss, 3 random (BossRaid only)
};
// Steam bytes are untrusted even if a previous name for this member was valid.
inline void sanitizeName(const char* src, wchar_t (&display)[129]) noexcept {
    auto n = src ? strnlen_s(src, 129) : 0;
    if (n == 129) {
        --n;
        while (n && (static_cast<unsigned char>(src[n]) & 0xc0) == 0x80) {
            --n;
        }
    }
    const int length =
        n ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, int(n), display, 128) : 0;
    if (!length) {
        display[0] = L'-';
        display[1] = 0;
        return;
    }
    display[length] = 0;
    for (int i = 0; i < length; ++i) {
        auto& c = display[i];
        if (c < 32 || (c >= 0x7f && c <= 0x9f) || (c >= 0x2028 && c <= 0x202e) ||
            (c >= 0x2066 && c <= 0x2069) || c == 0x061c || c == 0x200e || c == 0x200f) {
            c = L' ';
        }
    }
}
struct Player {
    Id id;
    char name[129]; // bounded Steam UTF-8 persona. No menu tokens or format strings.
    unsigned ping;
    bool ready, incompatible;
    Choice vote;
    LinkRoute route;
    Status linkStatus; // Local reachability, never copied to the wire roster.
};
struct Room {
    Id host;
    Code code;
    Rules rules;
    Player seats[4];              // A1 A2 B1 B2. No fake network users for CPU slots.
    Player spectators[kSpectators]; // Up to 4 spectators, zero impact on fighters.
    uint32_t revision;            // changes invalidate all in-flight ready/seat requests
    uint32_t serial;              // increments on every committed lobby update
};
struct Event {
    Op op;
    uint32_t ticket, revision;
    unsigned value;
    Rules rules;
    Code code;
    Status reason;
};
struct Actions {
    void* context;
    // Queue synchronously, return false on immediate failure. Copy any data
    // needed after return. Never call back into Session while dispatching.
    bool (*send)(void*, const Event&, const Room&) noexcept;
    // Optional stricter transport-specific check (checksum, lobby identifier).
    bool (*validCode)(void*, const char*) noexcept;
};

// --- Room code formats & editor ---
struct Format {
    const char* alphabet; // static uppercase ASCII
    unsigned min, max;
};
// 13 Crockford Base32 digits encode the transport's nonzero 64-bit lobby ID.
inline constexpr Format steamCode{"0123456789ABCDEFGHJKMNPQRSTVWXYZ", 13, 13};
inline constexpr Format decimalCode{"0123456789", 1, 20};
inline constexpr Format alphaCode{"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", 6, 16};
inline bool validFormat(Format f) noexcept {
    return f.alphabet && *f.alphabet && f.min && f.min <= f.max && f.max <= 32;
}
inline bool canonical(Code& dst, std::string_view s, Format f, bool complete = true) noexcept {
    if (!validFormat(f) || s.size() > f.max || (complete && s.size() < f.min)) {
        return false;
    }
    Code tmp{};
    const bool steam = !strcmp(f.alphabet, steamCode.alphabet);
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') {
            c = char(c - 'a' + 'A');
        }
        if (steam) {
            if (c == 'O') {
                c = '0';
            } else if (c == 'I' || c == 'L') {
                c = '1';
            }
        }
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')) || !strchr(f.alphabet, c)) {
            return false;
        }
        tmp.text[i] = c;
    }
    if (complete) {
        if (steam) {
            if (s.size() != 13 || tmp.text[0] > 'F' || !strcmp(tmp.text, "0000000000000")) {
                return false;
            }
        } else if (!strcmp(f.alphabet, decimalCode.alphabet)) {
            if (tmp.text[0] == '0' ||
                (s.size() == 20 && strcmp(tmp.text, "18446744073709551615") > 0)) {
                return false;
            }
        }
    }
    dst = tmp;
    return true;
}
struct Editor {
    Code code{};
    unsigned cursor{}, pick{};
    bool replace(std::string_view s, Format f) noexcept {
        while (!s.empty() &&
               (s.front() == ' ' || s.front() == '\r' || s.front() == '\n' || s.front() == '\t')) {
            s.remove_prefix(1);
        }
        while (!s.empty() &&
               (s.back() == ' ' || s.back() == '\r' || s.back() == '\n' || s.back() == '\t')) {
            s.remove_suffix(1);
        }
        if (!canonical(code, s, f)) {
            return false;
        }
        cursor = unsigned(s.size());
        return true;
    }
    bool type(char c, Format f) noexcept {
        Code ch{};
        const auto len = strlen(code.text);
        if (!canonical(ch, {&c, 1}, f, false) || cursor > len || len >= f.max) {
            return false;
        }
        memmove(code.text + cursor + 1, code.text + cursor, len + 1 - cursor);
        code.text[cursor++] = ch.text[0];
        return true;
    }
    void erase(bool backspace = true) noexcept {
        const unsigned len = unsigned(strlen(code.text));
        if (cursor > len) {
            cursor = len;
        }
        if (backspace && cursor) {
            --cursor;
        } else if (backspace || cursor >= len) {
            return;
        }
        memmove(code.text + cursor, code.text + cursor + 1, len - cursor);
    }
    void move(int delta) noexcept {
        if (delta < 0 && cursor) {
            --cursor;
        }
        if (delta > 0 && cursor < strlen(code.text)) {
            ++cursor;
        }
    }
    // The carousel contains the entire alphabet plus Delete and Join.
    void cycle(int delta, Format f) noexcept {
        const auto count = unsigned(strlen(f.alphabet)) + 2;
        pick = (pick + (delta < 0 ? count - 1 : 1)) % count;
    }
};

// --- Roster queries & readiness validation ---
inline bool active(Mode m, unsigned seat) noexcept {
    if (seat >= 4) {
        return false;
    }
    if (m == Mode::Duel) {
        return !(seat & 1);
    }
    if (m == Mode::BossRaid) {
        return seat < 2;
    }
    return true;
}
inline int findSeat(const Room& r, Id id) noexcept {
    if (id) {
        for (int i = 0; i < 4; ++i) {
            if (r.seats[i].id == id) {
                return i;
            }
        }
    }
    return -1;
}
inline int findSpectator(const Room& r, Id id) noexcept {
    if (id) {
        for (int i = 0; i < int(kSpectators); ++i) {
            if (r.spectators[i].id == id) {
                return i;
            }
        }
    }
    return -1;
}
inline bool isSpectator(const Room& r, Id id) noexcept {
    return findSpectator(r, id) >= 0;
}
inline bool inRoom(const Room& r, Id id) noexcept {
    return findSeat(r, id) >= 0 || findSpectator(r, id) >= 0;
}
inline unsigned humans(const Room& r) noexcept {
    unsigned n = 0;
    for (auto& p : r.seats) {
        if (p.id) {
            ++n;
        }
    }
    return n;
}
inline unsigned spectatorCount(const Room& r) noexcept {
    unsigned n = 0;
    for (auto& p : r.spectators) {
        if (p.id) {
            ++n;
        }
    }
    return n;
}
inline unsigned totalMembers(const Room& r) noexcept {
    return humans(r) + spectatorCount(r);
}
inline bool hasOpenSlot(const Room& r) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        if (active(r.rules.mode, i) && !r.seats[i].id) {
            return true;
        }
    }
    return spectatorCount(r) < kSpectators;
}
inline bool cpuSeat(const Room& r, unsigned i) noexcept {
    if (i >= 4 || r.rules.mode == Mode::Duel) {
        return false;
    }
    if (r.rules.mode == Mode::BossRaid) {
        return i >= 2 || (r.rules.cpu && !r.seats[i].id);
    }
    return r.rules.cpu && !r.seats[i].id;
}
inline bool validRules(const Rules& r) noexcept {
    return r.mode <= Mode::BossRaid && r.delay <= 5 && r.syncMode <= SyncMode::Delay &&
           r.audioPolicy <= AudioPolicy::Hybrid && (r.mode != Mode::Duel || !r.cpu) &&
           (r.mode == Mode::BossRaid ? r.bossChoice <= kRaidBossRandom : !r.bossChoice);
}
inline bool same(const Rules& a, const Rules& b) noexcept {
    return a.mode == b.mode && a.cpu == b.cpu && a.bossMoon == b.bossMoon && a.stages == b.stages &&
           a.intros == b.intros && a.delay == b.delay && a.syncMode == b.syncMode &&
           a.audioPolicy == b.audioPolicy && a.bossChoice == b.bossChoice;
}
inline bool validRoster(const Room& r, Id local) noexcept {
    if (!validRules(r.rules) || !local || !r.host) {
        return false;
    }
    bool hasLocal = false, hasHost = false;
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = r.seats[i];
        if (!p.id) {
            continue;
        }
        if (!active(r.rules.mode, i) || p.vote > Choice::Lobby ||
            !memchr(p.name, 0, sizeof(p.name))) {
            return false;
        }
        for (unsigned j = 0; j < i; ++j) {
            if (r.seats[j].id == p.id) {
                return false;
            }
        }
        if (p.id == local) {
            hasLocal = true;
        }
        if (p.id == r.host) {
            hasHost = true;
        }
    }
    for (unsigned i = 0; i < kSpectators; ++i) {
        const auto& p = r.spectators[i];
        if (!p.id) {
            continue;
        }
        if (p.ready || p.vote != Choice::None || !memchr(p.name, 0, sizeof(p.name)) ||
            findSeat(r, p.id) >= 0) {
            return false;
        }
        for (unsigned j = 0; j < i; ++j) {
            if (r.spectators[j].id == p.id) {
                return false;
            }
        }
        if (p.id == local) {
            hasLocal = true;
        }
        if (p.id == r.host) {
            hasHost = true;
        }
    }
    return hasLocal && hasHost;
}
// With CPU off, one human per team can control both Tag characters.
// Translate these two team owners to the bridge's shared input ports.
inline bool sharedTag(const Room& r) noexcept {
    return r.rules.mode == Mode::Tag && !r.rules.cpu && humans(r) == 2 &&
           (r.seats[0].id || r.seats[1].id) && (r.seats[2].id || r.seats[3].id);
}
inline Status transportStatus(const Room& r) noexcept {
    Status result = Status::None;
    for (const auto& p : r.seats) {
        if (p.id && p.linkStatus > result) {
            result = p.linkStatus; // Conflict takes priority over failure, then probing.
        }
    }
    return result;
}
inline Status validation(const Room& r, bool checkTransport = true) noexcept {
    Status link = Status::None;
    bool ready = true;
    bool incompatible = false;
    unsigned humanCount = 0;
    for (const auto& p : r.seats) {
        if (!p.id) {
            continue;
        }
        ++humanCount;
        if (checkTransport && p.linkStatus > link) {
            link = p.linkStatus;
        }
        if (p.incompatible) {
            incompatible = true;
        } else if (!p.ready) {
            ready = false;
        }
    }
    if (link != Status::None) {
        return link;
    }
    if (incompatible) {
        return Status::Mismatch;
    }
    if (r.rules.mode == Mode::BossRaid) {
        if (!humanCount) {
            return Status::WaitA;
        }
        if (humanCount < 2 && !r.rules.cpu) {
            return Status::WaitPlayers;
        }
        return ready ? Status::AllReady : Status::WaitReady;
    }
    if (r.rules.mode != Mode::Duel && r.rules.cpu && humanCount) {
        return ready ? Status::AllReady : Status::WaitReady;
    }
    if (!r.seats[0].id && !r.seats[1].id) {
        return Status::WaitA;
    }
    if (!r.seats[2].id && !r.seats[3].id) {
        return Status::WaitB;
    }
    const bool isSharedTag = r.rules.mode == Mode::Tag && !r.rules.cpu && humanCount == 2;
    if (r.rules.mode != Mode::Duel && !r.rules.cpu && humanCount != 4 &&
        !(r.rules.mode == Mode::Tag && humanCount == 3) && !isSharedTag) {
        return Status::WaitPlayers;
    }
    return ready ? Status::AllReady : Status::WaitReady;
}
inline bool inGame(Phase phase) noexcept {
    return phase >= Phase::SyncingCss && phase <= Phase::PostMatchMenu;
}
inline bool canUnready(Phase phase, const Room& r, Id local) noexcept {
    if (phase != Phase::InLobby) {
        return false;
    }
    const int seat = findSeat(r, local);
    return seat >= 0 && r.seats[seat].ready;
}

// --- Asynchronous clipboard worker ---
// Single outstanding clipboard job, including reads from delayed-rendering
// owners. OpenClipboard is tried once, entirely off the menu thread. Only the
// serial and POD data cross threads. No retained Session or widget pointers.
namespace clipboard {
struct Result {
    uint64_t token;
    bool copy, ok;
    Code code;
};
struct Job {
    std::atomic<unsigned> state{}; // 0 free, 1 running, 2 complete
    HWND window{};
    HMODULE module{};
    Result result{};
};
inline Job job;
inline bool read(Code& out) noexcept {
    out = {};
    auto h = GetClipboardData(CF_UNICODETEXT);
    if (!h) {
        return false;
    }
    const auto count = GlobalSize(h) / sizeof(wchar_t);
    auto* text = static_cast<const wchar_t*>(GlobalLock(h));
    if (!text) {
        return false;
    }
    size_t n = 0;
    while (n < count && n < 64 && text[n]) {
        ++n;
    }
    bool ok = n < count && n < 64;
    if (ok) {
        while (n && wcschr(L" \t\r\n", text[n - 1])) {
            --n;
        }
        while (n && wcschr(L" \t\r\n", *text)) {
            ++text;
            --n;
        }
        ok = n <= 32 &&
             mbaa::text::encodeInto({text, n}, out.text, 32, CP_UTF8, WC_ERR_INVALID_CHARS) > 0;
    }
    GlobalUnlock(h);
    return ok;
}
inline bool write(const Code& code) noexcept {
    wchar_t text[33]{};
    // start() checked the terminator before copying this fixed-size code into the job.
    const int n = mbaa::text::decodeInto(code.text, text) + 1;
    if (n < 2) {
        return false;
    }
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, SIZE_T(n) * sizeof(wchar_t));
    if (!mem) {
        return false;
    }
    if (auto* dest = GlobalLock(mem)) {
        memcpy(dest, text, SIZE_T(n) * sizeof(wchar_t));
        GlobalUnlock(mem);
        if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem)) {
            return true;
        }
    }
    GlobalFree(mem);
    return false;
}
inline void CALLBACK run(PTP_CALLBACK_INSTANCE instance, void*) noexcept {
    FreeLibraryWhenCallbackReturns(instance, job.module);
    if (OpenClipboard(job.window)) {
        auto& r = job.result;
        r.ok = r.copy ? write(r.code) : read(r.code);
        CloseClipboard();
    }
    job.state.store(2, std::memory_order_release);
}
inline bool start(HWND owner, uint64_t token, const Code* copy = nullptr) noexcept {
    if (!owner || !token || (copy && !memchr(copy->text, 0, sizeof(copy->text)))) {
        return false;
    }
    unsigned expected = 0;
    if (!job.state.compare_exchange_strong(expected, 1)) {
        return false;
    }
    job.result = {token, copy != nullptr, false, copy ? *copy : Code{}};
    job.window = owner;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&job),
                           &job.module)) {
        if (TrySubmitThreadpoolCallback(run, nullptr, nullptr)) {
            return true;
        }
        FreeLibrary(job.module);
    }
    job.state.store(0);
    return false;
}
// One menu controller polls even after cancel. Discard expired tickets.
inline bool poll(Result& out) noexcept {
    if (job.state.load(std::memory_order_acquire) != 2) {
        return false;
    }
    out = job.result;
    job.state.store(0, std::memory_order_release);
    return true;
}
} // namespace clipboard

// --- Session state machine ---
struct Session {
    Actions actions{};
    Format format = steamCode;
    TransportPolicy transport = TransportPolicy::Smart;
    bool matchHud = true;
    Phase phase{};
    Status notice{};
    Id local{};
    Room room{};
    Editor editor{};
    uint32_t ticket{};
    uint64_t clipboardTicket{};
    uint64_t deadline{}, now{}, expires{};
    bool invited{};
    int pendingSeat = -1;

    bool owner() const noexcept {
        return local && room.host == local;
    }
    bool say(Status s) noexcept {
        notice = s;
        expires = now + 3600;
        return false;
    }
    void enter(Phase next, Status s = Status::None, unsigned timeout = 0) noexcept {
        phase = next;
        mbaa::diagnostics::phase.store(unsigned(next), std::memory_order_relaxed);
        pendingSeat = -1;
        ++ticket;
        clipboardTicket = 0;
        deadline = timeout ? now + timeout : 0;
        say(s);
    }
    Event event(Op op, unsigned value = 0) const noexcept {
        return {op, ticket, room.revision, value, room.rules, room.code, notice};
    }
    bool send(const Event& e) const noexcept {
        return actions.send && actions.send(actions.context, e, room);
    }
    bool checkCode(const Code& c) const noexcept {
        Code tmp{};
        return memchr(c.text, 0, sizeof(c.text)) && canonical(tmp, c.text, format) &&
               !strcmp(tmp.text, c.text) &&
               (!actions.validCode || actions.validCode(actions.context, c.text));
    }
    bool open(Id self, Actions api, Format f = steamCode, uint64_t time = 0) noexcept {
        if (phase != Phase::Idle || !self || !api.send || !validFormat(f)) {
            return false;
        }
        actions = api;
        format = f;
        now = time;
        local = self;
        editor = {};
        room = {};
        enter(Phase::EntryMenu);
        return true;
    }
    bool input() noexcept {
        if (phase != Phase::EntryMenu) {
            return false;
        }
        editor = {};
        enter(Phase::JoinCodeInput);
        return true;
    }
    bool connect(bool create, bool inspected = false) noexcept {
        if (phase != (create ? Phase::EntryMenu : Phase::JoinCodeInput)) {
            return false;
        }
        if (!create && !checkCode(editor.code)) {
            return say(Status::InvalidCode);
        }
        enter(create ? Phase::CreatingLobby : Phase::JoiningLobby,
              create ? Status::Creating : Status::Joining, 20000);
        auto e = event(create ? Op::CreateFriendsOnly : Op::Join, inspected);
        if (!create) {
            e.code = editor.code;
        }
        if (send(e)) {
            return true;
        }
        enter(create ? Phase::EntryMenu : Phase::JoinCodeInput, Status::Failed);
        return false;
    }
    // Correlate asynchronous Steam failures just as strictly as successful joins.
    bool failed(uint32_t requestId, Status why) noexcept {
        if (!pending() || requestId != ticket) {
            return false;
        }
        fail(why);
        return true;
    }
    bool pending() const noexcept {
        return phase == Phase::JoiningLobby || phase == Phase::CreatingLobby;
    }
    bool connected(uint32_t request, const Room& initial, Phase target = Phase::InLobby) noexcept {
        if (!pending() || request != ticket) {
            return false;
        }
        if (!validRoster(initial, local) || !checkCode(initial.code) ||
            (phase == Phase::CreatingLobby ? initial.host != local
                                           : strcmp(initial.code.text, editor.code.text) != 0)) {
            fail(Status::Failed);
            return false;
        }
        if (target != Phase::InLobby) {
            // Only a joining guest spectator can be admitted directly into an active
            // authoritative phase when its initial InLobby snapshot was superseded by Start.
            if (phase != Phase::JoiningLobby || initial.host == local ||
                !isSpectator(initial, local) || validation(initial, false) != Status::AllReady ||
                (target != Phase::SyncingCss && target != Phase::LaunchingMatch &&
                 target != Phase::PostMatchMenu)) {
                fail(Status::Failed);
                return false;
            }
            room = initial;
            editor = {};
            if (target == Phase::PostMatchMenu) {
                enter(Phase::PostMatchMenu);
                return true;
            }
            return begin(target == Phase::LaunchingMatch);
        }
        room = initial;
        editor = {};
        enter(Phase::InLobby,
              validation(room) == Status::Mismatch ? Status::Mismatch : Status::None);
        return true;
    }
    void fail(Status why) noexcept {
        if (phase == Phase::Idle || phase == Phase::Leaving) {
            return;
        }
        if (inGame(phase)) {
            send(event(Op::Stop));
        }
        if (pending() || room.host) {
            send(event(Op::Leave));
        }
        room = {};
        editor = {};
        enter(Phase::EntryMenu, why);
    }
    bool leave() noexcept {
        if (phase == Phase::Idle || phase == Phase::Leaving) {
            return false;
        }
        if (phase == Phase::JoinCodeInput) {
            enter(Phase::EntryMenu);
            return true;
        }
        if (pending()) {
            fail(Status::None);
            return true;
        }
        if (inGame(phase)) {
            send(event(Op::Stop));
        }
        const bool hasRoom = room.host != 0;
        enter(Phase::Leaving, Status::Leaving, 3000);
        if (!hasRoom || !send(event(Op::Leave))) {
            finishLeave(ticket);
        }
        return true;
    }
    bool finishLeave(uint32_t request) noexcept {
        if (phase != Phase::Leaving || request != ticket) {
            return false;
        }
        send(event(Op::Back));
        editor = {};
        room = {};
        local = 0;
        enter(Phase::Idle);
        return true;
    }
    void clearReady(bool keepHost = false) noexcept {
        ++room.revision;
        for (auto& p : room.seats) {
            if (!keepHost || p.id != room.host) {
                p.ready = false;
            }
            p.vote = Choice::None;
        }
    }
    bool publish(Status s = Status::None) noexcept {
        ++room.serial;
        say(s);
        if (send(event(Op::Publish, unsigned(phase)))) {
            return true;
        }
        fail(Status::Lost);
        return false;
    }
    void compactSpectators() noexcept {
        unsigned out = 0;
        for (unsigned i = 0; i < kSpectators; ++i) {
            if (room.spectators[i].id) {
                if (out != i) {
                    room.spectators[out] = room.spectators[i];
                    room.spectators[i] = {};
                }
                ++out;
            }
        }
    }
    bool moveToSpectator(Player& src) noexcept {
        for (auto& sp : room.spectators) {
            if (!sp.id) {
                sp = src;
                sp.ready = false;
                sp.vote = Choice::None;
                src = {};
                return true;
            }
        }
        return false;
    }
    void enterPostMatch() noexcept {
        ++room.revision;
        for (auto& p : room.seats) {
            p.vote = Choice::None;
        }
        enter(Phase::PostMatchMenu);
    }
    // Only the host assigns seats. Commands are absolute and bound to the
    // current settings/roster, so delayed readiness cannot cross a rule edit.
    bool add(const Player& peer) noexcept {
        if (!owner() || phase != Phase::InLobby || !peer.id || inRoom(room, peer.id) ||
            !memchr(peer.name, 0, sizeof(peer.name))) {
            return false;
        }
        for (unsigned i : {0u, 2u, 1u, 3u}) {
            if (active(room.rules.mode, i) && !room.seats[i].id) {
                room.seats[i] = peer;
                clearReady();
                return publish(Status::PlayerJoined);
            }
        }
        for (unsigned i = 0; i < kSpectators; ++i) {
            if (!room.spectators[i].id) {
                room.spectators[i] = peer;
                room.spectators[i].ready = false;
                room.spectators[i].vote = Choice::None;
                return publish(Status::PlayerJoined);
            }
        }
        return say(Status::Full);
    }
    bool recover(Status why) noexcept {
        if (!inGame(phase)) {
            return false;
        }
        send(event(Op::Stop));
        if (!owner() && !isSpectator(room, local) && why != Status::PlayerLeft &&
            !send(event(Op::Abort, unsigned(why)))) {
            enter(Phase::InLobby);
            fail(Status::Lost);
            return false;
        }
        clearReady();
        enter(Phase::InLobby, why);
        return !owner() || publish(why);
    }
    bool disconnectedBatch(const Id* peers, unsigned count) noexcept {
        if ((phase != Phase::InLobby && !inGame(phase)) || !peers || !count) {
            return false;
        }
        bool fighterRemoved = false, specRemoved = false;
        for (unsigned k = 0; k < count; ++k) {
            const Id peer = peers[k];
            const int i = findSeat(room, peer);
            const int sp = i < 0 ? findSpectator(room, peer) : -1;
            if (i < 0 && sp < 0) {
                continue;
            }
            if (peer == local || peer == room.host) {
                fail(peer == local ? Status::Lost : Status::HostLeft);
                return true;
            }
            if (i >= 0) {
                room.seats[i] = {};
                fighterRemoved = true;
            } else {
                room.spectators[sp] = {};
                specRemoved = true;
            }
        }
        if (specRemoved) {
            compactSpectators();
        }
        if (!fighterRemoved && !specRemoved) {
            return false;
        }
        if (fighterRemoved) {
            if (inGame(phase)) {
                return recover(Status::PlayerLeft);
            }
            clearReady();
            say(Status::PlayerLeft);
            return !owner() || publish(Status::PlayerLeft);
        }
        // A spectator leaving mid-match never disturbs fighters, but PostMatchMenu
        // refreshes the room snapshot so remaining peers drop the departed spectator card.
        if (inGame(phase) && phase != Phase::PostMatchMenu) {
            return true;
        }
        say(Status::PlayerLeft);
        return !owner() || publish(Status::PlayerLeft);
    }
    bool disconnected(Id peer) noexcept {
        return disconnectedBatch(&peer, 1);
    }
    bool configure(Rules next) noexcept {
        if (phase != Phase::InLobby || !owner()) {
            return say(Status::HostOnly);
        }
        if (next.mode == Mode::Duel) {
            next.cpu = false;
        }
        if (next.mode == Mode::Team || next.mode == Mode::BossRaid) {
            next.intros = false;
        }
        if (next.mode == Mode::BossRaid) {
            next.bossMoon = false;
        } else {
            next.bossChoice = 0;
        }
        if (!validRules(next) || same(room.rules, next)) {
            return false;
        }
        if (next.mode == Mode::Duel || next.mode == Mode::BossRaid) {
            const unsigned curHumans = humans(room);
            const unsigned overflow = curHumans > 2 ? curHumans - 2 : 0;
            if (overflow && overflow > kSpectators - spectatorCount(room)) {
                return say(Status::Full);
            }
            auto relocate = [&](int src, int dst0, int dst1) noexcept {
                if (!room.seats[src].id) {
                    return;
                }
                for (int dst : {dst0, dst1}) {
                    if (!room.seats[dst].id) {
                        room.seats[dst] = room.seats[src];
                        room.seats[src] = {};
                        return;
                    }
                }
                moveToSpectator(room.seats[src]);
            };
            if (next.mode == Mode::Duel) {
                // Keep leads first; move partners to vacant leads, then overflow to spectators.
                relocate(1, 0, 2);
                relocate(3, 2, 0);
            } else {
                // BossRaid active seats are Team A (0, 1). Move Team B players into free A seats,
                // then overflow into spectator slots.
                relocate(2, 0, 1);
                relocate(3, 0, 1);
            }
            compactSpectators();
        }
        room.rules = next;
        clearReady(true);
        return publish(Status::SettingsChanged);
    }
    bool begin(bool rematch) noexcept {
        enter(rematch ? Phase::LaunchingMatch : Phase::SyncingCss,
              rematch ? Status::Launching : Status::Syncing, rematch ? 30000u : 120000u);
        if (!send(event(rematch ? Op::Launch : Op::BeginCss, rematch))) {
            recover(Status::Failed);
            return false;
        }
        return true;
    }
    bool accept(Id from, const Event& e) noexcept {
        if (!owner()) {
            return false;
        }
        const int i = findSeat(room, from);
        const int sp = i < 0 ? findSpectator(room, from) : -1;
        if (i < 0 && sp < 0) {
            return false;
        }
        if (e.revision != room.revision) {
            return from == local ? say(Status::SettingsChanged) : false;
        }
        if (e.op == Op::Abort && inGame(phase)) {
            if (i < 0 && from != local) {
                return false;
            }
            const Status reason = e.value == unsigned(Status::Desync)   ? Status::Desync
                                : e.value == unsigned(Status::Returned) ? Status::Returned
                                                                        : Status::Lost;
            return recover(reason);
        }
        if (phase != Phase::InLobby && phase != Phase::PostMatchMenu) {
            return false;
        }
        if (phase == Phase::PostMatchMenu) {
            if (e.op != Op::Vote || !e.value || e.value > unsigned(Choice::Lobby)) {
                return false;
            }
            if (i < 0) {
                return from == local && e.value == unsigned(Choice::Lobby) &&
                       recover(Status::Returned);
            }
            if (e.value != unsigned(Choice::Lobby)) {
                if (const auto issue = transportStatus(room); issue != Status::None) {
                    return say(issue);
                }
            }
            auto& player = room.seats[i];
            player.vote = Choice(e.value);
            if (player.vote == Choice::Lobby) {
                return recover(Status::Returned);
            }
            bool rematch = true;
            for (auto& p : room.seats) {
                if (p.id) {
                    if (p.vote == Choice::None) {
                        return publish(Status::PostVote);
                    }
                    if (p.vote == Choice::Change) {
                        rematch = false;
                    }
                }
            }
            ++room.revision;
            for (auto& p : room.seats) {
                p.vote = Choice::None;
            }
            return begin(rematch) && publish(notice);
        }
        switch (e.op) {
        case Op::Seat:
            if (e.value == kSpectatorSeat) {
                if (i < 0 || !moveToSpectator(room.seats[i])) {
                    return from == local ? say(Status::SeatTaken) : false;
                }
                clearReady();
                return publish();
            }
            if (!active(room.rules.mode, e.value) || room.seats[e.value].id) {
                return from == local ? say(Status::SeatTaken) : false;
            }
            if (i >= 0) {
                room.seats[e.value] = room.seats[i];
                room.seats[i] = {};
            } else {
                room.seats[e.value] = room.spectators[sp];
                room.spectators[sp] = {};
                compactSpectators();
            }
            clearReady();
            return publish();
        case Op::Ready: {
            if (i < 0 || e.value > 1 || (e.value && room.seats[i].incompatible)) {
                return false;
            }
            if (e.value) {
                if (const auto issue = transportStatus(room); issue != Status::None) {
                    return say(issue);
                }
            }
            room.seats[i].ready = e.value != 0;
            return publish();
        }
        case Op::Rules:
            return from == local && configure(e.rules);
        case Op::Start:
            if (from != local) {
                return false;
            }
            if (const auto ready = validation(room); ready != Status::AllReady) {
                return say(ready);
            }
            ++room.revision;
            return begin(false) && publish(notice);
        default:
            return false;
        }
    }
    bool request(Op op, unsigned value = 0) noexcept {
        const int seat = findSeat(room, local);
        const int spec = seat < 0 ? findSpectator(room, local) : -1;
        if ((op == Op::Vote ? phase != Phase::PostMatchMenu : phase != Phase::InLobby) ||
            (seat < 0 && spec < 0)) {
            return false;
        }
        switch (op) {
        case Op::Seat:
            if (value == kSpectatorSeat) {
                if (seat < 0 || spectatorCount(room) >= kSpectators) {
                    return say(Status::SeatTaken);
                }
            } else if (!active(room.rules.mode, value) || room.seats[value].id) {
                return say(Status::SeatTaken);
            }
            break;
        case Op::Ready:
            if (seat < 0 || value > 1) {
                return false;
            }
            if (value) {
                if (const auto link = transportStatus(room); link != Status::None) {
                    return say(link);
                }
                for (const auto& p : room.seats) {
                    if (p.id && p.incompatible) {
                        return say(Status::Mismatch);
                    }
                }
            }
            break;
        case Op::Vote:
            if (!value || value > unsigned(Choice::Lobby)) {
                return false;
            }
            if (seat < 0 && !(owner() && value == unsigned(Choice::Lobby))) {
                return false;
            }
            if (value != unsigned(Choice::Lobby)) {
                if (const auto link = transportStatus(room); link != Status::None) {
                    return say(link);
                }
            }
            break;
        case Op::Start:
            if (!owner()) {
                return say(Status::HostOnly);
            }
            break;
        default:
            return false;
        }
        const Event e = event(op, value);
        if (owner()) {
            return accept(local, e);
        }
        if (!send(e)) {
            return say(Status::Failed);
        }
        if (op == Op::Seat) {
            pendingSeat = int(value);
        }
        say(op == Op::Vote ? Status::PostVote : Status::Waiting);
        return true;
    }
    bool nextSeat(int direction) noexcept {
        const int seat = findSeat(room, local);
        const int spec = seat < 0 ? findSpectator(room, local) : -1;
        const int cur = seat >= 0 ? seat : (spec >= 0 ? int(kSpectatorSeat) : -1);
        if (cur < 0 || phase != Phase::InLobby) {
            return false;
        }
        constexpr int kCycle = 5;
        for (int step = 1; step < kCycle; ++step) {
            const auto next = unsigned((cur + kCycle + (direction < 0 ? -step : step)) % kCycle);
            if (next == kSpectatorSeat) {
                if (spectatorCount(room) < kSpectators) {
                    return request(Op::Seat, kSpectatorSeat);
                }
            } else if (active(room.rules.mode, next) && !room.seats[next].id) {
                return request(Op::Seat, next);
            }
        }
        return say(Status::SeatTaken);
    }

    // Ordered host updates. The sync bridge supplies cssDone/launched/ended
    // after its shared barriers on *each* machine. Only the host starts CSS
    // and resolves post-match votes, including the direct rematch path.
    bool snapshot(Id from, const Room& next, Phase target, Status reason = Status::None) noexcept {
        if (owner() || !from || from != room.host || next.host != from ||
            (phase != Phase::InLobby && !inGame(phase)) || next.serial <= room.serial ||
            !validRoster(next, local) || !checkCode(next.code) ||
            strcmp(room.code.text, next.code.text)) {
            return false;
        }
        if (target == Phase::InLobby) {
            Status s = Status::None;
            const unsigned nextCount = totalMembers(next);
            const unsigned prevCount = totalMembers(room);
            if (nextCount < prevCount) {
                s = Status::PlayerLeft;
            } else if (nextCount > prevCount) {
                s = Status::PlayerJoined;
            } else if (!same(room.rules, next.rules)) {
                s = Status::SettingsChanged;
            }
            if (pendingSeat >= 0 && next.revision != room.revision) {
                int nowSeat = findSeat(next, local);
                if (nowSeat < 0 && isSpectator(next, local)) {
                    nowSeat = int(kSpectatorSeat);
                }
                if (s == Status::None && nowSeat != pendingSeat) {
                    s = Status::SeatTaken;
                }
                pendingSeat = -1;
            }
            if (inGame(phase)) {
                send(event(Op::Stop));
                enter(Phase::InLobby);
                if (s == Status::None) {
                    s = Status::Returned;
                }
            }
            if (reason == Status::Lost || reason == Status::Desync || reason == Status::Failed ||
                (reason == Status::Returned && s == Status::None)) {
                s = reason;
            }
            room = next;
            say(s);
            return true;
        }
        const bool specJump = isSpectator(next, local) && next.revision >= room.revision;
        if (validation(next, false) != Status::AllReady ||
            (!specJump && !same(room.rules, next.rules))) {
            return false;
        }
        if (!specJump) {
            for (int i = 0; i < 4; ++i) {
                if (next.seats[i].id != room.seats[i].id) {
                    return false;
                }
            }
        }
        if (target == Phase::PostMatchMenu) {
            if (phase == target && next.revision == room.revision) {
                room = next;
                return true;
            }
            if (!specJump) {
                return false;
            }
            room = next;
            enter(Phase::PostMatchMenu);
            return true;
        }
        const bool replay = target == Phase::LaunchingMatch;
        if (target != Phase::SyncingCss && !replay) {
            return false;
        }
        if (!specJump &&
            (next.revision != room.revision + 1 ||
             (phase != Phase::PostMatchMenu && (phase != Phase::InLobby || replay)))) {
            return false;
        }
        room = next;
        return begin(replay);
    }
    bool updatePeer(Id id, const char* utf8, unsigned ms) noexcept {
        if (!utf8 || (!inGame(phase) && phase != Phase::InLobby)) {
            return false;
        }
        const int i = findSeat(room, id);
        const int sp = i < 0 ? findSpectator(room, id) : -1;
        if (i < 0 && sp < 0) {
            return false;
        }
        auto& p = i >= 0 ? room.seats[i] : room.spectators[sp];
        const size_t n = strnlen_s(utf8, sizeof(p.name));
        if (!n || n == sizeof(p.name)) {
            return false;
        }
        memmove(p.name, utf8, n + 1);
        p.ping = ms;
        return true;
    }
    bool cssDone(uint32_t requestId) noexcept {
        if (requestId != ticket || phase != Phase::SyncingCss) {
            return false;
        }
        enter(Phase::LaunchingMatch, Status::Launching, 30000);
        if (send(event(Op::Launch))) {
            return true;
        }
        recover(Status::Failed);
        return false;
    }
    bool launched(uint32_t requestId) noexcept {
        if (requestId != ticket || phase != Phase::LaunchingMatch) {
            return false;
        }
        enter(Phase::InMatch);
        return true;
    }
    bool ended(uint32_t requestId) noexcept {
        if (requestId != ticket || phase != Phase::InMatch) {
            return false;
        }
        enterPostMatch();
        return true;
    }
    bool spectatorEnded(uint32_t requestId) noexcept {
        if (requestId != ticket || owner() || !isSpectator(room, local) ||
            (phase != Phase::InMatch && phase != Phase::LaunchingMatch)) {
            return false;
        }
        enterPostMatch();
        return true;
    }
    bool paste(HWND window) noexcept {
        if (phase != Phase::JoinCodeInput) {
            return false;
        }
        if (clipboardTicket) {
            return say(Status::Busy);
        }
        const auto token = uint64_t(ticket) << 32 | 1;
        if (!clipboard::start(window, token)) {
            return say(Status::Busy);
        }
        clipboardTicket = token;
        return true;
    }
    bool invite(HWND window) noexcept {
        if (phase != Phase::InLobby) {
            return false;
        }
        if (clipboardTicket) {
            return say(Status::Busy);
        }
        invited = send(event(Op::Invite));
        const auto token = uint64_t(ticket) << 32 | 2;
        if (!clipboard::start(window, token, &room.code)) {
            return say(invited ? Status::CopyFailed : Status::Failed);
        }
        clipboardTicket = token;
        return true;
    }
    void completed(const clipboard::Result& r) noexcept {
        if (!clipboardTicket || r.token != clipboardTicket) {
            return;
        }
        clipboardTicket = 0;
        if (r.copy && phase == Phase::InLobby) {
            say(invited ? (r.ok ? Status::Copied : Status::CopyFailed)
                        : (r.ok ? Status::InviteFailed : Status::Failed));
        } else if (!r.copy && phase == Phase::JoinCodeInput) {
            say(r.ok && editor.replace(r.code.text, format) ? Status::Pasted : Status::InvalidCode);
        }
    }
    void tick(uint64_t time) noexcept {
        now = time;
        clipboard::Result result{};
        if (clipboard::poll(result)) {
            completed(result);
        }
        if (deadline && now >= deadline) {
            if (pending()) {
                fail(Status::Failed);
            } else if (phase == Phase::Leaving) {
                finishLeave(ticket);
            } else if (inGame(phase)) {
                recover(Status::Lost);
            }
        }
        if (now >= expires && (phase == Phase::InLobby || phase == Phase::JoinCodeInput ||
                               phase == Phase::EntryMenu || phase == Phase::PostMatchMenu)) {
            notice = Status::None;
        }
    }
};
static_assert(std::is_trivial_v<Room> && std::is_standard_layout_v<Room> &&
              std::is_trivial_v<Event> && std::is_trivial_v<Actions>);
} // namespace custom_online
