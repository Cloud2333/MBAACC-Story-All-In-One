#pragma once

// Modded-game-folder-direct localization engine: discovers all modes/files straight from
// <Game>\MBAACC_CN\releases\<rev>\manifest.json (with stock .p fallback), loads/validates/saves
// all 7 languages across JSON, native .txt scripts, move lists, codepage .ini, and Special catalogs,
// automatically patches .fnt fonts for new characters, and atomically re-signs manifest.json & active.json.

#include "editor_utf8.h"
#include "editor_rules.h"
#include "editor_csv.h"
#include "editor_filepac.h"
#include "editor_release.h"
#include "editor_fnt.h"
#include "editor_script_codec.h"

#include "../../vn_ingame/third_party/json.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace loctool {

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
    Heroine12Chapter,   // <lang>/heroine12/chapters/NN.json
    Heroine12Manifest,  // <lang>/heroine12/manifest.json
    VnStoryJson,        // <lang>/vn/story.json or <lang>/vn/prologue/story.json
    VnTextJson,         // <lang>/vn/text.json
    VnUiJson,           // <lang>/vn/ui.json
    DramaMenuJson,      // <lang>/drama/drama_menu.json
    DramaLibraryJson,   // <lang>/drama/library.json
    DramaChapterJson,   // <lang>/drama/chapters/{ladies,pyramid,radio}/NN.json
    NativeScriptTxt,    // <lang>/{boss_rush/scripts,mbac/scripts,react/scripts,vs,base/story/battle,base/eboss/story/battle}/*.txt
    CommandListTxt,     // <lang>/base/{grp/command/com_txt,eboss/grp/command/com_txt}/*.txt
    CodepageIni,        // <lang>/base/{information/*.ini,grp/training/training.ini,gametext.ini}
    SpecialCatalogJson, // common/special/*.json (7-lang dicts inside one file)
};

struct FileSpec {
    std::string modeId;
    std::string fileId;
    std::string displayName;
    FileSchema schema = FileSchema::NativeScriptTxt;
    WrapRuleKind rule = WrapRuleKind::ArcadeDialogue;
    std::string subRel;       // Path after "<lang>/", e.g. "base/story/battle/arc_start.txt" or "common/special/music_catalog.json"
    bool isCommonFile = false;// true for common/special/*.json
    std::string stockContainer;
    std::string stockEntryJpn;
    std::string stockEntryEng;
    std::string routeMode;    // for stock->override promotion
    std::string routeVPathJpn;
    std::string routeVPathEng;
    std::vector<std::string> allowedModes;
};

struct ModeSpec {
    std::string id;
    std::vector<FileSpec> files;
};

struct ReleaseWorkspace {
    fs::path releaseRoot;
    fs::path gameDir;
    std::string rev;
    std::unordered_set<std::string> manifestRelPaths;
    std::unordered_map<std::string, std::string> fontSetByEncoding;
    std::vector<ModeSpec> modes;
    std::shared_ptr<StockPackPool> stockPacks = std::make_shared<StockPackPool>();
    DynamicGlyphStore dynGlyphs;

