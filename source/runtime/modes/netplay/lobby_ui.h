#pragma once
// Full-screen Custom Online room/post-match scene, team/spectator cards,
// native menu motion sampling, and Screen-25 join-code panel overlay.
#include "lobby_paint.h"
#include "lobby_input.h"

namespace custom_online::ui {
// --- Team & spectator card renderers ---
inline int bars(unsigned ms) noexcept {
    return ms < 35 ? 4 : ms < 70 ? 3 : ms < 110 ? 2 : ms < 180 ? 1 : 0;
}
template <class Paint>
inline void cardFrame(Paint& q, int x, int y, int w, int topH, int midH, int endH, int bodyH,
                      DWORD frameTint, DWORD bodyTint) {
    q.art(na::Ranking, x, y, w, topH, na::cardTop, 1, frameTint);
    q.art(na::Ranking, x, y + topH, w, midH, na::cardMid, 1, frameTint);
    q.art(na::Ranking, x, y + topH + midH, w, endH, na::cardEnd, 1, frameTint);
    q.art(na::Window, x + 3, y + topH - 2, w - 6, bodyH, na::body, 2, bodyTint);
}
template <class Paint>
inline void teamRows(const View& v, Paint& q, unsigned side) {
    const auto& r = v.room;
    const auto l = v.lang;
    const int y = 92 + int(side) * 102;
    const bool raidBossSide = r.rules.mode == Mode::BossRaid && side == 1;
    const int count = (r.rules.mode == Mode::Duel || raidBossSide) ? 1 : 2;
    int filled = 0;
    if (raidBossSide) {
        filled = 1;
    } else {
        for (int j = 0; j < count; ++j) {
            const auto seat = side * 2 + j;
            if (r.seats[seat].id || cpuSeat(r, seat)) {
                ++filled;
            }
        }
    }
    cardFrame(q, 282, y, 342, 32, 58, 6, 62, 0xcaffffff, 0x81ffffff);
    q.art(na::sideBar(side), 285, y + 2, 336, 26, {0, 0, 320, 30}, 2);
    // Inset the transparent gutter to avoid sampling the adjacent atlas cell.
    q.art(na::Net, 298, y + 3, 28, 23, {44 + 34 * int(side), 220, 32, 26}, 4);
    q.text(335, y + 3, 200, 24, 15, raidBossSide ? gold : white, Align::Left,
           raidBossSide ? raidBossHeader[l] : teams[side][l]);
    wchar_t textBuf[32];
    q.text(540, y + 3, 64, 24, 15, white, Align::Right,
           text_fmt::ratio(textBuf, unsigned(filled), unsigned(count)));
    const auto drawRowBar = [&](int rowY, int rowH) {
        q.art(na::Net, 288, rowY, 165, rowH, {0, 48, 320, 30}, 3, 0xc8ffffff);
        q.art(na::Net, 453, rowY, 165, rowH, {0, 78, 320, 30}, 3, 0xc8ffffff);
    };
    if (raidBossSide) {
        const int row = y + 46;
        drawRowBar(row, 29);
        q.art(na::Cursor, 296, row + 4, 32, 21, na::cpu[1], 5);
        const auto bossIdx = r.rules.bossChoice < 4 ? r.rules.bossChoice : 0u;
        q.text(334, row + 1, 148, 27, 14, gold, Align::Left, raidBossNames[bossIdx][l]);
        q.art(na::Net, 486, row + 4, 36, 21, na::ok, 5);
        q.text(528, row + 1, 80, 27, 13, warning, Align::Right, L"HP 2×");
        return;
    }
    for (int j = 0; j < count; ++j) {
        const auto i = side * 2 + j;
        const auto& user = r.seats[i];
        const int row = y + 32 + (count == 1 ? 14 : j * 29);
        drawRowBar(row, 28);
        q.text(298, row, 23, 28, 13, user.id && user.id == v.local ? gold : accent(side), Align::Left,
               seatTag(i));
        if (!user.id && cpuSeat(r, i)) {
            q.art(na::Cursor, 324, row + 4, 32, 21, na::cpu[side], 5);
            q.art(na::Net, 486, row + 4, 36, 21, na::ok, 5);
            continue;
        }
        const bool owner = user.id && user.id == r.host;
        const bool badge = user.id && user.id != v.local && user.route != LinkRoute::Unknown;
        const int end = owner ? 459 : 481;
        account(q, v, i, 324, row + 4, 20, end - 351 - (badge ? 32 : 0), 13);
        if (!user.id) {
            q.text(351, row, 128, 28, 12, muted, Align::Left, unfilled[l]);
            continue;
        }
        if (badge) {
            const bool p2p = isUdpRoute(user.route);
            const bool relay = user.route == LinkRoute::SteamRelay;
            q.rect(end - 30, row + 5, 30, 17, 0xbf0a1225, 4);
            q.text(end - 29, row + 5, 28, 17, 11, p2p ? green : relay ? gold : ice,
                   Align::Center, p2p ? L"P2P" : relay ? L"RLY" : L"STM");
        }
        if (owner) {
            q.art(na::Net, 461, row + 3, 20, 22, na::crest, 5);
        }
        const bool ready = v.phase == Phase::PostMatchMenu ? voted(v, i) : user.ready;
        q.art(na::Net, 486, row + 4, 36, 21, ready ? na::ok : na::wait, 5);
        const bool known = user.id == v.local || user.ping != UINT_MAX;
        const auto ms = user.id == v.local ? 0u : user.ping;
        q.art(na::Net, 526, row + 4, 34, 21, na::antenna, 4, known ? 0xffffffff : 0x70ffffff);
        if (known) {
            q.art(na::Net, 533, row + 4, 18, 21, {320 + 22 * bars(ms), 96, 22, 26}, 5);
        }
        q.uiText(564, row, 44, 28, l == Lang::Kor ? 11 : 12, white, Align::Right,
                 known ? text_fmt::uintSuffix(textBuf, ms, L" ms") : std::wstring_view(L"—"));
    }
}
template <class Paint>
inline void spectatorRows(const View& v, Paint& q) {
    const auto& r = v.room;
    const auto l = v.lang;
    const int y = 296;
    const unsigned filled = spectatorCount(r);
    cardFrame(q, 282, y, 342, 26, 46, 6, 50, 0xb8ffffff, 0x81ffffff);
    q.rect(285, y + 2, 336, 22, 0xbe1b2642, 2);
    q.rect(285, y + 23, 336, 1, 0x808db4e0, 3);
    q.text(298, y + 2, 220, 21, 14, ice, Align::Left, spectatorsHeading[l]);
    wchar_t textBuf[32];
    q.text(540, y + 2, 64, 21, 14, white, Align::Right,
           text_fmt::ratio(textBuf, filled, kSpectators));
    for (unsigned k = 0; k < kSpectators; ++k) {
        const auto& user = r.spectators[k];
        const int col = int(k & 1u), rIdx = int(k >> 1u);
        const int cx = 288 + col * 166;
        const int cy = y + 26 + rIdx * 24;
        q.rect(cx, cy, 162, 22, 0xaa0e1426, 3);
        q.rect(cx, cy + 21, 162, 1, 0x458098c0, 3);
        if (!user.id) {
            q.text(cx + 8, cy + 1, 146, 20, 11, muted, Align::Left, unfilled[l]);
            continue;
        }
        const bool owner = user.id == r.host;
        const bool known = user.id == v.local || user.ping != UINT_MAX;
        const auto ms = user.id == v.local ? 0u : user.ping;
        const int rightReserve = (owner ? 18 : 0) + (known ? 38 : 16);
        accountAt(q, v, user, 4 + k, cx + 3, cy + 2, 18, 162 - 28 - rightReserve, 12);
        if (owner) {
            q.art(na::Net, cx + 162 - rightReserve - 1, cy + 1, 16, 19, na::crest, 5);
        }
        q.uiText(cx + 162 - (known ? 38 : 16), cy + 1, known ? 35 : 14, 20, 11, muted, Align::Right,
                 known ? text_fmt::uintSuffix(textBuf, ms, L"ms") : std::wstring_view(L"—"));
    }
}
// --- Native menu motion sampling & animation ---
// Snapshot the host CMenu's live 128D20/128EA0 fade and row timers so room
// pages keep the stock crimson trail, bounce, arrow pulse and page transitions.
struct RoomMotion {
    bool live{};
    float alpha = 1.f, brightness = 1.f;
    int selectAge[12]{};
    int fadeAge[12]{16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16};
};
inline RoomMotion sampleRoomMotion(void* manager, unsigned rows) noexcept {
    RoomMotion m{};
    if (!manager || !rows || rows > 12) {
        return m;
    }
    const auto first = i18n::field<uintptr_t>(manager, 0x0c);
    const auto end = i18n::field<uintptr_t>(manager, 0x10);
    const auto index = i18n::field<DWORD>(manager, 4);
    if (!first || end <= first || (end - first) % sizeof(void*)) {
        return m;
    }
    const size_t pages = (end - first) / sizeof(void*);
    if (pages > 64 || index >= pages) {
        return m;
    }
    auto* page = reinterpret_cast<BYTE* const*>(first)[index];
    if (!page) {
        return m;
    }
    const float screenAlpha = clamp01(i18n::field<float>(manager, 0x80));
    const float screenBright = clamp01(i18n::field<float>(manager, 0x84));
    const int in = i18n::field<int>(page, 0x5c);
    const int out = i18n::field<int>(page, 0x60);
    const float pageAlpha = clamp01((in ? float((std::min)(in, 16)) / 16.f : 1.f) -
                                    (out ? float((std::min)(out, 16)) / 16.f : 0.f));
    m.live = true;
    m.alpha = screenAlpha * pageAlpha;
    m.brightness = screenBright > 0.f ? screenBright : 1.f;
    const auto rStart = i18n::field<uintptr_t>(page, 0x40);
    const auto rEnd = i18n::field<uintptr_t>(page, 0x44);
    if (rStart && rEnd > rStart && !((rEnd - rStart) % sizeof(void*))) {
        const size_t count = (std::min)(size_t(rows), (rEnd - rStart) / sizeof(void*));
        auto* list = reinterpret_cast<BYTE* const*>(rStart);
        for (size_t i = 0; i < count; ++i) {
            if (!list[i]) {
                continue;
            }
            const bool active = i18n::field<int>(list[i], 8) != 0;
            m.selectAge[i] = active ? (std::max)(0, i18n::field<int>(list[i], 0x10)) : 0;
            m.fadeAge[i] = active ? 16 : (std::clamp)(i18n::field<int>(list[i], 0x14), 0, 16);
        }
    }
    return m;
}
inline constexpr int roomRowY(unsigned j, bool post) noexcept {
    return post ? (93 + int(j) * 25) : (91 + int(j) * 21 + (j >= 9 ? 6 : 0));
}
// Triangle wave in [0, 255] with period ms. Zero-cost deterministic ambient pulse.
inline unsigned pulseWave(uint64_t time, unsigned period) noexcept {
    if (period < 2) {
        return 0;
    }
    const unsigned half = period / 2;
    const unsigned phase = unsigned(time % period);
    const unsigned dist = phase < half ? phase : period - phase;
    return dist * 255u / half;
}
inline DWORD withAlpha(DWORD rgb, unsigned a) noexcept {
    return ((a & 255u) << 24) | (rgb & 0x00ffffffu);
}

// --- Full-screen room & post-match scene ---
template <class Paint>
inline bool roomScene(View v, Paint& q, const RoomMotion* motion = nullptr) {
    const bool inMatchSpec = v.phase == Phase::InMatch;
    const bool syncing =
        v.phase == Phase::SyncingCss || v.phase == Phase::LaunchingMatch || inMatchSpec;
    if (syncing) {
        v.notice = v.phase == Phase::SyncingCss ? Status::Syncing : Status::Launching;
        v.phase = v.phase == Phase::LaunchingMatch ? Phase::PostMatchMenu : Phase::InLobby;
        v.row = 0;
    }
    const auto l = v.lang;
    const auto& r = v.room;
    const bool post = v.phase == Phase::PostMatchMenu;
    const bool live = motion && motion->live;
    if (!q.art(na::Room, 0, 0, 640, 480, {0, 0, 640, 480}, 0)) {
        return false;
    }
    q.art(na::Menu, 0, 0, 640, 480, {0, 0, 640, 480}, 1, 0x74ffffff);
    const unsigned breath = live ? pulseWave(v.time, 2800) : 128u;
    const int drift = live ? int(breath * 10u / 255u) - 5 : 0;
    q.art(na::Streak, drift, 56, 406, 307, {512, 0, -512, 128}, 2,
          withAlpha(0xffffff, live ? 0x52u + breath * 0x1cu / 255u : 0x61u));
    q.art(na::Window, 0, 0, 640, 47, na::body, 2, 0x9fffffff);
    q.dbgText(24, 5, 212, 37, 26, white, Align::Left, L"CUSTOM MATCH");
    const bool subtitle = post || (l != Lang::Eng && l != Lang::Jpn);
    if (subtitle) {
        q.text(245, 1, 170, 20, 14, gold, Align::Left, post ? postMatch[l] : title[l]);
    }
    q.text(245, subtitle ? 22 : 10, 170, 23, 15, subtitle ? white : gold, Align::Left,
           modeName(r.rules.mode, l));
    q.text(418, 12, 66, 23, 13, ice, Align::Right, codeLabel[l]);
    wchar_t codeBuf[sizeof(r.code.text) + 1];
    const size_t codeLen = widenTo(r.code, codeBuf);
    q.text(490, 10, 128, 27, 16, white, Align::Right, std::wstring_view(codeBuf, codeLen));
    q.art(na::Rule, 0, 44, 640, 8, {0, 0, 512, 8}, 3, 0xacffffff);
    q.text(32, 57, 230, 27, 17, gold, Align::Left, post ? nextAction[l] : settings[l]);
    q.text(289, 57, 117, 27, 17, gold, Align::Left, players[l]);
    const auto status = syncing ? Status::None : post ? Status::PostVote : validation(r);
    if (syncing) {
        q.uiText(410, 58, 203, 26, 14, gold, Align::Right,
                 inMatchSpec ? spectatingStatus[l] : message(v.notice, l));
    } else if (post) {
        unsigned total = 0, totalHumans = 0;
        for (unsigned i = 0; i < 4; ++i) {
            if (r.seats[i].id) {
                ++totalHumans;
                if (voted(v, i)) {
                    ++total;
                }
            }
        }
        wchar_t voteBuf[64];
        size_t voteLen = text_fmt::appendView(voteBuf, std::size(voteBuf), 0, votes[l]);
        voteLen = text_fmt::appendView(voteBuf, std::size(voteBuf), voteLen, L"  ");
        voteLen = text_fmt::appendUint(voteBuf, std::size(voteBuf), voteLen, total);
        voteLen = text_fmt::appendView(voteBuf, std::size(voteBuf), voteLen, L" / ");
        voteLen = text_fmt::appendUint(voteBuf, std::size(voteBuf), voteLen, totalHumans);
        q.text(410, 58, 203, 26, 14, ice, Align::Right, std::wstring_view(voteBuf, voteLen));
    } else {
        q.uiText(410, 58, 203, 26, 14, status == Status::AllReady ? green : gold, Align::Right,
                 message(status, l));
    }
    q.art(na::Line, 25, 83, 241, 6, {0, 0, 512, 8}, 3);
    q.art(na::Line, 284, 83, 337, 6, {0, 0, 512, 8}, 3);
    const unsigned rows = count(v.phase);
    if (!syncing && v.row < rows) {
        // Native 128D20 16-frame trailing crimson fade on recently deselected rows.
        if (live) {
            for (unsigned j = 0; j < rows; ++j) {
                if (j == v.row || motion->fadeAge[j] >= 16) {
                    continue;
                }
                const int ry = roomRowY(j, post);
                const unsigned remain = unsigned(16 - (std::clamp)(motion->fadeAge[j], 0, 16));
                q.rect(14, ry + 1, 254, 20, withAlpha(0x73191e, remain * 0x90u / 16u), 3);
                q.art(na::Pointer, 14, ry - 1, 254, 24, {0, 0, 216, 32}, 3,
                      withAlpha(0xffffff, remain * 0x55u / 16u));
            }
        }
        const float targetY = float(roomRowY(v.row, post));
        auto& anim = q.skin.anim;
        if (!live || !anim.primed || anim.phase != v.phase || v.time < anim.lastTime ||
            v.time - anim.lastTime > 250) {
            anim.cursorY = targetY;
        } else {
            const float dt = float((std::max)(uint64_t{1}, v.time - anim.lastTime));
            const float step = (std::min)(1.f, dt * .026f);
            anim.cursorY += (targetY - anim.cursorY) * step;
            const float diff = targetY > anim.cursorY ? targetY - anim.cursorY
                                                      : anim.cursorY - targetY;
            if (diff < .5f) {
                anim.cursorY = targetY;
            }
        }
        anim.phase = v.phase;
        anim.lastTime = v.time;
        anim.primed = true;
        // Exact 128D20 damped bounce table {3, -3, 0, 0} over the first 16 ticks.
        int bounce = 0;
        const int age = live ? motion->selectAge[v.row] : 16;
        if (live && age < 16) {
            static constexpr int kBounce[4] = {3, -3, 0, 0};
            bounce = int((1.f - float(age) / 16.f) * float(kBounce[age & 3]));
        }
        const int cy = int(anim.cursorY + .5f) + bounce;
        const unsigned glowPulse = live ? pulseWave(v.time, 1400) : 128u;
        const unsigned glowAlpha = live ? 0x98u + glowPulse * 0x30u / 255u : 0xb0u;
        const int arrowShift = live ? int(pulseWave(v.time, 900) * 2u / 255u) : 0;
        q.art(na::Pointer, 14, cy - 1, 254, 24, {0, 0, 216, 32}, 3, 0x91ffffff);
        q.art(na::Glow, 17, cy - 1, 255, 24, {0, 0, 352, 32}, 4, withAlpha(0xffffff, glowAlpha));
        q.art(na::Pointer, 18 + arrowShift, cy + 3, 19, 19, na::arrow, 5);
    }
    const bool specPost = post && isSpectator(r, v.local);
    for (unsigned j = 0; j < rows; ++j) {
        const int y = roomRowY(j, post);
        if (!post && j == 9) {
            q.art(na::Rule, 24, y - 6, 239, 6, {0, 0, 512, 8}, 3, 0x90ffffff);
        }
        if (post) {
            const DWORD pTint = (specPost && j < 2) ? muted : white;
            q.text(39, y, 222, 24, 15, pTint, Align::Left, selected(v, j).name[l]);
            continue;
        }
        const bool canEdit = editable(v, j);
        const auto tint = j == v.row || j >= 9 || canEdit ? white : muted;
        const bool wideVal =
            j < 2 || j == 6 || j == 8 || (j == 3 && r.rules.mode == Mode::BossRaid);
        q.text(39, y, j >= 9 ? 222 : wideVal ? 106 : 161, 21, 14, tint, Align::Left,
               selected(v, j).name[l]);
        if (j < 9) {
            const int vx = wideVal ? 148 : 203;
            const int vw = wideVal ? 114 : 59;
            wchar_t valBuf[64];
            std::wstring_view text;
            if (j == 1) {
                const int seat = findSeat(r, v.local);
                text = seat >= 0 ? seatTag(unsigned(seat))
                                 : (isSpectator(r, v.local) ? spectateLabel[l] : L"-");
            } else if (j == 8) {
                if (r.rules.mode == Mode::Tag) {
                    const char* lbl = q.skin.tagLabel ? q.skin.tagLabel : "B+C";
                    size_t n = 0;
                    for (; lbl[n] && n < std::size(valBuf); ++n) {
                        valBuf[n] = wchar_t(static_cast<unsigned char>(lbl[n]));
                    }
                    text = {valBuf, n};
                } else if (r.rules.mode == Mode::Team || r.rules.mode == Mode::BossRaid) {
                    const uint32_t uiIdx = q.skin.teamOutlineUi < 3 ? q.skin.teamOutlineUi : 1u;
                    text = (uiIdx == 0 ? off : uiIdx == 1 ? automatic : on)[l];
                } else {
                    text = L"—";
                }
            } else {
                text = valueView(v, j, valBuf);
            }
            const bool activeEdit = live && !syncing && j == v.row && canEdit;
            const DWORD valTint = (j == 8 && r.rules.mode != Mode::Duel) ? gold
                                  : wideVal                              ? ice
                                                                         : tint;
            if (activeEdit) {
                const int nudge = (motion->selectAge[j] % 16) / 4;
                int measured = 0;
                if (auto* g = expui::detail::lookupCell(text, 2048, 39, 63,
                                                        mbaa::menu_font::Style::Menu, l)) {
                    measured = g->placement.advance;
                } else {
                    measured =
                        (expui::detail::measure(text, 2048, 39, 63, l,
                                                mbaa::menu_font::Style::Menu) +
                         2) /
                        3;
                }
                const int valW = (std::min)(vw - 18, measured);
                const int rightEdge = vx + vw - 9;
                q.text(vx + 9, y, vw - 18, 21, 13, valTint, Align::Right, text);
                q.text((std::max)(vx, rightEdge - valW - 10 - nudge), y, 9, 21, 13, gold,
                       Align::Center, L"<");
                q.text(rightEdge + 1 + nudge, y, 9, 21, 13, gold, Align::Center, L">");
            } else {
                q.text(vx, y, vw, 21, 13, valTint, Align::Right, text);
            }
        }
    }
    if (post) {
        // Show the rules a rematch will keep. These rows are read-only.
        q.text(32, 181, 230, 27, 17, gold, Align::Left, settings[l]);
        q.art(na::Line, 25, 207, 241, 6, {0, 0, 512, 8}, 3);
        int y = 218;
        wchar_t valBuf[64];
        for (unsigned j = r.rules.mode == Mode::Duel ? 3u : 2u; j < 8; ++j, y += 25) {
            const bool wide = j == 6 || (j == 3 && r.rules.mode == Mode::BossRaid);
            const auto& rowLabel =
                (j == 3 && r.rules.mode == Mode::BossRaid) ? raidBossRow.name[l] : lobby[j].name[l];
            q.text(39, y, wide ? 106 : 161, 24, 15, muted, Align::Left, rowLabel);
            q.text(wide ? 148 : 203, y, wide ? 114 : 59, 24, 14, ice, Align::Right,
                   valueView(v, j, valBuf));
        }
    }
    for (unsigned side = 0; side < 2; ++side) {
        teamRows(v, q, side);
    }
    spectatorRows(v, q);
    q.art(na::Window, 0, 381, 640, 87, {0, 0, 512, 128}, 2, 0xd0ffffff);
    q.art(na::Rule, 0, 382, 640, 8, {0, 0, 512, 8}, 3);
    q.art(na::Rule, 0, 461, 640, 8, {0, 0, 512, 8}, 3);
    q.art(na::Info, 18, 367, 128, 16, {0, 0, 128, 16}, 4);
    if (syncing) {
        q.uiText(30, 401, 580, 40, 20, gold, Align::Center,
                 inMatchSpec ? spectatingStatus[l] : message(v.notice, l));
        return true;
    }
    const bool blocked = !post && transportStatus(r) != Status::None;
    const auto hint = info(v);
    q.uiText(34, 391, 574, 23, 15, white, Align::Left, hint.first);
    if (blocked) {
        q.uiText(34, 414, 574, 18, 13, ice, Align::Left, message(status, l));
    } else if (post || (v.notice != Status::None && v.notice != status)) {
        q.uiText(34, 414, 574, 18, 13, ice, Align::Left, hint.second);
    }
    if (!post) {
        q.art(na::Buttons, 34, 437, 17, 17, {100, 0, 25, 25}, 5);
        q.art(na::Buttons, 52, 437, 17, 17, {150, 0, 25, 25}, 5);
        q.uiText(76, 435, 205, 21, 14, ice, Align::Left, change[l]);
    }
    button(q, l, 0, 342, 435, 94);
    button(q, l, 1, 478, 435, 97, canUnready(v.phase, r, v.local) ? unreadyGuide[l] : nullptr);
    return true;
}

// --- Join-code overlay & top-level page dispatch ---
// The text remains usable for callers without a Skin. Live screen 25 adds
// the stock card and button glyphs around the same code and selector.
template <class Paint>
inline void panel(const View& v, Paint& q) {
    if (v.phase != Phase::JoinCodeInput) {
        return;
    }
    const auto l = v.lang;
    const auto format = validFormat(v.format) ? v.format : steamCode;
    wchar_t digits[sizeof(v.code.text) + 2];
    const size_t digitsLen = widenTo(v.code, digits);
    q.text(399, 89, 123, 26, 16, white, Align::Left, codeLabel[l]);
    wchar_t buf[64];
    q.text(525, 89, 82, 26, 14, white, Align::Right,
           text_fmt::ratio(buf, unsigned(digitsLen), format.max));
    const size_t cur = (std::min)(digitsLen, size_t(v.cursor));
    std::memmove(digits + cur + 1, digits + cur, (digitsLen - cur) * sizeof(wchar_t));
    digits[cur] = L'|';
    q.text(397, 124, 214, 26, 18, white, Align::Center, std::wstring_view(digits, digitsLen + 1));
    const auto len = strlen(format.alphabet);
    wchar_t pickChar = 0;
    std::wstring_view pick;
    if (v.pick < len) {
        pickChar = wchar_t(static_cast<unsigned char>(format.alphabet[v.pick]));
        pick = {&pickChar, 1};
    } else {
        pick = v.pick == len ? eraseLabel[l] : joinLabel[l];
    }
    q.text(397, 160, 214, 26, 16, gold, Align::Center, text_fmt::join(buf, L"<   ", pick, L"   >"));
    q.uiText(397, 227, 214, 19, 13, ice, Align::Center, editorKeys[l]);
    q.uiText(397, 249, 214, 19, 13, ice, Align::Center,
             text_fmt::join(buf, L"Enter  ", joinLabel[l]));
}
template <class Paint>
inline void joinScene(const View& v, Paint& q) {
    cardFrame(q, 384, 84, 240, 39, 151, 7, 154, 0xcaffffff, 0xd0ffffff);
    q.art(na::sideBar(0), 387, 87, 234, 30, {0, 0, 320, 30}, 2);
    q.art(na::Line, 397, 150, 214, 6, {0, 0, 512, 8}, 3);
    q.art(na::Pointer, 390, 159, 227, 28, {0, 0, 216, 32}, 3, 0x91ffffff);
    q.art(na::Glow, 393, 159, 224, 27, {0, 0, 352, 32}, 4,
          withAlpha(0xffffff, 0x98u + pulseWave(v.time, 1400) * 0x30u / 255u));
    button(q, v.lang, 0, 405, 194, 78);
    button(q, v.lang, 1, 519, 194, 68);
    q.art(na::Line, 397, 219, 214, 6, {0, 0, 512, 8}, 3);
    panel(v, q);
}
// Called after bindDevice(). Only full-screen pages suppress the original
// list and its separate Information pass. The editor keeps both.
template <class Draw>
inline void drawPage(void* manager, const View& v, Draw original, Skin* skin = nullptr,
                     bool* roomDrawn = nullptr) noexcept {
    if (roomDrawn) {
        *roomDrawn = false;
    }
    if (!manager) {
        return;
    }
    if (!page(v.phase) || v.lang != i18n::currentLang()) {
        return original(manager);
    }
    if (skin && roomPageActive(v.phase) && expui::detail::frame.dev) {
        try {
            const auto motion = sampleRoomMotion(manager, count(v.phase));
            i18n::ScopedSpriteState sprite(i18n::image, 2, 1);
            NativePaint q{*skin, 0x1d0, v.time, motion.alpha, motion.brightness};
            if (roomScene(v, q, &motion)) {
                if (roomDrawn) {
                    *roomDrawn = true;
                }
                return;
            }
        } catch (...) {
            i18n::report("Room skin unavailable");
        }
    }
    expui::skin::ListLayout layout(manager, true);
    original(manager);
    if (v.phase != Phase::JoinCodeInput || !expui::detail::frame.dev) {
        return;
    }
    try {
        i18n::ScopedSpriteState sprite(i18n::image, 2, 1);
        if (skin) {
            NativePaint q{*skin, panelLayer, v.time};
            joinScene(v, q);
        } else {
            Queue q{panelLayer};
            panel(v, q);
        }
    } catch (...) {
        i18n::report("Custom online panel unavailable");
    }
}
} // namespace custom_online::ui
