#pragma once
// The 32-bit client's preloaded steam_api.dll only. No Steam SDK headers or import library.
// Each method uses Valve's flat __cdecl adapter. It performs the x86 __thiscall and
// converts CSteamID's hidden result pointer to a normal uint64_t return in EDX:EAX.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace netplay::steam {
static_assert(sizeof(void*) == 4, "Steam ABI for the x86 MBAA build only");
using Id = uint64_t;
using Call = uint64_t;
constexpr uint32_t kAppId = 411370;
constexpr int kPrivate = 0, kFriendsOnly = 1;
constexpr int kUnreliableNoDelay = 1, kReliable = 2;

// === Callback & Session Wire Layouts ===

#pragma pack(push, 8)
struct LobbyCreated {
    int result;
    uint32_t pad;
    Id lobby;
};
struct LobbyEnter {
    Id lobby;
    uint32_t permissions;
    uint8_t locked, pad[3];
    uint32_t response, tail;
};
struct LobbyDataUpdate {
    Id lobby, member;
    uint8_t success, pad[7];
};
struct JoinRequested {
    Id lobby, inviter;
};
struct SessionRequest {
    Id peer;
};
struct SessionState {
    uint8_t active, connecting, error, relay;
    int queuedBytes, queuedPackets;
    uint32_t ip;
    uint16_t port;
};
#pragma pack(pop)
#pragma pack(push, 1)
struct SessionFailed {
    Id peer;
    uint8_t error;
};
#pragma pack(pop)

// Steamworks 1.34 (matching redistributable). CSteamID has byte alignment,
// so the three int fields give this Win32 callback 4-byte alignment, not 8.
#pragma pack(push, 4)
struct AvatarImageLoaded {
    Id member;
    int image, width, height;
};
#pragma pack(pop)
constexpr int kAvatarImageLoaded = 334;
static_assert(sizeof(AvatarImageLoaded) == 20 && alignof(AvatarImageLoaded) == 4 &&
              offsetof(AvatarImageLoaded, member) == 0 && offsetof(AvatarImageLoaded, image) == 8 &&
              offsetof(AvatarImageLoaded, width) == 12 &&
              offsetof(AvatarImageLoaded, height) == 16);

constexpr int kLobbyCreated = 513, kLobbyEnter = 504, kLobbyDataUpdate = 505;
constexpr int kJoinRequested = 333, kSessionRequest = 1202, kSessionFailed = 1203;
static_assert(sizeof(LobbyCreated) == 16 && offsetof(LobbyCreated, lobby) == 8);
static_assert(sizeof(LobbyEnter) == 24 && offsetof(LobbyEnter, response) == 16);
static_assert(sizeof(LobbyDataUpdate) == 24 && offsetof(LobbyDataUpdate, success) == 16);
static_assert(sizeof(JoinRequested) == 16 && offsetof(JoinRequested, lobby) == 0 &&
              offsetof(JoinRequested, inviter) == 8);
static_assert(sizeof(SessionRequest) == 8 && sizeof(SessionFailed) == 9);
static_assert(sizeof(SessionState) == 20 && offsetof(SessionState, port) == 16);

// No virtual destructor slot. Steam owns the registration bit at +4 and reads the ID at +8.
#pragma pack(push, 4)
struct CallbackBase {
    // MBAA x86 slot 0 pops 16 bytes, slot 1 pops 4. Distinct names keep MSVC
    // from reordering these as overloads of a single Run() member.
    virtual void __thiscall result(void*, bool, Call) = 0;
    virtual void __thiscall run(void*) = 0;
    virtual int __thiscall size() = 0;
    uint8_t flags = 0, padding[3]{};
    int id = 0;

protected:
    ~CallbackBase() = default;
};
#pragma pack(pop)
static_assert(sizeof(CallbackBase) == 12);

// === Pinned Steamworks Flat-Export Tables ===

// For the PE verifier the last two numeric columns below are IAT RVA and export RVA.
// RunCallbacks is evidence only. The game owns the callback pump.
#define MCN_STEAM_CLIENTS(X)                                                                       \
    X(Matchmaking, "SteamMatchMaking009", 0x16B434, 0x7630)                                        \
    X(Networking, "SteamNetworking005", 0x16B43C, 0x7670)                                          \
    X(Friends, "SteamFriends015", 0x16B450, 0x75F0)                                                \
    X(User, "SteamUser018", 0x16B458, 0x76C0)                                                      \
    X(Utils, "SteamUtils007", 0x16B464, 0x76E0)