    fs::path revDir() const {
        return releaseRoot / L"releases" / toWide(rev);
    }
    bool hasRelPath(const std::string& rel) const {
        return manifestRelPaths.find(rel) != manifestRelPaths.end();
    }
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
    std::string leftSourceLabel;
    std::string rightRelPath;      // e.g. "zh/base/story/battle/arc_start.txt"
    std::string rightRawBytes;     // exact loaded bytes of target file for lossless span patching
    bool rightFromStock = false;   // true if right side was loaded from Steam .p and saving promotes stock->override
    bool targetWritable = false;
    bool hasBackup = false;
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

// --- Small formatting & JSON helpers ---

inline std::string vnToEditorText(std::string_view s, bool isStorySection) {
    if (!isStorySection) return normalizeLf(s);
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

inline bool parseOrderedJsonBytes(std::string_view raw, OrderedJson& out, std::string& err) {
    try {
        std::string_view sv = stripUtf8BomView(raw);
        out = OrderedJson::parse(sv.data(), sv.data() + sv.size());
        return true;
    } catch (const std::exception& ex) {
        err = std::string("JSON parse error: ") + ex.what();
        return false;
    }
}

inline std::string dumpOrderedJsonBytes(const OrderedJson& doc) {
    std::string text = doc.dump(2, ' ', false, nlohmann::json::error_handler_t::strict);
    text.push_back('\n');
    return text;
}

inline std::string encodingForNewOverride(const std::string& lang, FileSchema schema) {
    if (schema == FileSchema::CodepageIni) {
        if (lang == "zh") return "cp936-ui";
        if (lang == "kor") return "cp949-ui";
        if (lang == "rus") return "cp1251-ui";
        if (lang == "fra" || lang == "spa") return "cp1252-ui";
        return "cp932";
    }
    if (schema == FileSchema::NativeScriptTxt || schema == FileSchema::CommandListTxt) {
        if (lang == "zh") return "bitmap-zh";
        if (lang == "kor") return "bitmap-kor";
        if (lang == "rus") return "bitmap-rus";
        if (lang == "fra") return "bitmap-fra";
        if (lang == "spa") return "bitmap-spa";
        return "bitmap-stock";
    }
    return "utf8";
}

// --- Release workspace loader & dynamic 11-mode catalog builder ---

inline bool loadReleaseWorkspace(const fs::path& releaseRootIn,
                                 ReleaseWorkspace& out,
                                 std::string& err) {
    fs::path releaseRoot = normalizeReleaseRoot(releaseRootIn);
    if (releaseRoot.empty()) {
        err = "Invalid game/mod folder (missing MBAACC_CN/active.json & releases/)";
        return false;
    }

    ReleaseWorkspace ws;
    ws.stockPacks = out.stockPacks ? out.stockPacks : std::make_shared<StockPackPool>();
    ws.releaseRoot = releaseRoot;
    ws.gameDir = detectGameDirFromRelease(releaseRoot);
    if (!ws.gameDir.empty()) {
        ws.stockPacks->setGameDir(ws.gameDir);
    }

    fs::path manifestPath;
    if (!readActiveReleaseInfo(releaseRoot, ws.rev, manifestPath, err)) return false;

    std::string raw;
    if (!readAllBytes(manifestPath, raw, err)) return false;

    CanonicalJson m;
    try {
        m = CanonicalJson::parse(raw);
    } catch (const std::exception& ex) {
        err = std::string("manifest.json parse error: ") + ex.what();
        return false;
    }
    if (!m.is_object() || !m.contains("files") || !m["files"].is_array()) {
        err = "manifest.json missing files array";
        return false;
    }

    struct SubInfo {
        std::string subRel;
        std::string container;
        std::string origJpn;
        std::string origEng;
        std::vector<std::string> allowedModes;
    };

    auto collectSub = [&](std::map<std::string, SubInfo>& bucket,
                          const std::string& subRel,
                          const CanonicalJson& rec,
                          const std::string& lang) {
        auto& si = bucket[subRel];
        si.subRel = subRel;
        std::string cont = rec.value("container", "");
        std::string orig = rec.value("original_entry", "");
        if (si.container.empty() && !cont.empty()) si.container = cont;
        if (!orig.empty()) {
            if (lang == "jpn" || lang == "zh" || lang == "kor") {
                if (si.origJpn.empty()) si.origJpn = orig;
            } else {
                if (si.origEng.empty()) si.origEng = orig;
            }
        }
        if (si.allowedModes.empty() && rec.contains("allowed_modes") && rec["allowed_modes"].is_array()) {
            for (const auto& am : rec["allowed_modes"]) {
                if (am.is_string()) si.allowedModes.push_back(am.get<std::string>());
            }
        }
    };

    std::map<std::string, SubInfo> h12Ch, bossTxt, mbacTxt, reactTxt, vsTxt, baseStoryTxt, baseMoveTxt, baseIni;
    std::set<std::string> specialJsons;
    std::set<std::string> dramaLadies, dramaPyramid, dramaRadio;

    for (const auto& f : m["files"]) {
        if (!f.is_object()) continue;
        std::string rel = f.value("rel_path", "");
        std::string lang = f.value("lang", "");
        std::string enc = f.value("encoding", "");
        std::string fsid = f.value("font_set_id", "");
        ws.manifestRelPaths.insert(rel);
        if (!enc.empty() && !fsid.empty() && ws.fontSetByEncoding.find(enc) == ws.fontSetByEncoding.end()) {
            ws.fontSetByEncoding[enc] = fsid;
        }

        if (lang == "common") {
            if (rel.rfind("common/special/", 0) == 0 && rel.size() > 5 &&
                rel.compare(rel.size() - 5, 5, ".json") == 0 &&
                rel != "common/special/scenario_bindings.json") {
                specialJsons.insert(rel);
            }
            continue;
        }

        size_t slash = rel.find('/');
        if (slash == std::string::npos) continue;
        std::string sub = rel.substr(slash + 1);

        if (sub.rfind("heroine12/chapters/", 0) == 0 && sub.size() > 5 && sub.compare(sub.size() - 5, 5, ".json") == 0) {
            collectSub(h12Ch, sub, f, lang);
        } else if (sub.rfind("drama/chapters/ladies/", 0) == 0 && sub.compare(sub.size() - 5, 5, ".json") == 0) {
            dramaLadies.insert(sub);
        } else if (sub.rfind("drama/chapters/pyramid/", 0) == 0 && sub.compare(sub.size() - 5, 5, ".json") == 0) {
            dramaPyramid.insert(sub);
        } else if (sub.rfind("drama/chapters/radio/", 0) == 0 && sub.compare(sub.size() - 5, 5, ".json") == 0) {
            dramaRadio.insert(sub);
        } else if (sub.rfind("boss_rush/scripts/", 0) == 0 && sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(bossTxt, sub, f, lang);
        } else if (sub.rfind("mbac/scripts/", 0) == 0 && sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(mbacTxt, sub, f, lang);
        } else if (sub.rfind("react/scripts/", 0) == 0 && sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(reactTxt, sub, f, lang);
        } else if (sub.rfind("vs/", 0) == 0 && sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(vsTxt, sub, f, lang);
        } else if ((sub.rfind("base/story/battle/", 0) == 0 || sub.rfind("base/eboss/story/battle/", 0) == 0) &&
                   sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(baseStoryTxt, sub, f, lang);
        } else if ((sub.rfind("base/grp/command/com_txt/", 0) == 0 || sub.rfind("base/eboss/grp/command/com_txt/", 0) == 0) &&
                   sub.compare(sub.size() - 4, 4, ".txt") == 0) {
            collectSub(baseMoveTxt, sub, f, lang);
        } else if (sub.rfind("base/", 0) == 0 && sub.size() > 4 && sub.compare(sub.size() - 4, 4, ".ini") == 0) {
            collectSub(baseIni, sub, f, lang);
        }
    }

    auto baseName = [](const std::string& p) -> std::string {
        size_t s = p.rfind('/');
        return (s == std::string::npos) ? p : p.substr(s + 1);
    };
    auto makeLowerPath = [](std::string s) {
        for (char& c : s) c = asciiLowerChar(c);
        return s;
    };

    // 1. Heroine 12
    {
        ModeSpec mode{"heroine12", {}};
        for (const auto& [sub, _] : h12Ch) {
            std::string fn = baseName(sub);
            std::string stem = fn.substr(0, fn.size() - 5);
            mode.files.push_back({"heroine12", "ch" + stem, "ch" + stem + " (" + fn + ")",
                                  FileSchema::Heroine12Chapter, WrapRuleKind::Heroine12, sub});
        }
        mode.files.push_back({"heroine12", "manifest", "manifest.json (UI / Hub / Previews)",
                              FileSchema::Heroine12Manifest, WrapRuleKind::UiAndMenu, "heroine12/manifest.json"});
        ws.modes.push_back(std::move(mode));
    }

    // 2. Visual Novel (VN)
    {
        ModeSpec mode{"vn", {}};
        mode.files.push_back({"vn", "story", "story.json (Main Story / Choices / Titles)",
                              FileSchema::VnStoryJson, WrapRuleKind::VnStory, "vn/story.json"});
        mode.files.push_back({"vn", "text", "text.json (Story Overrides)",
                              FileSchema::VnTextJson, WrapRuleKind::VnStory, "vn/text.json"});
        mode.files.push_back({"vn", "prologue", "prologue/story.json (Prologue)",
                              FileSchema::VnStoryJson, WrapRuleKind::VnStory, "vn/prologue/story.json"});
        mode.files.push_back({"vn", "ui", "ui.json (UI / Speakers / Credits)",
                              FileSchema::VnUiJson, WrapRuleKind::VnMeta, "vn/ui.json"});
        ws.modes.push_back(std::move(mode));
    }

    // 3. Drama & Radio
    {
        ModeSpec mode{"drama", {}};
        mode.files.push_back({"drama", "drama_menu", "drama_menu.json (Menu Labels & Hints)",
                              FileSchema::DramaMenuJson, WrapRuleKind::UiAndMenu, "drama/drama_menu.json"});
        mode.files.push_back({"drama", "library", "library.json (Albums / Speakers / UI)",
                              FileSchema::DramaLibraryJson, WrapRuleKind::UiAndMenu, "drama/library.json"});
        for (const auto& sub : dramaLadies) {
            std::string stem = baseName(sub); stem = stem.substr(0, stem.size() - 5);
            mode.files.push_back({"drama", "ladies_" + stem, "Ladies in the water — Track " + stem,
                                  FileSchema::DramaChapterJson, WrapRuleKind::DramaCue, sub});
        }
        for (const auto& sub : dramaPyramid) {
            std::string stem = baseName(sub); stem = stem.substr(0, stem.size() - 5);
            mode.files.push_back({"drama", "pyramid_" + stem, "Back Alley Pyramid Night — Track " + stem,
                                  FileSchema::DramaChapterJson, WrapRuleKind::DramaCue, sub});
        }
        for (const auto& sub : dramaRadio) {
            std::string stem = baseName(sub); stem = stem.substr(0, stem.size() - 5);
            mode.files.push_back({"drama", "radio_" + stem, "Back Alley Radio — Ep " + stem + " (Subtitles & Comments)",
                                  FileSchema::DramaChapterJson, WrapRuleKind::DramaCue, sub});
        }
        ws.modes.push_back(std::move(mode));
    }

    auto pushTxtMode = [&](const std::string& modeId,
                           const std::map<std::string, SubInfo>& bucket,
                           FileSchema schema,
                           WrapRuleKind defaultRule,
                           const std::string& routeMode) {
        ModeSpec mode{modeId, {}};
        for (const auto& [sub, si] : bucket) {
            std::string fn = baseName(sub);
            std::string fid = sub;
            std::replace(fid.begin(), fid.end(), '/', '_');
            WrapRuleKind r = defaultRule;
            if (schema == FileSchema::NativeScriptTxt && fn.size() >= 8 &&
                toLowerAscii(fn.substr(fn.size() - 8)) == "_win.txt") {
                r = WrapRuleKind::WinQuote;
            }
            FileSpec fsSpec{};
            fsSpec.modeId = modeId;
            fsSpec.fileId = fid;
            fsSpec.displayName = (sub.find("/eboss/") != std::string::npos) ? ("[E-Boss] " + fn) : fn;
            fsSpec.schema = schema;
            fsSpec.rule = r;
            fsSpec.subRel = sub;
            fsSpec.stockContainer = si.container;
            fsSpec.stockEntryJpn = si.origJpn;
            fsSpec.stockEntryEng = si.origEng;
            fsSpec.routeMode = routeMode;
            fsSpec.routeVPathJpn = makeLowerPath(si.origJpn);
            fsSpec.routeVPathEng = makeLowerPath(si.origEng);
            fsSpec.allowedModes = si.allowedModes;
            mode.files.push_back(std::move(fsSpec));
        }
        ws.modes.push_back(std::move(mode));
    };

    // 4. Boss Rush
    pushTxtMode("boss_rush", bossTxt, FileSchema::NativeScriptTxt, WrapRuleKind::ArcadeDialogue, "boss_rush");
    // 5. MBAC Arcade
    pushTxtMode("mbac", mbacTxt, FileSchema::NativeScriptTxt, WrapRuleKind::ArcadeDialogue, "mbac");
    // 6. Re-ACT Arcade / Endings / Wins
    pushTxtMode("react", reactTxt, FileSchema::NativeScriptTxt, WrapRuleKind::ArcadeDialogue, "react");
    // 7. Merged VS Win Quotes
    pushTxtMode("vs", vsTxt, FileSchema::NativeScriptTxt, WrapRuleKind::WinQuote, "vs");
    // 8. AACC Base Story & Battle Wins
    pushTxtMode("base_story", baseStoryTxt, FileSchema::NativeScriptTxt, WrapRuleKind::ArcadeDialogue, "base");
    // 9. Move Lists (Command Lists)
    pushTxtMode("base_moves", baseMoveTxt, FileSchema::CommandListTxt, WrapRuleKind::UiAndMenu, "base");
    // 10. System / Menu Info / Training INIs
    pushTxtMode("base_ini", baseIni, FileSchema::CodepageIni, WrapRuleKind::UiAndMenu, "base");

    // 11. Special & Gallery Catalogs
    {
        ModeSpec mode{"special", {}};
        for (const auto& rel : specialJsons) {
            std::string fn = baseName(rel);
            FileSpec fsSpec{};
            fsSpec.modeId = "special";
            fsSpec.fileId = fn.substr(0, fn.size() - 5);
            fsSpec.displayName = fn;
            fsSpec.schema = FileSchema::SpecialCatalogJson;
            fsSpec.rule = WrapRuleKind::UiAndMenu;
            fsSpec.subRel = rel;
            fsSpec.isCommonFile = true;
            mode.files.push_back(std::move(fsSpec));
        }
        ws.modes.push_back(std::move(mode));
    }

    ws.dynGlyphs.load(releaseRoot);
    out = std::move(ws);
    return true;
}

// --- Read raw bytes for a FileSpec in a given language (release file OR Steam stock .p fallback) ---

inline bool loadFileBytesForLang(const ReleaseWorkspace& ws,
                                 const FileSpec& spec,
                                 const std::string& lang,
                                 std::string& outBytes,
                                 std::string& outRelPath,
                                 std::string& outSourceLabel,
                                 bool& outFromStock,
                                 std::string& err) {
    outBytes.clear();
    outFromStock = false;
    if (spec.isCommonFile) {
        outRelPath = spec.subRel;
        fs::path p = ws.revDir() / toWide(outRelPath);
        if (!isRegularFileSafe(p)) {
            err = "Missing release file: " + outRelPath;
            return false;
        }
        outSourceLabel = outRelPath;
        return readAllBytes(p, outBytes, err);
    }

    outRelPath = lang + "/" + spec.subRel;
    fs::path p = ws.revDir() / toWide(outRelPath);
    if (ws.hasRelPath(outRelPath) && isRegularFileSafe(p)) {
        outSourceLabel = outRelPath;
        return readAllBytes(p, outBytes, err);
    }

    // Fallback to Steam stock .p archive for jpn / eng base files
    if (ws.stockPacks && !ws.gameDir.empty() && (lang == "jpn" || lang == "eng")) {
        std::vector<std::string> cands;
        const std::string& primary = (lang == "eng") ? spec.stockEntryEng : spec.stockEntryJpn;
        const std::string& secondary = (lang == "eng") ? spec.stockEntryJpn : spec.stockEntryEng;
        if (!primary.empty()) cands.push_back(primary);
        if (!secondary.empty()) {
            std::string swapped = (lang == "eng")
                ? replaceAll(secondary, "/jpn/", "/eng/")
                : replaceAll(secondary, "/eng/", "/jpn/");
            if (swapped != primary) cands.push_back(swapped);
            if (secondary != primary && secondary != swapped) cands.push_back(secondary);
        }
        for (const auto& entry : cands) {
            std::string usedCont = spec.stockContainer;
            bool ok = !spec.stockContainer.empty()
                ? ws.stockPacks->readFromContainer(spec.stockContainer, entry, outBytes)
                : ws.stockPacks->findAndRead(entry, outBytes, usedCont);
            if (!ok && !spec.stockContainer.empty()) {
                ok = ws.stockPacks->findAndRead(entry, outBytes, usedCont);
            }
            if (ok && !outBytes.empty()) {
                outFromStock = true;
                outSourceLabel = usedCont + " : " + entry;
                return true;
            }
        }
    }

    err = "File not present for language [" + lang + "]: " + outRelPath;
    return false;
}

// --- Schema extractors (returns ordered key -> (text, meta, rule)) ---

struct ExtractedRow {
    std::string key;
    std::string text;
    EntryMeta meta;
    WrapRuleKind rule = WrapRuleKind::ArcadeDialogue;
};

inline bool isAllSevenLangDict(const OrderedJson& obj) {
    if (!obj.is_object() || obj.size() < 7) return false;
    return obj.contains("jpn") && obj.contains("eng") && obj.contains("zh") &&
           obj.contains("kor") && obj.contains("rus") && obj.contains("fra") && obj.contains("spa");
}

inline void collectSpecialLangEntries(const OrderedJson& node,
                                      const std::string& path,
                                      const std::string& leftLang,
                                      const std::string& rightLang,
                                      std::vector<std::tuple<std::string, std::string, std::string>>& out) {
    if (isAllSevenLangDict(node)) {
        const auto& lv = node.at(leftLang);
        const auto& rv = node.at(rightLang);
        if (lv.is_string() && rv.is_string()) {
            out.emplace_back(path, normalizeLf(lv.get_ref<const std::string&>()),
                             normalizeLf(rv.get_ref<const std::string&>()));
        } else if (lv.is_array() && rv.is_array()) {
            size_t n = (std::max)(lv.size(), rv.size());
            for (size_t i = 0; i < n; ++i) {
                std::string lt = (i < lv.size() && lv[i].is_string()) ? normalizeLf(lv[i].get_ref<const std::string&>()) : "";
                std::string rt = (i < rv.size() && rv[i].is_string()) ? normalizeLf(rv[i].get_ref<const std::string&>()) : "";
                out.emplace_back(path + "[" + std::to_string(i) + "]", std::move(lt), std::move(rt));
            }
        }
        return;
    }
    if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            std::string kp = path.empty() ? it.key() : (path + "." + it.key());
            collectSpecialLangEntries(it.value(), kp, leftLang, rightLang, out);
        }
    } else if (node.is_array()) {
        for (size_t i = 0; i < node.size(); ++i) {
            std::string seg = "[" + std::to_string(i) + "]";
            if (node[i].is_object() && node[i].contains("id") && node[i]["id"].is_string()) {
                seg = "[" + node[i]["id"].get_ref<const std::string&>() + "]";
            } else if (node[i].is_object() && node[i].contains("key") && node[i]["key"].is_string()) {
                seg = "[" + node[i]["key"].get_ref<const std::string&>() + "]";
            }
            collectSpecialLangEntries(node[i], path + seg, leftLang, rightLang, out);
        }
    }
}

