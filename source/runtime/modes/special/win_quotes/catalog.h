#pragma once
// Value-only victory quote catalog: schema parsing, native script extraction, and roster dedup.
#include "../controller/catalog.h"
#include <algorithm>
#include <unordered_map>

// Value-only catalog. No file access, render state, decoder or game globals.
namespace special::win_quotes {

// --- Domain Types ---

enum class Category { Generic, Opponent, Story, Special, Boss, Rare };
enum class Filter { All, Arcade, Opponent, Generic, Count };

inline constexpr bool arcade(Category category) noexcept {
    return category == Category::Story || category == Category::Special ||
           category == Category::Boss;
}

struct Quote {
    std::string id, portrait, voice;
    int line{}, opponent{}, flag{}, portraitIndex{};
    Category category{};
    Names opponents, texts;
};

struct Character {
    int cid{};
    std::string key, script;
    Names names;
    std::vector<Quote> quotes;
};

struct Edition {
    std::string id, mode;
    Names labels;
    std::vector<Character> characters;
};

using Editions = std::vector<Edition>;

namespace data {
using catalog::Json;
using catalog::require;

// --- Catalog JSON Parser ---

inline Category category(const Json& row) {
    constexpr const char* keys[] = {"generic",        "vs_opponent", "arcade_story",
                                    "arcade_special", "boss_rush",   "rare"};
    const int index = i18n::indexOf(keys, catalog::id(row, "category"));
    require(index >= 0, "Unknown victory quote category");
    return Category(index);
}

// Validate the media family separately from the checked manifest lookup.
inline bool source(std::string_view value, bool audio) {
    if (value.empty()) {
        return true; // unvoiced lines / unavailable artwork
    }
    const bool release = value.substr(0, 8) == "release:";
    if (!release && catalog::pack(value) != (audio ? 5u : 3u)) {
        return false;
    }
    const auto path = value.substr(release ? 8 : 13);
    const auto canonical = catalog::normalizeRelative(path);
    if (canonical.empty()) {
        return false;
    }
    std::string_view p = canonical;
    if (release) {
        if (p.substr(0, 7) != "common/") {
            return false;
        }
        p.remove_prefix(7);
        const auto slash = p.find('/');
        if (slash == p.npos) {
            return false;
        }
        p.remove_prefix(slash + 1);
    }
    const std::string_view dir = audio ? "se/windemo_se/" : "grp/win_aa/win_chara/";
    if (p.substr(0, dir.size()) != dir) {
        return false;
    }
    p.remove_prefix(dir.size());
    return p.size() > 4 && p.find('/') == p.npos &&
           p.substr(p.size() - 4) == (audio ? ".ogg" : ".png");
}

inline Names localized(const Json& j, const char* field, bool optional) {
    const auto& obj = j.at(field);
    Names result;
    for (size_t l = 0; l < result.size(); ++l) {
        const auto& raw = obj.at(i18n::locales[l]).get_ref<const std::string&>();
        if (raw.empty() && optional) {
            continue;
        }
        auto& text = result[l];
        text = catalog::wide(raw);
        std::replace(text.begin(), text.end(), L'■', L'\n');
    }
    return result;
}

inline Editions parse(const Json& doc) {
    catalog::schema(doc);
    const auto& editionList = catalog::array(doc, "editions");
    Editions result;
    result.reserve(editionList.size());
    catalog::Unique editions;
    for (const auto& e : editionList) {
        const auto& charList = catalog::array(e, "characters");
        Edition edition{editions(e), catalog::id(e, "mode"), catalog::names(e, "labels"), {}};
        edition.characters.reserve(charList.size());
        catalog::Unique characters;
        for (const auto& c : charList) {
            const auto& quoteList = catalog::array(c, "quotes");
            Character actor{catalog::number(c.at("cid"), 0, 255),
                            characters(c, "key"),
                            catalog::id(c, "script"),
                            catalog::names(c, "names"),
                            {}};
            require(scenario::leaf(actor.script), "Invalid victory script");
            actor.quotes.reserve(quoteList.size());
            catalog::Unique quotes;
            for (const auto& q : quoteList) {
                Quote line{quotes(q),
                           q.at("portrait_source").get<std::string>(),
                           q.at("voice_source").get<std::string>(),
                           catalog::number(q.at("line_index"), 0, 65535),
                           catalog::number(q.at("opponent_cid"), -1, 255),
                           catalog::number(q.at("flag"), -1, 65535),
                           catalog::number(q.at("portrait_index"), -1, 65535),
                           category(q),
                           localized(q, "opponent_names", true),
                           localized(q, "texts", false)};
                if (const auto it = q.find("condition_labels"); it != q.end()) {
                    for (const char* loc : i18n::locales) {
                        catalog::wide(it->at(loc).get_ref<const std::string&>());
                    }
                }
                require(source(line.portrait, false) && source(line.voice, true),
                        "Invalid victory media source");
                actor.quotes.push_back(std::move(line));
            }
            edition.characters.push_back(std::move(actor));
        }
        result.push_back(std::move(edition));
    }
    return result;
}

// --- Native Script Record Extraction ---

// 0DD2FA..0DD389. Preserve the game's own encoded glyph bytes, controls
// and delimiters. The localized catalog strings are only used for browsing.
struct Record {
    BYTE opponent{}, reserved{};
    WORD flag{}, pose{};
    char cue[32]{}, text[512]{};
};

static_assert(sizeof(Record) == 0x226 && offsetof(Record, text) == 0x26);

inline bool record(std::string_view script, const Quote& q, Record& out) noexcept {
    if (q.line < 0 || q.line >= 100 || q.opponent < 0 || q.opponent > 255 || q.flag < 0 ||
        q.flag > 65535 || q.portraitIndex < 0 || q.portraitIndex > 65535) {
        return false;
    }
    int index = 0;
    while (!script.empty()) {
        const auto nl = script.find('\n');
        auto line = script.substr(0, nl);
        script.remove_prefix(nl == script.npos ? script.size() : nl + 1);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        const auto skip = [&]() noexcept {
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
                line.remove_prefix(1);
            }
        };
        skip();
        if (line.empty() || line.substr(0, 2) == "//") {
            continue;
        }
        if (line.substr(0, 3) == "END") {
            break;
        }
        if (index++ != q.line) {
            continue;
        }
        const auto field = [&](int expected) noexcept {
            int v{};
            const auto end = line.data() + line.size();
            const auto r = std::from_chars(line.data(), end, v);
            if (r.ec != std::errc{} || v != expected || r.ptr == end ||
                (*r.ptr != ' ' && *r.ptr != '\t')) {
                return false;
            }
            line.remove_prefix(size_t(r.ptr - line.data()));
            skip();
            return true;
        };
        if (!field(q.opponent) || !field(q.flag) || !field(q.portraitIndex)) {
            return false;
        }
        Record row{BYTE(q.opponent), 0, WORD(q.flag), WORD(q.portraitIndex)};
        const auto token = line.substr(0, line.find_first_of(" \t"));
        if (token.size() >= 5 && !_strnicmp(token.data() + token.size() - 4, ".adx", 4)) {
            if (token.size() >= sizeof(row.cue)) {
                return false;
            }
            memcpy(row.cue, token.data(), token.size());
            line.remove_prefix(token.size());
            skip();
        }
        if (!q.voice.empty()) {
            const auto slash = q.voice.find_last_of('/');
            const auto pos = slash == q.voice.npos ? 0 : slash + 1;
            if (!row.cue[0] || q.voice.size() - pos != token.size() ||
                _strnicmp(q.voice.data() + pos, row.cue, token.size() - 4)) {
                return false;
            }
        }
        if (line.empty() || line.size() >= sizeof(row.text) || line.find('\0') != line.npos) {
            return false;
        }
        memcpy(row.text, line.data(), line.size());
        out = row;
        return true;
    }
    return false;
}

// --- Fighter Roster & Quote Deduplication ---

// The native CSS selects a fighter first. A single CID can have several
// scripts in one work, and stock WIN tables repeat shared opponent-group
// lines (e.g. flag 512) with identical text, voice, and pose. Merge exact
// duplicates per work while retaining the canonical script and row index.
struct Entry {
    const Character* actor{};
    const Quote* quote{};
    std::vector<int> opponentIds;
    std::vector<Names> targets;
    bool hasGeneric{}, hasArcade{}, hasSpecial{}, hasOpponent{}, hasGenericCat{}, hasRare{},
        secondaryVariant{};

