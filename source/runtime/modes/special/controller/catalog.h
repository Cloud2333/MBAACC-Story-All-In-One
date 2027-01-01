#pragma once
// Special Mode JSON catalog schemas, validators, and in-memory library definitions.
#include "../scenario/node.h"
#include "../../../core/stockpac.h"
#include "../../../i18n/overlay.h"
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace special::catalog {
using i18n::Json;
using i18n::require;

// --- Data Structures & Globals ---

struct Movie {
    std::string id, edition, path;
    Names titles;
    bool stock;
};

struct Track {
    std::string id, source, edition;
    Names titles;
    int slot;
    bool loop;
};

struct Album {
    std::string id;
    Names labels;
    std::vector<Track> tracks;
};

struct Art {
    std::string id, edition, category, source, mask;
    Names titles;
    uint64_t key;
};

template <class Item> struct Character {
    std::string key;
    int cid;
    Names names;
    std::vector<Item> items;
};

struct Edition {
    std::string mode;
    int story;
    Names labels;
    std::vector<Character<scenario::Node>> characters;
};

struct Library {
    std::vector<Movie> movies;
    std::vector<Edition> editions;
    std::vector<Art> endings;
    std::vector<Character<Art>> characters;
    std::vector<Album> albums;
};

inline Library library;
inline constexpr char winQuotesAction[] = "SPECIAL_WIN_QUOTES";
inline constexpr const char* artCategories[] = {"portrait",   "vs",     "win",    "cutin",
                                                "story_face", "ending", "special"};
inline std::wstring directory;

// --- Path & JSON Validation Helpers ---

inline std::wstring wide(std::string_view s) {
    require(s.find('\0') == s.npos, "Invalid Special text");
    auto w = mbaa::text::decode(s, 2048);
    require(!w.empty(), "Invalid Special UTF-8");
    return w;
}

inline std::string_view normalizeRelativeInto(std::string_view path, char (&buf)[MAX_PATH]) {
    if (path.empty() || path.size() >= MAX_PATH || path.find("..") != path.npos ||
        path.front() == '.' || path.find("//") != path.npos || path.find('\\') != path.npos) {
        return {};
    }
    return i18n::normalizeAsciiInto(path, buf);
}

inline std::string normalizeRelative(std::string_view path) {
    char buf[MAX_PATH];
    const auto view = normalizeRelativeInto(path, buf);
    return view.empty() ? std::string{} : std::string(view);
}

inline bool relative(std::string_view path) {
    char buf[MAX_PATH];
    return !normalizeRelativeInto(path, buf).empty();
}

inline bool releasePath(std::string_view path) {
    return relative(path) && path.substr(0, 7) == "common/";
}

inline unsigned pack(std::string_view source) noexcept {
    return source.size() > 13 && source.substr(0, 9) == "stock:000" && source[9] >= '1' &&
                   source[9] <= '9' && source.substr(10, 3) == ".p:"
               ? unsigned(source[9] - '0')
               : 0;
}

inline std::string canonicalValidSource(std::string_view source, bool music) {
    if (source.substr(0, 8) == "release:") {
        const auto path = source.substr(8);
        auto norm = normalizeRelative(path);
        if (norm.empty() || path.substr(0, 7) != "common/") {
            return {};
        }
        return "release:" + norm;
    }
    const auto id = pack(source);
    if (!(music ? id == 1 : id == 3 || id == 7)) {
        return {};
    }
    auto norm = normalizeRelative(source.substr(13));
    if (norm.empty()) {
        return {};
    }
    return std::string(source.substr(0, 13)) + norm;
}

inline int number(const Json& value, int low, int high) {
    require(value.is_number_integer() && value >= low && value <= high,
            "Special integer out of range");
    return value.get<int>();
}

inline std::string id(const Json& j, const char* field = "id") {
    auto s = j.at(field).get<std::string>();
    require(!s.empty() && s.size() <= 128 &&
                s.find_first_not_of(
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") ==
                    s.npos &&
                s.find("..") == s.npos,
            "Invalid Special ID");
    return s;
}

inline Names names(const Json& j, const char* field) {
    const auto& obj = j.at(field);
    Names n;
    for (size_t i = 0; i < n.size(); ++i) {
        n[i] = wide(obj.at(i18n::locales[i]).get_ref<const std::string&>());
    }
    return n;
}

inline const Json& array(const Json& doc, const char* key) {
    const auto& a = doc.at(key);
    require(a.is_array() && a.size() <= 32768, "Invalid Special array");
    return a;
}

inline void schema(const Json& j) {
    number(j.at("schema"), 1, 1);
}

inline Json parse(std::string_view bytes) {
    require(bytes.size() <= 16u * 1024 * 1024, "Special catalog too large");
    std::vector<std::set<std::string>> stack;
    auto j = Json::parse(bytes, [&](int depth, Json::parse_event_t event, Json& v) {
        require(depth <= 24, "Special catalog nesting");
        if (event == Json::parse_event_t::object_start) {
            stack.emplace_back();
        } else if (event == Json::parse_event_t::key) {
            require(!stack.empty() && stack.back().emplace(v.get_ref<const std::string&>()).second,
                    "Duplicate Special field");
        } else if (event == Json::parse_event_t::object_end) {
            require(!stack.empty(), "Malformed Special object");
            stack.pop_back();
        }
        return true;
    });
    schema(j);
    return j;
}

struct Unique {
    std::unordered_set<std::string> seen;

    std::string operator()(const Json& j, const char* field = "id") {
        auto s = id(j, field);
        require(seen.insert(s).second, "Duplicate Special ID");
        return s;
    }
};

// --- Catalog Parsers ---

inline std::vector<Movie> movies(const Json& doc) {
    schema(doc);
    const auto& list = array(doc, "movies");
    std::vector<Movie> result;
    result.reserve(list.size());
    Unique unique;
    for (const auto& j : list) {
        auto stock = j.at("stock_path").get<std::string>(),
             rel = j.at("rel_path").get<std::string>();
        require(stock.empty() != rel.empty() &&
                    (stock.empty() ? releasePath(rel)
                                   : relative(stock) && stock.compare(0, 6, "Movie/") == 0),
                "Invalid OP paths");
        const bool isStock = !stock.empty();
        result.push_back({unique(j), id(j, "edition"), std::move(isStock ? stock : rel),
                          names(j, "titles"), isStock});
    }
    return result;
}

inline std::vector<Album> music(const Json& doc) {
    schema(doc);
    const auto& editionList = array(doc, "editions");
    std::vector<Album> result;
    result.reserve(editionList.size() + 1);
    result.push_back(
        {"all", {L"すべて", L"All", L"全部", L"전체", L"Все", L"Tout", L"Todo"}, {}});
    Unique editions;
    std::unordered_set<std::string> sources;
    for (const auto& j : editionList) {
        const auto& trackList = array(j, "tracks");
        Album album{editions(j), names(j, "labels"), {}};
        require(album.id != "all", "Reserved album ID");
        album.tracks.reserve(trackList.size());
        Unique unique;
        for (const auto& t : trackList) {
            Track tr{unique(t),          t.at("source").get<std::string>(), album.id,
                     names(t, "titles"), number(t.at("bgm_id"), -1, 255),   t.value("loop", true)};
            auto key = canonicalValidSource(tr.source, true);
            require(!key.empty(), "Invalid BGM path");
            require(key.size() >= 4 && key.substr(key.size() - 4) == ".ogg", "BGM must be OGG");
            if (sources.insert(std::move(key)).second) {
                result.front().tracks.push_back(tr);
            }
            album.tracks.push_back(std::move(tr));
        }
        result.push_back(std::move(album));
    }
    return result;
}

inline void gallery(const Json& doc, Library& lib) {
    schema(doc);
    std::unordered_map<std::string, uint64_t> keys;
    const auto items = [&](const Json& list, bool art) {
        std::vector<Art> result;
        result.reserve(list.size());
        Unique unique;
        for (const auto& j : list) {
            Art a{unique(j),
                  id(j, "edition"),
                  art ? id(j, "category") : "ending",
                  j.at("source").get<std::string>(),
                  j.value("mask_source", ""),
                  names(j, "titles"),
                  0};
            require(i18n::known(artCategories, a.category), "Invalid Special artwork");
            auto key = canonicalValidSource(a.source, false);
            require(!key.empty(), "Invalid Special artwork");
            if (!a.mask.empty()) {
                auto maskKey = canonicalValidSource(a.mask, false);
                require(!maskKey.empty(), "Invalid Special artwork");
                key.reserve(key.size() + 1 + maskKey.size());
                key += '|';
                key += maskKey;
            } else {
                key += '|';
            }
            a.key = keys.emplace(std::move(key), uint64_t(keys.size()) + 1).first->second;
            result.push_back(std::move(a));
        }
        return result;
    };
    lib.endings = items(array(doc, "ending_cgs"), false);
    const auto& charList = array(doc, "characters");
    lib.characters.reserve(charList.size());
    Unique unique;
    for (const auto& j : charList) {
        lib.characters.push_back({unique(j, "key"), number(j.at("cid"), 0, 255), names(j, "names"),
                                  items(array(j, "items"), true)});
    }
}

inline scenario::Node scene(const Json& j, const Json* binding, int cid, Unique& unique) {
    scenario::Node node;
    node.id = unique(j);
    node.script = j.at("script").get<std::string>();
    require(scenario::leaf(node.script), "Unsafe native script leaf");
    node.labels = names(j, "labels");
    node.ordinal = number(j.at("stage_num"), 0, 255);
    node.opponent = number(j.at("opponent_cid"), -1, 99);
    const auto kind = id(j, "kind");
    require(kind == "start" || kind == "ending" || kind == "battle", "Invalid script kind");
    const auto get = [&](const char* k) -> const Json* {
        const auto jit = j.find(k);
        if (binding) {
            if (const auto bit = binding->find(k); bit != binding->end()) {
                require(jit == j.end() || *jit == *bit, "Conflicting scenario bindings");
                return &(*bit);
            }
        }
        return jit != j.end() ? &(*jit) : nullptr;
    };
    node.phase = kind == "start"                 ? 255
                 : kind == "ending"              ? 1
                 : node.script == "p_arc09a.txt" ? 10
                                                 : 0;
    const auto* phase = get("phase");
    const auto* host = get("host");
    if (phase) {
        node.phase = number(*phase, 0, 255);
    } else if (host) {
        if (*host == "world") {
            node.phase = 0;
        } else if (*host == "screen9" && !node.phase) {
            node.phase = 10;
        }
    }
    node.actor = cid;
    if (auto v = get("actor")) {
        node.actor = number(*v, 0, 99);
    }
    require(node.actor == cid &&
                (node.phase == 0 || node.phase == 1 || node.phase == 10 || node.phase == 255),
            "Invalid scenario actor or phase");
    node.world = node.phase == 0;
    if (host) {
        require(*host == (node.world ? "world" : "screen9"), "Mismatched scenario host");
    }
    if (auto v = get("route"); v && !v->is_null()) {
        require(v->is_array() && v->size() == 6, "Invalid scenario route width");
        auto& route = node.route.emplace();
        for (size_t k = 0; k < 6; ++k) {
            route[k] = number(v->at(k), -1, 65535);
        }
        require(scenario::valid(route, node.opponent), "Invalid scenario route");
    }
    require(!node.world || (node.ordinal > 0 && node.opponent >= 0), "Missing encounter");
    return node;
}

inline std::vector<Edition> scenarios(const Json& doc, const Json* bindings = nullptr) {
    schema(doc);
    const Json* byScript = nullptr;
    if (bindings) {
        schema(*bindings);
        byScript = &bindings->at("by_script");
        require(byScript->is_object(), "Malformed scenario bindings");
    }
    Unique unique;
    std::unordered_set<std::string> scripts;
    const auto& editionList = array(doc, "editions");
    std::vector<Edition> result;
    result.reserve(editionList.size());
    static constexpr const char* modes[] = {"base", "mbac", "react", "boss_rush"};
    for (const auto& j : editionList) {
        const auto& charList = array(j, "characters");
        Edition e{unique(j, "mode"), number(j.at("story_edition"), 0, 3), names(j, "labels"), {}};
        require(e.mode == modes[e.story], "Invalid scenario edition");
        e.characters.reserve(charList.size());
        Unique character;
        for (const auto& c : charList) {
            const auto& sceneList = array(c, "scenes");
            Character<scenario::Node> ch{
                character(c, "key"), number(c.at("cid"), 0, 99), names(c, "names"), {}};
            ch.items.reserve(sceneList.size());
            Unique ids;
            for (const auto& s : sceneList) {
                const auto key = e.mode + "/" + s.at("script").get_ref<const std::string&>();
                require(scripts.insert(key).second, "Duplicate scenario leaf");
                const Json* entry = nullptr;
                if (byScript) {
                    if (const auto it = byScript->find(key); it != byScript->end()) {
                        entry = &(*it);
                    }
                }
                require(!entry || entry->is_object(), "Invalid scenario binding");
                ch.items.push_back(scene(s, entry, ch.cid, ids));
            }
            e.characters.push_back(std::move(ch));
        }
        result.push_back(std::move(e));
    }
    return result;
}
} // namespace special::catalog
