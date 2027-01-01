#pragma once

// Localization mode catalog, multi-schema JSON document loader/saver, and CSV bridge.

#include "editor_utf8.h"
#include "editor_rules.h"
#include "editor_csv.h"

#include "../../vn_ingame/third_party/json.hpp"

#include <cstdio>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace loctool {

// --- Language & mode catalog ---

using OrderedJson = nlohmann::ordered_json;

struct LangInfo {
    const char* code;
    const char* shortCode;
};

inline const std::vector<LangInfo>& allLanguages() {
    static const std::vector<LangInfo> kLangs = {
        {"jpn", "jp"},
        {"zh",  "zh"},
        {"eng", "en"},
        {"kor", "ko"},
        {"rus", "ru"},
        {"fra", "fr"},
        {"spa", "es"},
    };
    return kLangs;
}

inline std::string langShortCode(const std::string& lang) {
    for (const auto& l : allLanguages()) {
        if (lang == l.code) return l.shortCode;
    }
    return lang;
}

enum class FileSchema {
    Heroine12Chapter,
    NestedLeaves,       // generic nested JSON string leaves (ui_and_hub, bg_cards, art_names, eboss, menu, ui_labels)
    VnSection,          // vn_*.json -> section (story/overrides/prologue/ui/speakers/credits)
    DramaTranscript,    // source/drama/transcripts/... (ja/en/zh) vs source/content/<lang>/drama/transcripts/... (<lang>)
    DramaRadio,         // source/drama/radio/01.json (ja/en/text) vs source/content/<lang>/drama/radio/01.json (<lang>)
    DramaRadioComments, // radio/01.comments.json (comments[] + sign)
    DramaLibrary,       // source/drama/library.json vs source/content/<lang>/drama/library.json
    BossRushFlat,       // boss_rush_ref (jpn/eng ro) / story_corrections (zh subset) / boss_rush_<short>.json (4-lang)
    FlatDict,           // mbac_*.json, react_*.json, gametext*.json, staff_zh.json
    ReactEnding,        // dict[id -> [[start,end,a,b,text], ...]]
    ReactWins,          // dict[char -> [[a,b,c,qid,text], ...]]
    BaseStory,          // story_ref (jpn/eng ro) / story_corrections (zh) / story_<short>.json (4-lang)
    BaseMoves,          // moves_jp.json (jpn/eng/zh ref) vs moves.json (4-lang)
    BaseTeamNames,      // team_names_ref.json (jpn/eng/zh ref) vs team_names.json (4-lang)
};

struct FileSpec {
    std::string modeId;
    std::string fileId;
    std::string displayName;
    FileSchema schema = FileSchema::FlatDict;
    WrapRuleKind rule = WrapRuleKind::ArcadeDialogue;
    std::string subArg; // chapter "01", vn section "story", drama track "ladies/01", etc.
};

struct ModeSpec {
    std::string id;
    std::vector<FileSpec> files;
};

enum class TargetNoticeKind {
    None = 0,
    MissingForLang = 1,
    ReadOnlyRefSource = 2,
};

struct TextEntry {
    std::string key;
    std::string refText;      // Left reference language (displayed with \n)
    std::string origTarget;   // Loaded target language text (displayed with \n)
    std::string targetText;   // Current edited target text (displayed with \n)
    EntryMeta meta;
    ValidationResult validation;
    bool modified = false;
    bool existsInTarget = true;
    WrapRuleKind effectiveRule = WrapRuleKind::ArcadeDialogue;
};

struct LoadedDocument {
    FileSpec spec;
    std::string leftLang;
    std::string rightLang;
    fs::path leftPath;
    fs::path rightPath;
    bool targetWritable = false;
    TargetNoticeKind targetNoticeKind = TargetNoticeKind::None;
    std::string targetNotice;
    std::vector<TextEntry> entries;
    std::unordered_map<std::string, size_t> keyToIndex;

    void countStats(size_t& outModified, size_t& outWarnings) const {
        size_t mod = 0, warn = 0;
        for (const auto& e : entries) {
            if (e.modified) ++mod;
            if (e.validation.hasError || e.validation.hasWarning) ++warn;
        }
        outModified = mod;
        outWarnings = warn;
    }
    size_t modifiedCount() const {
        size_t c = 0;
        for (const auto& e : entries) if (e.modified) ++c;
        return c;
    }
};

inline std::vector<ModeSpec> buildModeCatalog() {
    std::vector<ModeSpec> modes;

    // 1. Heroine 12 (十二宫模式)
    {
        ModeSpec m{"heroine12", {}};
        for (int i = 1; i <= 13; ++i) {
            char buf[8];
            snprintf(buf, sizeof(buf), "%02d", i);
            std::string num(buf);
            m.files.push_back({"heroine12", "ch" + num, "第 " + num + " 章 (ch" + num + ".json)",
                               FileSchema::Heroine12Chapter, WrapRuleKind::Heroine12, num});
        }
        m.files.push_back({"heroine12", "ui_and_hub", "界面与主菜单 (ui_and_hub.json)",
                           FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "heroine12/ui_and_hub.json"});
        modes.push_back(std::move(m));
    }

    // 2. VN (视觉小说模式)
    {
        ModeSpec m{"vn", {}};
        m.files.push_back({"vn", "story", "正篇剧情 (vn.story · 4663条)", FileSchema::VnSection, WrapRuleKind::VnStory, "story"});
        m.files.push_back({"vn", "overrides", "剧情覆写 (vn.overrides · 249条)", FileSchema::VnSection, WrapRuleKind::VnStory, "overrides"});
        m.files.push_back({"vn", "prologue", "序章剧情 (vn.prologue · 254条)", FileSchema::VnSection, WrapRuleKind::VnStory, "prologue"});
        m.files.push_back({"vn", "ui", "界面文本 (vn.ui · 95条)", FileSchema::VnSection, WrapRuleKind::VnMeta, "ui"});
        m.files.push_back({"vn", "speakers", "角色名 (vn.speakers · 13条)", FileSchema::VnSection, WrapRuleKind::VnMeta, "speakers"});
        m.files.push_back({"vn", "credits", "职员表 (vn.credits · 41条)", FileSchema::VnSection, WrapRuleKind::VnMeta, "credits"});
        m.files.push_back({"vn", "bg_cards", "背景卡片文本 (vn_bg_cards · 4语)", FileSchema::NestedLeaves, WrapRuleKind::VnMeta, "vn_bg_cards"});
        modes.push_back(std::move(m));
    }

    // 3. Drama & Radio (广播剧与电台)
    {
        ModeSpec m{"drama", {}};
        m.files.push_back({"drama", "library", "专辑/章节/角色/UI目录 (library.json)",
                           FileSchema::DramaLibrary, WrapRuleKind::UiAndMenu, "library"});
        for (int i = 1; i <= 9; ++i) {
            char buf[8]; snprintf(buf, sizeof(buf), "%02d", i);
            std::string num(buf);
            m.files.push_back({"drama", "ladies_" + num, "Ladies in the water 第" + num + "轨",
                               FileSchema::DramaTranscript, WrapRuleKind::DramaCue, "ladies/" + num});
        }
        for (int i = 1; i <= 10; ++i) {
            char buf[8]; snprintf(buf, sizeof(buf), "%02d", i);
            std::string num(buf);
            m.files.push_back({"drama", "pyramid_" + num, "小巷子金字塔之夜 第" + num + "轨",
                               FileSchema::DramaTranscript, WrapRuleKind::DramaCue, "pyramid/" + num});
        }
        for (int i = 1; i <= 2; ++i) {
            char buf[8]; snprintf(buf, sizeof(buf), "%02d", i);
            std::string num(buf);
            m.files.push_back({"drama", "radio_" + num, "小巷子广播 第" + num + "回字幕",
                               FileSchema::DramaRadio, WrapRuleKind::DramaCue, num});
            m.files.push_back({"drama", "radio_" + num + "_comments", "小巷子广播 第" + num + "回弹幕与告示",
                               FileSchema::DramaRadioComments, WrapRuleKind::DramaComment, num});
        }
        modes.push_back(std::move(m));
    }

    // 4. Boss Rush
    {
        ModeSpec m{"boss_rush", {}};
        m.files.push_back({"boss_rush", "boss_rush", "Boss Rush 全剧情对话 (137条)",
                           FileSchema::BossRushFlat, WrapRuleKind::ArcadeDialogue, ""});
        modes.push_back(std::move(m));
    }

    // 5. MBAC Arcade
    {
        ModeSpec m{"mbac", {}};
        m.files.push_back({"mbac", "mbac_story", "MBAC 街机剧情对话 (1020条)",
                           FileSchema::FlatDict, WrapRuleKind::ArcadeDialogue, "mbac"});
        m.files.push_back({"mbac", "art_names", "MBAC 贴图与场景名 (art_names · 4语)",
                           FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "mbac/art_names.json"});
        modes.push_back(std::move(m));
    }

    // 6. Re-ACT Arcade / Endings / Wins
    {
        ModeSpec m{"react", {}};
        m.files.push_back({"react", "react_story", "Re-ACT 街机剧情对话 (624条)",
                           FileSchema::FlatDict, WrapRuleKind::ArcadeDialogue, "react"});
        m.files.push_back({"react", "react_ending", "Re-ACT 结局视频字幕 (18结局)",
                           FileSchema::ReactEnding, WrapRuleKind::ReactEnding, ""});
        m.files.push_back({"react", "react_wins", "Re-ACT 胜利台词 (21角色)",
                           FileSchema::ReactWins, WrapRuleKind::WinQuote, ""});
        modes.push_back(std::move(m));
    }

    // 7. AACC Base Story / E-Boss / System UI
    {
        ModeSpec m{"base", {}};
        m.files.push_back({"base", "story", "AACC 本体街机剧情 (3095条)",
                           FileSchema::BaseStory, WrapRuleKind::ArcadeDialogue, ""});
        m.files.push_back({"base", "eboss", "E-Boss 名称/出招表/胜利台词 (4语)",
                           FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "base/eboss.json"});
        m.files.push_back({"base", "gametext", "战斗与训练场文本 (gametext)",
                           FileSchema::FlatDict, WrapRuleKind::UiAndMenu, "gametext"});
        m.files.push_back({"base", "menu", "主菜单与训练说明 (menu)",
                           FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "base/menu.json"});
        m.files.push_back({"base", "moves", "招式表名称 (moves)",
                           FileSchema::BaseMoves, WrapRuleKind::UiAndMenu, ""});
        m.files.push_back({"base", "team_names", "组队队名 (496组)",
                           FileSchema::BaseTeamNames, WrapRuleKind::UiAndMenu, ""});
        m.files.push_back({"base", "ui_labels", "系统界面标签 (ui_labels · 4语)",
                           FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "base/ui_labels.json"});
        modes.push_back(std::move(m));
    }

    return modes;
}

