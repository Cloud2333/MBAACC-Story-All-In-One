#pragma once

// Per-mode text wrapping, character limit, and control-code validation rules.

#include "editor_utf8.h"
#include "editor_i18n.h"

#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace loctool {

enum class WrapRuleKind {
    Heroine12 = 0,   // ch01..ch13: explicit \n, <=3 lines typical, UTF-8 byte cuts
    VnStory = 1,     // vn_*.json story/overrides/prologue: | parity required, \u2028 <-> \n in UI
    VnMeta = 2,      // vn_*.json ui/speakers/credits & bg_cards
    DramaCue = 3,    // drama/radio cues: <=100 chars, no fullwidth ASCII, frame-tick reveal check
    DramaComment = 4,// radio danmaku comment: single line, concise
    ArcadeDialogue = 5, // boss_rush / mbac / react / base story (MD / XM): auto-wrap, <=3 lines, forbid \ < > ■
    WinQuote = 6,    // react_wins / WIN: <=4 lines, \n -> ■ at build time, forbid \ < > ■
    ReactEnding = 7, // react_ending: timed XM captions, <=3 lines, forbid \ < > ■
    UiAndMenu = 8,   // menu/gametext/moves/team_names/ui_labels/library: preserve {} and literal \n
};

struct EntryMeta {
    std::string speaker;
    int startMs = -1;
    int endMs = -1;
    std::vector<int> cutOffsets; // Heroine 12 UTF-8 byte offsets
    bool isEnding = false;       // XM ending vs MD dialogue
    bool isWin = false;          // WIN quote
};

struct ValidationResult {
    bool hasError = false;
    bool hasWarning = false;
    int lineCount = 1;
    int maxLineUnits = 0;
    size_t codepoints = 0;
    int pipeCount = 0;
    std::string summary;
};

// --- Text inspection helpers ---

inline int countChar(std::string_view s, char ch) {
    int c = 0;
    for (char x : s) if (x == ch) ++c;
    return c;
}

inline int countPlaceholders(std::string_view s) {
    int c = 0;
    size_t pos = 0;
    while ((pos = s.find("{}", pos)) != std::string_view::npos) {
        ++c;
        pos += 2;
    }
    return c;
}

// --- Per-mode entry validator ---