inline void applySpecialLangEntries(OrderedJson& node,
                                    const std::string& path,
                                    const std::string& rightLang,
                                    const std::unordered_map<std::string, std::string>& edits) {
    if (isAllSevenLangDict(node)) {
        auto& rv = node.at(rightLang);
        if (rv.is_string()) {
            auto it = edits.find(path);
            if (it != edits.end()) rv = it->second;
        } else if (rv.is_array()) {
            for (size_t i = 0; i < rv.size(); ++i) {
                auto it = edits.find(path + "[" + std::to_string(i) + "]");
                if (it != edits.end() && rv[i].is_string()) rv[i] = it->second;
            }
        }
        return;
    }
    if (node.is_object()) {
        for (auto it = node.begin(); it != node.end(); ++it) {
            std::string kp = path.empty() ? it.key() : (path + "." + it.key());
            applySpecialLangEntries(it.value(), kp, rightLang, edits);
        }
    } else if (node.is_array()) {
        for (size_t i = 0; i < node.size(); ++i) {
            std::string seg = "[" + std::to_string(i) + "]";
            if (node[i].is_object() && node[i].contains("id") && node[i]["id"].is_string()) {
                seg = "[" + node[i]["id"].get_ref<const std::string&>() + "]";
            } else if (node[i].is_object() && node[i].contains("key") && node[i]["key"].is_string()) {
                seg = "[" + node[i]["key"].get_ref<const std::string&>() + "]";
            }
            applySpecialLangEntries(node[i], path + seg, rightLang, edits);
        }
    }
}