// --- JSON & text helpers ---

inline std::string dramaTextField(const std::string& lang, const char* zhField) {
    if (lang == "jpn") return "ja";
    if (lang == "eng") return "en";
    if (lang == "zh") return zhField;
    return lang;
}

inline const OrderedJson* findJsonField(const OrderedJson& obj, std::string_view key) {
    auto it = obj.find(key);
    return (it != obj.end()) ? &it.value() : nullptr;
}

inline OrderedJson* findJsonField(OrderedJson& obj, std::string_view key) {
    auto it = obj.find(key);
    return (it != obj.end()) ? &it.value() : nullptr;
}

inline std::unordered_map<std::string_view, OrderedJson*> indexOrderedObject(OrderedJson& obj) {
    std::unordered_map<std::string_view, OrderedJson*> idx;
    idx.reserve(obj.size());
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        idx.emplace(it.key(), &it.value());
    }
    return idx;
}

template <typename ValueFn>
inline void saveFlatObjectEntries(OrderedJson& obj, const std::vector<TextEntry>& entries, ValueFn&& makeValue) {
    std::vector<const TextEntry*> modified;
    for (const auto& e : entries) {
        if (e.modified) modified.push_back(&e);
    }
    if (modified.empty()) return;
    if (modified.size() <= 4) {
        for (const auto* e : modified) {
            auto it = obj.find(e->key);
            if (it != obj.end()) it.value() = makeValue(*e);
            else obj[e->key] = makeValue(*e);
        }
        return;
    }
    auto index = indexOrderedObject(obj);
    std::vector<const TextEntry*> missing;
    for (const auto* e : modified) {
        auto it = index.find(e->key);
        if (it != index.end()) {
            *it->second = makeValue(*e);
        } else {
            missing.push_back(e);
        }
    }
    for (const auto* e : missing) {
        obj[e->key] = makeValue(*e);
    }
}

inline bool parseOrderedJsonFile(const fs::path& p, OrderedJson& out, std::string& err) {
    std::string raw;
    if (!readAllBytes(p, raw, err)) return false;
    try {
        std::string_view sv = stripUtf8BomView(raw);
        out = OrderedJson::parse(sv.data(), sv.data() + sv.size());
        return true;
    } catch (const std::exception& ex) {
        err = "解析 JSON 失败 (" + toUtf8(p.wstring()) + "): " + ex.what();
        return false;
    }
}

inline bool saveOrderedJsonFile(const fs::path& p, const OrderedJson& doc, std::string& err) {
    try {
        std::string text = doc.dump(2, ' ', false, nlohmann::json::error_handler_t::strict);
        text.push_back('\n');
        return writeFileAtomic(p, text, err);
    } catch (const std::exception& ex) {
        err = std::string("序列化 JSON 失败: ") + ex.what();
        return false;
    }
}

inline bool isBossRushKey(std::string_view key) {
    return key.rfind("boss_rash_", 0) == 0 || key.rfind("shiki_boss_", 0) == 0;
}

// Nested JSON string leaf flatten / update (skips metadata keys like "meta.*")
inline void flattenJsonStrings(const OrderedJson& node,
                               const std::string& prefix,
                               std::vector<std::pair<std::string, std::string>>& out,
                               bool skipMetaRoot) {
    if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            if (prefix.empty() && skipMetaRoot && (it.key() == "meta" || it.key() == "locale" || it.key() == "source_sha256"))
                continue;
            std::string kp = prefix.empty() ? it.key() : (prefix + "." + it.key());
            flattenJsonStrings(it.value(), kp, out, skipMetaRoot);
        }
    } else if (node.is_array()) {
        for (size_t i = 0; i < node.size(); ++i) {
            std::string kp = prefix + "[" + std::to_string(i) + "]";
            flattenJsonStrings(node[i], kp, out, skipMetaRoot);
        }
    } else if (node.is_string()) {
        out.emplace_back(prefix, normalizeLf(node.get_ref<const std::string&>()));
    }
}

inline bool parseUnsignedIndex(std::string_view s, size_t& out) noexcept {
    if (s.empty()) return false;
    size_t v = 0;
    const size_t maxVal = (std::numeric_limits<size_t>::max)();
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        size_t digit = static_cast<size_t>(c - '0');
        if (v > (maxVal - digit) / 10) return false;
        v = v * 10 + digit;
    }
    out = v;
    return true;
}

// Recursive key-aware path updater: supports object keys containing '.' or '[' (e.g. "gamemenuinfo.ini", "*.jpg", "Num .").
inline bool setNestedJsonString(OrderedJson& node, std::string_view path, const std::string& value) {
    if (path.empty()) {
        if (!node.is_string()) return false;
        node = value;
        return true;
    }
    if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            const std::string& k = it.key();
            if (path.size() == k.size() && path == k) {
                if (it.value().is_string()) {
                    it.value() = value;
                    return true;
                }
            } else if (!k.empty() && path.size() > k.size() && path.compare(0, k.size(), k) == 0) {
                if (path[k.size()] == '.') {
                    if (setNestedJsonString(it.value(), path.substr(k.size() + 1), value)) return true;
                } else if (path[k.size()] == '[') {
                    if (setNestedJsonString(it.value(), path.substr(k.size()), value)) return true;
                }
            }
        }
        return false;
    }
    if (node.is_array()) {
        if (path[0] != '[') return false;
        size_t close = path.find(']', 1);
        if (close == std::string_view::npos) return false;
        size_t idx = 0;
        if (!parseUnsignedIndex(path.substr(1, close - 1), idx) || idx >= node.size()) return false;
        size_t nextPos = close + 1;
        if (nextPos == path.size()) {
            return setNestedJsonString(node[idx], {}, value);
        }
        if (path[nextPos] == '.') {
            return setNestedJsonString(node[idx], path.substr(nextPos + 1), value);
        }
        if (path[nextPos] == '[') {
            return setNestedJsonString(node[idx], path.substr(nextPos), value);
        }
        return false;
    }
    return false;
}

