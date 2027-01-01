#pragma once
// Steam lobby invite interception, startup argv routing, and Coordinator singleton accessor.
#include "../modes/session.h"
#include "../modes/team/names.h"
#include "../modes/netplay/coordinator.h"
#include "../modes/netplay/steam_invites.h"

inline namespace mbaacc {
// Constructed by the DirectInput startup path, never by DllMain. Only the
// Coordinator's published lease and CSS bit are read by the asset workers.
netplay::Coordinator& online() {
    static netplay::Coordinator instance;
    return instance;
}

// One stock 333 listener. Intercept only its notification slot, retaining
// the original callback object and both IDs for exact asynchronous replay.
netplay::InviteRouter lobbyInvites;
bool passedInviteStartup{};

void __fastcall lobbyJoinRequested(void* callback, void*, const void* payload) noexcept {
    if (!payload) {
        return;
    }
    netplay::steam::JoinRequested request{};
    std::memcpy(&request, payload, sizeof(request));
    if (!netplay::transport::lobbyId(request.lobby)) {
        return;
    }
    if (!online().initialized()) {
        return i18n::host<void(__thiscall*)(void*, const void*)>(0x017DE0)(callback, payload);
    }
    lobbyInvites.receive(request, callback);
}

// 01E683 reads the parsed argv pair into EDX (low), EAX (high). Returning
// zero skips 01E6A5 without touching the command line or the stock service.
uint64_t __cdecl startupLobby() noexcept {
    const auto id = i18n::readUnaligned<uint64_t>(gameImage + 0x3D5D18);
    if (!online().initialized()) {
        return (id << 32) | (id >> 32);
    }
    lobbyInvites.receive({id, 0}, nullptr);
    return 0;
}

void tickLobbyInvites(uint64_t now) noexcept {
    netplay::InviteRouter::Request stock{};
    if (lobbyInvites.poll(now, stock)) {
        if (stock.callback) {
            // The service can unregister and destroy its callback on exit.
            if (i18n::global<void*>(0xF1EAA8) == stock.callback) {
                i18n::host<void(__thiscall*)(void*, const void*)>(0x017DE0)(stock.callback,
                                                                            &stock.data);
            }
        } else {
            // Replay 01E6A5..01E6BE with its native setter. If screen 3 has
            // already initialized, replay its one-shot 1 -> 2 promotion too.
            std::memcpy(gameImage + 0xF1EAAC, &stock.data.lobby, sizeof(stock.data.lobby));
            const auto set = i18n::host<void(__thiscall*)(void*, int, int)>(0x01FCC0);
            set(gameImage + 0xF1DF30, 0, 1);
            if (passedInviteStartup) {
                set(gameImage + 0xF1DF30, 0, 2);
            }
        }
    }
    if (!passedInviteStartup && i18n::global<DWORD>(kVnCurrentScreen) == 3) {
        passedInviteStartup = true;
    }
    if (const auto target = lobbyInvites.target(); target && online().joiningOrIn(target)) {
        lobbyInvites.clear();
    }
}

} // namespace mbaacc
