#pragma once
// Scenario Play node model, script/route validation, and playback phase state machine.
#include "../../../contracts/locale.h"
#include <array>
#include <string>
#include <optional>
#include <string_view>
#include <charconv>

namespace special {
using Names = std::array<std::wstring, std::size(i18n::locales)>;

namespace scenario {
using Route = std::array<int, 6>;

struct Node {
    std::string id, script;
    Names labels;
    int actor{}, opponent{}, ordinal{}, phase{};
    bool world{};
    std::optional<Route> route;
};

inline bool leaf(std::string_view s) noexcept {
    // Both native path builders use a 64-byte stack buffer.
    constexpr size_t prefix = sizeof(".\\story\\battle\\jpn\\");
    return s.size() > 4 && s.size() + prefix <= 64 && s.substr(s.size() - 4) == ".txt" &&
           s.substr(0, s.size() - 4)
                   .find_first_not_of(
                       "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
               s.npos;
}

inline std::string_view trim(std::string_view line) noexcept {
    line = line.substr(0, line.find("//"));
    const auto first = line.find_first_not_of(" \t\r\n");
    return first == line.npos ? std::string_view{}
                              : line.substr(first, line.find_last_not_of(" \t\r\n") - first + 1);
}

inline std::string_view next(std::string_view& script) noexcept {
    while (!script.empty()) {
        auto end = script.find('\n');
        auto line = trim(script.substr(0, end));
        script.remove_prefix(end == script.npos ? script.size() : end + 1);
        if (!line.empty()) {
            return line;
        }
    }
    return {};
}

inline bool complete(std::string_view script) noexcept {
    if (script.empty() || script.size() > 2u * 1024 * 1024 || script.find('\0') != script.npos) {
        return false;
    }
    while (!script.empty()) {
        if (next(script) == "ED") {
            return true;
        }
    }
    return false;
}

inline bool valid(const Route& r, int opponent) noexcept {
    return r[0] == opponent && opponent >= 0 && opponent < 100 && r[1] > 0 && r[1] < 100 &&
           r[4] >= 0 && r[4] < 100;
}

// Compatibility for schema 1 without bindings. Match the encounter and the
// variant in the actual table. An ordinal is never a stage ID.
inline std::optional<Route> fallback(const Node& node, std::string_view table) noexcept {
    auto integer = [](std::string_view s, int& out) {
        if (s.empty()) {
            return false;
        }
        auto r = std::from_chars(s.data(), s.data() + s.size(), out);
        return r.ec == std::errc{} && r.ptr == s.data() + s.size();
    };
    int variant = 0, count = 0;
    std::string_view stem(node.script);
    if (!leaf(stem)) {
        return {};
    }
    stem.remove_suffix(4);
    auto split = stem.rfind('_');
    if (split != stem.npos && split + 1 < stem.size() && stem[split + 1] >= '0' &&
        stem[split + 1] <= '9' && !integer(stem.substr(split + 1), variant)) {
        return {};
    }
    if (!integer(next(table), count) || count < 1 || count > 256) {
        return {};
    }
    for (int t = 0; t < count; ++t) {
        int n{};
        if (!integer(next(table), n) || n < 1 || n > 256) {
            return {};
        }
        for (int j = 1; j <= n; ++j) {
            auto row = next(table);
            Route r{};
            for (size_t k = 0; k < r.size(); ++k) {
                const auto comma = row.find(',');
                if ((comma == row.npos) != (k + 1 == r.size()) ||
                    !integer(trim(row.substr(0, comma)), r[k])) {
                    return {};
                }
                if (comma != row.npos) {
                    row.remove_prefix(comma + 1);
                }
            }
            if (j == node.ordinal && r[4] == variant && valid(r, node.opponent)) {
                return r;
            }
        }
    }
    return {};
}

enum class Phase { Idle, Queued, Screen9, LoadingWorld, Fighting, Returning };

struct State {
    Phase phase{};
    bool world{};
    unsigned previous{};

    bool queue(bool hosted) noexcept {
        if (phase != Phase::Idle) {
            return false;
        }
        world = hosted;
        previous = 0;
        phase = Phase::Queued;
        return true;
    }

    void start() noexcept {
        if (phase == Phase::Queued) {
            phase = world ? Phase::LoadingWorld : Phase::Screen9;
        }
    }

    bool tick(unsigned state) noexcept {
        if (phase == Phase::LoadingWorld) {
            phase = Phase::Fighting;
        }
        if (phase != Phase::Fighting || !world) {
            return false;
        }
        if (state != 0 && state != 0xfa && state != 0xfb) {
            return false;
        }
        if (state < previous) {
            return false;
        }
        previous = state;
        return true;
    }

    bool leave() noexcept {
        if (phase == Phase::Idle || phase == Phase::Returning) {
            return false;
        }
        phase = Phase::Returning;
        return true;
    }

    static bool stop(int code, bool cancel) noexcept {
        return cancel || code == 0xfe || code == 0xff || code == 0x100;
    }
};
} // namespace scenario
} // namespace special
