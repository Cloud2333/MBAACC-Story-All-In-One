#pragma once
// Classifies Steam join-requested callbacks and +connect_lobby startup args as MCN1 vs stock.
#include "steam_transport.h"

namespace netplay {
// The game owns the callback pump. Notification handlers only copy borrowed
// data. All API calls, listener changes and forwarding happen on the next tick.
class InviteRouter final : private steam::CallbackBase {
public:
    struct Request {
        steam::JoinRequested data{};
        void* callback{}; // null for the native +connect_lobby path
    };

private:
    enum class Phase { Empty, New, Binding, Waiting, Custom };
    Phase phase_{};
    Request request_{};
    steam::Api api_{};
    uint64_t deadline_{};
    bool registered_{}, answered_{};

    void __thiscall result(void*, bool, steam::Call) override {
    }
    int __thiscall size() override {
        return sizeof(steam::LobbyDataUpdate);
    }
    void __thiscall run(void* payload) override {
        if (!payload || phase_ != Phase::Waiting) {
            return;
        }
        steam::LobbyDataUpdate update{};
        std::memcpy(&update, payload, sizeof(update));
        if (update.lobby == request_.data.lobby &&
            (update.member == update.lobby || (!update.success && !update.member))) {
            answered_ = true;
        }
    }
    void unsubscribe() noexcept {
        if (registered_ && api_.UnregisterCallback) {
            api_.UnregisterCallback(this);
        }
        registered_ = false;
    }
    bool custom() const noexcept {
        const auto lobby = request_.data.lobby;
        const char* mode = api_.GetLobbyData(api_.Matchmaking, lobby, transport::kModeKey);
        if (mode && !std::strcmp(mode, transport::kMode)) {
            return true;
        }
        // Existing MCN1 hosts (including f478db13) only publish the owner.epoch.
        steam::Id owner{}, epoch{};
        return transport::readMarker(api_, lobby, owner, epoch);
    }

public:
    InviteRouter() noexcept {
        id = steam::kLobbyDataUpdate;
    }
    explicit InviteRouter(const steam::Api& api) noexcept : InviteRouter() {
        api_ = api;
    }
    InviteRouter(const InviteRouter&) = delete;
    InviteRouter& operator=(const InviteRouter&) = delete;
    ~InviteRouter() {
        unsubscribe();
    }

    void receive(const steam::JoinRequested& data, void* callback) noexcept {
        if (!transport::lobbyId(data.lobby)) {
            return;
        }
        if (data.lobby != request_.data.lobby) {
            phase_ = Phase::New;
        }
        request_ = {data, callback};
    }
    steam::Id target() const noexcept {
        return phase_ == Phase::Custom ? request_.data.lobby : 0;
    }
    void clear() noexcept {
        unsubscribe();
        phase_ = Phase::Empty;
        request_ = {};
    }
    // true returns the exact pending request to stock once. A positive tag
    // always wins over an expired or failed metadata request.
    bool poll(uint64_t now, Request& stock) noexcept {
        if (phase_ == Phase::Empty || phase_ == Phase::Custom) {
            return false;
        }
        if (phase_ == Phase::Waiting && !answered_ && now < deadline_) {
            return false;
        }
        unsubscribe();
        if (phase_ == Phase::New) {
            phase_ = Phase::Binding;
            deadline_ = now + 3000;
        }
        // Cold launch can reach the first frame before the Steam user is
        // online. Include that wait in the same bounded classification.
        if (!api_.complete()) {
            steam::Api::bindLoaded(api_);
        }
        if (!api_.ready()) {
            if (now < deadline_) {
                return false;
            }
        } else {
            if (custom()) {
                phase_ = Phase::Custom;
                return false;
            }
            if (phase_ == Phase::Binding && now < deadline_) {
                phase_ = Phase::Waiting;
                answered_ = false;
                api_.RegisterCallback(this, id);
                registered_ = true;
                if (api_.RequestLobbyData(api_.Matchmaking, request_.data.lobby)) {
                    return false;
                }
            }
        }
        stock = request_;
        clear();
        return true;
    }
};
} // namespace netplay