#define MCN_STEAM_CALLBACKS(X)                                                                     \
    X(RegisterCallback, 0x16B45C, 0x70D0, CallbackBase*, int)                                      \
    X(UnregisterCallback, 0x16B454, 0x7440, CallbackBase*)                                         \
    X(RegisterCallResult, 0x16B430, 0x70B0, CallbackBase*, Call)                                   \
    X(UnregisterCallResult, 0x16B44C, 0x7420, CallbackBase*, Call)
constexpr uint32_t kPumpIat = 0x16B46C, kPumpExport = 0x7260;

// Interface, method, zero-based vtable slot, flat export RVA, result, arguments.
// The named adapters are DLL exports. MBAA imports the five accessors above.
#define MCN_STEAM_METHODS(X)                                                                       \
    X(Matchmaking, CreateLobby, 13, 0x2A70, Call, void*, int, int)                                 \
    X(Matchmaking, JoinLobby, 14, 0x3070, Call, void*, Id)                                         \
    X(Matchmaking, LeaveLobby, 15, 0x2400, void, void*, Id)                                        \
    X(Matchmaking, InviteUserToLobby, 16, 0x26A0, bool, void*, Id, Id)                             \
    X(Matchmaking, GetNumLobbyMembers, 17, 0x2480, int, void*, Id)                                 \
    X(Matchmaking, GetLobbyMemberByIndex, 18, 0x2B90, Id, void*, Id, int)                          \
    X(Matchmaking, GetLobbyData, 19, 0x2B20, const char*, void*, Id, const char*)                  \
    X(Matchmaking, SetLobbyData, 20, 0x2C80, bool, void*, Id, const char*, const char*)            \
    X(Matchmaking, GetLobbyMemberData, 24, 0x2BC0, const char*, void*, Id, Id, const char*)        \
    X(Matchmaking, SetLobbyMemberData, 25, 0x2CC0, void, void*, Id, const char*, const char*)      \
    X(Matchmaking, RequestLobbyData, 28, 0x2C30, bool, void*, Id)                                  \
    X(Matchmaking, SetLobbyJoinable, 34, 0x39D0, bool, void*, Id, bool)                            \
    X(Matchmaking, GetLobbyOwner, 35, 0x2BE0, Id, void*, Id)                                       \
    X(Networking, SendP2PPacket, 0, 0x21E0, bool, void*, Id, const void*, uint32_t, int, int)      \
    X(Networking, IsP2PPacketAvailable, 1, 0x3DB0, bool, void*, uint32_t*, int)                    \
    X(Networking, ReadP2PPacket, 2, 0x3B70, bool, void*, void*, uint32_t, uint32_t*, Id*, int)     \
    X(Networking, AcceptP2PSessionWithUser, 3, 0x2350, bool, void*, Id)                            \
    X(Networking, CloseP2PSessionWithUser, 4, 0x2F90, bool, void*, Id)                             \
    X(Networking, CloseP2PChannelWithUser, 5, 0x3570, bool, void*, Id, int)                        \
    X(Networking, GetP2PSessionState, 6, 0x3550, bool, void*, Id, SessionState*)                   \
    X(Friends, GetPersonaName, 0, 0x2AC0, const char*, void*)                                      \
    X(Friends, GetFriendPersonaName, 7, 0x1800, const char*, void*, Id)                            \
    X(Friends, ActivateGameOverlayInviteDialog, 33, 0x18B0, void, void*, Id)                       \
    X(User, BLoggedOn, 1, 0x3F80, bool, void*)                                                     \
    X(User, GetSteamID, 2, 0x4010, Id, void*)                                                      \
    X(Utils, GetAppID, 9, 0x4150, uint32_t, void*)

// Optional for headless transports. Always checked against the pinned RVAs
// on a real client. No avatar handles or image bytes go on either channel.
// SteamNetworking005 slot 7, pinned flat export in the shipping client.
#define MCN_STEAM_RELAY(X) X(Networking, AllowP2PPacketRelay, 7, 0x2DA0, bool, void*, bool)
#define MCN_STEAM_AVATARS(X)                                                                       \
    X(Friends, GetSmallFriendAvatar, 34, 0x23C0, int, void*, Id)                                   \
    X(Friends, GetMediumFriendAvatar, 35, 0x1D30, int, void*, Id)                                  \
    X(Utils, GetImageSize, 5, 0x3570, bool, void*, int, uint32_t*, uint32_t*)                      \
    X(Utils, GetImageRGBA, 6, 0x3550, bool, void*, int, uint8_t*, int)