inline ValidationResult validateEntry(WrapRuleKind rule,
                                      const std::string& lang,
                                      const std::string& refJp,
                                      const std::string& target,
                                      const EntryMeta& meta,
                                      UiLang ui = UiLang::Zh) {
    const auto& tr = getUiStrings(ui);
    ValidationResult res;

    // Single zero-allocation UTF-8 scan collecting line count, width, codepoints, and control flags.
    int curLineUnits = 0;
    int ltCount = 0;
    int gtCount = 0;
    bool hasTab = false;
    bool hasFullwidth = false;
    bool hasForbiddenCtrl = false;
    size_t idx = 0;
    uint32_t cp = 0;
    while (decodeUtf8Next(target, idx, cp)) {
        ++res.codepoints;
        if (cp == '\n') {
            ++res.lineCount;
            curLineUnits = 0;
            continue;
        }
        curLineUnits += (cp <= 0x7Fu || (cp >= 0xFF61u && cp <= 0xFF9Fu)) ? 1 : 2;
        if (curLineUnits > res.maxLineUnits) res.maxLineUnits = curLineUnits;
        if (cp == '|') ++res.pipeCount;
        else if (cp == '\t') hasTab = true;
        else if (cp == '<') { ++ltCount; hasForbiddenCtrl = true; }
        else if (cp == '>') { ++gtCount; hasForbiddenCtrl = true; }
        else if (cp == '\\' || cp == 0x25A0u) hasForbiddenCtrl = true;
        else if ((cp >= 0xFF10u && cp <= 0xFF19u) ||
                 (cp >= 0xFF21u && cp <= 0xFF3Au) ||
                 (cp >= 0xFF41u && cp <= 0xFF5Au)) {
            hasFullwidth = true;
        }
    }

    auto appendMsg = [&](const char* tag, std::string_view m) {
        if (!res.summary.empty()) res.summary += " | ";
        res.summary += tag;
        res.summary.push_back(' ');
        res.summary.append(m);
    };
    auto addErr = [&](std::string_view m) { res.hasError = true; appendMsg(tr.valErrTag, m); };
    auto addWarn = [&](std::string_view m) { res.hasWarning = true; appendMsg(tr.valWarnTag, m); };

    if (hasTab) addErr(tr.valTabChar);

    const bool isZh = (lang == "zh");
    const bool isLatin = (lang == "eng" || lang == "rus" || lang == "fra" || lang == "spa");

    switch (rule) {
    case WrapRuleKind::ArcadeDialogue:
    case WrapRuleKind::WinQuote:
    case WrapRuleKind::ReactEnding: {
        const bool isWin = (rule == WrapRuleKind::WinQuote) || meta.isWin;
        const bool isEnding = (rule == WrapRuleKind::ReactEnding) || meta.isEnding;
        const int maxLines = isWin ? 4 : 3;

        if (hasForbiddenCtrl) {
            addErr(tr.valForbiddenCtrl);
        }
        if (res.lineCount > maxLines) {
            addErr(std::string(tr.valExceedLines) + " (" + std::to_string(res.lineCount) + "/" + std::to_string(maxLines) + ")");
        }
        if (isZh) {
            const int unitLimit = isWin ? 36 : (isEnding ? 48 : 46);
            if (res.lineCount > 1 && res.maxLineUnits > unitLimit) {
                addWarn(std::string(tr.valManualWidth) + " (" + std::to_string(res.maxLineUnits) + ">" + std::to_string(unitLimit) + ")");
            }
            if (res.lineCount == 1) {
                int estLines = (res.maxLineUnits + unitLimit - 1) / unitLimit;
                if (estLines > maxLines) {
                    addWarn(std::string(tr.valAutoWrapEst) + " (" + std::to_string(estLines) + ">" + std::to_string(maxLines) + ")");
                }
            }
        } else if (isLatin) {
            const int softChars = isWin ? 190 : 175;
            if (static_cast<int>(res.codepoints) > softChars) {
                addWarn(std::string(tr.valLongLatin) + " (" + std::to_string(res.codepoints) + ")");
            }
        }
        break;
    }

    case WrapRuleKind::VnStory: {
        int jpPipes = countChar(refJp, '|');
        if (!refJp.empty() && res.pipeCount != jpPipes) {
            addErr(std::string(tr.valPipeMismatch) + " (" + std::to_string(res.pipeCount) + " != " + std::to_string(jpPipes) + ")");
        }
        if (ltCount != gtCount) addErr(tr.valRubyUnpaired);
        if (res.lineCount > 4) addWarn(std::string(tr.valVnLinesWarn) + " (" + std::to_string(res.lineCount) + ")");
        break;
    }

    case WrapRuleKind::VnMeta:
        if (ltCount != gtCount) addErr(tr.valRubyUnpaired);
        break;

    case WrapRuleKind::Heroine12:
        if (res.lineCount > 3) addWarn(std::string(tr.valH12LinesWarn) + " (" + std::to_string(res.lineCount) + ")");
        if (!meta.cutOffsets.empty()) {
            bool badCut = false;
            for (int off : meta.cutOffsets) {
                if (off < 0 || static_cast<size_t>(off) > target.size() || !isUtf8Boundary(target, static_cast<size_t>(off))) {
                    badCut = true;
                    break;
                }
            }
            if (badCut) addErr(tr.valH12CutsBad);
            else addWarn(std::string(tr.valH12CutsNote) + " (" + std::to_string(meta.cutOffsets.size()) + ")");
        }
        break;

    case WrapRuleKind::DramaCue:
        if (res.codepoints > 100) addErr(std::string(tr.valDramaOver100) + " (" + std::to_string(res.codepoints) + ")");
        else if (res.codepoints > 95) addWarn(std::string(tr.valDramaNear100) + " (" + std::to_string(res.codepoints) + ")");
        if (hasFullwidth) addErr(tr.valDramaFwAscii);
        if (!target.empty() && (target.front() == ' ' || target.back() == ' ')) addWarn(tr.valDramaEdgeSpace);
        if (res.lineCount > 3) addErr(tr.valDramaOver3Lines);
        if (meta.startMs >= 0 && meta.endMs > meta.startMs) {
            int64_t startTick = static_cast<int64_t>(meta.startMs) * 60 / 1000;
            int64_t endTick = static_cast<int64_t>(meta.endMs - 1) * 60 / 1000 + 1;
            int64_t maxReveal = isLatin ? ((endTick * 2) / 3 - (startTick * 2) / 3) : (endTick / 3 - startTick / 3);
            if (maxReveal > 0 && static_cast<uint64_t>(res.codepoints) > static_cast<uint64_t>(maxReveal)) {
                if (isZh) addWarn(std::string(tr.valDramaRevealWarn) + " (" + std::to_string(res.codepoints) + "/" + std::to_string(maxReveal) + ")");
                else addErr(std::string(tr.valDramaRevealErr) + " (" + std::to_string(res.codepoints) + ">" + std::to_string(maxReveal) + ")");
            }
        }
        break;

    case WrapRuleKind::DramaComment:
        if (res.lineCount > 1) addErr(tr.valCommentNewline);
        if (res.codepoints > 80) addWarn(std::string(tr.valCommentLong) + " (" + std::to_string(res.codepoints) + ")");
        break;

    case WrapRuleKind::UiAndMenu:
        if (!refJp.empty()) {
            int refPh = countPlaceholders(refJp);
            int tgtPh = countPlaceholders(target);
            if (refPh != tgtPh) {
                addErr(std::string(tr.valPlaceholderMismatch) + " (" + std::to_string(tgtPh) + " != " + std::to_string(refPh) + ")");
            }
        }
        break;
    }

    if (res.summary.empty()) {
        res.summary = tr.valPass;
    }
    return res;
}

inline std::string ruleHintOneLine(WrapRuleKind rule, UiLang ui = UiLang::Zh) {
    const auto& tr = getUiStrings(ui);
    int idx = static_cast<int>(rule);
    if (idx < 0 || static_cast<size_t>(idx) >= std::size(tr.ruleHints)) return "";
    return tr.ruleHints[idx];
}

} // namespace loctool