inline bool isFourLang(const std::string& lang) {
    return lang == "kor" || lang == "rus" || lang == "fra" || lang == "spa";
}

inline std::string vnToEditorText(std::string_view s, bool isStorySection) {
    if (!isStorySection) return normalizeLf(s);
    // VN uses U+2028 (UTF-8: E2 80 A8) for explicit line breaks; show as real newlines in UI
    return replaceAll(normalizeLf(s), "\xE2\x80\xA8", "\n");
}

inline std::string editorToVnText(std::string_view s, bool isStorySection) {
    if (!isStorySection) return normalizeLf(s);
    return replaceAll(normalizeLf(s), "\n", "\xE2\x80\xA8");
}

inline std::string formatMs(int ms) {
    if (ms < 0) return "";
    int totalSec = ms / 1000;
    int min = totalSec / 60;
    int sec = totalSec % 60;
    int tenth = (ms % 1000) / 100;
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d.%d", min, sec, tenth);
    return buf;
}

inline std::string formatEntryMetaSummary(const EntryMeta& m) {
    std::string s;
    if (!m.speaker.empty()) s += m.speaker;
    if (m.startMs >= 0 && m.endMs >= 0) {
        if (!s.empty()) s += " ";
        s += "[" + formatMs(m.startMs) + "-" + formatMs(m.endMs) + "]";
    }
    if (!m.cutOffsets.empty()) {
        if (!s.empty()) s += " ";
        s += "cuts(" + std::to_string(m.cutOffsets.size()) + ")";
    }
    if (m.isWin) {
        if (!s.empty()) s += " ";
        s += "WIN";
    } else if (m.isEnding) {
        if (!s.empty()) s += " ";
        s += "XM";
    }
    return s;
}

// --- Path resolution ---

inline fs::path resolveFilePath(const fs::path& repoRoot, const FileSpec& spec, const std::string& lang, bool& writable) {
    writable = true;
    const std::string sh = langShortCode(lang);
    switch (spec.schema) {
    case FileSchema::Heroine12Chapter:
        return repoRoot / L"source" / L"content" / toWide(lang) / L"heroine12" / toWide("ch" + spec.subArg + ".json");

    case FileSchema::NestedLeaves:
        if (spec.subArg == "vn_bg_cards") {
            if (isFourLang(lang))
                return repoRoot / L"source" / L"content" / toWide(lang) / L"vn" / toWide("vn_" + sh + "_bg_cards.json");
            if (lang == "zh")
                return repoRoot / L"source" / L"content" / L"zh" / L"vn" / L"staff_zh.json";
            writable = false;
            return {};
        }
        if (spec.subArg == "base/menu.json") {
            if (lang == "zh") return repoRoot / L"source" / L"data" / L"menu_zh.json";
            if (isFourLang(lang)) return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / L"menu.json";
            writable = false;
            return {};
        }
        if (spec.subArg == "base/ui_labels.json") {
            if (lang == "jpn" || lang == "eng" || lang == "zh") {
                writable = false;
                return repoRoot / L"source" / L"content" / L"jpn" / L"base" / L"base_ui_jp.json";
            }
            if (isFourLang(lang)) return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / L"ui_labels.json";
            writable = false;
            return {};
        }
        if (spec.subArg == "heroine12/ui_and_hub.json") {
            return repoRoot / L"source" / L"content" / toWide(lang) / L"heroine12" / L"ui_and_hub.json";
        }
        if (isFourLang(lang)) {
            return repoRoot / L"source" / L"content" / toWide(lang) / toWide(spec.subArg);
        }
        writable = false;
        return {};

    case FileSchema::VnSection:
        return repoRoot / L"source" / L"content" / toWide(lang) / L"vn" / toWide("vn_" + sh + ".json");

    case FileSchema::DramaTranscript:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            return repoRoot / L"source" / L"drama" / L"transcripts" / toWide(spec.subArg + ".json");
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"drama" / L"transcripts" / toWide(spec.subArg + ".json");

    case FileSchema::DramaRadio:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            return repoRoot / L"source" / L"drama" / L"radio" / toWide(spec.subArg + ".json");
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"drama" / L"radio" / toWide(spec.subArg + ".json");

    case FileSchema::DramaRadioComments:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            return repoRoot / L"source" / L"drama" / L"radio" / toWide(spec.subArg + ".comments.json");
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"drama" / L"radio" / toWide(spec.subArg + ".comments.json");

    case FileSchema::DramaLibrary:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            return repoRoot / L"source" / L"drama" / L"library.json";
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"drama" / L"library.json";

    case FileSchema::BossRushFlat:
        if (lang == "jpn" || lang == "eng") {
            writable = false;
            fs::path ref = repoRoot / L".build" / L"work" / L"i18n_7lang" / L"ref" / L"boss_rush_ref.json";
            if (isRegularFileSafe(ref)) return ref;
            return repoRoot / L"source" / L"data" / L"boss_rush_subtitles.json";
        }
        if (lang == "zh") return repoRoot / L"source" / L"data" / L"story_corrections.json";
        return repoRoot / L"source" / L"content" / toWide(lang) / L"boss_rush" / toWide("boss_rush_" + sh + ".json");

    case FileSchema::FlatDict:
        if (spec.subArg == "mbac") {
            if (lang == "zh") return repoRoot / L"source" / L"data" / L"mbac_zh.json";
            return repoRoot / L"source" / L"content" / toWide(lang) / L"mbac" / toWide("mbac_" + sh + ".json");
        }
        if (spec.subArg == "react") {
            if (lang == "zh") return repoRoot / L"source" / L"data" / L"react_zh.json";
            return repoRoot / L"source" / L"content" / toWide(lang) / L"react" / toWide("react_" + sh + ".json");
        }
        if (spec.subArg == "gametext") {
            if (lang == "zh") return repoRoot / L"source" / L"data" / L"gametext_zh.json";
            if (isFourLang(lang)) return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / L"gametext.json";
            writable = false;
            return {};
        }
        writable = false;
        return {};

    case FileSchema::ReactEnding:
        if (lang == "zh") return repoRoot / L"source" / L"data" / L"react_ending_zh.json";
        return repoRoot / L"source" / L"content" / toWide(lang) / L"react" / toWide("react_ending_" + sh + ".json");

    case FileSchema::ReactWins:
        if (lang == "zh") return repoRoot / L"source" / L"data" / L"react_wins.json";
        return repoRoot / L"source" / L"content" / toWide(lang) / L"react" / toWide("react_wins_" + sh + ".json");

    case FileSchema::BaseStory:
        if (lang == "jpn" || lang == "eng") {
            writable = false;
            return repoRoot / L".build" / L"work" / L"i18n_7lang" / L"ref" / L"story_ref.json";
        }
        if (lang == "zh") return repoRoot / L"source" / L"data" / L"story_corrections.json";
        return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / toWide("story_" + sh + ".json");

    case FileSchema::BaseMoves:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            writable = false;
            return repoRoot / L"source" / L"content" / L"jpn" / L"base" / L"moves_jp.json";
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / L"moves.json";

    case FileSchema::BaseTeamNames:
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            writable = false;
            return repoRoot / L".build" / L"work" / L"i18n_7lang" / L"ref" / L"team_names_ref.json";
        }
        return repoRoot / L"source" / L"content" / toWide(lang) / L"base" / L"team_names.json";
    }
    writable = false;
    return {};
}

// --- Schema extraction & document loading ---

struct ExtractedLangData {
    std::vector<std::string> orderedKeys;
    std::unordered_map<std::string, std::string> values;
    std::unordered_map<std::string, EntryMeta> metas;
};