    bool matches(Filter filter) const noexcept {
        return filter == Filter::All || (filter == Filter::Arcade && hasArcade) ||
               (filter == Filter::Opponent && (!hasGeneric && (!targets.empty() || hasOpponent))) ||
               (filter == Filter::Generic && (hasGeneric || hasGenericCat));
    }
};

struct Work {
    const Edition* edition{};
    std::vector<Entry> items;
    size_t specials{};
};

struct Fighter {
    int cid{};
    const Character* actor{};
    std::vector<Work> works;
    size_t total{}, specials{};
};

using Roster = std::vector<Fighter>;

inline bool isSecondaryVariant(std::string_view key) noexcept {
    return key == "common" || key == "xnechaos" || key.compare(0, 2, "b_") == 0 ||
           (key.size() > 2 && key.substr(key.size() - 2) == "ex");
}

inline Roster roster(const Editions& editions) {
    struct QuoteKey {
        int cid;
        int portraitIndex;
        std::string_view voice;
        std::wstring_view text;

        bool operator==(const QuoteKey& o) const noexcept {
            return cid == o.cid && portraitIndex == o.portraitIndex && voice == o.voice &&
                   text == o.text;
        }
    };

    struct QuoteKeyHash {
        size_t operator()(const QuoteKey& k) const noexcept {
            size_t h = std::hash<int>{}(k.cid);
            h ^= std::hash<int>{}(k.portraitIndex) + 0x9e3779b9u + (h << 6) + (h >> 2);
            h ^= std::hash<std::string_view>{}(k.voice) + 0x9e3779b9u + (h << 6) + (h >> 2);
            h ^= std::hash<std::wstring_view>{}(k.text) + 0x9e3779b9u + (h << 6) + (h >> 2);
            return h;
        }
    };

    Roster rows;
    std::array<int, 256> cidToRow;
    cidToRow.fill(-1);
    std::unordered_map<QuoteKey, size_t, QuoteKeyHash> seenInEdition;
    for (const auto& e : editions) {
        if (e.id == "boss_rush") {
            continue;
        }
        seenInEdition.clear();
        // Order primary actors before secondary variants (e.g. p_arc before b_arc,
        // arc before common, neco/ries before necoex/riesex) so shared quotes bind
        // to the primary character and only unique variant lines keep variant tags.
        std::vector<const Character*> ordered;
        ordered.reserve(e.characters.size());
        for (const auto& c : e.characters) {
            if (!c.quotes.empty() && c.key != "f_ciel") {
                ordered.push_back(&c);
            }
        }
        std::stable_partition(ordered.begin(), ordered.end(), [](const Character* c) noexcept {
            return !isSecondaryVariant(c->key);
        });
        for (const auto* cp : ordered) {
            const auto& c = *cp;
            const bool secondary = isSecondaryVariant(c.key);
            if (unsigned(c.cid) >= cidToRow.size()) {
                continue;
            }
            size_t rowIdx = rows.size();
            if (cidToRow[unsigned(c.cid)] >= 0) {
                rowIdx = size_t(cidToRow[unsigned(c.cid)]);
            }
            if (rowIdx == rows.size()) {
                rows.push_back({c.cid, &c, {}});
                cidToRow[unsigned(c.cid)] = int(rowIdx);
            } else if (isSecondaryVariant(rows[rowIdx].actor->key) && !secondary) {
                rows[rowIdx].actor = &c;
            }
            auto& fighter = rows[rowIdx];
            if (fighter.works.empty() || fighter.works.back().edition != &e) {
                fighter.works.push_back({&e, {}});
            }
            auto& work = fighter.works.back();
            const auto mergeQuote = [&](Entry& entry, const Quote& q, bool isNew) {
                if (q.opponent < 0 || q.opponent == 255) {
                    entry.hasGeneric = true;
                } else if (isNew || std::find(entry.opponentIds.begin(), entry.opponentIds.end(),
                                              q.opponent) == entry.opponentIds.end()) {
                    entry.opponentIds.push_back(q.opponent);
                    entry.targets.push_back(q.opponents);
                }
                if (!entry.hasArcade && arcade(q.category)) {
                    entry.hasArcade = true;
                    ++work.specials;
                    ++fighter.specials;
                }
                entry.hasSpecial = entry.hasSpecial || q.category == Category::Special;
                entry.hasOpponent = entry.hasOpponent || q.category == Category::Opponent;
                entry.hasGenericCat = entry.hasGenericCat || q.category == Category::Generic;
                entry.hasRare = entry.hasRare || q.category == Category::Rare;
                if (isNew) {
                    entry.secondaryVariant = secondary;
                } else if (!secondary) {
                    entry.secondaryVariant = false;
                }
            };
            for (const auto& q : c.quotes) {
                const QuoteKey key{c.cid, q.portraitIndex, q.voice, q.texts[0]};
                const auto [pos, inserted] = seenInEdition.emplace(key, work.items.size());
                if (!inserted) {
                    mergeQuote(work.items[pos->second], q, false);
                    continue;
                }
                Entry entry{&c, &q};
                mergeQuote(entry, q, true);
                work.items.push_back(std::move(entry));
                ++fighter.total;
            }
        }
    }
    return rows;
}
} // namespace data
} // namespace special::win_quotes