// === Runtime Steamworks API Binding ===

struct Api {
#define MCN_DECLARE_CLIENT(name, version, iat, rva) void* name = nullptr;
    MCN_STEAM_CLIENTS(MCN_DECLARE_CLIENT)
#undef MCN_DECLARE_CLIENT
#define MCN_DECLARE_CB(name, iat, rva, ...) void(__cdecl * name)(__VA_ARGS__) = nullptr;
    MCN_STEAM_CALLBACKS(MCN_DECLARE_CB)
#undef MCN_DECLARE_CB
#define MCN_DECLARE_METHOD(iface, name, slot, rva, type, ...)                                      \
    type(__cdecl* name)(__VA_ARGS__) = nullptr;
    MCN_STEAM_METHODS(MCN_DECLARE_METHOD)
    MCN_STEAM_RELAY(MCN_DECLARE_METHOD)
    MCN_STEAM_AVATARS(MCN_DECLARE_METHOD)
#undef MCN_DECLARE_METHOD

    bool hasAvatars() const noexcept {
        return Friends && Utils && RegisterCallback && UnregisterCallback && GetSmallFriendAvatar &&
               GetMediumFriendAvatar && GetImageSize && GetImageRGBA;
    }
    bool complete() const noexcept {
#define MCN_CHECK_CLIENT(name, version, iat, rva)                                                  \
    if (!name)                                                                                     \
        return false;
        MCN_STEAM_CLIENTS(MCN_CHECK_CLIENT)
#undef MCN_CHECK_CLIENT
#define MCN_CHECK_CB(name, ...)                                                                    \
    if (!name)                                                                                     \
        return false;
        MCN_STEAM_CALLBACKS(MCN_CHECK_CB)
#undef MCN_CHECK_CB
#define MCN_CHECK_METHOD(iface, name, ...)                                                         \
    if (!name)                                                                                     \
        return false;
        MCN_STEAM_METHODS(MCN_CHECK_METHOD)
#undef MCN_CHECK_METHOD
        return true;
    }
    bool ready() const noexcept {
        return complete() && GetAppID(Utils) == kAppId && BLoggedOn(User) && GetSteamID(User);
    }

    // Resolve against this exact export layout. No executable writes, cached
    // absolute addresses, load attempts or extra initialization of Steam.
    static bool bindLoaded(Api& out) noexcept {
        out = {};
        HMODULE module = GetModuleHandleW(L"steam_api.dll");
        if (!module) {
            return false;
        }
        Api tmp{};
#define MCN_BIND_CLIENT(name, version, iat, rva)                                                   \
    {                                                                                              \
        void*(__cdecl * accessor)() = nullptr;                                                     \
        if (!resolve(module, "Steam" #name, rva, accessor) || !(tmp.name = accessor()))            \
            return false;                                                                          \
    }
        MCN_STEAM_CLIENTS(MCN_BIND_CLIENT)
#undef MCN_BIND_CLIENT
#define MCN_BIND_CB(name, iat, rva, ...)                                                           \
    if (!resolve(module, "SteamAPI_" #name, rva, tmp.name))                                        \
        return false;
        MCN_STEAM_CALLBACKS(MCN_BIND_CB)
#undef MCN_BIND_CB
#define MCN_BIND_METHOD(iface, name, slot, rva, ...)                                               \
    if (!resolve(module, "SteamAPI_ISteam" #iface "_" #name, rva, tmp.name))                       \
        return false;
        MCN_STEAM_METHODS(MCN_BIND_METHOD)
        MCN_STEAM_RELAY(MCN_BIND_METHOD)
        MCN_STEAM_AVATARS(MCN_BIND_METHOD)
#undef MCN_BIND_METHOD
        if (!tmp.ready()) {
            return false;
        }
        out = tmp;
        return true;
    }

private:
    template <typename T>
    static bool resolve(HMODULE module, const char* name, uint32_t rva, T& fn) noexcept {
        const FARPROC addr = GetProcAddress(module, name);
        if (!addr ||
            reinterpret_cast<uintptr_t>(addr) != reinterpret_cast<uintptr_t>(module) + rva) {
            return false;
        }
        static_assert(sizeof(fn) == sizeof(addr));
        std::memcpy(&fn, &addr, sizeof(fn));
        return true;
    }
};
#undef MCN_STEAM_RELAY
#undef MCN_STEAM_AVATARS
#undef MCN_STEAM_METHODS
#undef MCN_STEAM_CALLBACKS
#undef MCN_STEAM_CLIENTS
} // namespace netplay::steam