inline bool extractLanguageEntries(const fs::path& path,
                                   const FileSpec& spec,
                                   const std::string& lang,
                                   ExtractedLangData& out,
                                   std::string& err) {
    out = ExtractedLangData{};
    if (!isRegularFileSafe(path)) return false;

    OrderedJson j;
    if (!parseOrderedJsonFile(path, j, err)) return false;

    auto hasMeta = [](const EntryMeta& m) noexcept {
        return !m.speaker.empty() || m.startMs >= 0 || m.endMs >= 0 || !m.cutOffsets.empty() || m.isEnding || m.isWin;
    };
    auto push = [&](const std::string& key, std::string val, EntryMeta meta = {}) {
        auto [it, inserted] = out.values.try_emplace(key, std::move(val));
        if (inserted) {
            out.orderedKeys.push_back(key);
        } else {
            it->second = std::move(val);
        }
        if (hasMeta(meta)) {
            out.metas[key] = std::move(meta);
        } else if (!inserted) {
            out.metas.erase(key);
        }
    };
    auto extractCueArray = [&](const OrderedJson& cues, const std::string& field) {
        out.orderedKeys.reserve(cues.size());
        out.values.reserve(cues.size());
        for (size_t i = 0; i < cues.size(); ++i) {
            const auto& c = cues[i];
            if (!c.is_object()) continue;
            char kbuf[32];
            snprintf(kbuf, sizeof(kbuf), "cue_%04zu", i + 1);
            EntryMeta m;
            if (const auto* sp = findJsonField(c, "speaker"); sp && sp->is_string()) m.speaker = sp->get_ref<const std::string&>();
            if (const auto* st = findJsonField(c, "start_ms"); st && st->is_number_integer()) m.startMs = st->get<int>();
            if (const auto* en = findJsonField(c, "end_ms"); en && en->is_number_integer()) m.endMs = en->get<int>();
            const auto* tf = findJsonField(c, field);
            std::string txt = (tf && tf->is_string()) ? normalizeLf(tf->get_ref<const std::string&>()) : std::string();
            push(kbuf, std::move(txt), std::move(m));
        }
    };

    switch (spec.schema) {
    case FileSchema::Heroine12Chapter:
        if (!j.is_object()) return false;
        out.orderedKeys.reserve(j.size());
        out.values.reserve(j.size());
        for (auto it = j.begin(); it != j.end(); ++it) {
            const auto& node = it.value();
            if (!node.is_object()) continue;
            const auto* txt = findJsonField(node, "text");
            if (!txt || !txt->is_string()) continue;
            EntryMeta m;
            if (const auto* cuts = findJsonField(node, "cuts"); cuts && cuts->is_array()) {
                for (const auto& c : *cuts) {
                    if (c.is_array() && c.size() >= 2 && c[1].is_number_integer()) {
                        m.cutOffsets.push_back(c[1].get<int>());
                    }
                }
            }
            push(it.key(), normalizeLf(txt->get_ref<const std::string&>()), std::move(m));
        }
        return true;

    case FileSchema::NestedLeaves: {
        // Special mapping for base/ui_labels.json (and base_ui_jp.json for jpn/eng/zh reference).
        if (spec.subArg == "base/ui_labels.json" && j.is_object()) {
            auto pushTextSites = [&](const OrderedJson& rootObj, const std::string& field) {
                if (const auto* sites = findJsonField(rootObj, "text_sites");
                    sites && sites->is_array()) {
                    for (const auto& row : *sites) {
                        if (!row.is_object()) continue;
                        const auto* op = findJsonField(row, "operand");
                        if (!op || !op->is_string()) continue;
                        const auto* txt = findJsonField(row, field);
                        if (!txt || !txt->is_string()) continue;
                        push("text_sites." + op->get_ref<const std::string&>(),
                             normalizeLf(txt->get_ref<const std::string&>()));
                    }
                }
            };
            if (lang == "jpn" || lang == "eng" || lang == "zh") {
                if (const auto* klabels = findJsonField(j, "klabels"); klabels && klabels->is_array()) {
                    for (const auto& row : *klabels) {
                        if (!row.is_object()) continue;
                        const auto* op = findJsonField(row, "operand");
                        const auto* st = findJsonField(row, "stock");
                        if (op && op->is_string() && st && st->is_string()) {
                            std::string k = "labels." + op->get_ref<const std::string&>();
                            std::string v;
                            if (lang == "zh") {
                                const auto* zh = findJsonField(row, "zh");
                                v = (zh && zh->is_string()) ? zh->get_ref<const std::string&>()
                                                            : st->get_ref<const std::string&>();
                            } else {
                                v = st->get_ref<const std::string&>();
                                if (lang == "jpn") {
                                    if (const auto* zh = findJsonField(row, "zh"); zh && zh->is_string()) {
                                        v += " / ";
                                        v += zh->get_ref<const std::string&>();
                                    }
                                }
                            }
                            push(k, std::move(v));
                        }
                    }
                }
                for (const char* sec : {"settings_values", "binding_actions", "training_values"}) {
                    const auto* secNode = findJsonField(j, sec);
                    if (!secNode) continue;
                    std::vector<std::pair<std::string, std::string>> leaves;
                    flattenJsonStrings(*secNode, sec, leaves, false);
                    for (auto& [k, v] : leaves) push(k, std::move(v));
                }
                pushTextSites(j, lang);
                return true;
            }
            std::vector<std::pair<std::string, std::string>> leaves;
            for (auto it = j.begin(); it != j.end(); ++it) {
                if (it.key() == "meta" || it.key() == "text_sites") continue;
                flattenJsonStrings(it.value(), it.key(), leaves, false);
            }
            out.orderedKeys.reserve(leaves.size() + 64);
            out.values.reserve(leaves.size() + 64);
            for (auto& [k, v] : leaves) push(k, std::move(v));
            pushTextSites(j, lang);
            return true;
        }
        std::vector<std::pair<std::string, std::string>> leaves;
        flattenJsonStrings(j, "", leaves, true);
        out.orderedKeys.reserve(leaves.size());
        out.values.reserve(leaves.size());
        for (auto& [k, v] : leaves) {
            EntryMeta m;
            if (k.rfind("g_akiha_win_quotes.", 0) == 0) m.isWin = true;
            push(k, std::move(v), std::move(m));
        }
        return true;
    }

    case FileSchema::VnSection: {
        if (!j.is_object()) return false;
        const auto* sec = findJsonField(j, spec.subArg);
        if (!sec || !sec->is_object()) return false;
        const bool isStory = (spec.subArg == "story" || spec.subArg == "overrides" || spec.subArg == "prologue");
        out.orderedKeys.reserve(sec->size());
        out.values.reserve(sec->size());
        for (auto it = sec->begin(); it != sec->end(); ++it) {
            if (!it.value().is_string()) continue;
            push(it.key(), vnToEditorText(it.value().get_ref<const std::string&>(), isStory));
        }
        return true;
    }

    case FileSchema::DramaTranscript: {
        if (!j.is_object()) return false;
        const auto* cues = findJsonField(j, "cues");
        if (!cues || !cues->is_array()) return false;
        extractCueArray(*cues, dramaTextField(lang, "zh"));
        return true;
    }

    case FileSchema::DramaRadio: {
        if (!j.is_array()) return false;
        extractCueArray(j, dramaTextField(lang, "text"));
        return true;
    }

    case FileSchema::DramaRadioComments: {
        if (!j.is_object()) return false;
        const std::string field = dramaTextField(lang, "text");
        if (const auto* arr = findJsonField(j, "comments"); arr && arr->is_array()) {
            for (size_t i = 0; i < arr->size(); ++i) {
                const auto& c = (*arr)[i];
                if (!c.is_object()) continue;
                char kbuf[32];
                snprintf(kbuf, sizeof(kbuf), "comment_%03zu", i + 1);
                EntryMeta m;
                if (const auto* st = findJsonField(c, "start_ms"); st && st->is_number_integer()) m.startMs = st->get<int>();
                if (const auto* en = findJsonField(c, "end_ms"); en && en->is_number_integer()) m.endMs = en->get<int>();
                const auto* tf = findJsonField(c, field);
                std::string txt = (tf && tf->is_string()) ? normalizeLf(tf->get_ref<const std::string&>()) : std::string();
                push(kbuf, std::move(txt), std::move(m));
            }
        }
        if (const auto* s = findJsonField(j, "sign"); s && s->is_object()) {
            EntryMeta m;
            m.speaker = "sign";
            if (const auto* st = findJsonField(*s, "start_ms"); st && st->is_number_integer()) m.startMs = st->get<int>();
            if (const auto* en = findJsonField(*s, "end_ms"); en && en->is_number_integer()) m.endMs = en->get<int>();
            const auto* tf = findJsonField(*s, field);
            std::string txt = (tf && tf->is_string()) ? normalizeLf(tf->get_ref<const std::string&>()) : std::string();
            push("sign", std::move(txt), std::move(m));
        }
        return true;
    }

    case FileSchema::DramaLibrary: {
        if (!j.is_object()) return false;
        const bool isMaster = (lang == "jpn" || lang == "eng" || lang == "zh");
        if (!isMaster) {
            if (const auto* uiObj = findJsonField(j, "ui"); uiObj && uiObj->is_object()) {
                for (auto it = uiObj->begin(); it != uiObj->end(); ++it) {
                    if (it.value().is_string()) push("ui." + it.key(), normalizeLf(it.value().get_ref<const std::string&>()));
                }
            }
        }
        if (const auto* spObj = findJsonField(j, "speakers"); spObj && spObj->is_object()) {
            const std::string fld = (lang == "jpn") ? "name_jp" : (lang == "eng" ? "name_en" : "name");
            for (auto it = spObj->begin(); it != spObj->end(); ++it) {
                if (!it.value().is_object()) continue;
                if (const auto* nf = findJsonField(it.value(), fld); nf && nf->is_string()) {
                    push("speakers." + it.key() + ".name", normalizeLf(nf->get_ref<const std::string&>()));
                }
            }
        }
        const std::string tfld = (lang == "jpn") ? "title_jp" : (lang == "eng" ? "title_en" : "title");
        if (const auto* albs = findJsonField(j, "albums"); albs && albs->is_array()) {
            for (const auto& alb : *albs) {
                if (!alb.is_object()) continue;
                const auto* idF = findJsonField(alb, "id");
                if (!idF || !idF->is_string()) continue;
                const std::string& aid = idF->get_ref<const std::string&>();
                if (const auto* t = findJsonField(alb, tfld); t && t->is_string())
                    push("albums." + aid + ".title", normalizeLf(t->get_ref<const std::string&>()));
                if (!isMaster || lang == "zh") {
                    if (const auto* d = findJsonField(alb, "description"); d && d->is_string())
                        push("albums." + aid + ".description", normalizeLf(d->get_ref<const std::string&>()));
                }
                if (const auto* chs = findJsonField(alb, "chapters"); chs && chs->is_array()) {
                    for (size_t ci = 0; ci < chs->size(); ++ci) {
                        const auto& ch = (*chs)[ci];
                        if (!ch.is_object()) continue;
                        char nbuf[8]; snprintf(nbuf, sizeof(nbuf), "%02zu", ci + 1);
                        const auto* chIdF = findJsonField(ch, "id");
                        std::string cid = (chIdF && chIdF->is_string()) ? chIdF->get_ref<const std::string&>() : std::string(nbuf);
                        if (const auto* ct = findJsonField(ch, tfld); ct && ct->is_string())
                            push("albums." + aid + ".chapters." + cid + ".title", normalizeLf(ct->get_ref<const std::string&>()));
                        if (!isMaster || lang == "zh") {
                            if (const auto* cd = findJsonField(ch, "description"); cd && cd->is_string())
                                push("albums." + aid + ".chapters." + cid + ".description", normalizeLf(cd->get_ref<const std::string&>()));
                        }
                    }
                }
            }
        }
        if (const auto* vids = findJsonField(j, "videos"); vids && vids->is_array()) {
            for (const auto& vid : *vids) {
                if (!vid.is_object()) continue;
                const auto* idF = findJsonField(vid, "id");
                if (!idF || !idF->is_string()) continue;
                const std::string& vidId = idF->get_ref<const std::string&>();
                if (const auto* vt = findJsonField(vid, tfld); vt && vt->is_string())
                    push("videos." + vidId + ".title", normalizeLf(vt->get_ref<const std::string&>()));
                if (!isMaster) {
                    if (const auto* vd = findJsonField(vid, "description"); vd && vd->is_string())
                        push("videos." + vidId + ".description", normalizeLf(vd->get_ref<const std::string&>()));
                }
            }
        }
        return true;
    }

    case FileSchema::BossRushFlat:
    case FileSchema::BaseStory: {
        if (!j.is_object()) return false;
        const bool bossOnly = (spec.schema == FileSchema::BossRushFlat);
        if (!bossOnly) {
            out.orderedKeys.reserve(j.size());
            out.values.reserve(j.size());
        }
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (bossOnly && !isBossRushKey(it.key())) continue;
            EntryMeta m;
            if (it.key().find(":WIN:") != std::string::npos) m.isWin = true;
            if (it.key().find(":XM:") != std::string::npos) m.isEnding = true;
            if (it.value().is_string()) {
                push(it.key(), normalizeLf(it.value().get_ref<const std::string&>()), std::move(m));
            } else if (it.value().is_object()) {
                if (const auto* vf = findJsonField(it.value(), "voice"); vf && vf->is_string())
                    m.speaker = vf->get_ref<const std::string&>();
                if (const auto* lf = findJsonField(it.value(), lang); lf && lf->is_string()) {
                    push(it.key(), normalizeLf(lf->get_ref<const std::string&>()), std::move(m));
                }
            }
        }
        return true;
    }

    case FileSchema::FlatDict:
        if (!j.is_object()) return false;
        out.orderedKeys.reserve(j.size());
        out.values.reserve(j.size());
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (!it.value().is_string()) continue;
            EntryMeta m;
            if (it.key().find(":WIN:") != std::string::npos) m.isWin = true;
            if (it.key().find(":XM:") != std::string::npos) m.isEnding = true;
            push(it.key(), normalizeLf(it.value().get_ref<const std::string&>()), std::move(m));
        }
        return true;

    case FileSchema::ReactEnding:
        if (!j.is_object()) return false;
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (!it.value().is_array()) continue;
            const auto& arr = it.value();
            for (size_t i = 0; i < arr.size(); ++i) {
                const auto& row = arr[i];
                if (!row.is_array() || row.size() < 5 || !row[4].is_string()) continue;
                char kbuf[48];
                snprintf(kbuf, sizeof(kbuf), "%s#%03zu", it.key().c_str(), i + 1);
                EntryMeta m;
                m.isEnding = true;
                if (row[0].is_number_integer()) m.startMs = static_cast<int>(row[0].get<int64_t>() * 1000 / 60);
                if (row[1].is_number_integer()) m.endMs = static_cast<int>(row[1].get<int64_t>() * 1000 / 60);
                push(kbuf, normalizeLf(row[4].get_ref<const std::string&>()), std::move(m));
            }
        }
        return true;

    case FileSchema::ReactWins:
        if (!j.is_object()) return false;
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (!it.value().is_array()) continue;
            const auto& arr = it.value();
            for (size_t i = 0; i < arr.size(); ++i) {
                const auto& row = arr[i];
                if (!row.is_array() || row.size() < 5 || !row[4].is_string()) continue;
                const char* qid = row[3].is_string() ? row[3].get_ref<const std::string&>().c_str() : "";
                char kbuf[96];
                snprintf(kbuf, sizeof(kbuf), "%s#%02zu:%s", it.key().c_str(), i + 1, qid);
                EntryMeta m;
                m.speaker = it.key();
                m.isWin = true;
                push(kbuf, normalizeLf(row[4].get_ref<const std::string&>()), std::move(m));
            }
        }
        return true;

    case FileSchema::BaseMoves: {
        if (!j.is_object()) return false;
        if (lang == "jpn" || lang == "eng" || lang == "zh") {
            const std::string sub = (lang == "eng") ? "eng_ref" : "zh_ref";
            for (const char* sec : {"com_moves", "preview_only"}) {
                const auto* secObj = findJsonField(j, sec);
                if (!secObj || !secObj->is_object()) continue;
                for (auto it = secObj->begin(); it != secObj->end(); ++it) {
                    std::string k = std::string(sec) + "." + it.key();
                    if (lang == "jpn") {
                        push(k, it.key());
                    } else if (it.value().is_object()) {
                        if (const auto* sf = findJsonField(it.value(), sub); sf && sf->is_string()) {
                            push(k, normalizeLf(sf->get_ref<const std::string&>()));
                        }
                    } else if (lang == "zh" && it.value().is_string()) {
                        push(k, normalizeLf(it.value().get_ref<const std::string&>()));
                    }
                }
            }
            static constexpr struct { const char* src; const char* prefix; } kSimpleSections[] = {
                {"small_conditions_zh", "small_conditions"},
                {"badges_zh", "badges"},
            };
            for (const auto& s : kSimpleSections) {
                const auto* secNode = findJsonField(j, s.src);
                if (!secNode) continue;
                if (secNode->is_array()) {
                    std::vector<std::pair<std::string, std::string>> leaves;
                    flattenJsonStrings(*secNode, s.prefix, leaves, false);
                    for (auto& [k, v] : leaves) push(k, std::move(v));
                } else if (secNode->is_object()) {
                    for (auto it = secNode->begin(); it != secNode->end(); ++it) {
                        std::string k = std::string(s.prefix) + "." + it.key();
                        push(k, (lang == "jpn") ? it.key()
                                                : (it.value().is_string() ? it.value().get_ref<const std::string&>() : it.key()));
                    }
                }
            }
            return true;
        }
        std::vector<std::pair<std::string, std::string>> leaves;
        flattenJsonStrings(j, "", leaves, false);
        out.orderedKeys.reserve(leaves.size());
        out.values.reserve(leaves.size());
        for (auto& [k, v] : leaves) push(k, std::move(v));
        return true;
    }

    case FileSchema::BaseTeamNames:
        if (!j.is_array()) return false;
        out.orderedKeys.reserve(j.size());
        out.values.reserve(j.size());
        for (size_t i = 0; i < j.size(); ++i) {
            const auto& row = j[i];
            if (!row.is_object()) continue;
            const auto* idxF = findJsonField(row, "index");
            int idx = (idxF && idxF->is_number_integer()) ? idxF->get<int>() : static_cast<int>(i);
            const auto* pairF = findJsonField(row, "pair");
            const char* pair = (pairF && pairF->is_string()) ? pairF->get_ref<const std::string&>().c_str() : "";
            char kbuf[48];
            snprintf(kbuf, sizeof(kbuf), "%03d_%s", idx, pair);
            if (const auto* lf = findJsonField(row, lang); lf && lf->is_string()) {
                push(kbuf, normalizeLf(lf->get_ref<const std::string&>()));
            }
        }
        return true;
    }
    return false;
}