inline bool extractRowsFromBytes(const ReleaseWorkspace& ws,
                                 const FileSpec& spec,
                                 const std::string& lang,
                                 std::string_view rawBytes,
                                 std::vector<ExtractedRow>& out,
                                 std::string& err) {
    out.clear();
    switch (spec.schema) {
    case FileSchema::Heroine12Chapter: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        std::unordered_map<int, std::vector<int>> pcCuts;
        if (j.contains("text_cues") && j["text_cues"].is_array()) {
            for (const auto& cue : j["text_cues"]) {
                if (cue.is_object() && cue.contains("pc") && cue["pc"].is_number_integer()) {
                    int pc = cue["pc"].get<int>();
                    if (cue.contains("cuts") && cue["cuts"].is_array()) {
                        auto& vec = pcCuts[pc];
                        for (const auto& c : cue["cuts"]) {
                            if (c.is_array() && c.size() >= 2 && c[1].is_number_integer()) {
                                vec.push_back(c[1].get<int>());
                            } else if (c.is_number_integer()) {
                                vec.push_back(c.get<int>());
                            }
                        }
                    }
                }
            }
        }
        if (!j.contains("script") || !j["script"].is_array()) {
            err = "Heroine12 chapter missing script array";
            return false;
        }
        const auto& sc = j["script"];
        for (size_t i = 0; i < sc.size(); ++i) {
            const auto& item = sc[i];
            if (!item.is_object() || item.value("name", "") != "text") continue;
            if (!item.contains("vars") || !item["vars"].is_object()) continue;
            const auto& vars = item["vars"];
            if (!vars.contains("text") || !vars["text"].is_object()) continue;
            const auto& tv = vars["text"];
            if (!tv.contains("val") || !tv["val"].is_string()) continue;
            EntryMeta m;
            auto cit = pcCuts.find(static_cast<int>(i));
            if (cit != pcCuts.end()) m.cutOffsets = cit->second;
            out.push_back({"pc:" + std::to_string(i), normalizeLf(tv["val"].get_ref<const std::string&>()),
                           std::move(m), WrapRuleKind::Heroine12});
        }
        return true;
    }

    case FileSchema::Heroine12Manifest: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        auto pushStr = [&](const std::string& k, const OrderedJson& v) {
            if (v.is_string()) out.push_back({k, normalizeLf(v.get_ref<const std::string&>()), EntryMeta{}, WrapRuleKind::UiAndMenu});
        };
        if (j.contains("title")) pushStr("title", j["title"]);
        if (j.contains("subtitle")) pushStr("subtitle", j["subtitle"]);
        if (j.contains("top_prologue") && j["top_prologue"].is_array()) {
            for (size_t i = 0; i < j["top_prologue"].size(); ++i)
                pushStr("top_prologue[" + std::to_string(i) + "]", j["top_prologue"][i]);
        }
        if (j.contains("palaces") && j["palaces"].is_array()) {
            for (size_t i = 0; i < j["palaces"].size(); ++i) {
                const auto& p = j["palaces"][i];
                if (!p.is_object()) continue;
                std::string pfx = "palaces[" + std::to_string(i) + "].";
                for (const char* fld : {"zodiac", "name", "boss", "ep_title", "ep_sub"}) {
                    if (p.contains(fld)) pushStr(pfx + fld, p[fld]);
                }
            }
        }
        if (j.contains("story_paragraphs") && j["story_paragraphs"].is_array()) {
            for (size_t i = 0; i < j["story_paragraphs"].size(); ++i) {
                if (j["story_paragraphs"][i].is_object() && j["story_paragraphs"][i].contains("text"))
                    pushStr("story_paragraphs[" + std::to_string(i) + "].text", j["story_paragraphs"][i]["text"]);
            }
        }
        if (j.contains("emb_display_names") && j["emb_display_names"].is_object()) {
            for (auto it = j["emb_display_names"].begin(); it != j["emb_display_names"].end(); ++it)
                pushStr("emb_display_names." + it.key(), it.value());
        }
        if (j.contains("yokoku_subtitles") && j["yokoku_subtitles"].is_object()) {
            for (auto it = j["yokoku_subtitles"].begin(); it != j["yokoku_subtitles"].end(); ++it) {
                if (!it.value().is_array()) continue;
                for (size_t i = 0; i < it.value().size(); ++i) {
                    const auto& cue = it.value()[i];
                    if (!cue.is_object()) continue;
                    for (auto cit = cue.begin(); cit != cue.end(); ++cit) {
                        if (cit.key() != "t" && cit.value().is_string()) {
                            pushStr("yokoku." + it.key() + "[" + std::to_string(i) + "]", cit.value());
                            break;
                        }
                    }
                }
            }
        }
        if (j.contains("ui") && j["ui"].is_object()) {
            for (auto it = j["ui"].begin(); it != j["ui"].end(); ++it)
                pushStr("ui." + it.key(), it.value());
        }
        return true;
    }

    case FileSchema::VnStoryJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        if (!j.contains("instructions") || !j["instructions"].is_array()) {
            err = "VN story.json missing instructions";
            return false;
        }
        const auto& ins = j["instructions"];
        std::unordered_map<std::string, int> keySeen;
        auto uniqueKey = [&](std::string k) {
            int c = ++keySeen[k];
            return (c == 1) ? k : (k + "#" + std::to_string(c));
        };
        for (size_t i = 0; i < ins.size(); ++i) {
            const auto& row = ins[i];
            if (!row.is_array() || row.empty() || !row[0].is_string()) continue;
            const std::string& op = row[0].get_ref<const std::string&>();
            if (op == "page" && row.size() >= 5 && row[1].is_string() && row[4].is_string()) {
                std::string k = uniqueKey("page:" + row[1].get_ref<const std::string&>());
                out.push_back({std::move(k), vnToEditorText(row[4].get_ref<const std::string&>(), true),
                               EntryMeta{}, WrapRuleKind::VnStory});
            } else if (op == "choice" && row.size() >= 4 && row[1].is_string() && row[2].is_string() && row[3].is_string()) {
                std::string k = uniqueKey("choice:" + row[1].get_ref<const std::string&>() + ":" + row[2].get_ref<const std::string&>());
                out.push_back({std::move(k), normalizeLf(row[3].get_ref<const std::string&>()),
                               EntryMeta{}, WrapRuleKind::VnMeta});
            } else if (op == "chapter-title" && row.size() >= 3 && row[1].is_string() && row[2].is_string()) {
                std::string k = uniqueKey("chapter-title:" + row[1].get_ref<const std::string&>());
                out.push_back({std::move(k), normalizeLf(row[2].get_ref<const std::string&>()),
                               EntryMeta{}, WrapRuleKind::VnMeta});
            } else if (op == "ending-title" && row.size() >= 3 && row[1].is_string() && row[2].is_string()) {
                std::string id = row[1].get_ref<const std::string&>();
                out.push_back({uniqueKey("ending-title:" + id), normalizeLf(row[2].get_ref<const std::string&>()),
                               EntryMeta{}, WrapRuleKind::VnMeta});
                if (row.size() >= 4 && row[3].is_string() && !row[3].get_ref<const std::string&>().empty()) {
                    out.push_back({uniqueKey("ending-sub:" + id), normalizeLf(row[3].get_ref<const std::string&>()),
                                   EntryMeta{}, WrapRuleKind::VnMeta});
                }
            }
        }
        return true;
    }

    case FileSchema::VnTextJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        if (!j.is_object()) { err = "VN text.json not an object"; return false; }
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (it.value().is_string()) {
                out.push_back({it.key(), vnToEditorText(it.value().get_ref<const std::string&>(), true),
                               EntryMeta{}, WrapRuleKind::VnStory});
            }
        }
        return true;
    }

    case FileSchema::VnUiJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        for (const char* sec : {"ui", "speakers", "credits"}) {
            if (j.contains(sec) && j[sec].is_object()) {
                for (auto it = j[sec].begin(); it != j[sec].end(); ++it) {
                    if (it.value().is_string()) {
                        out.push_back({std::string(sec) + "." + it.key(),
                                       normalizeLf(it.value().get_ref<const std::string&>()),
                                       EntryMeta{}, WrapRuleKind::VnMeta});
                    }
                }
            }
        }
        return true;
    }

    case FileSchema::DramaMenuJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        for (const char* sec : {"labels", "hints"}) {
            if (j.contains(sec) && j[sec].is_object()) {
                for (auto it = j[sec].begin(); it != j[sec].end(); ++it) {
                    if (it.value().is_string()) {
                        out.push_back({std::string(sec) + "." + it.key(),
                                       normalizeLf(it.value().get_ref<const std::string&>()),
                                       EntryMeta{}, WrapRuleKind::UiAndMenu});
                    }
                }
            }
        }
        return true;
    }

    case FileSchema::DramaLibraryJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        if (j.contains("speakers") && j["speakers"].is_object()) {
            for (auto it = j["speakers"].begin(); it != j["speakers"].end(); ++it) {
                if (it.value().is_object() && it.value().contains("name") && it.value()["name"].is_string()) {
                    out.push_back({"speakers." + it.key(), normalizeLf(it.value()["name"].get_ref<const std::string&>()),
                                   EntryMeta{}, WrapRuleKind::UiAndMenu});
                }
            }
        }
        if (j.contains("ui") && j["ui"].is_object()) {
            for (auto it = j["ui"].begin(); it != j["ui"].end(); ++it) {
                if (it.value().is_string()) {
                    out.push_back({"ui." + it.key(), normalizeLf(it.value().get_ref<const std::string&>()),
                                   EntryMeta{}, WrapRuleKind::UiAndMenu});
                }
            }
        }
        if (j.contains("albums") && j["albums"].is_array()) {
            for (size_t i = 0; i < j["albums"].size(); ++i) {
                const auto& a = j["albums"][i];
                if (!a.is_object()) continue;
                std::string aid = a.value("id", std::to_string(i));
                if (a.contains("title") && a["title"].is_string())
                    out.push_back({"album." + aid + ".title", normalizeLf(a["title"].get_ref<const std::string&>()),
                                   EntryMeta{}, WrapRuleKind::UiAndMenu});
                if (a.contains("chapters") && a["chapters"].is_array()) {
                    for (size_t c = 0; c < a["chapters"].size(); ++c) {
                        const auto& ch = a["chapters"][c];
                        if (ch.is_object() && ch.contains("title") && ch["title"].is_string()) {
                            std::string cid = ch.value("id", std::to_string(c));
                            out.push_back({"album." + aid + ".ch." + cid,
                                           normalizeLf(ch["title"].get_ref<const std::string&>()),
                                           EntryMeta{}, WrapRuleKind::UiAndMenu});
                        }
                    }
                }
            }
        }
        if (j.contains("videos") && j["videos"].is_array()) {
            for (size_t i = 0; i < j["videos"].size(); ++i) {
                const auto& v = j["videos"][i];
                if (v.is_object() && v.contains("title") && v["title"].is_string()) {
                    std::string vid = v.value("id", std::to_string(i));
                    out.push_back({"video." + vid + ".title", normalizeLf(v["title"].get_ref<const std::string&>()),
                                   EntryMeta{}, WrapRuleKind::UiAndMenu});
                }
            }
        }
        return true;
    }

    case FileSchema::DramaChapterJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(rawBytes, j, err)) return false;
        // Load shared timing/nameplate metadata from common/<subRel>
        OrderedJson commonJ;
        std::string commonRaw, cerr;
        fs::path commonPath = ws.revDir() / toWide("common/" + spec.subRel);
        if (isRegularFileSafe(commonPath) && readAllBytes(commonPath, commonRaw, cerr)) {
            parseOrderedJsonBytes(commonRaw, commonJ, cerr);
        }
        if (j.contains("cues") && j["cues"].is_array()) {
            const auto& cues = j["cues"];
            const bool hasCommonCues = commonJ.is_object() && commonJ.contains("cues") && commonJ["cues"].is_array();
            for (size_t i = 0; i < cues.size(); ++i) {
                if (!cues[i].is_object() || !cues[i].contains("text") || !cues[i]["text"].is_string()) continue;
                EntryMeta m;
                if (hasCommonCues && i < commonJ["cues"].size() && commonJ["cues"][i].is_object()) {
                    const auto& cc = commonJ["cues"][i];
                    m.startMs = cc.value("start_ms", -1);
                    m.endMs = cc.value("end_ms", -1);
                    m.speaker = cc.value("nameplate", "");
                }
                char kbuf[32];
                snprintf(kbuf, sizeof(kbuf), "cue:%04zu", i + 1);
                out.push_back({kbuf, normalizeLf(cues[i]["text"].get_ref<const std::string&>()),
                               std::move(m), WrapRuleKind::DramaCue});
            }
        }
        if (j.contains("comments") && j["comments"].is_array()) {
            const auto& comms = j["comments"];
            for (size_t i = 0; i < comms.size(); ++i) {
                if (!comms[i].is_object() || !comms[i].contains("text") || !comms[i]["text"].is_string()) continue;
                char kbuf[32];
                snprintf(kbuf, sizeof(kbuf), "comment:%03zu", i + 1);
                out.push_back({kbuf, normalizeLf(comms[i]["text"].get_ref<const std::string&>()),
                               EntryMeta{}, WrapRuleKind::DramaComment});
            }
        }
        if (j.contains("sign") && j["sign"].is_string()) {
            out.push_back({"sign", normalizeLf(j["sign"].get_ref<const std::string&>()),
                           EntryMeta{}, WrapRuleKind::UiAndMenu});
        }
        return true;
    }

    case FileSchema::NativeScriptTxt: {
        auto spans = scanRawScriptSpans(spec.subRel, rawBytes);
        for (const auto& sp : spans) {
            const bool isWin = (sp.kind == "WIN");
            const bool isXm = (sp.kind == "XM");
            EntryMeta m;
            m.speaker = sp.voice;
            m.isWin = isWin;
            m.isEnding = isXm;
            WrapRuleKind r = isWin ? WrapRuleKind::WinQuote : (isXm ? WrapRuleKind::ReactEnding : WrapRuleKind::ArcadeDialogue);
            std::string txt = decodeBitmapBytes(lang, rawBytes.substr(sp.begin, sp.end - sp.begin), &ws.dynGlyphs, isWin);
            out.push_back({sp.key, std::move(txt), std::move(m), r});
        }
        return true;
    }

    case FileSchema::CommandListTxt: {
        auto spans = scanCommandListSpans(rawBytes);
        std::unordered_map<std::string, int> seen;
        for (const auto& sp : spans) {
            int c = ++seen[sp.key];
            std::string k = (c == 1) ? sp.key : (sp.key + "#" + std::to_string(c));
            std::string txt = decodeBitmapBytes(lang, rawBytes.substr(sp.begin, sp.end - sp.begin), &ws.dynGlyphs, false);
            out.push_back({std::move(k), std::move(txt), EntryMeta{}, WrapRuleKind::UiAndMenu});
        }
        return true;
    }

    case FileSchema::CodepageIni: {
        auto entries = parseCodepageIni(lang, rawBytes);
        for (auto& e : entries) {
            out.push_back({std::move(e.key), std::move(e.utf8Value), EntryMeta{}, WrapRuleKind::UiAndMenu});
        }
        return true;
    }

    case FileSchema::SpecialCatalogJson:
        return true; // handled directly in loadDocument()
    }
    return false;
}

