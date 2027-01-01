#pragma once
// Screen-25 input dispatch for Custom Online entry, lobby settings, post-match
// voting, and physical keyboard/controller room-code entry.
#include "lobby_labels.h"

namespace custom_online::ui {
inline bool adjust(Session& s, unsigned row, int direction) noexcept {
    if (s.phase != Phase::InLobby || row >= 8) {
        return false;
    }
    if (row == 1) {
        return s.nextSeat(direction);
    }
    if (!s.owner()) {
        return s.say(Status::HostOnly);
    }
    auto r = s.room.rules;
    switch (row) {
    case 0:
        r.mode = Mode((unsigned(r.mode) + (direction < 0 ? 3 : 1)) % 4);
        break;
    case 2:
        if (r.mode == Mode::Duel) {
            return false;
        }
        r.cpu = !r.cpu;
        break;
    case 3:
        if (r.mode == Mode::BossRaid) {
            r.bossChoice = uint8_t((r.bossChoice + (direction < 0 ? 3 : 1)) % 4);
        } else {
            r.bossMoon = !r.bossMoon;
        }
        break;
    case 4:
        r.stages = !r.stages;
        break;
    case 5:
        if (r.mode == Mode::Team || r.mode == Mode::BossRaid) {
            return false;
        }
        r.intros = !r.intros;
        break;
    case 6:
        r.syncMode = r.syncMode == SyncMode::Rollback ? SyncMode::Delay : SyncMode::Rollback;
        break;
    case 7:
        r.delay = uint8_t((r.delay + (direction < 0 ? 5 : 1)) % 6);
        break;
    default:
        return false;
    }
    return s.configure(r);
}
// Called with the active native +38 index AFTER vertical movement. Consume
// A/B and horizontal presses before the original type-3 page can navigate.
inline bool action(Session& s, unsigned row, unsigned edge, HWND window) noexcept {
    if (edge & expui::Cancel) {
        if (s.phase == Phase::PostMatchMenu) {
            if (!s.owner() && isSpectator(s.room, s.local)) {
                return s.leave();
            }
            return s.request(Op::Vote, unsigned(Choice::Lobby));
        }
        if (canUnready(s.phase, s.room, s.local)) {
            return s.request(Op::Ready, 0);
        }
        if (s.phase == Phase::InMatch) {
            // Only a non-host spectator already back on Screen 25 may leave mid-match;
            // a spectating host stays to coordinate Resources/Settled/Results for fighters.
            return !s.owner() && isSpectator(s.room, s.local) && s.leave();
        }
        return page(s.phase) && s.leave();
    }
    if (row >= count(s.phase)) {
        return false;
    }
    const bool ok = (edge & expui::Ok) != 0;
    if (s.phase == Phase::EntryMenu) {
        if (!row && (edge & (expui::Left | expui::Right | expui::Ok))) {
            s.transport = TransportPolicy((unsigned(s.transport) + (edge & expui::Left ? 2 : 1)) % 3);
            s.notice = Status::None;
            return true;
        }
        if (row == 1 && (edge & (expui::Left | expui::Right | expui::Ok))) {
            s.matchHud = !s.matchHud;
            s.notice = Status::None;
            return true;
        }
        return ok && (row == 2 ? s.connect(true) : row == 3 ? s.input() : s.leave());
    }
    if (s.phase == Phase::PostMatchMenu && ok) {
        if (!s.owner() && isSpectator(s.room, s.local)) {
            return row == 2 && s.leave();
        }
        return s.request(Op::Vote, row + 1);
    }
    if (s.phase != Phase::InLobby) {
        return false;
    }
    if (row < 8 && (edge & (expui::Left | expui::Right | expui::Ok))) {
        return adjust(s, row, edge & expui::Left ? -1 : 1);
    }
    if (!ok) {
        return false;
    }
    if (row == 9) {
        return s.invite(window);
    }
    if (row == 11) {
        return s.leave();
    }
    if (row != 10) {
        return false;
    }
    if (s.owner()) {
        const auto ready = validation(s.room);
        if (ready == Status::AllReady) {
            return s.request(Op::Start);
        }
        const int i = findSeat(s.room, s.local);
        return i < 0 ? s.say(ready) : s.request(Op::Ready, !s.room.seats[i].ready);
    }
    const int i = findSeat(s.room, s.local);
    return i >= 0 && s.request(Op::Ready, !s.room.seats[i].ready);
}
// Call every menu tick while editing, including focus loss. Physical typing
// wins over mapped fighter keys. The first sample arms after page entry or
// focus change, preventing the key that opened the editor from entering text.
struct Keyboard {
    bool previous[256]{};
    uint32_t armed{};
    template <class Key>
    bool edit(Session& s, unsigned edge, bool focused, HWND window, Key down) noexcept {
        if (s.phase != Phase::JoinCodeInput || !focused || down(VK_MENU)) {
            armed = 0;
            return false;
        }
        bool fresh[256]{};
        int character = 0;
        const auto sample = [&](int key, bool text) {
            const bool held = down(key);
            fresh[key] = held && !previous[key];
            previous[key] = held;
            if (text && !character && fresh[key]) {
                character = key;
            }
        };
        for (int k = '0'; k <= '9'; ++k) {
            sample(k, true);
        }
        for (int k = 'A'; k <= 'Z'; ++k) {
            sample(k, true);
        }
        for (int k = VK_NUMPAD0; k <= VK_NUMPAD9; ++k) {
            sample(k, true);
        }
        for (int k :
             {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_BACK, VK_DELETE, VK_RETURN, VK_ESCAPE}) {
            sample(k, false);
        }
        if (armed != s.ticket) {
            armed = s.ticket;
            return false;
        }
        auto& e = s.editor;
        if (fresh[VK_ESCAPE]) {
            return s.leave();
        }
        if (s.clipboardTicket) {
            return (edge & expui::Cancel) && s.leave();
        }
        if (down(VK_CONTROL)) {
            return fresh['V'] && s.paste(window);
        }
        if (fresh[VK_RETURN]) {
            return s.connect(false);
        }
        if (fresh[VK_BACK] || fresh[VK_DELETE]) {
            e.erase(fresh[VK_BACK]);
            s.notice = Status::None;
            return true;
        }
        if (character) {
            const char c = char(character >= VK_NUMPAD0 ? character - VK_NUMPAD0 + '0' : character);
            s.notice = Status::None;
            return e.type(c, s.format) || s.say(Status::InvalidCode);
        }
        if (fresh[VK_UP]) {
            edge |= expui::Up;
        }
        if (fresh[VK_DOWN]) {
            edge |= expui::Down;
        }
        if (fresh[VK_LEFT]) {
            edge |= expui::Left;
        }
        if (fresh[VK_RIGHT]) {
            edge |= expui::Right;
        }
        if (edge & expui::Cancel) {
            return s.leave();
        }
        if (edge & expui::Aux) {
            return s.connect(false);
        }
        if (!(edge & (expui::Up | expui::Down | expui::Left | expui::Right | expui::Prev |
                      expui::Ok))) {
            return false;
        }
        if (!validFormat(s.format)) {
            return false;
        }
        s.notice = Status::None;
        if (edge & (expui::Up | expui::Down)) {
            e.cycle(edge & expui::Down ? 1 : -1, s.format);
        } else if (edge & (expui::Left | expui::Right)) {
            e.move(edge & expui::Right ? 1 : -1);
        } else if (edge & expui::Prev) {
            e.erase();
        } else if (edge & expui::Ok) {
            const size_t n = strlen(s.format.alphabet);
            if (e.pick > n) {
                return s.connect(false);
            }
            if (e.pick == n) {
                e.erase();
            } else if (!e.type(s.format.alphabet[e.pick], s.format)) {
                return s.say(Status::InvalidCode);
            }
        }
        return true;
    }
    bool poll(Session& s, const expui::Input& in, HWND window,
              HWND foreground = GetForegroundWindow()) noexcept {
        return edit(s, in.edge, in.focused && window && window == foreground, window,
                    [](int vk) noexcept { return GetAsyncKeyState(vk) < 0; });
    }
};
} // namespace custom_online::ui