inline WrapRuleKind effectiveRuleForKey(const FileSpec& spec, const EntryMeta& meta, const std::string& key) {
    if (meta.isWin || key.find(":WIN:") != std::string::npos) return WrapRuleKind::WinQuote;
    if (spec.schema == FileSchema::DramaRadioComments && key == "sign") return WrapRuleKind::DramaCue;
    return spec.rule;
}

inline bool loadDocument(const fs::path& repoRoot,
                         const FileSpec& spec,
                         const std::string& leftLang,
                         const std::string& rightLang,
                         LoadedDocument& doc,
                         std::string& err,
                         UiLang ui = UiLang::Zh) {
    const auto& tr = getUiStrings(ui);
    doc = LoadedDocument{};
    doc.spec = spec;
    doc.leftLang = leftLang;
    doc.rightLang = rightLang;

    bool leftWritable = false;
    bool rightWritable = false;
    doc.leftPath = resolveFilePath(repoRoot, spec, leftLang, leftWritable);
    doc.rightPath = resolveFilePath(repoRoot, spec, rightLang, rightWritable);
    doc.targetWritable = rightWritable && isRegularFileSafe(doc.rightPath);

    ExtractedLangData leftData, rightData;
    std::string leftErr, rightErr;
    bool hasLeft = extractLanguageEntries(doc.leftPath, spec, leftLang, leftData, leftErr);
    bool hasRight = extractLanguageEntries(doc.rightPath, spec, rightLang, rightData, rightErr);

    if (!hasRight && !hasLeft) {
        err = tr.msgFileMissingForLang;
        return false;
    }
    if (!hasRight) {
        doc.targetWritable = false;
        doc.targetNoticeKind = TargetNoticeKind::MissingForLang;
        doc.targetNotice = tr.msgFileMissingForLang;
    } else if (!rightWritable) {
        doc.targetNoticeKind = TargetNoticeKind::ReadOnlyRefSource;
        doc.targetNotice = tr.msgReadOnlyRefSource;
    }

    // Build unified key order: prefer rightLang's exact file order when available, append any missing left keys
    std::vector<std::string> keys;
    std::unordered_set<std::string> seen;
    const auto& primaryKeys = hasRight ? rightData.orderedKeys : leftData.orderedKeys;
    seen.reserve(primaryKeys.size());
    keys.reserve(primaryKeys.size());
    for (const auto& k : primaryKeys) {
        if (seen.insert(k).second) keys.push_back(k);
    }
    if (hasLeft && hasRight) {
        for (const auto& k : leftData.orderedKeys) {
            if (seen.insert(k).second) keys.push_back(k);
        }
    }

    // For BaseStory zh, prefill the ~150 keys not yet overridden in story_corrections.json from story_ref.json["zh"]
    std::unordered_map<std::string, std::string> storyRefZhFallback;
    if (spec.schema == FileSchema::BaseStory && rightLang == "zh") {
        fs::path refP = repoRoot / L".build" / L"work" / L"i18n_7lang" / L"ref" / L"story_ref.json";
        if (isRegularFileSafe(refP)) {
            ExtractedLangData zhRef;
            std::string tmpErr;
            if (extractLanguageEntries(refP, spec, "zh", zhRef, tmpErr)) {
                storyRefZhFallback = std::move(zhRef.values);
                for (const auto& k : zhRef.orderedKeys) {
                    if (seen.insert(k).second) keys.push_back(k);
                }
            }
        }
    }

    doc.entries.reserve(keys.size());
    doc.keyToIndex.reserve(keys.size());
    for (const auto& k : keys) {
        TextEntry e;
        e.key = k;
        auto lit = leftData.values.find(k);
        if (lit != leftData.values.end()) e.refText = std::move(lit->second);
        auto rit = rightData.values.find(k);
        if (rit != rightData.values.end()) {
            e.origTarget = rit->second;
            e.targetText = std::move(rit->second);
            e.existsInTarget = true;
        } else {
            auto fbit = storyRefZhFallback.find(k);
            if (fbit != storyRefZhFallback.end()) {
                e.origTarget = fbit->second;
                e.targetText = std::move(fbit->second);
            }
            e.existsInTarget = false;
        }
        auto rmit = rightData.metas.find(k);
        if (rmit != rightData.metas.end()) e.meta = std::move(rmit->second);
        auto lmit = leftData.metas.find(k);
        if (lmit != leftData.metas.end()) {
            if (e.meta.speaker.empty()) e.meta.speaker = std::move(lmit->second.speaker);
            if (e.meta.startMs < 0) e.meta.startMs = lmit->second.startMs;
            if (e.meta.endMs < 0) e.meta.endMs = lmit->second.endMs;
            if (!e.meta.isWin && lmit->second.isWin) e.meta.isWin = true;
            if (!e.meta.isEnding && lmit->second.isEnding) e.meta.isEnding = true;
        }
        e.effectiveRule = effectiveRuleForKey(spec, e.meta, k);
        e.validation = validateEntry(e.effectiveRule, rightLang, e.refText, e.targetText, e.meta, ui);
        doc.keyToIndex.emplace(k, doc.entries.size());
        doc.entries.push_back(std::move(e));
    }
    return true;
}