// --- Load full side-by-side document from ReleaseWorkspace ---

inline bool loadDocument(const ReleaseWorkspace& ws,
                         const FileSpec& spec,
                         const std::string& leftLang,
                         const std::string& rightLang,
                         LoadedDocument& out,
                         std::string& err,
                         UiLang ui = UiLang::Zh) {
    out = LoadedDocument{};
    out.spec = spec;
    out.leftLang = leftLang;
    out.rightLang = rightLang;

    if (spec.schema == FileSchema::SpecialCatalogJson) {
        std::string raw, relPath, srcLbl;
        bool fromStock = false;
        if (!loadFileBytesForLang(ws, spec, rightLang, raw, relPath, srcLbl, fromStock, err)) return false;
        OrderedJson j;
        if (!parseOrderedJsonBytes(raw, j, err)) return false;
        std::vector<std::tuple<std::string, std::string, std::string>> pairs;
        collectSpecialLangEntries(j, "", leftLang, rightLang, pairs);
        out.leftSourceLabel = srcLbl + " [" + leftLang + "]";
        out.rightRelPath = relPath;
        out.rightRawBytes = std::move(raw);
        out.targetWritable = true;
        out.hasBackup = isRegularFileSafe(releaseBackupPath(ws.releaseRoot, relPath));
        out.entries.reserve(pairs.size());
        for (auto& [k, lt, rt] : pairs) {
            TextEntry te;
            te.key = std::move(k);
            te.refText = std::move(lt);
            te.origTarget = rt;
            te.targetText = std::move(rt);
            te.effectiveRule = WrapRuleKind::UiAndMenu;
            te.validation = validateEntry(te.effectiveRule, rightLang, te.refText, te.targetText, te.meta, ui);
            out.keyToIndex[te.key] = out.entries.size();
            out.entries.push_back(std::move(te));
        }
        return true;
    }

    // Load left (reference) and right (target)
    std::string leftRaw, leftRel, leftErr;
    bool leftStock = false;
    bool hasLeft = loadFileBytesForLang(ws, spec, leftLang, leftRaw, leftRel, out.leftSourceLabel, leftStock, leftErr);

    std::string rightRaw, rightSrcLbl, rightErr;
    bool hasRight = loadFileBytesForLang(ws, spec, rightLang, rightRaw, out.rightRelPath, rightSrcLbl, out.rightFromStock, rightErr);

    if (!hasLeft && !hasRight) {
        err = rightErr;
        return false;
    }

    std::vector<ExtractedRow> leftRows, rightRows;
    if (hasLeft) {
        std::string lerr;
        if (!extractRowsFromBytes(ws, spec, leftLang, leftRaw, leftRows, lerr)) {
            hasLeft = false;
        }
    }
    if (hasRight) {
        if (!extractRowsFromBytes(ws, spec, rightLang, rightRaw, rightRows, err)) {
            return false;
        }
        out.rightRawBytes = std::move(rightRaw);
        out.targetWritable = true;
        out.hasBackup = isRegularFileSafe(releaseBackupPath(ws.releaseRoot, out.rightRelPath));
    } else {
        out.targetWritable = false;
        out.targetNoticeKind = TargetNoticeKind::MissingForLang;
        out.targetNotice = getUiStrings(ui).msgFileMissingForLang;
    }

    // Merge left & right rows by key preserving target order (or left order if target missing)
    std::unordered_map<std::string, size_t> leftByKey, rightByKey;
    leftByKey.reserve(leftRows.size());
    for (size_t i = 0; i < leftRows.size(); ++i) leftByKey[leftRows[i].key] = i;
    rightByKey.reserve(rightRows.size());
    for (size_t i = 0; i < rightRows.size(); ++i) rightByKey[rightRows[i].key] = i;

    const auto& primaryRows = hasRight ? rightRows : leftRows;
    out.entries.reserve(primaryRows.size());
    for (const auto& pr : primaryRows) {
        TextEntry te;
        te.key = pr.key;
        auto lit = leftByKey.find(pr.key);
        auto rit = rightByKey.find(pr.key);
        if (lit != leftByKey.end()) te.refText = leftRows[lit->second].text;
        if (rit != rightByKey.end()) {
            te.origTarget = rightRows[rit->second].text;
            te.targetText = te.origTarget;
            te.meta = rightRows[rit->second].meta;
            te.effectiveRule = rightRows[rit->second].rule;
            te.existsInTarget = true;
        } else {
            te.meta = pr.meta;
            te.effectiveRule = pr.rule;
            te.existsInTarget = false;
        }
        if (te.meta.speaker.empty() && lit != leftByKey.end()) te.meta.speaker = leftRows[lit->second].meta.speaker;
        if (te.meta.startMs < 0 && lit != leftByKey.end()) {
            te.meta.startMs = leftRows[lit->second].meta.startMs;
            te.meta.endMs = leftRows[lit->second].meta.endMs;
        }
        te.validation = validateEntry(te.effectiveRule, rightLang, te.refText, te.targetText, te.meta, ui);
        out.keyToIndex[te.key] = out.entries.size();
        out.entries.push_back(std::move(te));
    }
    return true;
}