inline void revalidateDocument(LoadedDocument& doc, UiLang ui) {
    const auto& tr = getUiStrings(ui);
    if (doc.targetNoticeKind == TargetNoticeKind::MissingForLang) {
        doc.targetNotice = tr.msgFileMissingForLang;
    } else if (doc.targetNoticeKind == TargetNoticeKind::ReadOnlyRefSource) {
        doc.targetNotice = tr.msgReadOnlyRefSource;
    } else {
        doc.targetNotice.clear();
    }
    for (auto& e : doc.entries) {
        e.validation = validateEntry(e.effectiveRule, doc.rightLang, e.refText, e.targetText, e.meta, ui);
    }
}

// --- Lossless JSON saving ---

inline bool saveDocument(LoadedDocument& doc, std::string& err) {
    if (!doc.targetWritable || doc.rightPath.empty()) {
        err = "当前目标语言文件不可写（只读参考源或文件不存在）。";
        return false;
    }
    OrderedJson j;
    if (!parseOrderedJsonFile(doc.rightPath, j, err)) return false;

    const std::string& lang = doc.rightLang;
    const FileSpec& spec = doc.spec;
    size_t failedWrites = 0;
    std::string firstFailKey;
    auto noteFailure = [&](const std::string& k) {
        ++failedWrites;
        if (firstFailKey.empty()) firstFailKey = k;
    };

    auto saveCueArray = [&](OrderedJson& cues, const std::string& field) {
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            size_t oneBased = 0;
            if (e.key.rfind("cue_", 0) == 0 && parseUnsignedIndex(std::string_view(e.key).substr(4), oneBased) &&
                oneBased >= 1 && oneBased - 1 < cues.size() && cues[oneBased - 1].is_object()) {
                cues[oneBased - 1][field] = normalizeLf(e.targetText);
            } else {
                noteFailure(e.key);
            }
        }
    };

    switch (spec.schema) {
    case FileSchema::Heroine12Chapter: {
        if (!j.is_object()) { err = "JSON 根节点不是对象"; return false; }
        std::vector<const TextEntry*> modified;
        for (const auto& e : doc.entries) {
            if (e.modified) modified.push_back(&e);
        }
        if (modified.size() <= 4) {
            for (const auto* e : modified) {
                if (auto* obj = findJsonField(j, e->key); obj && obj->is_object()) {
                    (*obj)["text"] = normalizeLf(e->targetText);
                } else {
                    noteFailure(e->key);
                }
            }
        } else {
            auto index = indexOrderedObject(j);
            for (const auto* e : modified) {
                auto it = index.find(e->key);
                if (it != index.end() && it->second->is_object()) {
                    (*it->second)["text"] = normalizeLf(e->targetText);
                } else {
                    noteFailure(e->key);
                }
            }
        }
        break;
    }

    case FileSchema::NestedLeaves:
    case FileSchema::BaseMoves:
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            if (spec.schema == FileSchema::NestedLeaves && spec.subArg == "base/ui_labels.json" &&
                e.key.rfind("text_sites.", 0) == 0 && j.is_object()) {
                bool written = false;
                const std::string_view operand = std::string_view(e.key).substr(11);
                if (auto* sites = findJsonField(j, "text_sites"); sites && sites->is_array()) {
                    for (auto& row : *sites) {
                        if (!row.is_object()) continue;
                        const auto* op = findJsonField(row, "operand");
                        if (op && op->is_string() && op->get_ref<const std::string&>() == operand) {
                            row[lang] = normalizeLf(e.targetText);
                            written = true;
                            break;
                        }
                    }
                }
                if (!written) noteFailure(e.key);
                continue;
            }
            if (!setNestedJsonString(j, e.key, normalizeLf(e.targetText))) {
                noteFailure(e.key);
            }
        }
        break;

    case FileSchema::VnSection: {
        const bool isStory = (spec.subArg == "story" || spec.subArg == "overrides" || spec.subArg == "prologue");
        auto* sec = j.is_object() ? findJsonField(j, spec.subArg) : nullptr;
        if (!sec || !sec->is_object()) {
            err = "VN JSON 缺少节点: " + spec.subArg;
            return false;
        }
        saveFlatObjectEntries(*sec, doc.entries, [&](const TextEntry& e) {
            return editorToVnText(e.targetText, isStory);
        });
        break;
    }

    case FileSchema::DramaTranscript: {
        auto* cues = j.is_object() ? findJsonField(j, "cues") : nullptr;
        if (!cues || !cues->is_array()) {
            err = "广播剧 JSON 缺少 cues 数组";
            return false;
        }
        saveCueArray(*cues, dramaTextField(lang, "zh"));
        break;
    }

    case FileSchema::DramaRadio: {
        if (!j.is_array()) {
            err = "电台字幕 JSON 根节点不是数组";
            return false;
        }
        saveCueArray(j, dramaTextField(lang, "text"));
        break;
    }

    case FileSchema::DramaRadioComments: {
        if (!j.is_object()) {
            err = "电台弹幕 JSON 根节点不是对象";
            return false;
        }
        const std::string field = dramaTextField(lang, "text");
        auto* signObj = findJsonField(j, "sign");
        auto* commentsArr = findJsonField(j, "comments");
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            size_t oneBased = 0;
            if (e.key == "sign" && signObj && signObj->is_object()) {
                (*signObj)[field] = normalizeLf(e.targetText);
            } else if (e.key.rfind("comment_", 0) == 0 &&
                       parseUnsignedIndex(std::string_view(e.key).substr(8), oneBased) &&
                       commentsArr && commentsArr->is_array() &&
                       oneBased >= 1 && oneBased - 1 < commentsArr->size() &&
                       (*commentsArr)[oneBased - 1].is_object()) {
                (*commentsArr)[oneBased - 1][field] = normalizeLf(e.targetText);
            } else {
                noteFailure(e.key);
            }
        }
        break;
    }

    case FileSchema::DramaLibrary: {
        if (!j.is_object()) {
            err = "library.json 根节点不是对象";
            return false;
        }
        const bool isMaster = (lang == "jpn" || lang == "eng" || lang == "zh");
        const std::string spFld = (lang == "jpn") ? "name_jp" : (lang == "eng" ? "name_en" : "name");
        const std::string tFld = (lang == "jpn") ? "title_jp" : (lang == "eng" ? "title_en" : "title");
        auto* uiObj = findJsonField(j, "ui");
        auto* spObj = findJsonField(j, "speakers");
        auto* albsArr = findJsonField(j, "albums");
        auto* vidsArr = findJsonField(j, "videos");
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            bool written = false;
            const std::string& k = e.key;
            std::string val = normalizeLf(e.targetText);
            if (k.rfind("ui.", 0) == 0 && !isMaster && uiObj && uiObj->is_object()) {
                (*uiObj)[k.substr(3)] = std::move(val);
                written = true;
            } else if (k.rfind("speakers.", 0) == 0 && k.size() > 14 && k.compare(k.size() - 5, 5, ".name") == 0) {
                std::string_view sid = std::string_view(k).substr(9, k.size() - 14);
                if (spObj && spObj->is_object()) {
                    if (auto* sp = findJsonField(*spObj, sid); sp && sp->is_object()) {
                        (*sp)[spFld] = std::move(val);
                        written = true;
                    }
                }
            } else if (k.rfind("albums.", 0) == 0 && albsArr && albsArr->is_array()) {
                std::string_view rest = std::string_view(k).substr(7);
                size_t d1 = rest.find('.');
                if (d1 != std::string_view::npos) {
                    std::string_view aid = rest.substr(0, d1);
                    std::string_view sub = rest.substr(d1 + 1);
                    for (auto& alb : *albsArr) {
                        if (!alb.is_object()) continue;
                        const auto* idF = findJsonField(alb, "id");
                        if (!idF || !idF->is_string() || idF->get_ref<const std::string&>() != aid) continue;
                        if (sub == "title") { alb[tFld] = std::move(val); written = true; }
                        else if (sub == "description" && (!isMaster || lang == "zh")) { alb["description"] = std::move(val); written = true; }
                        else if (sub.rfind("chapters.", 0) == 0) {
                            if (auto* chs = findJsonField(alb, "chapters"); chs && chs->is_array()) {
                                std::string_view chRest = sub.substr(9);
                                size_t d2 = chRest.find('.');
                                if (d2 != std::string_view::npos) {
                                    std::string_view cid = chRest.substr(0, d2);
                                    std::string_view cfld = chRest.substr(d2 + 1);
                                    for (size_t ci = 0; ci < chs->size(); ++ci) {
                                        auto& ch = (*chs)[ci];
                                        if (!ch.is_object()) continue;
                                        char nbuf[8]; snprintf(nbuf, sizeof(nbuf), "%02zu", ci + 1);
                                        const auto* chIdF = findJsonField(ch, "id");
                                        std::string_view curId = (chIdF && chIdF->is_string())
                                            ? std::string_view(chIdF->get_ref<const std::string&>())
                                            : std::string_view(nbuf);
                                        if (curId != cid) continue;
                                        if (cfld == "title") { ch[tFld] = std::move(val); written = true; }
                                        else if (cfld == "description" && (!isMaster || lang == "zh")) { ch["description"] = std::move(val); written = true; }
                                        break;
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            } else if (k.rfind("videos.", 0) == 0 && vidsArr && vidsArr->is_array()) {
                std::string_view rest = std::string_view(k).substr(7);
                size_t lastDot = rest.rfind('.');
                if (lastDot != std::string_view::npos) {
                    std::string_view vidId = rest.substr(0, lastDot);
                    std::string_view vfld = rest.substr(lastDot + 1);
                    for (auto& vid : *vidsArr) {
                        if (!vid.is_object()) continue;
                        const auto* idF = findJsonField(vid, "id");
                        if (!idF || !idF->is_string() || idF->get_ref<const std::string&>() != vidId) continue;
                        if (vfld == "title") { vid[tFld] = std::move(val); written = true; }
                        else if (vfld == "description" && !isMaster) { vid["description"] = std::move(val); written = true; }
                        break;
                    }
                }
            }
            if (!written) noteFailure(e.key);
        }
        break;
    }

    case FileSchema::BossRushFlat:
    case FileSchema::BaseStory:
    case FileSchema::FlatDict:
        if (!j.is_object()) { err = "JSON 根节点不是对象"; return false; }
        saveFlatObjectEntries(j, doc.entries, [](const TextEntry& e) {
            return normalizeLf(e.targetText);
        });
        break;

    case FileSchema::ReactEnding:
        if (!j.is_object()) { err = "JSON 根节点不是对象"; return false; }
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            size_t hash = e.key.find('#');
            size_t oneBased = 0;
            if (hash != std::string::npos &&
                parseUnsignedIndex(std::string_view(e.key).substr(hash + 1), oneBased) && oneBased >= 1) {
                std::string_view eid = std::string_view(e.key).substr(0, hash);
                size_t idx = oneBased - 1;
                if (auto* arr = findJsonField(j, eid); arr && arr->is_array() &&
                    idx < arr->size() && (*arr)[idx].is_array() && (*arr)[idx].size() >= 5) {
                    (*arr)[idx][4] = normalizeLf(e.targetText);
                    continue;
                }
            }
            noteFailure(e.key);
        }
        break;

    case FileSchema::ReactWins:
        if (!j.is_object()) { err = "JSON 根节点不是对象"; return false; }
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            size_t hash = e.key.find('#');
            size_t colon = (hash == std::string::npos) ? std::string::npos : e.key.find(':', hash + 1);
            size_t oneBased = 0;
            if (hash != std::string::npos && colon != std::string::npos &&
                parseUnsignedIndex(std::string_view(e.key).substr(hash + 1, colon - hash - 1), oneBased) && oneBased >= 1) {
                std::string_view cid = std::string_view(e.key).substr(0, hash);
                size_t idx = oneBased - 1;
                if (auto* arr = findJsonField(j, cid); arr && arr->is_array() &&
                    idx < arr->size() && (*arr)[idx].is_array() && (*arr)[idx].size() >= 5) {
                    (*arr)[idx][4] = normalizeLf(e.targetText);
                    continue;
                }
            }
            noteFailure(e.key);
        }
        break;

    case FileSchema::BaseTeamNames:
        if (!j.is_array()) { err = "team_names.json 根节点不是数组"; return false; }
        for (const auto& e : doc.entries) {
            if (!e.modified) continue;
            size_t us = e.key.find('_');
            size_t idx = 0;
            bool written = false;
            if (us != std::string::npos && parseUnsignedIndex(std::string_view(e.key).substr(0, us), idx) &&
                idx <= static_cast<size_t>((std::numeric_limits<int>::max)())) {
                const int64_t targetIdx = static_cast<int64_t>(idx);
                if (idx < j.size() && j[idx].is_object()) {
                    const auto* idxF = findJsonField(j[idx], "index");
                    if (!idxF || (idxF->is_number_integer() && idxF->get<int64_t>() == targetIdx)) {
                        j[idx][lang] = normalizeLf(e.targetText);
                        written = true;
                    }
                }
                if (!written) {
                    for (auto& row : j) {
                        if (!row.is_object()) continue;
                        const auto* idxF = findJsonField(row, "index");
                        if (idxF && idxF->is_number_integer() && idxF->get<int64_t>() == targetIdx) {
                            row[lang] = normalizeLf(e.targetText);
                            written = true;
                            break;
                        }
                    }
                }
            }
            if (!written) noteFailure(e.key);
        }
        break;
    }

    if (failedWrites > 0) {
        err = "无法定位并写入目标 JSON 条目 (" + std::to_string(failedWrites) + " 条失败，首条: " + firstFailKey + ")";
        return false;
    }

    if (!saveOrderedJsonFile(doc.rightPath, j, err)) return false;

    for (auto& e : doc.entries) {
        if (e.modified) {
            e.origTarget = e.targetText;
            e.modified = false;
            e.existsInTarget = true;
        }
    }
    return true;
}

// --- CSV conversion & import ---

inline std::vector<CsvRow> buildCsvRowsForDocument(const LoadedDocument& doc) {
    std::vector<CsvRow> rows;
    rows.reserve(doc.entries.size());
    for (const auto& e : doc.entries) {
        CsvRow r;
        r.mode = doc.spec.modeId;
        r.file = doc.spec.fileId;
        r.key = e.key;
        r.meta = formatEntryMetaSummary(e.meta);
        r.refText = e.refText;
        r.targetText = e.targetText;
        r.warning = (e.validation.hasError || e.validation.hasWarning) ? e.validation.summary : "";
        rows.push_back(std::move(r));
    }
    return rows;
}

struct CsvImportSummary {
    size_t matchedChanged = 0;
    size_t matchedUnchanged = 0;
    size_t unmatchedKeys = 0;
    size_t newErrors = 0;
    size_t newWarnings = 0;
};

inline CsvImportSummary applyCsvToDocument(LoadedDocument& doc,
                                           const std::vector<CsvRow>& rows,
                                           bool dryRun,
                                           UiLang ui = UiLang::Zh) {
    CsvImportSummary sum;
    for (const auto& r : rows) {
        if (!r.mode.empty() && r.mode != doc.spec.modeId) continue;
        if (!r.file.empty() && r.file != doc.spec.fileId) continue;
        auto it = doc.keyToIndex.find(r.key);
        if (it == doc.keyToIndex.end()) {
            ++sum.unmatchedKeys;
            continue;
        }
        auto& e = doc.entries[it->second];
        std::string incoming = normalizeLf(r.targetText);
        if (incoming == e.targetText) {
            ++sum.matchedUnchanged;
            continue;
        }
        ++sum.matchedChanged;
        ValidationResult vr = validateEntry(e.effectiveRule, doc.rightLang, e.refText, incoming, e.meta, ui);
        if (vr.hasError) ++sum.newErrors;
        else if (vr.hasWarning) ++sum.newWarnings;
        if (!dryRun) {
            e.targetText = std::move(incoming);
            e.modified = (e.targetText != e.origTarget);
            e.validation = std::move(vr);
        }
    }
    return sum;
}

} // namespace loctool