// --- Serialize an edited LoadedDocument back to exact native bytes ---

inline bool serializeEditedDocument(const LoadedDocument& doc,
                                    FntPatchSession* fntSession,
                                    std::string& outBytes,
                                    std::string& err) {
    std::unordered_map<std::string, std::string> modMap;
    for (const auto& e : doc.entries) {
        if (e.modified) modMap[e.key] = e.targetText;
    }
    if (modMap.empty()) {
        outBytes = doc.rightRawBytes;
        return true;
    }

    switch (doc.spec.schema) {
    case FileSchema::Heroine12Chapter: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        auto& sc = j["script"];
        for (size_t i = 0; i < sc.size(); ++i) {
            auto it = modMap.find("pc:" + std::to_string(i));
            if (it != modMap.end()) {
                sc[i]["vars"]["text"]["val"] = normalizeLf(it->second);
            }
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::Heroine12Manifest: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        auto applyIf = [&](const std::string& k, OrderedJson& v) {
            auto it = modMap.find(k);
            if (it != modMap.end() && v.is_string()) v = normalizeLf(it->second);
        };
        if (j.contains("title")) applyIf("title", j["title"]);
        if (j.contains("subtitle")) applyIf("subtitle", j["subtitle"]);
        if (j.contains("top_prologue") && j["top_prologue"].is_array()) {
            for (size_t i = 0; i < j["top_prologue"].size(); ++i)
                applyIf("top_prologue[" + std::to_string(i) + "]", j["top_prologue"][i]);
        }
        if (j.contains("palaces") && j["palaces"].is_array()) {
            for (size_t i = 0; i < j["palaces"].size(); ++i) {
                auto& p = j["palaces"][i];
                if (!p.is_object()) continue;
                std::string pfx = "palaces[" + std::to_string(i) + "].";
                for (const char* fld : {"zodiac", "name", "boss", "ep_title", "ep_sub"}) {
                    if (p.contains(fld)) applyIf(pfx + fld, p[fld]);
                }
            }
        }
        if (j.contains("story_paragraphs") && j["story_paragraphs"].is_array()) {
            for (size_t i = 0; i < j["story_paragraphs"].size(); ++i) {
                if (j["story_paragraphs"][i].is_object() && j["story_paragraphs"][i].contains("text"))
                    applyIf("story_paragraphs[" + std::to_string(i) + "].text", j["story_paragraphs"][i]["text"]);
            }
        }
        if (j.contains("emb_display_names") && j["emb_display_names"].is_object()) {
            for (auto it = j["emb_display_names"].begin(); it != j["emb_display_names"].end(); ++it)
                applyIf("emb_display_names." + it.key(), it.value());
        }
        if (j.contains("yokoku_subtitles") && j["yokoku_subtitles"].is_object()) {
            for (auto it = j["yokoku_subtitles"].begin(); it != j["yokoku_subtitles"].end(); ++it) {
                if (!it.value().is_array()) continue;
                for (size_t i = 0; i < it.value().size(); ++i) {
                    auto& cue = it.value()[i];
                    if (!cue.is_object()) continue;
                    for (auto cit = cue.begin(); cit != cue.end(); ++cit) {
                        if (cit.key() != "t" && cit.value().is_string()) {
                            applyIf("yokoku." + it.key() + "[" + std::to_string(i) + "]", cit.value());
                            break;
                        }
                    }
                }
            }
        }
        if (j.contains("ui") && j["ui"].is_object()) {
            for (auto it = j["ui"].begin(); it != j["ui"].end(); ++it)
                applyIf("ui." + it.key(), it.value());
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::VnStoryJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        auto& ins = j["instructions"];
        std::unordered_map<std::string, int> keySeen;
        auto uniqueKey = [&](std::string k) {
            int c = ++keySeen[k];
            return (c == 1) ? k : (k + "#" + std::to_string(c));
        };
        for (size_t i = 0; i < ins.size(); ++i) {
            auto& row = ins[i];
            if (!row.is_array() || row.empty() || !row[0].is_string()) continue;
            const std::string& op = row[0].get_ref<const std::string&>();
            if (op == "page" && row.size() >= 5 && row[1].is_string() && row[4].is_string()) {
                auto it = modMap.find(uniqueKey("page:" + row[1].get_ref<const std::string&>()));
                if (it != modMap.end()) row[4] = editorToVnText(it->second, true);
            } else if (op == "choice" && row.size() >= 4 && row[1].is_string() && row[2].is_string() && row[3].is_string()) {
                auto it = modMap.find(uniqueKey("choice:" + row[1].get_ref<const std::string&>() + ":" + row[2].get_ref<const std::string&>()));
                if (it != modMap.end()) row[3] = normalizeLf(it->second);
            } else if (op == "chapter-title" && row.size() >= 3 && row[1].is_string() && row[2].is_string()) {
                auto it = modMap.find(uniqueKey("chapter-title:" + row[1].get_ref<const std::string&>()));
                if (it != modMap.end()) row[2] = normalizeLf(it->second);
            } else if (op == "ending-title" && row.size() >= 3 && row[1].is_string() && row[2].is_string()) {
                std::string id = row[1].get_ref<const std::string&>();
                auto it1 = modMap.find(uniqueKey("ending-title:" + id));
                if (it1 != modMap.end()) row[2] = normalizeLf(it1->second);
                if (row.size() >= 4 && row[3].is_string() && !row[3].get_ref<const std::string&>().empty()) {
                    auto it2 = modMap.find(uniqueKey("ending-sub:" + id));
                    if (it2 != modMap.end()) row[3] = normalizeLf(it2->second);
                }
            }
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::VnTextJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        for (const auto& [k, v] : modMap) {
            j[k] = editorToVnText(v, true);
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::VnUiJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        for (const char* sec : {"ui", "speakers", "credits"}) {
            if (j.contains(sec) && j[sec].is_object()) {
                for (auto it = j[sec].begin(); it != j[sec].end(); ++it) {
                    auto mit = modMap.find(std::string(sec) + "." + it.key());
                    if (mit != modMap.end()) it.value() = normalizeLf(mit->second);
                }
            }
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::DramaMenuJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        for (const char* sec : {"labels", "hints"}) {
            if (j.contains(sec) && j[sec].is_object()) {
                for (auto it = j[sec].begin(); it != j[sec].end(); ++it) {
                    auto mit = modMap.find(std::string(sec) + "." + it.key());
                    if (mit != modMap.end()) it.value() = normalizeLf(mit->second);
                }
            }
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::DramaLibraryJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        if (j.contains("speakers") && j["speakers"].is_object()) {
            for (auto it = j["speakers"].begin(); it != j["speakers"].end(); ++it) {
                auto mit = modMap.find("speakers." + it.key());
                if (mit != modMap.end() && it.value().is_object()) it.value()["name"] = normalizeLf(mit->second);
            }
        }
        if (j.contains("ui") && j["ui"].is_object()) {
            for (auto it = j["ui"].begin(); it != j["ui"].end(); ++it) {
                auto mit = modMap.find("ui." + it.key());
                if (mit != modMap.end()) it.value() = normalizeLf(mit->second);
            }
        }
        if (j.contains("albums") && j["albums"].is_array()) {
            for (size_t i = 0; i < j["albums"].size(); ++i) {
                auto& a = j["albums"][i];
                if (!a.is_object()) continue;
                std::string aid = a.value("id", std::to_string(i));
                auto ait = modMap.find("album." + aid + ".title");
                if (ait != modMap.end()) a["title"] = normalizeLf(ait->second);
                if (a.contains("chapters") && a["chapters"].is_array()) {
                    for (size_t c = 0; c < a["chapters"].size(); ++c) {
                        auto& ch = a["chapters"][c];
                        std::string cid = ch.value("id", std::to_string(c));
                        auto cit = modMap.find("album." + aid + ".ch." + cid);
                        if (cit != modMap.end()) ch["title"] = normalizeLf(cit->second);
                    }
                }
            }
        }
        if (j.contains("videos") && j["videos"].is_array()) {
            for (size_t i = 0; i < j["videos"].size(); ++i) {
                auto& v = j["videos"][i];
                std::string vid = v.value("id", std::to_string(i));
                auto vit = modMap.find("video." + vid + ".title");
                if (vit != modMap.end()) v["title"] = normalizeLf(vit->second);
            }
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::DramaChapterJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        if (j.contains("cues") && j["cues"].is_array()) {
            for (size_t i = 0; i < j["cues"].size(); ++i) {
                char kbuf[32];
                snprintf(kbuf, sizeof(kbuf), "cue:%04zu", i + 1);
                auto mit = modMap.find(kbuf);
                if (mit != modMap.end() && j["cues"][i].is_object()) {
                    j["cues"][i]["text"] = normalizeLf(mit->second);
                }
            }
        }
        if (j.contains("comments") && j["comments"].is_array()) {
            for (size_t i = 0; i < j["comments"].size(); ++i) {
                char kbuf[32];
                snprintf(kbuf, sizeof(kbuf), "comment:%03zu", i + 1);
                auto mit = modMap.find(kbuf);
                if (mit != modMap.end() && j["comments"][i].is_object()) {
                    j["comments"][i]["text"] = normalizeLf(mit->second);
                }
            }
        }
        auto sit = modMap.find("sign");
        if (sit != modMap.end() && j.contains("sign")) {
            j["sign"] = normalizeLf(sit->second);
        }
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }

    case FileSchema::NativeScriptTxt: {
        auto spans = scanRawScriptSpans(doc.spec.subRel, doc.rightRawBytes);
        std::vector<std::tuple<size_t, size_t, std::string>> repls;
        for (const auto& sp : spans) {
            auto mit = modMap.find(sp.key);
            if (mit == modMap.end()) continue;
            std::string enc;
            if (!encodeBitmapBytes(doc.rightLang, mit->second, sp.kind == "WIN", false, fntSession, enc, err)) {
                err = sp.key + ": " + err;
                return false;
            }
            repls.emplace_back(sp.begin, sp.end, std::move(enc));
        }
        return replaceRawSpans(doc.rightRawBytes, repls, outBytes, err);
    }

    case FileSchema::CommandListTxt: {
        auto spans = scanCommandListSpans(doc.rightRawBytes);
        std::unordered_map<std::string, int> seen;
        std::vector<std::tuple<size_t, size_t, std::string>> repls;
        for (const auto& sp : spans) {
            int c = ++seen[sp.key];
            std::string k = (c == 1) ? sp.key : (sp.key + "#" + std::to_string(c));
            auto mit = modMap.find(k);
            if (mit == modMap.end()) continue;
            std::string enc;
            if (!encodeBitmapBytes(doc.rightLang, mit->second, false, true, fntSession, enc, err)) {
                err = k + ": " + err;
                return false;
            }
            repls.emplace_back(sp.begin, sp.end, std::move(enc));
        }
        return replaceRawSpans(doc.rightRawBytes, repls, outBytes, err);
    }

    case FileSchema::CodepageIni: {
        auto entries = parseCodepageIni(doc.rightLang, doc.rightRawBytes);
        const UINT cp = iniCodepageForLang(doc.rightLang);
        std::vector<std::tuple<size_t, size_t, std::string>> repls;
        for (const auto& e : entries) {
            auto mit = modMap.find(e.key);
            if (mit == modMap.end()) continue;
            std::string oneLine = replaceAll(normalizeLf(mit->second), "\n", "\\n");
            std::string enc;
            bool usedDef = false;
            if (!utf8ToCodepage(cp, oneLine, enc, usedDef) || usedDef) {
                err = e.key + ": contains characters not representable in codepage CP" + std::to_string(cp);
                return false;
            }
            repls.emplace_back(e.valBegin, e.valEnd, std::move(enc));
        }
        return replaceRawSpans(doc.rightRawBytes, repls, outBytes, err);
    }

    case FileSchema::SpecialCatalogJson: {
        OrderedJson j;
        if (!parseOrderedJsonBytes(doc.rightRawBytes, j, err)) return false;
        applySpecialLangEntries(j, "", doc.rightLang, modMap);
        outBytes = dumpOrderedJsonBytes(j);
        return true;
    }
    }
    err = "Unknown file schema";
    return false;
}

// --- Atomic save (single doc or batch) directly to <Game>\MBAACC_CN + re-sign manifest/active.json ---

inline bool saveDocumentsBatch(ReleaseWorkspace& ws,
                               std::vector<LoadedDocument*>& docs,
                               size_t& outNewGlyphsAdded,
                               std::string& err,
                               bool checkGameRunning = true) {
    outNewGlyphsAdded = 0;
    if (docs.empty()) return true;

    // One FntPatchSession per modified target language
    std::map<std::string, FntPatchSession> fntSessions;
    auto getFntSession = [&](const std::string& lang) -> FntPatchSession* {
        auto it = fntSessions.find(lang);
        if (it != fntSessions.end()) return &it->second;
        FntPatchSession s;
        s.releaseRoot = ws.releaseRoot;
        s.revDir = ws.revDir();
        s.lang = lang;
        s.dynStore = &ws.dynGlyphs;
        return &fntSessions.emplace(lang, std::move(s)).first->second;
    };

    std::vector<std::pair<std::string, std::string>> updates;
    std::vector<ReleaseFilePromote> promotes;
    std::vector<fs::path> createdBackups;
    std::vector<std::string> serializedBytes;
    serializedBytes.reserve(docs.size());

    const auto prevDynMap = ws.dynGlyphs.byLang;
    const bool prevDynDirty = ws.dynGlyphs.dirty;

    for (LoadedDocument* d : docs) {
        if (!d || !d->targetWritable || d->modifiedCount() == 0) {
            serializedBytes.emplace_back();
            continue;
        }
        FntPatchSession* fnt = (d->spec.schema == FileSchema::NativeScriptTxt ||
                                d->spec.schema == FileSchema::CommandListTxt)
                                   ? getFntSession(d->rightLang)
                                   : nullptr;
        std::string newBytes;
        if (!serializeEditedDocument(*d, fnt, newBytes, err)) {
            ws.dynGlyphs.byLang = prevDynMap;
            ws.dynGlyphs.dirty = prevDynDirty;
            return false;
        }
        serializedBytes.push_back(newBytes);

        if (d->rightFromStock) {
            ReleaseFilePromote pr;
            pr.id = d->rightRelPath;
            pr.mode = d->spec.routeMode.empty() ? "base" : d->spec.routeMode;
            pr.lang = d->rightLang;
            pr.relPath = d->rightRelPath;
            pr.encoding = encodingForNewOverride(d->rightLang, d->spec.schema);
            auto fsIt = ws.fontSetByEncoding.find(pr.encoding);
            if (fsIt != ws.fontSetByEncoding.end()) pr.fontSetId = fsIt->second;
            pr.container = d->spec.stockContainer;
            pr.originalEntry = (d->rightLang == "eng" && !d->spec.stockEntryEng.empty())
                                   ? d->spec.stockEntryEng
                                   : d->spec.stockEntryJpn;
            pr.allowedModes = d->spec.allowedModes.empty() ? std::vector<std::string>{pr.mode} : d->spec.allowedModes;
            pr.routeMode = pr.mode;
            pr.routeVPath = (d->rightLang == "eng" && !d->spec.routeVPathEng.empty())
                                ? d->spec.routeVPathEng
                                : d->spec.routeVPathJpn;
            pr.bytes = std::move(newBytes);
            promotes.push_back(std::move(pr));
        } else {
            bool created = false;
            if (!backupReleaseFileIfNeeded(ws.releaseRoot, d->rightRelPath,
                                           ws.revDir() / toWide(d->rightRelPath), err, &created)) {
                std::error_code ec;
                for (const auto& bp : createdBackups) fs::remove(bp, ec);
                ws.dynGlyphs.byLang = prevDynMap;
                ws.dynGlyphs.dirty = prevDynDirty;
                return false;
            }
            if (created) createdBackups.push_back(releaseBackupPath(ws.releaseRoot, d->rightRelPath));
            updates.emplace_back(d->rightRelPath, std::move(newBytes));
        }
    }

    // Collect any dynamically patched .fnt files (backing up originals first!)
    for (const auto& [lang, sess] : fntSessions) {
        if (!sess.modified) continue;
        for (const auto& [rel, f] : sess.fonts) {
            bool created = false;
            if (!backupReleaseFileIfNeeded(ws.releaseRoot, rel, ws.revDir() / toWide(rel), err, &created)) {
                std::error_code ec;
                for (const auto& bp : createdBackups) fs::remove(bp, ec);
                ws.dynGlyphs.byLang = prevDynMap;
                ws.dynGlyphs.dirty = prevDynDirty;
                return false;
            }
            if (created) createdBackups.push_back(releaseBackupPath(ws.releaseRoot, rel));
            updates.emplace_back(rel, f.serialize());
        }
    }

    // Count newly added dynamic glyphs
    size_t prevGlyphTotal = 0, newGlyphTotal = 0;
    for (const auto& [_, m] : prevDynMap) prevGlyphTotal += m.size();
    for (const auto& [_, m] : ws.dynGlyphs.byLang) newGlyphTotal += m.size();
    outNewGlyphsAdded = (newGlyphTotal > prevGlyphTotal) ? (newGlyphTotal - prevGlyphTotal) : 0;

    std::string newRev;
    if (!commitReleaseChanges(ws.releaseRoot, updates, promotes, {}, newRev, err, checkGameRunning)) {
        std::error_code ec;
        for (const auto& bp : createdBackups) fs::remove(bp, ec);
        ws.dynGlyphs.byLang = prevDynMap;
        ws.dynGlyphs.dirty = prevDynDirty;
        return false;
    }

    ws.rev = newRev;
    for (const auto& p : promotes) ws.manifestRelPaths.insert(p.relPath);
    if (!ws.dynGlyphs.saveIfDirty(ws.releaseRoot, err)) {
        return false;
    }

    for (size_t i = 0; i < docs.size(); ++i) {
        LoadedDocument* d = docs[i];
        if (!d || serializedBytes[i].empty()) continue;
        d->rightRawBytes = std::move(serializedBytes[i]);
        d->rightFromStock = false;
        d->hasBackup = isRegularFileSafe(releaseBackupPath(ws.releaseRoot, d->rightRelPath));
        for (auto& e : d->entries) {
            if (e.modified) {
                e.origTarget = e.targetText;
                e.modified = false;
            }
        }
    }
    return true;
}

inline bool saveDocument(ReleaseWorkspace& ws,
                         LoadedDocument& doc,
                         size_t& outNewGlyphsAdded,
                         std::string& err,
                         bool checkGameRunning = true) {
    std::vector<LoadedDocument*> one = {&doc};
    return saveDocumentsBatch(ws, one, outNewGlyphsAdded, err, checkGameRunning);
}

inline bool revertDocumentToOriginal(ReleaseWorkspace& ws,
                                     LoadedDocument& doc,
                                     std::string& err,
                                     bool checkGameRunning = true) {
    fs::path bp = releaseBackupPath(ws.releaseRoot, doc.rightRelPath);
    if (isRegularFileSafe(bp)) {
        std::string origBytes;
        if (!readAllBytes(bp, origBytes, err)) return false;
        std::string newRev;
        if (!commitReleaseUpdates(ws.releaseRoot, {{doc.rightRelPath, origBytes}}, newRev, err, checkGameRunning)) {
            return false;
        }
        ws.rev = newRev;
        std::error_code ec;
        fs::remove(bp, ec);
        return true;
    }
    // If this was a promoted stock override (no backup existed because original is in Steam .p), demote back to stock!
    if ((doc.rightLang == "jpn" || doc.rightLang == "eng") && !doc.spec.stockContainer.empty() &&
        ws.hasRelPath(doc.rightRelPath)) {
        ReleaseFileDemote dm;
        dm.relPath = doc.rightRelPath;
        dm.routeMode = doc.spec.routeMode.empty() ? "base" : doc.spec.routeMode;
        dm.lang = doc.rightLang;
        dm.routeVPath = (doc.rightLang == "eng" && !doc.spec.routeVPathEng.empty())
                            ? doc.spec.routeVPathEng
                            : doc.spec.routeVPathJpn;
        std::string newRev;
        if (!commitReleaseChanges(ws.releaseRoot, {}, {}, {dm}, newRev, err, checkGameRunning)) {
            return false;
        }
        ws.rev = newRev;
        ws.manifestRelPaths.erase(doc.rightRelPath);
        return true;
    }
    err = "No backup available for this file";
    return false;
}

// --- Re-validate & CSV bridge ---

inline void revalidateDocument(LoadedDocument& doc, UiLang ui) {
    if (doc.targetNoticeKind == TargetNoticeKind::MissingForLang) {
        doc.targetNotice = getUiStrings(ui).msgFileMissingForLang;
    } else if (doc.targetNoticeKind == TargetNoticeKind::ReadOnlyRefSource) {
        doc.targetNotice = getUiStrings(ui).msgReadOnlyRefSource;
    }
    for (auto& e : doc.entries) {
        e.validation = validateEntry(e.effectiveRule, doc.rightLang, e.refText, e.targetText, e.meta, ui);
    }
}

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
        r.warning = e.validation.hasError
            ? ("ERROR: " + e.validation.summary)
            : (e.validation.hasWarning ? ("WARN: " + e.validation.summary) : "");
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
    CsvImportSummary s;
    for (const auto& r : rows) {
        if (!r.mode.empty() && r.mode != doc.spec.modeId) continue;
        if (!r.file.empty() && r.file != doc.spec.fileId) continue;
        auto it = doc.keyToIndex.find(r.key);
        if (it == doc.keyToIndex.end()) {
            ++s.unmatchedKeys;
            continue;
        }
        auto& e = doc.entries[it->second];
        std::string incoming = normalizeLf(r.targetText);
        if (incoming == e.targetText) {
            ++s.matchedUnchanged;
            continue;
        }
        ++s.matchedChanged;
        auto vr = validateEntry(e.effectiveRule, doc.rightLang, e.refText, incoming, e.meta, ui);
        if (vr.hasError) ++s.newErrors;
        else if (vr.hasWarning) ++s.newWarnings;
        if (!dryRun) {
            e.targetText = std::move(incoming);
            e.modified = (e.targetText != e.origTarget);
            e.validation = std::move(vr);
        }
    }
    return s;
}

} // namespace loctool
