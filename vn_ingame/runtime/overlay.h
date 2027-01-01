#pragma once
// In-game visual novel D3D9/GDI+ overlay renderer, dialogue reflow engine, and menu controller.

#include <d3d9.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cwctype>
#include <memory>
#include <string_view>
#include <unordered_map>
#include "audio.h"
#include "pad.h"
#include "player_common.h"
#include "story.h"

#pragma comment(lib, "gdiplus.lib")

namespace vn_ingame {

constexpr UINT Width = 960, Height = 720;

// --- Dialogue Line-Breaking & Reflow ---

inline std::vector<bool> protectedBreaks(std::wstring_view whole) {
    struct InitialIndex {
        wchar_t minChar = 0xFFFF;
        wchar_t maxChar = 0;
        std::unordered_map<wchar_t, std::vector<std::wstring_view>> grouped;
    };
    static const auto index = [] {
        constexpr std::wstring_view words[] = {
#include "../../source/runtime/linebreak_words.inc"
        };
        InitialIndex result;
        for (auto word : words) {
            const wchar_t first = word.front();
            if (first < result.minChar) result.minChar = first;
            if (first > result.maxChar) result.maxChar = first;
            result.grouped[first].push_back(word);
        }
        return result;
    }();
    std::vector<bool> protectedAt(whole.size() + 1);
    for (size_t at = 0; at < whole.size(); ++at) {
        const wchar_t ch = whole[at];
        if (ch < index.minChar || ch > index.maxChar) continue;
        const auto group = index.grouped.find(ch);
        if (group == index.grouped.end()) continue;
        for (auto word : group->second) {
            if (at + word.size() <= whole.size() && whole.compare(at, word.size(), word) == 0) {
                for (size_t k = 1; k < word.size(); ++k) protectedAt[at + k] = true;
            }
        }
    }
    return protectedAt;
}

struct ReflowBreak {
    int pos = 0;
    bool hang = false;
    bool trimSpace = false;
    int indent = 0;
};

inline std::vector<ReflowBreak> computeReflowBreaks(Gdiplus::Graphics& canvas, const std::wstring& text,
                                                    const Gdiplus::Font& font, float width, bool balancePreview,
                                                    const std::vector<bool>& protectedAt, bool hangJapanese = false,
                                                    bool wordWrap = false, bool hardWrap = false) {
    using namespace Gdiplus;
    constexpr std::wstring_view breakAfter = L"，、；：。！？!?」』”»）】";
    constexpr std::wstring_view avoidBefore =
        L"，、；：。！？!?,.：:;％%）)]》】〉」』”»’"
        L"ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶー・々〆ゝゞヽヾ〜～";
    constexpr std::wstring_view avoidAfter = L"「『“«‘（(【[《〈¡¿";
    const int length = static_cast<int>(text.size());
    if (!length) return {};
    const std::wstring_view whole(text);
    const auto latin = [](wchar_t c) {
        return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9');
    };
    const auto katakana = [](wchar_t c) {
        return (c >= L'ァ' && c <= L'ヴ') || c == L'ー' || c == L'ヵ' || c == L'ヶ';
    };
    const auto jpNum = [](wchar_t c) {
        constexpr std::wstring_view numerals = L"一二三四五六七八九十百千万億数";
        return (c >= L'0' && c <= L'9') || (c >= L'０' && c <= L'９') || numerals.find(c) != numerals.npos;
    };
    const auto isLowSurrogate = [](wchar_t c) { return c >= 0xDC00 && c <= 0xDFFF; };
    const auto isWordChar = [](wchar_t c) {
        return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') ||
               (c >= L'0' && c <= L'9') || (c >= 0x00C0 && c <= 0x024F) ||
               (c >= 0x0400 && c <= 0x052F) || c == L'\'' || c == L'\u2019';
    };
    const auto symbolRunLength = [&](int at, wchar_t ch) {
        int lo = at, hi = at;
        while (lo > 0 && text[lo - 1] == ch) --lo;
        while (hi < length && text[hi] == ch) ++hi;
        return hi - lo;
    };
    const auto canBreakSymbolRun = [&](int at) {
        const wchar_t before = text[at - 1], after = text[at];
        if (isLowSurrogate(after) || isWordChar(before) || isWordChar(after)) return false;
        if (avoidAfter.find(before) != whole.npos) return false;
        if (before == after && before != L' ') {
            return hardWrap || symbolRunLength(at, before) >= 4;
        }
        if (avoidBefore.find(after) != whole.npos) return false;
        if (!hardWrap) {
            const int beforeRun = before != L' ' ? symbolRunLength(at - 1, before) : 0;
            const int afterRun = after != L' ' ? symbolRunLength(at, after) : 0;
            if (beforeRun < 4 && afterRun < 4) return false;
        }
        return true;
    };
    const auto endsHonorificSpace = [&](int at) {
        if (at < 3 || text[at - 1] != L' ') return false;
        int lo = at - 1;
        while (lo > 0 && text[lo - 1] != L' ' && text[lo - 1] != L'\n') --lo;
        while (lo < at - 1 && (text[lo] == L'«' || text[lo] == L'¡' || text[lo] == L'¿' ||
                               text[lo] == L'(' || text[lo] == L'"')) ++lo;
        const std::wstring_view tok(text.data() + lo, static_cast<size_t>((at - 1) - lo));
        return tok == L"M." || tok == L"Mme" || tok == L"Mlle" || tok == L"Dr" || tok == L"Dra." ||
               tok == L"Sr." || tok == L"Sra." || tok == L"Srta." || tok == L"n°" || tok == L"n.°" ||
               tok == L"N°" || tok == L"N.°";
    };
    const auto canBreak = [&](int at) {
        const auto before = text[at - 1], after = text[at];
        // Keep contractions, hyphenated names, quotes and ellipses intact.
        // A closed em dash is also a boundary, except inside a dash run.
        if (wordWrap) {
            if (before != L' ' && (before != L'—' || after == L'—')) return false;
            return !isLowSurrogate(after) && !protectedAt[at] && after != L' ' &&
                   avoidBefore.find(after) == whole.npos &&
                   !(before == L' ' && at >= 2 && text[at - 2] == L'«') && !endsHonorificSpace(at);
        }
        if (isLowSurrogate(after) || protectedAt[at] || (latin(before) && latin(after)) ||
            (katakana(before) && katakana(after)) || (jpNum(before) && katakana(after)) ||
            after == L' ' || avoidBefore.find(after) != whole.npos || avoidAfter.find(before) != whole.npos ||
            (before == L' ' && at >= 2 && text[at - 2] == L'«')) return false;
        if (after == L'…' && before != L'…' && breakAfter.find(before) == whole.npos) return false;
        if (before == after && (after == L'…' || after == L'—' || after == L'―')) {
            int first = at - 1;
            while (first && text[first - 1] == after) --first;
            return (at - first) % 2 == 0;
        }
        return true;
    };

    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(format.GetFormatFlags() | StringFormatFlagsLineLimit);
    const float lineHeight = font.GetHeight(&canvas) + 1.0f;
    const RectF lineBox(0, 0, width, lineHeight);
    StringFormat indentFormat(StringFormat::GenericTypographic());
    indentFormat.SetFormatFlags(indentFormat.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces);
    float indentWidth = 0.0f;
    if (hangJapanese) {
        RectF bounds;
        const wchar_t fullSpace = L'\u3000';
        indentWidth = canvas.MeasureString(&fullSpace, 1, &font, PointF(0, 0), &indentFormat, &bounds) == Ok &&
                      bounds.Width >= 1.0f ? bounds.Width : font.GetSize();
    }
    const RectF contBox(0, 0, (std::max)(1.0f, width - indentWidth), lineHeight);
    std::vector<ReflowBreak> allBreaks;
    std::vector<int> fitted(static_cast<size_t>(wordWrap ? 0 : length), -1);
    for (int start = 0; start < length;) {
        const auto newline = text.find(L'\n', start);
        const int end = newline == text.npos ? length : static_cast<int>(newline);
        // Align wrapped continuation lines under a single fullwidth paragraph
        // indent or opening Japanese quotation mark, while preserving multi-space
        // artistic positioning (e.g. centered/staggered prologue lines).
        const bool hang = hangJapanese && start < end && (
            text[start] == L'「' || text[start] == L'『' ||
            (text[start] == L'\u3000' && (start + 1 >= end || text[start + 1] != L'\u3000'))
        );
        int indentEnd = start;
        if (wordWrap) {
            while (indentEnd < end && text[indentEnd] == L' ') ++indentEnd;
        }
        const int leadingSpaces = indentEnd < end ? indentEnd - start : 0;
        const bool explicitIndent = wordWrap && leadingSpaces >= 2;
        int wrapIndent = 0;
        RectF indentBox = lineBox;
        if (explicitIndent) {
            RectF bounds;
            if (canvas.MeasureString(text.data() + start, leadingSpaces, &font, PointF(0, 0),
                                     &indentFormat, &bounds) == Ok &&
                bounds.Width >= 1.0f && bounds.Width < width * 0.5f) {
                wrapIndent = leadingSpaces;
                indentBox = RectF(0, 0, (std::max)(1.0f, width - bounds.Width), lineHeight);
            }
        }
        const auto layout = [&](bool phraseBreaks) {
            std::vector<int> breaks;
            for (int first = start; first < end;) {
                const RectF& activeBox = first > start ? (hang ? contBox : wrapIndent > 0 ? indentBox : lineBox) : lineBox;
                int measured = -1;
                int& count = wordWrap ? measured : fitted[first];
                if (count < 0) {
                    RectF bounds;
                    canvas.MeasureString(text.data() + first, end - first, &font, activeBox, &format, &bounds, &count);
                }
                const int limit = (std::min)(end, first + (std::max)(1, count));
                if (limit == end) break;
                const int minSplit = (wordWrap && first == start && indentEnd < end) ? indentEnd : first;
                int split = limit;
                while (split > minSplit && !canBreak(split)) --split;
                if (split <= minSplit && wordWrap) {
                    // 1. Long decorative bar/punctuation runs (e.g. "────...", "……...") wrap cleanly
                    //    without splitting normal Latin/Cyrillic or Korean words.
                    split = limit;
                    while (split > minSplit && !canBreakSymbolRun(split)) --split;
                    // 2. When a whitespace-delimited token exceeds width, allow breaking after
                    //    U+002D '-', keeping '-' at the end of the broken line.
                    if (split <= minSplit) {
                        int hyphenFloor = minSplit;
                        while (hyphenFloor < end && (avoidAfter.find(text[hyphenFloor]) != whole.npos ||
                                                     text[hyphenFloor] == L'"' || text[hyphenFloor] == L'\''))
                            ++hyphenFloor;
                        while (hyphenFloor < end && text[hyphenFloor] == L'-') ++hyphenFloor;
                        split = limit;
                        while (split > hyphenFloor &&
                               !(text[split - 1] == L'-' && text[split] != L'-' &&
                                 !protectedAt[split] && !isLowSurrogate(text[split]) &&
                                 avoidBefore.find(text[split]) == whole.npos)) --split;
                        if (split <= hyphenFloor) split = minSplit;
                    }
                    // 3. An eojeol wider than an empty row may break between Hangul syllables
                    //    (keeping repeated 2-syllable units like "아직아직..." whole).
                    if (split <= minSplit) {
                        const auto syllable = [](wchar_t ch) { return ch >= 0xAC00 && ch <= 0xD7A3; };
                        split = limit;
                        while (split > minSplit && !(syllable(text[split - 1]) && syllable(text[split]))) --split;
                        if (split > minSplit) {
                            int runStart = split;
                            while (runStart > minSplit && syllable(text[runStart - 1])) --runStart;
                            int runEnd = split;
                            while (runEnd < end && syllable(text[runEnd])) ++runEnd;
                            const int runLen = runEnd - runStart;
                            if (runLen >= 6 && (runLen & 1) == 0) {
                                bool pairRepeat = text[runStart] != text[runStart + 1];
                                for (int k = 2; pairRepeat && k < runLen; ++k) {
                                    if (text[runStart + k] != text[runStart + (k & 1)]) pairRepeat = false;
                                }
                                if (pairRepeat && ((split - runStart) & 1) != 0 && split - 1 > runStart) --split;
                            }
                        }
                    }
                    // 4. While font fitting above the floor, keep indivisible Latin/Cyrillic words
                    //    whole so the caller can shrink the font size to fit them intact.
                    //    At the floor (hardWrap), fall through to the codepoint-boundary wrap below.
                    if (split <= minSplit && !hardWrap) {
                        split = (std::max)(limit, minSplit) + 1;
                        while (split < end && !canBreak(split)) ++split;
                        if (split >= end) break;
                    }
                }
                if (split <= minSplit) {
                    split = limit;
                    while (split > minSplit && isLowSurrogate(text[split])) --split;
                    if (split <= minSplit) {
                        split = (std::min)(end, (std::max)(limit, minSplit) + 1);
                        while (split < end && isLowSurrogate(text[split])) ++split;
                    }
                    if (split >= end) break;
                }
                if (phraseBreaks) {
                    const int spare = balancePreview ? 6 : 4;
                    const int floor = (std::max)(first + 1, limit - spare);
                    const int tail = end - split;
                    int preferred = split;
                    if (tail <= 3) {
                        while (preferred > floor && (end - preferred < 4 || !canBreak(preferred))) --preferred;
                        if (!canBreak(preferred)) preferred = split;
                    }
                    for (int pos = preferred; pos >= floor; --pos) {
                        if (breakAfter.find(text[pos - 1]) != whole.npos && canBreak(pos)) {
                            preferred = pos;
                            break;
                        }
                    }
                    split = preferred;
                }
                breaks.push_back(split);
                first = split;
            }
            return breaks;
        };
        auto breaks = layout(false);
        if (!wordWrap && !breaks.empty()) {
            auto phrased = layout(true);
            if (phrased.size() <= breaks.size()) breaks.swap(phrased);
        }
        // Only rebalance the last two lines. Measure shaped strings rather
        // than counting letters. The previous line can only get shorter,
        // and the replacement tail must fit the same one-line box.
        // Skip rebalancing for explicitly indented lines (>= 2 leading spaces)
        // so leading indent width is never treated as content width.
        if (wordWrap && !breaks.empty() && !explicitIndent) {
            const int from = breaks.size() == 1 ? start : breaks[breaks.size() - 2];
            const int minPos = (from == start && indentEnd < end) ? indentEnd : from;
            const auto measure = [&](int first, int last) {
                RectF bounds;
                int count = 0;
                if (canvas.MeasureString(text.data() + first, last - first, &font, lineBox,
                                         &format, &bounds, &count) != Ok || count != last - first)
                    return width + 1;
                return bounds.Width;
            };
            int best = breaks.back();
            const float tail = measure(best, end);
            if (tail < width * .45f || text.find(L' ', best) >= static_cast<size_t>(end)) {
                float score = width;
                for (int pos = best; pos > minPos; --pos) {
                    if (!canBreak(pos)) continue;
                    const float right = measure(pos, end);
                    if (right > width) break;
                    const float left = measure(from, pos);
                    const float difference = std::abs(left - right);
                    if (difference < score) { best = pos; score = difference; }
                    if (left <= right) break;
                }
                breaks.back() = best;
            }
        }
        for (int split : breaks) allBreaks.push_back({split, hang, wordWrap && text[split - 1] == L' ', wrapIndent});
        start = end + static_cast<int>(end < length);
    }
    return allBreaks;
}

inline std::wstring applyReflowBreaks(const std::wstring& text, int visibleLength,
                                      const std::vector<ReflowBreak>& breaks) {
    const int length = static_cast<int>(text.size());
    visibleLength = (std::clamp)(visibleLength, 0, length);
    if (!visibleLength) return {};
    size_t extra = 0;
    for (const auto& br : breaks) {
        if (br.pos >= visibleLength) break;
        extra += 2 + static_cast<size_t>((std::max)(0, br.indent));
    }
    std::wstring visible;
    visible.reserve(static_cast<size_t>(visibleLength) + extra);
    int first = 0;
    for (const auto& br : breaks) {
        if (br.pos >= visibleLength) break;
        visible.append(text, first, br.pos - first - int(br.trimSpace));
        visible += L'\n';
        if (br.hang) visible += L'\u3000';
        else if (br.indent > 0) visible.append(static_cast<size_t>(br.indent), L' ');
        first = br.pos;
    }
    visible.append(text, first, visibleLength - first);
    return visible;
}

inline std::wstring reflowDialogue(Gdiplus::Graphics& canvas, const std::wstring& text, int visibleLength,
                                   const Gdiplus::Font& font, float width, bool balancePreview,
                                   const std::vector<bool>& protectedAt, bool hangJapanese = false,
                                   bool wordWrap = false, bool hardWrap = false) {
    const int length = static_cast<int>(text.size());
    visibleLength = (std::clamp)(visibleLength, 0, length);
    if (!visibleLength) return {};
    const auto breaks = computeReflowBreaks(canvas, text, font, width, balancePreview, protectedAt, hangJapanese, wordWrap, hardWrap);
    return applyReflowBreaks(text, visibleLength, breaks);
}

inline std::wstring reflowDialogue(Gdiplus::Graphics& canvas, const std::wstring& text, int visibleLength,
                                   const Gdiplus::Font& font, float width, bool balancePreview = false,
                                   bool hangJapanese = false, bool wordWrap = false, bool hardWrap = false) {
    return reflowDialogue(canvas, text, visibleLength, font, width, balancePreview, protectedBreaks(text), hangJapanese, wordWrap, hardWrap);
}

// --- Speech Quotation Normalization ---

inline bool startsWithSpeechQuote(std::wstring_view text) {
    const auto first = text.find_first_not_of(L" \t\r\n\v\f\u00a0\u2028\u2029\u3000");
    return first != text.npos && speechOpen.find(text[first]) != text.npos;
}

inline void quoteSpeech(std::wstring& text, int& visible, std::string_view code) {
    if (text.empty()) return;
    const bool complete = visible == static_cast<int>(text.size());
    const auto open = speechOpen.find(text.front());
    size_t depth = 0;
    if (open != text.npos && speechEnd(text, open, depth) != text.npos) return;
    const auto last = text.find_last_of(speechClose);
    const auto close = last != text.npos && closingQuoteEdge(text, last) ? speechClose.find(text[last]) : text.npos;
    // Respect a single authored edge even if it differs from the locale default.
    const auto pair = open != text.npos ? open : close != text.npos ? close :
        player_common::isGuillemetLocale(code) ? 2u : code == "eng" ? 1u : 0u;
    const bool spaced = code == "fra" && pair == 2u;
    if (open == text.npos) {
        const bool pad = spaced && text.front() != L' ';
        text.insert(0, pad ? 2 : 1, L' ');
        text.front() = speechOpen[pair];
        visible += pad ? 2 : 1;
    }
    if (close == text.npos) {
        if (spaced && text.back() != L' ') text.push_back(L' ');
        text.push_back(speechClose[pair]);
        if (complete) visible = static_cast<int>(text.size());
    }
}

inline const std::wstring& dialogueMessage(const DialoguePanel& panel, bool react, size_t index,
                                           std::string_view code, int& visible, std::wstring& quoted) {
    if (!react || index >= 2 || panel.speaker.empty() || panel.authoredQuotes || panel.text.empty() ||
        (code == "jpn" && panel.text.front() == L'　')) return panel.text;
    quoted = panel.text;
    quoteSpeech(quoted, visible, code);
    return quoted;
}

// --- Overlay Public API & Lifecycle ---

enum class Action { None, Next, History, Auto, Skip, Save, Load, Slot, Choice1, Choice2, Choice3, Choice4, Hint };

class Overlay {
public:
    ~Overlay() { close(); }

    bool open(const std::filesystem::path& folder, const std::filesystem::path& saves,
              ULONGLONG now, bool simulateBattles = false, const char* prologueBattle = nullptr,
              bool entryMenu = false, bool animateMenus = false) {
        if (active_ && localeCode_.empty()) return true;
        return open(folder, folder, {}, saves, now, simulateBattles, prologueBattle, entryMenu, animateMenus);
    }

    bool open(const std::filesystem::path& folder, const std::filesystem::path& locale,
              const std::string& code, const std::filesystem::path& saves, ULONGLONG now,
              bool simulateBattles = false, const char* prologueBattle = nullptr,
              bool entryMenu = false, bool animateMenus = false) {
        Session next;
        std::error_code error;
        const auto absolute = std::filesystem::absolute(folder, error);
        if (error || !session_.flushHistory() || !next.open(absolute, locale, code, saves, prologueBattle)) return false;
        auto titleLogo = locale / L"ui/title_logo.png";
        if (!code.empty()) {
            for (const auto& label : legacyLabels())
                if (!next.labels().count(label.first)) return false;
            for (const auto* required : {L"ui/dialogue.png", L"ui/dialogue_lower.png", L"ui/page_turn.png",
                                        L"ui/title_background.png"})
                if (!std::filesystem::is_regular_file(folder / required, error)) return false;
            // Identical title art can be stored once under the shared VN root.
            bool logoProbeError = false;
            if (!probeStoryAsset(titleLogo, logoProbeError)) {
                if (logoProbeError) return false;
                titleLogo = folder / L"ui/title_logo.png";
                if (!std::filesystem::is_regular_file(titleLogo, error)) return false;
            }
        }
        std::unordered_map<std::filesystem::path, float> audioGains;
        std::ifstream levels(folder / L"audio-levels.json", std::ios::binary);
        if (!code.empty() && !levels) return false;
        if (levels) {
            try {
                const auto parsed = nlohmann::json::parse(levels);
                if (!parsed.is_object()) return false;
                audioGains.reserve(parsed.size());
                for (auto it = parsed.begin(); it != parsed.end(); ++it) {
                    std::int64_t db = 0;
                    if (it.value().is_number_unsigned()) {
                        const auto raw = it.value().get<std::uint64_t>();
                        db = raw > 2000ULL ? 2000LL : static_cast<std::int64_t>(raw);
                    } else if (it.value().is_number_integer()) {
                        db = (std::clamp)(it.value().get<std::int64_t>(), -10000LL, 2000LL);
                    } else {
                        return false;
                    }
                    audioGains.emplace(absolute / std::filesystem::u8path(it.key()),
                                       std::pow(10.0f, static_cast<float>(db) / 2000.0f));
                }
            } catch (const nlohmann::json::exception&) {
                return false;
            }
        }
        close();
        session_ = std::move(next);
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&graphicsToken_, &input, nullptr) != Gdiplus::Ok) return false;
        active_ = true;
        localeCode_ = code;
        panelFits_ = {};
        uiFace_ = L"Microsoft YaHei UI";
        storyFace_ = uiFace_;
        auto pickFace = [](std::initializer_list<const wchar_t*> candidates, const wchar_t* fallback) {
            for (const auto* candidate : candidates) {
                Gdiplus::FontFamily family(candidate);
                if (family.GetLastStatus() == Gdiplus::Ok && family.IsStyleAvailable(Gdiplus::FontStyleRegular))
                    return candidate;
            }
            return fallback;
        };
        if (code == "eng") {
            uiFace_ = L"Segoe UI";
            storyFace_ = uiFace_;
        } else if (code == "kor") {
            uiFace_ = storyFace_ = pickFace({L"Malgun Gothic", L"Gulim", L"Dotum"}, L"Malgun Gothic");
        } else if (player_common::isGuillemetLocale(code)) {
            uiFace_ = storyFace_ = pickFace({L"Segoe UI", L"Arial", L"Tahoma"}, L"Segoe UI");
        } else if (code == "zh") {
            uiFace_ = L"Microsoft YaHei";
            storyFace_ = uiFace_;
        } else if (code == "jpn") {
            uiFace_ = pickFace({L"Yu Gothic UI", L"Yu Gothic", L"MS Gothic"}, L"MS Gothic");
            // Use fullwidth Japanese metrics (Yu Gothic / MS Gothic) for story body so U+3000
            // paragraph indents and opening brackets 「 align on an exact 1-em grid.
            storyFace_ = pickFace({L"Yu Gothic Medium", L"Yu Gothic", L"MS Gothic", L"Yu Gothic UI"}, uiFace_);
        }
        simulateBattles_ = simulateBattles;
        preferences_ = saves.empty() ? std::filesystem::path{} : saves / L"options.ini";
        hintVisible_ = preferences_.empty() ||
                       GetPrivateProfileIntW(L"Interface", L"ShowControls", 1, preferences_.c_str()) != 0;
        entryOpen_ = entryMenu;
        animateMenus_ = animateMenus;
        menuTime_ = now;
        lastMenuFadeTime_ = 0;
        hasPaintedMenuFade_ = false;
        entrySelection_ = 0;
        dirty_ = true;
        audioGains_ = std::move(audioGains);
        if (session_.stackedLayout()) {
            dialogueFrame_.set(folder / L"ui" / L"dialogue.png");
            lowerDialogueFrame_.set(folder / L"ui" / L"dialogue_lower.png");
        }
        pageTurn_.set(folder / L"ui" / L"page_turn.png");
        activeTint_ = 0;
        if (session_.reactLayout() && (entryOpen_ || !code.empty())) {
            entryLogo_.set(titleLogo);
            entryBackground_.set(folder / L"ui" / L"title_background.png");
            if (!entryBackground_.bitmap) entryBackground_.set(folder / L"backgrounds" / L"BG14.png");
        }
        if (!entryOpen_) show(now);
        return true;
    }

    bool active() const { return active_; }

    void setAudioVolumes(long music, long effects) {
        music_.setVolume(music);
        voice_.setVolume(effects);
        sound_.setVolume(effects);
    }

    void close() {
        if (!active_) return;
        session_.flushHistory();
        releaseTexture();
        resetPlaybackState();
        dialogueFrame_ = {};
        lowerDialogueFrame_ = {};
        pageTurn_ = {};
        localeCode_.clear();
        uiFace_ = nullptr;
        storyFace_ = nullptr;
        preferences_.clear();
        slotCards_ = {};
        saveStatus_.clear();
        confirmOverwrite_ = false;
        slot_ = 1;
        padSelection_ = 0;
        audioGains_.clear();
        owner_ = nullptr;
        scratchFrame_.reset();
        menuFrame_.reset();
        previousMenuFrame_.reset();
        paintedMenu_ = MenuScreen::Story;
        menuTime_ = menuFadeUntil_ = lastMenuFadeTime_ = 0;
        hasPaintedMenuFade_ = false;
        pageTurnFrame_ = 0;
        entryLogo_ = {};
        entryBackground_ = {};
        fadeStarted_ = 0;
        fadeDuration_ = backgroundFadeMode_ = 0;
        creditsAppear_ = creditsY_ = 0;
        since_ = advanceAt_ = historyOpenedAt_ = padMenuSince_ = saveOpenedAt_ = 0;
        enteredRead_ = false;
        entryOpen_ = false;
        Gdiplus::GdiplusShutdown(graphicsToken_);
        graphicsToken_ = 0;
        active_ = false;
    }

    void releaseTexture() {
        if (texture_) texture_->Release();
        texture_ = nullptr;
        dirty_ = true;
    }

    const Session& session() const { return session_; }
    size_t letters() const { return letters_; }
    bool history() const { return history_; }
    bool skipping() const { return skip_; }
    bool voicePlaying() const { return voice_.busy(); }
    bool musicPlaying() const { return music_.busy(); }
    bool soundPlaying() const { return sound_.busy(); }
    enum class InputScreen : unsigned {
        Inactive = 0,
        Title,
        Endings,
        SaveLoad,
        GameOver,
        Credits,
        PadMenu,
        History,
        Choices,
        Reading,
    };

    bool saveScreenOpen() const { return saveMode_ != Action::None; }
    bool titleMenuOpen() const { return active_ && entryOpen_ && !endingsOpen_ && !saveScreenOpen(); }
    bool navigationOpen() const {
        return active_ && (entryOpen_ || saveScreenOpen() || history_ || padMenu_ || gameOverOpen() || session_.page().credits);
    }
    bool gameOverOpen() const { return active_ && !entryOpen_ && session_.page().gameOver; }
    InputScreen inputScreen() const {
        if (!active_) return InputScreen::Inactive;
        if (saveScreenOpen()) return InputScreen::SaveLoad;
        if (entryOpen_) return endingsOpen_ ? InputScreen::Endings : InputScreen::Title;
        if (gameOverOpen()) return InputScreen::GameOver;
        if (session_.page().credits) return InputScreen::Credits;
        if (padMenu_) return InputScreen::PadMenu;
        if (history_) return InputScreen::History;
        if (visibleChoices() > 0) return InputScreen::Choices;
        return InputScreen::Reading;
    }

    bool takeBattleRequest() {
        if (battleHandoff_ != BattleHandoff::Requested) return false;
        saveCheckpoint(Checkpoint::Battle);
        battleHandoff_ = BattleHandoff::Dispatched;
        dirty_ = true;
        voice_.close();
        sound_.close();
        music_.close();
        currentMusic_.clear();
        auto_ = skip_ = false;
        return true;
    }

    void resumeBattle(BattleResult result, ULONGLONG now) {
        if (!session_.battleResult(result)) return;
        menuTime_ = now;
        show(now, false);
    }

    // --- Input Handling & Playback Progression ---

    // A true return asks the host to close the VN and resume its native menu.
    bool updatePad(ULONGLONG now, PadInput input) {
        if (!active_) return false;
        menuTime_ = now;
        if (saveScreenOpen()) { updateSaveScreen(now, input); return false; }
        if (entryOpen_) {
            if (endingsOpen_) {
                if (input == PadInput::Back || input == PadInput::Confirm) {
                    endingsOpen_ = false;
                    dirty_ = true;
                }
                return false;
            }
            if (input == PadInput::Back) return true;
            if (input == PadInput::Confirm) confirmEntry(now);
            else if (input == PadInput::Left || input == PadInput::Right)
                changeSelection(entrySelection_, session_.endingTitles().empty() ? 2 : 3, input);
            return false;
        }
        if (gameOverOpen()) {
            if (input == PadInput::Confirm) confirmGameOver(now);
            else if (input == PadInput::Up || input == PadInput::Down ||
                     input == PadInput::Left || input == PadInput::Right)
                changeSelection(choiceSelection_, 2, input);
            return false;
        }
        if (session_.page().credits) {
            updateCredits(now, input == PadInput::Confirm);
            return false;
        }
        if (padMenu_) {
            if (input == PadInput::Back || input == PadInput::Right) {
                closePadMenu(now);
            } else if (input == PadInput::Up || input == PadInput::Down) {
                changeSelection(padSelection_, _countof(padMenuItems), input);
            } else if (input == PadInput::Confirm) {
                const auto item = padMenuItems[padSelection_];
                if (item.exit) return true;
                closePadMenu(now);
                update(now, item.action);
            }
            return false;
        }
        if (history_) {
            if (input == PadInput::Back || input == PadInput::Left) update(now, Action::History);
            else if (input == PadInput::Up) update(now, Action::Next);
            else if (input == PadInput::Down) update(now, Action::Skip);
            return false;
        }
        if (input == PadInput::Back || input == PadInput::Right) {
            padMenu_ = true;
            padSelection_ = 0;
            padMenuSince_ = now;
            dirty_ = true;
        } else if (input == PadInput::Left) {
            update(now, Action::History);
        } else if (input == PadInput::Confirm && visibleChoices()) {
            update(now, static_cast<Action>(static_cast<unsigned>(Action::Choice1) + choiceSelection_));
        } else if (input == PadInput::Confirm) {
            update(now, Action::Next);
        } else if ((input == PadInput::Up || input == PadInput::Down) && visibleChoices()) {
            changeSelection(choiceSelection_, visibleChoices(), input);
        }
        return false;
    }

    void update(ULONGLONG now, Action action = Action::None) {
        if (!active_) return;
        menuTime_ = now;
        if (action == Action::Hint) { toggleHint(); return; }
        if (padMenu_) return;
        if (saveScreenOpen()) {
            if (action == Action::Next) updateSaveScreen(now, PadInput::Confirm);
            if (action == Action::Slot) updateSaveScreen(now, PadInput::Right);
            return;
        }
        if (entryOpen_) {
            if (endingsOpen_) return;
            if (action == Action::Next) confirmEntry(now);
            else if (action == Action::Load) openSaveScreen(now, Action::Load);
            return;
        }
        if (gameOverOpen()) {
            if (action == Action::Next) confirmGameOver(now);
            else if (action == Action::Load) openSaveScreen(now, Action::Load);
            return;
        }
        if (session_.page().credits) {
            updateCredits(now, action == Action::Next);
            return;
        }
        if (action == Action::History) {
            history_ = !history_;
            if (history_) {
                historyOpenedAt_ = now;
                historyEntries_.clear();
                const auto& trail = session_.trail();
                constexpr size_t historyLimit = 60;
                for (size_t i = trail.size(); i > 0 && historyEntries_.size() < historyLimit; --i) {
                    const auto& item = session_.page(trail[i - 1]);
                    if (item.sceneFrames || !item.battleResults.empty() || item.text.empty()) continue;
                    if (i == trail.size() && letters_ < item.text.size()) continue;
                    historyEntries_.push_back(i - 1);
                }
                historyEnd_ = historyEntries_.size();
            } else {
                shiftClocks(now >= historyOpenedAt_ ? now - historyOpenedAt_ : 0);
            }
            dirty_ = true;
            return;
        }
        if (history_) {
            if (action == Action::Next && historyEnd_ > 1) { --historyEnd_; dirty_ = true; }
            if (action == Action::Skip && historyEnd_ < historyEntries_.size()) {
                ++historyEnd_;
                dirty_ = true;
            }
            return;
        }
        if (outgoingBackground_) {
            const auto elapsed = now >= fadeStarted_ ? now - fadeStarted_ : 0;
            fadeOpacity_ = fadeDuration_ ? (std::min)(1.0f, static_cast<float>(elapsed) / fadeDuration_) : 1.0f;
            if (fadeOpacity_ >= 1.0f) outgoingBackground_.reset();
            dirty_ = true;
        }
        const auto& page = session_.page();
        const auto& text = page.text;
        const bool readBefore = enteredRead_;
        if (action == Action::Auto) {
            auto_ = !auto_;
            skip_ = false;
            dirty_ = true;
        } else if (action == Action::Skip) {
            skip_ = !skip_ && readBefore && session_.linear();
            auto_ = false;
            if (skip_) { voice_.close(); advanceAt_ = now + SkipDelay; }
            dirty_ = true;
        } else if (action == Action::Save || action == Action::Load || action == Action::Slot) {
            openSaveScreen(now, action == Action::Load ? Action::Load : Action::Save);
            return;
        }
        const auto elapsed = now >= since_ ? now - since_ : 0;
        if (page.sceneFrames) {
            const float progress = (std::min)(1.0f, static_cast<float>(elapsed) * 60.0f /
                                                   (page.sceneFrames * 1000.0f));
            if (page.shakeMode) {
                const auto frame = static_cast<unsigned>((std::min)(elapsed, 60000ULL) * 60 / 1000);
                if (frame != shakeFrame_) {
                    shakeFrame_ = frame;
                    dirty_ = true;
                }
            }
            if (page.screenTint) {
                const auto start = previousTint_ >> 24;
                const auto end = *page.screenTint >> 24;
                const auto alpha = static_cast<std::uint32_t>(start * (1.0f - progress) + end * progress);
                const auto nextTint = (*page.screenTint & 0x00FFFFFFu) | (alpha << 24);
                if (nextTint != activeTint_) {
                    activeTint_ = nextTint;
                    dirty_ = true;
                }
            }
            if (layerFading_) {
                if (progress != layerOpacity_) {
                    layerOpacity_ = progress;
                    dirty_ = true;
                }
                if (progress >= 1.0f) {
                    outgoingLayer_.reset();
                    layerFading_ = false;
                }
            }
            if (elapsed >= (page.sceneFrames * 1000 + 59) / 60 && session_.advance()) show(now);
            return;
        }
        const auto timed = page.reveal == Reveal::Instant ? text.size()
                         : page.reveal == Reveal::Fast ? elapsed / 50 * 3 + elapsed % 50 * 3 / 50
                         : page.reveal == Reveal::Slow ? elapsed / 50 : elapsed / 42;
        auto desired = action == Action::Next || skip_ || timed >= text.size()
            ? text.size() : static_cast<size_t>(timed);
        if (desired && desired < text.size() && text[desired] >= 0xDC00 && text[desired] <= 0xDFFF)
            --desired;
        if (desired > letters_) {
            letters_ = desired;
            dirty_ = true;
            if (letters_ == text.size()) {
                session_.markRead();
                advanceAt_ = now + (skip_ ? SkipDelay : 900 + 32 * text.size());
            }
            return;
        }
        if (letters_ != text.size()) return;
        if (action >= Action::Choice1 && action <= Action::Choice4) {
            const auto index = static_cast<size_t>(action) - static_cast<size_t>(Action::Choice1);
            if (session_.choose(index) || (simulateBattles_ && index < 3 &&
                                           session_.battleResult(static_cast<BattleResult>(index)))) show(now);
        } else if (action == Action::Next || (now >= advanceAt_ && (skip_ || (auto_ && !voicePlaying())))) {
            if (action == Action::Next && !simulateBattles_ && !page.battleResults.empty())
                battleHandoff_ = BattleHandoff::Requested;
            else if (session_.advance()) {
                if (skip_) session_.skipScenesBeforeReadDialogue();
                show(now, !(skip_ && session_.wasRead() && session_.linear()));
            }
        }
    }

    bool draw(IDirect3DDevice9* device, bool refresh = true) {
        if (!active_ || !device) return false;
        // A lost handoff frame can be rebuilt from the scene without a confirmation prompt.
        refresh = refresh || !texture_ || owner_ != device;
        if (refresh && animateMenus_) updateMenuFade();
        if (refresh && pageTurn_.bitmap && readyForPageTurn()) {
            constexpr int frames[] = {0, 1, 2, 1};
            const int frame = frames[(GetTickCount64() / 120) % _countof(frames)];
            if (frame != pageTurnFrame_) {
                pageTurnFrame_ = frame;
                dirty_ = true;
            }
        }
        if (refresh && !upload(device)) return false;
        D3DVIEWPORT9 viewport{};
        if (FAILED(device->GetViewport(&viewport)) || !viewport.Width || !viewport.Height) return false;
        player_common::D3D9StateBlockGuard state(device);
        if (!state) return false;
        bool drawn = false;
        if (SUCCEEDED(device->BeginScene())) {
            drawn = drawTexture(device, viewport);
            device->EndScene();
        }
        return drawn;
    }

private:
#ifdef VN_INGAME_AUDIT
    friend struct OverlayAudit;
#endif
    bool westernLayout() const {
        return player_common::isWesternLocale(localeCode_);
    }
    bool usesWordWrap() const { return westernLayout() || localeCode_ == "kor"; }

    enum class BattleHandoff { Idle, Requested, Dispatched };
    enum class MenuScreen { Story, Entry, Save, Load, Pause, History, Endings };
    static constexpr ULONGLONG MenuFadeDuration = 160, SkipDelay = 35;

    void updateMenuFade() {
        const auto screen = saveMode_ == Action::Save ? MenuScreen::Save :
            saveMode_ == Action::Load ? MenuScreen::Load : endingsOpen_ ? MenuScreen::Endings : entryOpen_ ? MenuScreen::Entry :
            padMenu_ ? MenuScreen::Pause : history_ ? MenuScreen::History : MenuScreen::Story;
        if (screen != paintedMenu_) {
            paintedMenu_ = screen;
            if (!scratchFrame_ && previousMenuFrame_) scratchFrame_ = std::move(previousMenuFrame_);
            previousMenuFrame_ = std::move(menuFrame_);
            menuFadeUntil_ = menuTime_ + MenuFadeDuration;
            hasPaintedMenuFade_ = false;
            dirty_ = true;
        }
        if (menuFadeUntil_) {
            if (menuTime_ >= menuFadeUntil_) {
                menuFadeUntil_ = 0;
                if (!scratchFrame_ && previousMenuFrame_) scratchFrame_ = std::move(previousMenuFrame_);
                else previousMenuFrame_.reset();
                hasPaintedMenuFade_ = false;
                dirty_ = true;
            } else if (!hasPaintedMenuFade_ || menuTime_ != lastMenuFadeTime_) {
                lastMenuFadeTime_ = menuTime_;
                hasPaintedMenuFade_ = true;
                dirty_ = true;
            }
        }
    }

    bool readyForPageTurn() const {
        const auto& page = session_.page();
        return !entryOpen_ && !history_ && !padMenu_ && !saveScreenOpen() && !page.text.empty() &&
               letters_ == page.text.size() && page.choices.empty() && page.battleResults.empty();
    }

    Gdiplus::Font storyFont(float size) const {
        using namespace Gdiplus;
        return Font(storyFace_ ? storyFace_ : uiFace_, size, FontStyleRegular, UnitPixel);
    }

    // Size against the complete panel, including the page-turn marker, before
    // the typewriter starts. A late font change would move already visible words.
    struct PanelFit {
        std::wstring text;
        float width = 0, height = 0, size = 27;
        bool marker = false;
        bool hangJapanese = false;
        std::vector<bool> protectedAt;
        std::vector<ReflowBreak> breaks;
    };
    // --- Text Measurement, Legacy UI Catalog & Menu State ---

    mutable std::array<PanelFit, 3> panelFits_{};

    float paintStoryText(Gdiplus::Graphics& canvas, const std::wstring& text, int length,
                        const Gdiplus::Font& font, const Gdiplus::RectF& visible,
                        const Gdiplus::Brush& ink, const Gdiplus::Brush* shadow, bool turn,
                        bool measureOnly = false, bool prewrapped = false) const {
        using namespace Gdiplus;
        if (!length) return 0;
        StringFormat format(StringFormat::GenericTypographic());
        // Lines were fitted before reveal. A second GDI+ wrap can split a long word.
        if (prewrapped) format.SetFormatFlags(format.GetFormatFlags() | StringFormatFlagsNoWrap);
        RectF layout(visible.X, visible.Y, visible.Width, 4096), bounds;
        canvas.MeasureString(text.c_str(), length, &font, layout, &format, &bounds);
        float bottom = bounds.GetBottom();
        RectF icon;
        if (turn && pageTurn_.bitmap) {
            int end = length;
            while (end && std::iswspace(text[end - 1])) --end;
            if (end) {
                RectF last;
                // GDI+ assigns the advance of a shaped cluster (e.g. ——) to
                // its first code unit. Its final unit alone can have zero width.
                for (int begin = end - 1; begin >= 0 && text[begin] != L'\n'; --begin) {
                    CharacterRange tail(begin, end - begin);
                    format.SetMeasurableCharacterRanges(1, &tail);
                    Region region;
                    if (canvas.MeasureCharacterRanges(text.c_str(), length, &font, layout, &format, 1, &region) != Ok ||
                        region.GetBounds(&last, &canvas) != Ok) break;
                    if (last.Width > 0 && last.Height > 0) break;
                }
                constexpr float width = 24, height = 26.4f, gap = 4;
                const bool fits = last.Width > 0 && last.Height > 0 && last.GetRight() + gap + width <= visible.GetRight();
                icon = RectF(fits ? last.GetRight() + gap : visible.X,
                             fits ? last.Y + (last.Height - height) / 2 : bottom, width, height);
                bottom = (std::max)(bottom, icon.GetBottom());
            }
        }
        const float overflow = (std::max)(0.0f, bottom - visible.GetBottom());
        if (measureOnly) return (std::max)(overflow, bounds.Width - visible.Width);
        layout.Y -= overflow;
        const auto state = canvas.Save();
        // A leading Segoe UI "j" extends 3 px left of its advance origin.
        // Allow ink in the existing panel padding without changing line breaks.
        RectF inkClip = visible;
        if (westernLayout()) inkClip.Inflate(3.0f, 0.0f);
        else inkClip.Width += 2.0f;
        canvas.SetClip(inkClip);
        if (shadow) {
            RectF offset = layout;
            offset.Offset(1.5f, 1.5f);
            canvas.DrawString(text.c_str(), length, &font, offset, &format, shadow);
        }
        canvas.DrawString(text.c_str(), length, &font, layout, &format, &ink);
        if (icon.Width > 0) {
            icon.Y -= overflow;
            canvas.DrawImage(pageTurn_.bitmap.get(), icon,
                             static_cast<REAL>(pageTurnFrame_ * 20), 0, 20, 22, UnitPixel);
        }
        canvas.Restore(state);
        return overflow;
    }

    // Only single-root profiles have no UI catalog. Keep their original defaults.
    static const std::unordered_map<std::string, const wchar_t*>& legacyLabels() {
        static const std::unordered_map<std::string, const wchar_t*> defaults = {
            {"resume", L"回到剧情"},
            {"history", L"回看对白"},
            {"auto", L"自动播放"},
            {"skip_read", L"跳过已读"},
            {"save", L"保存"},
            {"load", L"读取"},
            {"hints", L"操作提示"},
            {"exit", L"退回故事菜单"},
            {"unavailable", L"该槽没有可用存档"},
            {"automatic", L"由剧情自动保存"},
            {"overwrite", L"再次确认覆盖存档"},
            {"failed", L"保存失败"},
            {"saved", L"已保存"},
            {"title", L"MELTY BLOOD"},
            {"start", L"开始新游戏"},
            {"continue", L"加载存档"},
            {"endings", L"结局一览"},
            {"title_keys", L"← →  选择     A / Enter  确认     B / Esc  返回"},
            {"unknown", L"？？？"},
            {"cleared", L"已通关"},
            {"locked", L"未解锁"},
            {"endings_keys", L"A / Enter / B / Esc  返回"},
            {"save_title", L"保存剧情"},
            {"load_title", L"读取剧情"},
            {"manual", L"手动存档  "},
            {"autosave", L"自动存档"},
            {"before_battle", L"战斗前"},
            {"before_choice", L"选项前"},
            {"slot", L"存档 "},
            {"empty", L"空槽"},
            {"no_preview", L"无缩略图"},
            {"no_save", L"此处尚无存档"},
            {"load_keys", L"↑↓ 选槽   ←→ 换页／自动档   A / Enter 确认   B / Esc 返回"},
            {"save_keys", L"↑↓ 选槽   ←→ 换页   A / Enter 确认   B / Esc 返回"},
            {"menu", L"剧情菜单"},
            {"hide_hints", L"隐藏操作提示"},
            {"show_hints", L"显示操作提示"},
            {"on", L"开"},
            {"off", L"关"},
            {"menu_keys", L"↑↓ 选择   A / Enter 确认   B / Esc 返回"},
            {"log", L"对话记录"},
            {"speaker", L"说话人"},
            {"text", L"正文"},
            {"dialogue", L"对白"},
            {"narration", L"旁白"},
            {"no_history", L"暂无已显示的对话"},
            {"log_keys", L"↑↓ 滚动   F8 向前   F7 向后   B / Esc / F9 返回"},
            {"help", L"F8 / A 翻页   F9 / ← 记录   F6 自动   F7 快进   F5 保存   F4 读取   Esc / B 菜单   F1 隐藏提示"},
            {"enter", L"进入对局"},
            {"confirm", L"A / F8  确认"},
            {"game_over", L"GAME OVER"},
            {"back", L"返回标题"},
            {"load_game", L"读取存档"},
            {"win", L"1 胜利"},
            {"loss", L"2 失败"},
            {"interrupt", L"3 中断"},
        };
        return defaults;
    }
    const wchar_t* ui(const char* key) const {
        const auto& labels = session_.labels();
        const auto it = labels.find(key);
        return it != labels.end() ? it->second.c_str() : legacyLabels().at(key);
    }

    struct MenuItem { const char* label; Action action; bool exit = false; };
    static constexpr MenuItem padMenuItems[] = {
        {"resume", Action::None},
        {"history", Action::History},
        {"auto", Action::Auto},
        {"skip_read", Action::Skip},
        {"save", Action::Save},
        {"load", Action::Load},
        {"hints", Action::Hint},
        {"exit", Action::None, true},
    };

    size_t visibleChoices() const {
        const auto& page = session_.page();
        if (letters_ != page.text.size()) return 0;
        return !page.choices.empty() ? page.choices.size() :
            simulateBattles_ ? page.battleResults.size() : 0;
    }

    void changeSelection(size_t& selection, size_t count, PadInput input) {
        if (!count) return;
        const bool backward = input == PadInput::Up || input == PadInput::Left;
        selection = (selection + (backward ? count - 1 : 1)) % count;
        dirty_ = true;
    }

    static constexpr unsigned SlotsPerPage = 5;
    static constexpr Checkpoint automaticSlots_[] = {Checkpoint::Battle, Checkpoint::Choice};
    static constexpr unsigned AutomaticSlots = _countof(automaticSlots_);

    void toggleHint() {
        hintVisible_ = !hintVisible_;
        dirty_ = true;
        if (preferences_.empty()) return;
        std::error_code error;
        std::filesystem::create_directories(preferences_.parent_path(), error);
        if (!error)
            WritePrivateProfileStringW(L"Interface", L"ShowControls", hintVisible_ ? L"1" : L"0",
                                       preferences_.c_str());
    }

    void confirmEntry(ULONGLONG now) {
        if (entrySelection_ == 1) {
            openSaveScreen(now, Action::Load);
        } else if (entrySelection_ == 2) {
            endingsOpen_ = true;
            dirty_ = true;
        } else {
            entryOpen_ = false;
            show(now);
        }
    }

    void confirmGameOver(ULONGLONG now) {
        if (choiceSelection_ == 1) {
            openSaveScreen(now, Action::Load);
            return;
        }
        returnToTitle();
    }

    void shiftClocks(ULONGLONG paused) {
        since_ += paused;
        advanceAt_ += paused;
        if (outgoingBackground_) fadeStarted_ += paused;
    }

    void resetPlaybackState() {
        voice_.close();
        sound_.close();
        music_.close();
        currentMusic_.clear();
        creditsStaff_ = {};
        creditsEnd_ = {};
        creditsArt_ = {};
        sceneLayer_ = {};
        portrait_ = {};
        background_ = {};
        panelPortraits_ = {};
        activeTint_ = previousTint_ = 0;
        outgoingBackground_.reset();
        outgoingLayer_.reset();
        fadeOpacity_ = 1.0f;
        layerOpacity_ = 1.0f;
        layerFading_ = false;
        rollFrame_ = creditStartFrame_ = 0;
        creditsSkipped_ = false;
        shakeFrame_ = 0;
        letters_ = 0;
        choiceSelection_ = 0;
        historyEntries_.clear();
        historyEnd_ = 0;
        panelFits_ = {};
        battleHandoff_ = BattleHandoff::Idle;
        auto_ = skip_ = history_ = padMenu_ = false;
        saveMode_ = Action::None;
        endingsOpen_ = false;
        entrySelection_ = 0;
    }

    void returnToTitle() {
        session_.restart();
        resetPlaybackState();
        entryOpen_ = true;
        dirty_ = true;
    }

    void updateCredits(ULONGLONG now, bool skip) {
        const auto& credits = *session_.page().credits;
        const auto elapsed = (now >= since_ ? now - since_ : 0) * 60 / 1000;
        const auto frame = creditStartFrame_ + elapsed;
        if (frame >= credits.frames) {
            returnToTitle();
        } else if (skip && frame < credits.frames - 60) {
            if (creditsSkipped_ || !credits.glow.empty()) {
                since_ = now;
                creditStartFrame_ = rollFrame_ = credits.frames - 60;
            } else {
                rollFrame_ = static_cast<unsigned>(frame);
            }
            creditsSkipped_ = true;
            dirty_ = true;
        } else if (rollFrame_ != frame) {
            rollFrame_ = static_cast<unsigned>(frame);
            dirty_ = true;
        }
    }

    // --- Save/Load Screen & Thumbnail Capture ---

    static constexpr unsigned LastSavePage = (SaveSlots + SlotsPerPage - 1) / SlotsPerPage;
    unsigned savePage() const { return slot_ > SaveSlots ? 0 : 1 + (slot_ - 1) / SlotsPerPage; }
    static unsigned firstSlot(unsigned page) { return page ? 1 + (page - 1) * SlotsPerPage : SaveSlots + 1; }
    static unsigned slotsOnPage(unsigned page) {
        return page ? (std::min)(SlotsPerPage, SaveSlots + 1 - firstSlot(page)) : AutomaticSlots;
    }
    static Checkpoint checkpointForSlot(unsigned slot) {
        return automaticSlots_[slot - SaveSlots - 1];
    }

    void openSaveScreen(ULONGLONG now, Action mode) {
        saveMode_ = mode;
        if (mode == Action::Load) slot_ = firstSlot(0);
        else if (!savePage()) slot_ = 1;
        saveOpenedAt_ = now;
        refreshSlots();
        dirty_ = true;
    }

    void refreshSlots() {
        const unsigned page = savePage();
        const unsigned first = firstSlot(page);
        for (unsigned row = 0; row < SlotsPerPage; ++row) {
            const unsigned slot = first + row;
            if (row >= slotsOnPage(page)) slotCards_[row].reset();
            else if (page) slotCards_[row] = session_.slotInfo(slot);
            else slotCards_[row] = session_.checkpointInfo(checkpointForSlot(slot));
        }
        saveStatus_.clear();
        confirmOverwrite_ = false;
    }

    void closeSaveScreen(ULONGLONG now) {
        shiftClocks(now >= saveOpenedAt_ ? now - saveOpenedAt_ : 0);
        saveMode_ = Action::None;
        dirty_ = true;
    }

    void updateSaveScreen(ULONGLONG now, PadInput input) {
        if (input == PadInput::None) return;
        dirty_ = true;
        if (input == PadInput::Back) {
            if (!confirmOverwrite_) { closeSaveScreen(now); return; }
            confirmOverwrite_ = false;
            saveStatus_.clear();
            return;
        }
        if (input != PadInput::Confirm) {
            const unsigned previousPage = savePage();
            const unsigned first = firstSlot(previousPage);
            constexpr unsigned count = SaveSlots + AutomaticSlots;
            const unsigned index = previousPage ? slot_ + AutomaticSlots - 1 : slot_ - first;
            if (input == PadInput::Up || input == PadInput::Down) {
                const unsigned next = (index + (input == PadInput::Up ? count - 1 : 1)) % count;
                slot_ = next < AutomaticSlots ? firstSlot(0) + next : next - AutomaticSlots + 1;
            } else if (input == PadInput::Left || input == PadInput::Right) {
                constexpr unsigned pages = LastSavePage + 1;
                const unsigned nextPage = (previousPage + (input == PadInput::Left ? pages - 1 : 1)) % pages;
                slot_ = firstSlot(nextPage) + (std::min)(slot_ - first, slotsOnPage(nextPage) - 1);
            }
            if (savePage() != previousPage) refreshSlots();
            confirmOverwrite_ = false;
            saveStatus_.clear();
            return;
        }
        if (saveMode_ == Action::Load) {
            const bool loaded = slot_ <= SaveSlots ? session_.load(slot_) : session_.loadCheckpoint(checkpointForSlot(slot_));
            if (!loaded) { saveStatus_ = ui("unavailable"); return; }
            closeSaveScreen(now);
            auto_ = skip_ = false;
            entryOpen_ = false;
            show(now, false, false);
            return;
        }
        if (!savePage()) { saveStatus_ = ui("automatic"); return; }
        const bool occupied = slotCards_[slot_ - firstSlot(savePage())].has_value();
        if (occupied && !confirmOverwrite_) {
            confirmOverwrite_ = true;
            saveStatus_ = ui("overwrite");
            return;
        }
        const auto preview = thumbnail();
        if (preview.empty() || !session_.save(slot_, preview)) {
            saveStatus_ = ui("failed");
            return;
        }
        refreshSlots();
        saveStatus_ = ui("saved");
    }

    std::vector<char> thumbnail() const {
        using namespace Gdiplus;
        Bitmap scene(Width, Height, PixelFormat32bppARGB);
        if (scene.GetLastStatus() != Ok) return {};
        paint(scene, true);
        Bitmap previewImage(ThumbnailWidth, ThumbnailHeight, PixelFormat32bppRGB);
        if (previewImage.GetLastStatus() != Ok) return {};
        {
            Graphics scaled(&previewImage);
            scaled.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            if (scaled.DrawImage(&scene, Rect(0, 0, ThumbnailWidth, ThumbnailHeight)) != Ok) return {};
        }
        std::vector<char> pixels(ThumbnailBytes);
        BitmapData data{};
        const Rect bounds(0, 0, ThumbnailWidth, ThumbnailHeight);
        if (previewImage.LockBits(&bounds, ImageLockModeRead, PixelFormat32bppRGB, &data) != Ok) return {};
        for (int row = 0; row < ThumbnailHeight; ++row)
            std::memcpy(pixels.data() + static_cast<size_t>(row) * ThumbnailWidth * 4,
                        static_cast<const char*>(data.Scan0) + static_cast<ptrdiff_t>(row) * data.Stride,
                        ThumbnailWidth * 4);
        if (previewImage.UnlockBits(&data) != Ok) return {};
        return pixels;
    }

    // --- Menu, History, Game Over & Credits Rendering ---

    struct MenuInk {
        Gdiplus::SolidBrush rule{Gdiplus::Color(135, 162, 180, 198)};
        Gdiplus::SolidBrush divider{Gdiplus::Color(57, 162, 180, 198)};
        Gdiplus::SolidBrush text{Gdiplus::Color(236, 240, 244)};
        Gdiplus::SolidBrush secondary{Gdiplus::Color(185, 197, 216)};
        Gdiplus::SolidBrush cursor{Gdiplus::Color(175, 28, 28)};
    };

    template<class DestRect, class Coord>
    static void drawImageAlpha(Gdiplus::Graphics& canvas, Gdiplus::Image* img, const DestRect& dst,
                               Coord sx, Coord sy, Coord sw, Coord sh, float opacity) {
        if (!img || opacity <= 0.0f) return;
        if (opacity >= 1.0f) {
            canvas.DrawImage(img, dst, sx, sy, sw, sh, Gdiplus::UnitPixel);
            return;
        }
        Gdiplus::ImageAttributes blend;
        if (!player_common::setAlphaAttributes(blend, opacity)) return;
        canvas.DrawImage(img, dst, sx, sy, sw, sh, Gdiplus::UnitPixel, &blend);
    }

    static void paintFrameFill(Gdiplus::Graphics& canvas, Gdiplus::Image& frame,
                               const Gdiplus::RectF& box, Gdiplus::REAL opacity) {
        using namespace Gdiplus;
        // Sample the interior so the window's portrait cutout does not become a seam.
        const auto width = static_cast<REAL>(frame.GetWidth());
        const auto height = static_cast<REAL>(frame.GetHeight());
        drawImageAlpha(canvas, &frame, box, width * 0.25f, height * 0.05f,
                       width * 0.5f, height * 0.9f, opacity);
    }

    void paintMenuSurface(Gdiplus::Graphics& canvas, const Gdiplus::RectF& box) const {
        using namespace Gdiplus;
        LinearGradientBrush surface(box, Color(158, 23, 31, 44), Color(176, 12, 21, 34),
                                    LinearGradientModeVertical);
        canvas.FillRectangle(&surface, box);
        if (dialogueFrame_.bitmap) paintFrameFill(canvas, *dialogueFrame_.bitmap, box, 0.18f);
    }

    static void paintMenuCursor(Gdiplus::Graphics& canvas, const MenuInk& ink, float x, float y) {
        using namespace Gdiplus;
        const PointF corners[] = {{x, y - 4}, {x + 4, y}, {x, y + 4}, {x - 4, y}};
        canvas.FillPolygon(&ink.cursor, corners, static_cast<INT>(_countof(corners)));
    }

    static void paintMenuBackdrop(Gdiplus::Graphics& canvas, BYTE topAlpha, BYTE bottomAlpha) {
        using namespace Gdiplus;
        const RectF screen(0, 0, Width, Height);
        const LinearGradientBrush shade(screen, Color(topAlpha, 11, 16, 34), Color(bottomAlpha, 6, 10, 22),
                                        LinearGradientModeVertical);
        canvas.FillRectangle(&shade, screen);
    }

    void menuFrame(Gdiplus::Graphics& canvas, const MenuInk& ink,
                   const Gdiplus::RectF& box, const wchar_t* heading) const {
        using namespace Gdiplus;
        paintMenuBackdrop(canvas, 240, 222);
        canvas.FillRectangle(&ink.rule, box.X + 22, box.Y + 64, box.Width - 44, 1.0f);
        canvas.FillRectangle(&ink.cursor, box.X + 22, box.Y + 64, 54.0f, 1.0f);
        canvas.FillRectangle(&ink.rule, box.X + 22, box.GetBottom() - 45, box.Width - 44, 1.0f);
        const Font font(uiFace_, 32, FontStyleRegular, UnitPixel);
        canvas.DrawString(heading, -1, &font, PointF(box.X + 24, box.Y + 14), &ink.text);
    }

    void menuFooter(Gdiplus::Graphics& canvas, const MenuInk& ink, const Gdiplus::RectF& box,
                           const wchar_t* controls, const wchar_t* status = L"") const {
        using namespace Gdiplus;
        const Font font(uiFace_, 16, FontStyleRegular, UnitPixel);
        canvas.DrawString(controls, -1, &font, PointF(box.X + 24, box.GetBottom() - 35), &ink.secondary);
        StringFormat right;
        right.SetAlignment(StringAlignmentFar);
        canvas.DrawString(status, -1, &font, RectF(box.X + 24, box.GetBottom() - 35,
                                                  box.Width - 48, 25), &right, &ink.text);
    }

    void paintEntryMenu(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const RectF screen(0, 0, Width, Height);
        LinearGradientBrush shade(screen, Color(117, 3, 5, 16), Color(237, 4, 7, 17),
                                  LinearGradientModeVertical);
        const Color tones[] = {Color(117, 3, 5, 16), Color(14, 3, 5, 16), Color(0, 3, 5, 16),
                               Color(155, 4, 7, 17), Color(237, 4, 7, 17)};
        const REAL stops[] = {0.0f, 0.24f, 0.43f, 0.79f, 1.0f};
        shade.SetInterpolationColors(tones, stops, static_cast<INT>(_countof(stops)));
        canvas.FillRectangle(&shade, screen);
        StringFormat centered;
        centered.SetAlignment(StringAlignmentCenter);
        if (entryLogo_.bitmap) {
            canvas.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            canvas.DrawImage(entryLogo_.bitmap.get(), RectF(150, 138, 660, 660.0f * 75 / 512));
        } else {
            const Font title(L"Times New Roman", 70, FontStyleRegular, UnitPixel);
            canvas.DrawString(ui("title"), -1, &title, RectF(0, 144, Width, 84), &centered, &ink.text);
        }
        const Font font(uiFace_, 26, FontStyleRegular, UnitPixel);
        const wchar_t* labels[] = {ui("start"), ui("continue"), ui("endings")};
        const size_t count = session_.endingTitles().empty() ? 2 : _countof(labels);
        constexpr float itemWidth = 228.0f;
        const float first = (Width - itemWidth - (count - 1) * 268.0f) / 2;
        for (size_t i = 0; i < count; ++i) {
            const float x = first + i * 268.0f;
            const bool selected = i == entrySelection_;
            if (selected) {
                const RectF field(x, 532, itemWidth, 56);
                LinearGradientBrush light(field, Color(0, 201, 211, 237), Color(0, 201, 211, 237),
                                          LinearGradientModeHorizontal);
                const Color shine[] = {Color(0, 201, 211, 237), Color(34, 201, 211, 237), Color(0, 201, 211, 237)};
                const REAL positions[] = {0.0f, 0.5f, 1.0f};
                light.SetInterpolationColors(shine, positions, static_cast<INT>(_countof(positions)));
                canvas.FillRectangle(&light, field);
            }
            canvas.FillRectangle(&ink.divider, x, 588.0f, itemWidth, 1.0f);
            if (selected) canvas.FillRectangle(&ink.cursor, x + (itemWidth - 74) / 2, 587.0f, 74.0f, 2.0f);
            canvas.DrawString(labels[i], -1, &font, RectF(x, 545, itemWidth, 37), &centered,
                              selected ? &ink.text : &ink.secondary);
        }
        const Font controls(uiFace_, 16, FontStyleRegular, UnitPixel);
        canvas.DrawString(ui("title_keys"), -1, &controls,
                          RectF(0, 660, Width, 27), &centered, &ink.secondary);
    }

    float endingTitleSize(Gdiplus::Graphics& canvas, const wchar_t* text, float width) const {
        float size = westernLayout() ? 17.0f : localeCode_ == "kor" ? 22.0f : 23.0f;
        if (!usesWordWrap()) return size;
        for (; size > 12; --size) {
            const auto font = storyFont(size);
            Gdiplus::RectF bounds;
            if (canvas.MeasureString(text, -1, &font, Gdiplus::PointF(), &bounds) == Gdiplus::Ok &&
                bounds.Width <= width) break;
        }
        return size;
    }

    void paintEndingList(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const RectF box(78, 35, 804, 650);
        menuFrame(canvas, ink, box, ui("endings"));
        constexpr float subtitleX = 406;
        const float titleX = box.X + 33, titleWidth = subtitleX - titleX - 8;
        StringFormat titleFormat;
        titleFormat.SetFormatFlags(StringFormatFlagsNoWrap);
        titleFormat.SetTrimming(StringTrimmingEllipsisCharacter);
        const Font english(L"Times New Roman", 21, FontStyleItalic, UnitPixel);
        const Font state(uiFace_, 17, FontStyleRegular, UnitPixel);
        StringFormat right;
        right.SetAlignment(StringAlignmentFar);
        unsigned cleared = 0;
        float y = 108;
        for (const auto& ending : session_.endingTitles()) {
            const bool completed = session_.clearedEnding(ending.node);
            cleared += completed;
            const auto* label = completed ? ending.title.c_str() : ui("unknown");
            const auto title = storyFont(endingTitleSize(canvas, label, titleWidth));
            canvas.DrawString(label, -1, &title, RectF(titleX, y + 13, titleWidth, 46), &titleFormat,
                              completed ? &ink.text : &ink.secondary);
            if (completed)
                canvas.DrawString(ending.subtitle.c_str(), -1, &english, PointF(subtitleX, y + 16), &ink.secondary);
            canvas.DrawString(completed ? ui("cleared") : ui("locked"), -1, &state,
                              RectF(box.GetRight() - 152, y + 16, 120, 25), &right,
                              completed ? &ink.text : &ink.secondary);
            y += 64;
            canvas.FillRectangle(&ink.divider, box.X + 24, y, box.Width - 48, 1.0f);
        }
        const auto progress = std::to_wstring(cleared) + L" / " +
                              std::to_wstring(session_.endingTitles().size());
        menuFooter(canvas, ink, box, ui("endings_keys"), progress.c_str());
    }

    static bool hasKoreanAutoOrphan(const std::wstring& wrapped, const std::wstring& src) {
        auto isTrail = [](wchar_t c) {
            return c == L' ' || c == L'.' || c == L',' || c == L'!' || c == L'?' ||
                   c == L'「' || c == L'」' || c == L'『' || c == L'』' || c == L'"' ||
                   c == L'\'' || c == L'“' || c == L'”' || c == L'’' || c == L')' || c == L'(';
        };
        // Walk source paragraphs separated by authored \n / \u2028 in lockstep with wrapped lines.
        size_t si = 0, wi = 0;
        while (si <= src.size() && wi <= wrapped.size()) {
            size_t sEnd = si;
            while (sEnd < src.size() && src[sEnd] != L'\n' && src[sEnd] != L'\u2028') ++sEnd;
            const size_t wStart = wi;
            size_t nonWsSrc = 0;
            for (size_t k = si; k < sEnd; ++k) if (!std::iswspace(src[k])) ++nonWsSrc;
            size_t matched = 0, wEnd = wi;
            while (wEnd < wrapped.size() && matched < nonWsSrc) {
                if (!std::iswspace(wrapped[wEnd])) ++matched;
                ++wEnd;
            }
            while (wEnd < wrapped.size() && wrapped[wEnd] != L'\n') ++wEnd;
            // Only inspect paragraphs where reflow inserted at least one automatic newline.
            if (wrapped.find(L'\n', wStart) < wEnd) {
                for (size_t ls = wStart; ls < wEnd;) {
                    size_t le = wrapped.find(L'\n', ls);
                    if (le == std::wstring::npos || le > wEnd) le = wEnd;
                    size_t core = 0;
                    for (size_t k = ls; k < le; ++k) if (!isTrail(wrapped[k])) ++core;
                    if (core <= 1) return true;
                    ls = le + 1;
                }
            }
            si = sEnd + 1;
            wi = wEnd + 1;
        }
        return false;
    }

    void paintSaveScreen(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        constexpr float listX = 74, previewX = 441, previewW = 450;
        const RectF box(40, 35, 880, 650);
        menuFrame(canvas, ink, box, saveMode_ == Action::Save ? ui("save_title") : ui("load_title"));
        Font label(uiFace_, 22, FontStyleRegular, UnitPixel);
        Font selectedLabel(uiFace_, 22, FontStyleBold, UnitPixel);
        Font detailFont(uiFace_, 17, FontStyleRegular, UnitPixel);
        const unsigned page = savePage();
        const unsigned first = firstSlot(page);
        const auto caption = page ? ui("manual") + std::to_wstring(page) + L" / " + std::to_wstring(LastSavePage) :
            std::wstring(ui("autosave"));
        StringFormat alignRight;
        alignRight.SetAlignment(StringAlignmentFar);
        canvas.DrawString(caption.c_str(), -1, &detailFont, RectF(665, 63, 230, 26), &alignRight, &ink.secondary);
        const wchar_t* checkpointLabels[] = {ui("before_battle"), ui("before_choice")};
        static_assert(_countof(checkpointLabels) == AutomaticSlots);
        const unsigned rows = slotsOnPage(page);
        for (unsigned i = 0; i < rows; ++i) {
            const float y = 115.0f + 99.0f * i;
            const bool selected = first + i == slot_;
            if (selected) paintMenuCursor(canvas, ink, listX + 4, y + 26);
            const auto& info = slotCards_[i];
            const auto id = first <= SaveSlots ? ui("slot") + std::to_wstring(first + i) :
                std::wstring(checkpointLabels[i]);
            canvas.DrawString(id.c_str(), -1, selected ? &selectedLabel : &label,
                              PointF(listX + 19, y + 11), selected ? &ink.text : &ink.secondary);
            const std::wstring detail = info ? (info->route.empty() ? info->time : info->route) : ui("empty");
            canvas.DrawString(detail.c_str(), -1, &detailFont, RectF(listX + 19, y + 47, 306, 49), nullptr, &ink.secondary);
            if (i + 1 < rows)
                canvas.FillRectangle(&ink.divider, listX + 19, y + 82, 300.0f, 1.0f);
        }
        const auto& selected = slotCards_[slot_ - first];
        constexpr float shotTop = 148, maxShotHeight = 315, summaryBottom = 627;
        constexpr float summaryWidth = maxShotHeight * 4.0f / 3.0f;
        float shotHeight = maxShotHeight, summarySize = 20;
        std::wstring summary;
        StringFormat summaryFormat(StringFormat::GenericTypographic());
        summaryFormat.SetFormatFlags(summaryFormat.GetFormatFlags() | StringFormatFlagsNoWrap);
        if (selected) {
            // A long localized chapter title can otherwise run into the timestamp.
            RectF stamp;
            canvas.MeasureString(selected->time.c_str(), -1, &detailFont, PointF(0, 0), &stamp);
            const float routeWidth = previewW - 30 - stamp.Width - 6;
            for (float size = 19; size >= 12; --size) {
                const Font routeFont(uiFace_, size, FontStyleBold, UnitPixel);
                RectF route;
                canvas.MeasureString(selected->route.c_str(), -1, &routeFont, PointF(0, 0), &route);
                if (route.Width > routeWidth && size > 12) continue;
                canvas.DrawString(selected->route.c_str(), -1, &routeFont, PointF(previewX + 15, 137 - size), &ink.text);
                break;
            }
            canvas.DrawString(selected->time.c_str(), -1, &detailFont,
                              RectF(previewX + 15, 122, previewW - 30, 24), &alignRight, &ink.secondary);
            constexpr float minShotHeight = 125;
            const auto protectedAt = protectedBreaks(selected->text);
            const bool isJpn = localeCode_ == "jpn";
            const bool isKor = localeCode_ == "kor";
            const bool wordWrap = usesWordWrap();
            const bool dashOnlyQuote = player_common::isGuillemetLocale(localeCode_) &&
                selected->text.find(L"——") != std::wstring::npos &&
                selected->text.find_first_not_of(L"«»— \n") == std::wstring::npos;
            for (;;) {
                const auto font = storyFont(summarySize);
                const bool atFloor = summarySize <= 13;
                summary = reflowDialogue(canvas, selected->text, static_cast<int>(selected->text.size()),
                                         font, summaryWidth, true, protectedAt, isJpn, wordWrap, atFloor);
                if (dashOnlyQuote && !atFloor && summary != selected->text) {
                    summarySize -= 1;
                    continue;
                }
                if (isKor && !atFloor && hasKoreanAutoOrphan(summary, selected->text)) {
                    summarySize -= 1;
                    continue;
                }
                RectF bounds;
                canvas.MeasureString(summary.c_str(), -1, &font, RectF(0, 0, summaryWidth, 4096),
                                     &summaryFormat, &bounds);
                const float available = summaryBottom - shotTop - 24 - std::ceil(bounds.Height);
                shotHeight = (std::min)(maxShotHeight, available);
                if (shotHeight >= minShotHeight || summarySize <= 13) {
                    shotHeight = (std::max)(minShotHeight, shotHeight);
                    break;
                }
                summarySize -= 1;
            }
        }
        const float shotWidth = shotHeight * 4.0f / 3.0f;
        const RectF shotArea(previewX + (previewW - shotWidth) / 2, shotTop, shotWidth, shotHeight);
        if (selected && selected->thumbnail.size() == ThumbnailBytes) {
            Bitmap shot(ThumbnailWidth, ThumbnailHeight, ThumbnailWidth * 4, PixelFormat32bppRGB,
                        reinterpret_cast<BYTE*>(const_cast<char*>(selected->thumbnail.data())));
            canvas.DrawImage(&shot, shotArea);
            const Pen frame(Color(122, 159, 176, 204));
            canvas.DrawRectangle(&frame, RectF(shotArea.X - .5f, shotArea.Y - .5f,
                                               shotArea.Width + 1, shotArea.Height + 1));
        } else {
            StringFormat center;
            center.SetAlignment(StringAlignmentCenter);
            center.SetLineAlignment(StringAlignmentCenter);
            canvas.DrawString(selected ? ui("no_preview") : ui("no_save"), -1, &label,
                              shotArea, &center, &ink.secondary);
        }
        if (selected) {
            const float divider = shotArea.GetBottom() + 9;
            canvas.FillRectangle(&ink.divider, previewX + 15, divider, previewW - 30, 1.0f);
            const auto summaryFont = storyFont(summarySize);
            const float top = divider + 10;
            canvas.DrawString(summary.c_str(), -1, &summaryFont,
                              RectF(previewX + (previewW - summaryWidth) / 2, top, summaryWidth, summaryBottom - top),
                              &summaryFormat, &ink.text);
        }
        const auto* controls = saveMode_ == Action::Load ? ui("load_keys")
                                                        : ui("save_keys");
        menuFooter(canvas, ink, box, controls, saveStatus_.c_str());
    }

    void paintPauseMenu(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const RectF box(247, 86, 466, 548);
        menuFrame(canvas, ink, box, ui("menu"));
        const Font font(uiFace_, 23, FontStyleRegular, UnitPixel);
        StringFormat right;
        right.SetAlignment(StringAlignmentFar);
        for (size_t i = 0; i < _countof(padMenuItems); ++i) {
            const float y = 164.0f + static_cast<float>(i) * 49.0f;
            const bool selected = i == padSelection_;
            if (selected) paintMenuCursor(canvas, ink, 281, y + 22);
            const auto& item = padMenuItems[i];
            const auto* label = item.action == Action::Hint
                ? (hintVisible_ ? ui("hide_hints") : ui("show_hints")) : ui(item.label);
            canvas.DrawString(label, -1, &font, PointF(300, y + 7), selected ? &ink.text : &ink.secondary);
            if (item.action == Action::Auto || item.action == Action::Skip) {
                const bool enabled = item.action == Action::Auto ? auto_ : skip_;
                canvas.DrawString(enabled ? ui("on") : ui("off"), -1, &font,
                                  RectF(580, y + 7, 83, 32), &right, &ink.secondary);
            }
        }
        menuFooter(canvas, ink, box, ui("menu_keys"));
    }

    void paintHistory(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const RectF box(40, 38, 880, 644);
        menuFrame(canvas, ink, box, ui("log"));
        const Font heading(uiFace_, 17, FontStyleRegular, UnitPixel);
        const auto font = storyFont(21);
        constexpr float left = 66, divider = 222, textX = 239, right = 890;
        constexpr float top = 148, bottom = 623, textWidth = right - textX - 12;
        canvas.DrawString(ui("speaker"), -1, &heading, PointF(left + 12, 113), &ink.secondary);
        canvas.DrawString(ui("text"), -1, &heading, PointF(textX, 113), &ink.secondary);
        canvas.FillRectangle(&ink.divider, left, top - 5, right - left, 1.0f);
        struct Row { const Page* page; std::wstring text; float height; };
        std::vector<Row> rows;
        const bool wordWrap = usesWordWrap();
        const bool reflow = session_.reactLayout() || wordWrap;
        const bool hangJapanese = localeCode_ == "jpn";
        StringFormat bodyFormat(StringFormat::GenericTypographic());
        // Clip each row explicitly so the text column retains glyph overhangs.
        bodyFormat.SetFormatFlags(bodyFormat.GetFormatFlags() | StringFormatFlagsNoClip);
        if (wordWrap) bodyFormat.SetFormatFlags(bodyFormat.GetFormatFlags() | StringFormatFlagsNoWrap);
        bodyFormat.SetTrimming(StringTrimmingEllipsisCharacter);
        float used = 0;
        for (size_t i = historyEntries_.size() - historyEnd_; i < historyEntries_.size(); ++i) {
            const auto& page = session_.page(session_.trail()[historyEntries_[i]]);
            auto text = reflow ?
                reflowDialogue(canvas, page.text, static_cast<int>(page.text.size()), font, textWidth,
                               false, hangJapanese, wordWrap, true) : page.text;
            RectF bounds;
            canvas.MeasureString(text.c_str(), -1, &font, RectF(0, 0, textWidth, 4096), &bodyFormat, &bounds);
            const float height = (std::max)(42.0f, std::ceil(bounds.Height) + 16);
            if (used + height > bottom - top && !rows.empty()) break;
            rows.push_back({&page, std::move(text), (std::min)(height, bottom - top)});
            used += height;
        }
        float y = top;
        StringFormat clip;
        clip.SetTrimming(StringTrimmingEllipsisCharacter);
        for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
            const auto& page = *row->page;
            const bool quote = startsWithSpeechQuote(page.text);
            const auto* speaker = page.speaker.empty() ? (quote ? ui("dialogue") : ui("narration")) : page.speaker.c_str();
            canvas.DrawString(speaker, -1, &heading, RectF(left + 12, y + 10, divider - left - 22, 28),
                              &clip, &ink.secondary);
            const auto bodyState = canvas.Save();
            canvas.SetClip(RectF(textX - 3, y + 7, textWidth + 6, row->height - 13), CombineModeIntersect);
            canvas.DrawString(row->text.c_str(), -1, &font, RectF(textX, y + 7, textWidth, row->height - 13),
                              &bodyFormat, &ink.text);
            canvas.Restore(bodyState);
            y += row->height;
            if (row + 1 != rows.rend())
                canvas.FillRectangle(&ink.divider, left, y - 1, right - left, 1.0f);
        }
        if (rows.empty()) canvas.DrawString(ui("no_history"), -1, &font, PointF(textX, top), &ink.secondary);
        const auto range = rows.empty() ? L"0" :
            std::to_wstring(historyEnd_ - rows.size() + 1) + L"–" + std::to_wstring(historyEnd_) +
            L" / " + std::to_wstring(historyEntries_.size());
        menuFooter(canvas, ink, box, ui("log_keys"), range.c_str());
    }

    void paintControls(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const Font font(uiFace_, 14, FontStyleRegular, UnitPixel);
        const RectF box(72, 677, 816, 29);
        paintMenuSurface(canvas, box);
        StringFormat center;
        center.SetAlignment(StringAlignmentCenter);
        center.SetLineAlignment(StringAlignmentCenter);
        canvas.DrawString(ui("help"),
                          -1, &font, box, &center, &ink.text);
    }

    void paintBattlePrompt(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        const MenuInk ink;
        const RectF box((Width - 388.0f) / 2, (Height - 58.0f) / 2, 388, 58);
        paintMenuBackdrop(canvas, 154, 178);
        paintMenuSurface(canvas, box);
        canvas.FillRectangle(&ink.rule, box.X, box.Y, box.Width, 1.0f);
        canvas.FillRectangle(&ink.cursor, box.X, box.Y, 46.0f, 1.0f);
        canvas.FillRectangle(&ink.divider, box.X, box.GetBottom() - 1, box.Width, 1.0f);
        StringFormat align;
        align.SetLineAlignment(StringAlignmentCenter);
        RectF content(box.X + 25, box.Y, box.Width - 50, box.Height);
        const Font heading(uiFace_, 26, FontStyleRegular, UnitPixel);
        canvas.DrawString(ui("enter"), -1, &heading, content, &align, &ink.text);
        const Font controls(uiFace_, 16, FontStyleRegular, UnitPixel);
        align.SetAlignment(StringAlignmentFar);
        canvas.DrawString(ui("confirm"), -1, &controls, content, &align, &ink.secondary);
    }

    void paintGameOver(Gdiplus::Graphics& canvas) const {
        using namespace Gdiplus;
        canvas.Clear(Color(3, 3, 3));
        const Font heading(L"Times New Roman", 46, FontStyleRegular, UnitPixel);
        const SolidBrush bright(Color(245, 245, 245)), muted(Color(164, 169, 181));
        StringFormat center;
        center.SetAlignment(StringAlignmentCenter);
        canvas.DrawString(ui("game_over"), -1, &heading, RectF(0, 257, Width, 66), &center, &bright);
        StringFormat singleLine;
        singleLine.SetAlignment(StringAlignmentCenter);
        singleLine.SetFormatFlags(StringFormatFlagsNoWrap);
        const wchar_t* options[] = {ui("back"), ui("load_game")};
        constexpr float kBtnWidth = 240.0f;
        constexpr float kBtnMaxText = 232.0f;
        float labelSize = 22.0f;
        while (labelSize > 16.0f) {
            const Font probe(uiFace_, labelSize, FontStyleRegular, UnitPixel);
            bool fits = true;
            for (const wchar_t* opt : options) {
                RectF box{};
                if (canvas.MeasureString(opt, -1, &probe, PointF(0, 0), &singleLine, &box) == Ok &&
                    box.Width > kBtnMaxText) {
                    fits = false;
                    break;
                }
            }
            if (fits) break;
            labelSize -= 1.0f;
        }
        const Font label(uiFace_, labelSize, FontStyleRegular, UnitPixel);
        const float textY = 366.0f + (22.0f - labelSize) * 0.5f;
        for (size_t i = 0; i < _countof(options); ++i) {
            const auto x = 234.0f + 252.0f * static_cast<float>(i);
            const bool selected = i == choiceSelection_;
            canvas.DrawString(options[i], -1, &label, RectF(x, textY, kBtnWidth, 36.0f), &singleLine,
                              selected ? &bright : &muted);
            if (selected) canvas.FillRectangle(&bright, x + 88.0f, 400.0f, 64.0f, 1.0f);
        }
    }

    void paintCredits(Gdiplus::Graphics& canvas, const Credits& credits) const {
        using namespace Gdiplus;
        canvas.Clear(Color(0, 0, 0));
        constexpr float scale = 1.5f;
        if (!credits.glow.empty()) {
            auto* staff = creditsStaff_.bitmap.get();
            auto* glow = creditsEnd_.bitmap.get();
            if (!staff || !glow) return;
            const int top = 480 - static_cast<int>(rollFrame_ * credits.speedHundredths / 100);
            for (int tile = (std::max)(0, (-32 - top) / 60); tile < 80; ++tile) {
                const int y = top + tile * 60;
                if (y > 448) break;
                if (y < 0) continue;
                const float alpha = (std::clamp)((std::min)(y - 16, 432 - y) / 8.0f, 0.0f, 1.0f);
                const RectF rect(126 * scale, y * scale, 512 * scale, 32 * scale);
                drawImageAlpha(canvas, glow, rect, 0.f, static_cast<float>(tile * 60), 512.f, 32.f, 1.0f - alpha);
                drawImageAlpha(canvas, staff, rect, 0.f, static_cast<float>(tile * 60), 512.f, 32.f, alpha);
            }
            return;
        }
        if (creditsArt_.bitmap && (creditsSkipped_ || rollFrame_ >= creditsAppear_)) {
            const float opacity = creditsSkipped_ ? 1.0f : (std::min)(1.0f, (rollFrame_ - creditsAppear_) / 60.0f);
            drawImageAlpha(canvas, creditsArt_.bitmap.get(),
                           RectF(64 * scale, creditsY_ * scale, 512 * scale, 384 * scale),
                           0.f, 0.f, 512.f, 384.f, opacity);
        }
        if (!creditsSkipped_ && creditsStaff_.bitmap) {
            auto* staff = creditsStaff_.bitmap.get();
            const int y = 480 - static_cast<int>(rollFrame_ * credits.speedHundredths / 100);
            const int from = (std::max)(0, -y);
            const int rows = (std::min)(480 - (std::max)(0, y), static_cast<int>(staff->GetHeight()) - from);
            if (rows > 0) canvas.DrawImage(staff, RectF(64 * scale, (y + from) * scale, 512 * scale, rows * scale),
                                           0, static_cast<float>(from), 512, static_cast<float>(rows), UnitPixel);
        }
        if ((creditsSkipped_ || rollFrame_ >= credits.endAt) && creditsEnd_.bitmap) {
            const float opacity = creditsSkipped_ ? 1.0f : (std::min)(1.0f, (rollFrame_ - credits.endAt) / 60.0f);
            drawImageAlpha(canvas, creditsEnd_.bitmap.get(), Rect(768, 624, 192, 96),
                           0, 0, 128, 64, opacity);
        }
        const auto remaining = credits.frames - rollFrame_;
        if (rollFrame_ < 30 || remaining < 60) {
            const auto alpha = rollFrame_ < 30 ? 255 - rollFrame_ * 255 / 30 : 255 - remaining * 255 / 60;
            const SolidBrush white(Color(static_cast<BYTE>(alpha), 255, 255, 255));
            canvas.FillRectangle(&white, 0, 0, static_cast<int>(Width), static_cast<int>(Height));
        }
    }

    void closePadMenu(ULONGLONG now) {
        shiftClocks(now >= padMenuSince_ ? now - padMenuSince_ : 0);
        padMenu_ = false;
        dirty_ = true;
    }

    static std::unique_ptr<Gdiplus::Bitmap> image(const std::filesystem::path& path) {
        if (path.empty()) return nullptr;
        auto picture = std::make_unique<Gdiplus::Bitmap>(path.c_str());
        if (picture->GetLastStatus() != Gdiplus::Ok || !picture->GetWidth() || !picture->GetHeight())
            return nullptr;
        return picture;
    }

    struct Picture {
        std::filesystem::path path;
        std::unique_ptr<Gdiplus::Bitmap> bitmap;

        void set(const std::filesystem::path& next) {
            if (path == next) return;
            path = next;
            bitmap = image(next);
        }
    };

    void saveCheckpoint(Checkpoint kind) {
        if (preferences_.empty()) return;
        const auto revealed = letters_;
        letters_ = session_.page().text.size();
        if (!session_.checkpoint(kind, thumbnail()))
            OutputDebugStringW(L"MBAACC VN: checkpoint write failed\n");
        letters_ = revealed;
    }

    // --- Scene Presentation, Dialogue Panels & Frame Compositing ---

    void show(ULONGLONG now, bool animate = true, bool freshVisit = true) {
        since_ = now;
        shakeFrame_ = 0;
        letters_ = 0;
        choiceSelection_ = 0;
        dirty_ = true;
        enteredRead_ = session_.wasRead();
        if (!enteredRead_ || !session_.linear()) skip_ = false;
        const auto& page = session_.page();
        const auto* creditsArt = session_.creditsArt();
        if (page.credits) {
            rollFrame_ = creditStartFrame_ = 0;
            creditsSkipped_ = false;
            creditsStaff_.set(page.credits->staff);
            creditsEnd_.set(page.credits->glow.empty() ? page.credits->endMark : page.credits->glow);
            creditsArt_.set(creditsArt ? creditsArt->image : std::filesystem::path{});
            creditsAppear_ = creditsArt ? creditsArt->appear : 0;
            creditsY_ = creditsArt ? creditsArt->y : 0;
        }
        battleHandoff_ = freshVisit && !simulateBattles_ && page.battlePreset
            ? BattleHandoff::Requested : BattleHandoff::Idle;
        if ((!freshVisit || !simulateBattles_) && !page.battleResults.empty()) letters_ = page.text.size();
        const auto& presentation = session_.presentation();
        previousTint_ = activeTint_;
        if (!animate || page.sceneFrames < 2 || !page.screenTint) {
            activeTint_ = presentation.screenTint;
        } else {
            const uint32_t targetTint = *page.screenTint;
            if ((targetTint >> 24) == 0 && (previousTint_ >> 24) == 0) {
                previousTint_ = (targetTint & 0x00FFFFFFu) | 0xFF000000u;
            } else if ((targetTint >> 24) == 0xFF && (previousTint_ >> 24) == 0xFF &&
                       (previousTint_ & 0x00FFFFFFu) != (targetTint & 0x00FFFFFFu)) {
                previousTint_ = targetTint & 0x00FFFFFFu;
            }
            activeTint_ = (targetTint & 0x00FFFFFFu) | (previousTint_ & 0xFF000000u);
        }
        outgoingLayer_.reset();
        layerOpacity_ = 1.0f;
        layerFading_ = false;
        if (sceneLayer_.path != presentation.layer) {
            const bool animateLayer = animate && page.sceneFrames && !page.layer.empty();
            if (animateLayer) {
                outgoingLayer_ = std::move(sceneLayer_.bitmap);
                layerOpacity_ = 0.0f;
            }
            sceneLayer_.set(presentation.layer);
            layerFading_ = outgoingLayer_ != nullptr || (animateLayer && sceneLayer_.bitmap != nullptr);
            if (!layerFading_) layerOpacity_ = 1.0f;
        }
        portrait_.set(presentation.layered ? std::filesystem::path{} : page.portrait);
        if (!animate) outgoingBackground_.reset();
        if (background_.path != presentation.background) {
            outgoingBackground_.reset();
            if (animate && page.backgroundFadeFrames) {
                outgoingBackground_ = std::move(background_.bitmap);
                fadeStarted_ = now;
                fadeDuration_ = (page.backgroundFadeFrames * 1000 + 30) / 60;
                backgroundFadeMode_ = page.backgroundFadeMode;
                fadeOpacity_ = 0;
            }
            background_.set(presentation.background);
            if (!background_.bitmap) outgoingBackground_.reset();
        }
        for (size_t index = 0; index < panelPortraits_.size(); ++index)
            panelPortraits_[index].set(presentation.panels[index].portrait);
        const auto& music = creditsArt ? creditsArt->music : presentation.music;
        if (page.battleResults.empty() &&
            (music != currentMusic_ || (!animate && music.empty() && music_.busy()))) {
            if (animate && page.stopMusicWithFade) {
                music_.fadeOut((page.sceneFrames * 1000 + 30) / 60);
                currentMusic_.clear();
            } else if (music_.set(music, !page.credits, cueGain(music))) {
                currentMusic_ = music;
            } else {
                // set() closes the previous track before decoding the replacement.
                currentMusic_.clear();
            }
        }
        voice_.set(skip_ ? std::filesystem::path{} : page.voice, false, cueGain(page.voice));
        if (!animate) sound_.close();
        else if (!page.sound.empty() && !skip_) sound_.set(page.sound, false, cueGain(page.sound));
        if (freshVisit && !page.choices.empty()) saveCheckpoint(Checkpoint::Choice);
    }

    void paintPanels(Gdiplus::Graphics& canvas, const Gdiplus::Font& titleFont,
                     const Gdiplus::Font& textFont, const Gdiplus::Brush& title,
                     const Gdiplus::Brush& white) const {
        using namespace Gdiplus;
        const std::array<RectF, 3> layout = {
            RectF(36, 30, 888, 168), RectF(36, 497, 888, 168), RectF(96, 214, 768, 100)
        };
        const SolidBrush panelBrush(Color(220, 12, 16, 25));
        const SolidBrush border(Color(130, 161, 182));
        const auto& page = session_.page();
        const auto& panels = session_.presentation().panels;
        const bool stacked = session_.stackedLayout();
        const bool react = session_.reactLayout();
        const bool western = westernLayout();
        const bool wordWrap = usesWordWrap();
        const bool hangJapanese = localeCode_ == "jpn";
        const SolidBrush shadow(Color(16, 12, 16));
        const SolidBrush inactiveInk(Color(184, 192, 208));
        const std::array<RectF, 3> stackedBoxes = react
            ? std::array<RectF, 3>{RectF(52, 32, 856, 198), RectF(52, 452, 856, 198), RectF(72, 42, 816, 618)}
            : std::array<RectF, 3>{RectF(96, 33, 768, 192), RectF(96, 480, 768, 192), RectF(96, 36, 768, 648)};
        const Font speakerFont(uiFace_, 20, FontStyleBold, UnitPixel);
        const SolidBrush speakerInk(Color(232, 243, 255)), speakerInactive(Color(172, 187, 206));
        const Color speakerAccent(186, 214, 240), speakerDimAccent(128, 153, 180);
        for (size_t order = 0; order < panels.size(); ++order) {
            const size_t index = stacked ? (order + 2) % panels.size() : order;
            const auto& panel = panels[index];
            const bool showWindow = panel.windowVisible && (react || !panel.text.empty());
            // Re-ACT draws faces only for visible upper and lower dialogue windows.
            const bool drawPortrait = panel.portraitVisible &&
                (!react || (showWindow && index != static_cast<size_t>(Window::Narration)));
            auto* portrait = drawPortrait ? panelPortraits_[index].bitmap.get() : nullptr;
            if (!showWindow && !portrait) continue;
            auto box = stacked ? stackedBoxes[index] : layout[index];
            if (react && index < 2 && portrait) {
                box.Width = box.GetRight() - 218.0f;
                box.X = 218.0f;
            }
            if (showWindow && !(react && index == static_cast<size_t>(Window::Narration))) {
                auto* frame = index == 1 && lowerDialogueFrame_.bitmap
                    ? lowerDialogueFrame_.bitmap.get() : dialogueFrame_.bitmap.get();
                if (stacked && index < 2 && frame) {
                    if (react) {
                        const SolidBrush backing(Color(80, 13, 23, 47));
                        const SolidBrush edge(Color(102, 160, 184, 217));
                        canvas.FillRectangle(&backing, box);
                        paintFrameFill(canvas, *frame, box, 1.0f);
                        canvas.FillRectangle(&edge, box.X, box.Y, box.Width, 1.0f);
                        canvas.FillRectangle(&edge, box.X, box.GetBottom() - 1, box.Width, 1.0f);
                    } else canvas.DrawImage(frame, box);
                } else {
                    canvas.FillRectangle(&panelBrush, box);
                    canvas.FillRectangle(&border, box.X, box.Y, box.Width, 2.0f);
                }
            }
            float left = box.X + 24;
            if (portrait) {
                if (stacked) {
                    const RectF face = react ? RectF(36, box.Y + (box.Height - 244.0f) / 2.0f, 182, 244)
                                             : RectF(36, index == 0 ? 0.0f : 444.0f, 192, 258);
                    canvas.DrawImage(portrait, face);
                } else {
                    const float availableHeight = box.Height - 12;
                    const float sx = 168.0f / portrait->GetWidth(), sy = availableHeight / portrait->GetHeight();
                    const float scale = sx < sy ? sx : sy;
                    const float width = portrait->GetWidth() * scale, height = portrait->GetHeight() * scale;
                    canvas.DrawImage(portrait, RectF(left + (168 - width) / 2,
                        box.GetBottom() - 6 - height, width, height));
                    left += 184;
                }
            }
            if (!showWindow) continue;
            if (stacked) left = react ? box.X + (portrait ? 13.0f : 20.0f) : (index < 2 ? 234.0f : 96.0f);
            const bool active = session_.presentation().lastMessageWindow == static_cast<Window>(index);
            const bool showSpeaker = !panel.speaker.empty() && (!react || portrait);
            if (showSpeaker) {
                if (react) {
                    RectF name;
                    const float nameY = box.Y + 8;
                    const float nameX = left + 13;
                    canvas.MeasureString(panel.speaker.c_str(), -1, &speakerFont, PointF(nameX, nameY), &name);
                    const auto& accent = active ? speakerAccent : speakerDimAccent;
                    const SolidBrush marker(accent);
                    const float accentCenter = nameY + (western ? 15.0f
                        : hangJapanese ? 14.0f
                        : localeCode_ == "kor" ? 13.5f : 12.5f);
                    const float barY = std::floor(accentCenter - 7.0f + 0.5f);
                    const float lineY = std::floor(accentCenter + 0.5f);
                    canvas.FillRectangle(&marker, left, barY, 2.0f, 14.0f);
                    const float lineStart = name.GetRight() + 8.0f;
                    const float lineEnd = (std::min)(box.GetRight() - 12.0f, lineStart + 61.0f);
                    if (lineEnd > lineStart) {
                        LinearGradientBrush line(PointF(lineStart, lineY), PointF(lineEnd, lineY),
                                                 accent, Color(0, 170, 199, 231));
                        canvas.FillRectangle(&line, lineStart, lineY, lineEnd - lineStart, 1.0f);
                    }
                    canvas.DrawString(panel.speaker.c_str(), -1, &speakerFont,
                                      PointF(nameX + 1, nameY + 1), &shadow);
                    canvas.DrawString(panel.speaker.c_str(), -1, &speakerFont,
                                      PointF(nameX, nameY), active ? &speakerInk : &speakerInactive);
                } else canvas.DrawString(panel.speaker.c_str(), -1, &titleFont, PointF(left, box.Y + 8), &title);
            }
            const float textTop = react ? box.Y + (index < 2 ? 13.0f : 0.0f)
                : stacked ? (index == 0 ? 48.0f : index == 1 ? 504.0f : 36.0f) : box.Y + 10;
            const float y = textTop + (showSpeaker ? 27 : 0);
            const float rightInset = western ? 12.0f : react ? (portrait ? 13.0f : 20.0f) : 24.0f;
            const float textWidth = box.GetRight() - left - rightInset;
            const RectF visible(left, y, textWidth, box.GetBottom() - y - 10);
            const size_t available = static_cast<size_t>(page.window) == index
                ? panel.text.size() - page.text.size() + letters_ : panel.text.size();
            if (!available) continue;
            std::wstring quoted;
            int length = static_cast<int>(available);
            const auto& message = dialogueMessage(panel, react, index, localeCode_, length, quoted);
            const Brush& ink = react && !active ? inactiveInk : white;
            const bool turn = active && static_cast<size_t>(page.window) == index && readyForPageTurn();
            // Authored breaks include append/gesture boundaries and dramatic
            // pauses. Reflow each paragraph without changing reveal offsets.
            if (react || wordWrap) {
                auto& fit = panelFits_[index];
                const bool marker = pageTurn_.bitmap && (static_cast<size_t>(page.window) != index ||
                    (page.choices.empty() && page.battleResults.empty()));
                const bool changed = fit.text != message;
                if (changed) {
                    fit.text = message;
                    fit.protectedAt = protectedBreaks(message);
                }
                if (changed || fit.width != textWidth || fit.height != visible.Height ||
                    fit.marker != marker || fit.hangJapanese != hangJapanese) {
                    fit.width = textWidth;
                    fit.height = visible.Height;
                    fit.marker = marker;
                    fit.hangJapanese = hangJapanese;
                    fit.size = react ? 27.0f : 28.0f;
                    const int msgLen = static_cast<int>(message.size());
                    for (;;) {
                        const auto candidate = storyFont(fit.size);
                        const bool atFloor = fit.size <= 16.0f;
                        fit.breaks = computeReflowBreaks(canvas, message, candidate, textWidth,
                                                         false, fit.protectedAt, hangJapanese, wordWrap, atFloor);
                        if (atFloor) break;
                        if (fit.breaks.empty()) {
                            if (paintStoryText(canvas, message, msgLen, candidate, visible,
                                               ink, &shadow, marker, true, wordWrap) <= 0) break;
                        } else {
                            const auto full = applyReflowBreaks(message, msgLen, fit.breaks);
                            if (paintStoryText(canvas, full, static_cast<int>(full.size()), candidate, visible,
                                               ink, &shadow, marker, true, wordWrap) <= 0) break;
                        }
                        fit.size -= 1.0f;
                    }
                }
                const auto fitted = storyFont(fit.size);
                if (!fit.breaks.empty() && fit.breaks.front().pos < length) {
                    const auto lines = applyReflowBreaks(message, length, fit.breaks);
                    paintStoryText(canvas, lines, static_cast<int>(lines.size()), fitted, visible,
                                   ink, react ? &shadow : nullptr, turn, false, wordWrap);
                } else {
                    const int clamped = (std::clamp)(length, 0, static_cast<int>(message.size()));
                    paintStoryText(canvas, message, clamped, fitted, visible,
                                   ink, react ? &shadow : nullptr, turn, false, wordWrap);
                }
            } else paintStoryText(canvas, message, length, textFont, visible, ink, nullptr, turn);
            if (react && index == static_cast<size_t>(Window::Lower) && page.window == Window::Lower &&
                !page.choices.empty() && letters_ == page.text.size()) {
                const SolidBrush selection(Color(85, 112, 148, 205));
                const SolidBrush marker(speakerAccent);
                StringFormat centered;
                centered.SetAlignment(StringAlignmentCenter);
                centered.SetLineAlignment(StringAlignmentCenter);
                for (size_t i = 0; i < page.choices.size(); ++i) {
                    const RectF row(left, y + 40.0f + static_cast<float>(i) * 34.0f, textWidth, 32.0f);
                    const bool selected = i == choiceSelection_;
                    if (selected) {
                        canvas.FillRectangle(&selection, row);
                        canvas.FillRectangle(&marker, row.X, row.Y + (row.Height - 18.0f) / 2, 2.0f, 18.0f);
                    }
                    RectF label = row;
                    label.Offset(0, 2.0f); // Center the visible CJK glyphs within the font's line box.
                    canvas.DrawString(page.choices[i].label.c_str(), -1, &titleFont, label,
                                      &centered, selected ? &white : &inactiveInk);
                }
            }
        }
    }


    void paint(Gdiplus::Bitmap& bitmap, bool sceneOnly = false) const {
        using namespace Gdiplus;
        Graphics canvas(&bitmap);
        const auto& page = session_.page();
        if (!entryOpen_ && page.credits) { paintCredits(canvas, *page.credits); return; }
        if (!sceneOnly && !saveScreenOpen() && gameOverOpen()) {
            canvas.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            paintGameOver(canvas);
            return;
        }
        LinearGradientBrush sky(Point(0, 0), Point(0, Height), Color(31, 49, 66), Color(10, 16, 23));
        canvas.FillRectangle(&sky, 0, 0, static_cast<int>(Width), static_cast<int>(Height));
        const auto shift = page.shakeMode && !sceneOnly && !navigationOpen()
            ? storyShake(*page.shakeMode, page.sceneFrames, shakeFrame_) : ShakeOffset{};
        if (shift.x || shift.y) canvas.TranslateTransform(shift.x * 1.5f, shift.y * 1.5f);
        const auto drawBackground = [&](Bitmap* backdrop, float opacity) {
            if (!backdrop || opacity <= 0.0f) return;
            ImageAttributes edges;
            edges.SetWrapMode(WrapModeTileFlipXY);
            if (opacity < 1.0f && !player_common::setAlphaAttributes(edges, opacity)) return;
            canvas.DrawImage(backdrop, Rect(0, 0, Width, Height), 0, 0,
                static_cast<INT>(backdrop->GetWidth()), static_cast<INT>(backdrop->GetHeight()),
                UnitPixel, &edges);
        };
        const bool titleScreen = !sceneOnly && entryOpen_;
        if (titleScreen) {
            drawBackground(entryBackground_.bitmap.get(), 1.0f);
        } else if (outgoingBackground_ && !sceneOnly && backgroundFadeMode_) {
            drawBackground(background_.bitmap.get(), 1.0f);
            GraphicsPath strips;
            const float remaining = static_cast<float>(static_cast<int>((1.0f - fadeOpacity_) * 255.0f));
            const bool vertical = backgroundFadeMode_ == 1;
            for (int row = 0; row < 2; ++row) {
                for (int column = 0; column < 3; ++column) {
                    for (int strip = 0; strip < 16; ++strip) {
                        const float phase = vertical ? ((3 - column) * 16 - strip) * 4.3125f
                                                     : ((2 - row) * 16 - strip) * 6.375f;
                        const int thickness = (std::min)(48, static_cast<int>(std::round(remaining - phase))) / 3;
                        if (thickness <= 0) continue;
                        const float width = static_cast<float>(vertical ? 256 : thickness);
                        const float height = static_cast<float>(vertical ? thickness : 256);
                        const int offset = strip * 16 + (16 - thickness) / 2;
                        const float x = static_cast<float>(column * 256 + (vertical ? 0 : offset));
                        const float y = static_cast<float>(row * 256 + (vertical ? offset : 0));
                        strips.AddRectangle(RectF(x * 1.5f, y * 1.5f, width * 1.5f, height * 1.5f));
                    }
                }
            }
            const auto state = canvas.Save();
            canvas.SetClip(&strips);
            drawBackground(outgoingBackground_.get(), 1.0f);
            canvas.Restore(state);
        } else {
            if (!sceneOnly) drawBackground(outgoingBackground_.get(), 1.0f);
            drawBackground(background_.bitmap.get(), outgoingBackground_ && !sceneOnly ? fadeOpacity_ : 1.0f);
        }
        const auto drawLayer = [&](Bitmap* layer, float opacity) {
            if (!layer) return;
            drawImageAlpha(canvas, layer, Rect(0, 0, Width, Height), 0, 0,
                static_cast<INT>(layer->GetWidth()), static_cast<INT>(layer->GetHeight()), opacity);
        };
        if (!sceneOnly) drawLayer(outgoingLayer_.get(), 1.0f - layerOpacity_);
        drawLayer(sceneLayer_.bitmap.get(), sceneOnly ? 1.0f : layerOpacity_);
        const bool layered = session_.presentation().layered;
        if (!titleScreen && session_.reactLayout() && layered &&
            session_.presentation().panels[static_cast<size_t>(Window::Narration)].windowVisible) {
            const SolidBrush narrationDim(Color(128, 0, 0, 0));
            canvas.FillRectangle(&narrationDim, 0, 0, static_cast<INT>(Width), static_cast<INT>(Height));
        }
        const auto& portrait = portrait_.bitmap;
        if (portrait) {
            const UINT width = portrait->GetWidth(), height = portrait->GetHeight();
            const float scaleX = 456.0f / width, scaleY = 555.0f / height;
            const float scale = scaleX < scaleY ? scaleX : scaleY;
            const float drawWidth = width * scale, drawHeight = height * scale;
            canvas.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            canvas.DrawImage(portrait.get(), RectF(715.0f - drawWidth / 2, 561.0f - drawHeight,
                                                  drawWidth, drawHeight));
        }
        canvas.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        if (!sceneOnly && saveScreenOpen()) { paintSaveScreen(canvas); return; }
        if (!sceneOnly && entryOpen_) {
            if (endingsOpen_) paintEndingList(canvas);
            else paintEntryMenu(canvas);
            return;
        }
        SolidBrush panel(Color(232, 12, 16, 25)), border(Color(130, 161, 182));
        SolidBrush title(Color(191, 214, 224)), white(Color(243, 243, 235));
        const bool nativeBattle = !simulateBattles_ && !page.battleResults.empty();
        if (!layered && !nativeBattle) {
            canvas.FillRectangle(&panel, 36, 497, 888, 182);
            canvas.FillRectangle(&border, 36, 497, 888, 2);
        }
        if (!sceneOnly && padMenu_) {
            paintPauseMenu(canvas);
            return;
        }
        if (!sceneOnly && history_) {
            paintHistory(canvas);
            return;
        }
        Font labelFont(uiFace_, 23, FontStyleRegular, UnitPixel);
        const auto textFont = storyFont(session_.reactLayout() ? 27.0f : 28.0f);
        SolidBrush highlight(Color(60, 91, 110));
        const bool layeredBattle = layered && !page.battleResults.empty();
        const float battlePromptY = layeredBattle ? 416.0f : 636.0f;
        if (layered) paintPanels(canvas, labelFont, textFont, title, white);
        if (!nativeBattle && (!layered || layeredBattle)) {
            if (layeredBattle) canvas.FillRectangle(&panel, 36, 327, 888, 138);
            const float textY = layeredBattle ? 351.0f : 550.0f;
            canvas.DrawString(page.speaker.c_str(), -1, &labelFont, PointF(62, textY - 37), &title);
            const RectF visible(62, textY, 836, layeredBattle ? 64.0f : 108.0f);
            paintStoryText(canvas, page.text, static_cast<int>(letters_), textFont, visible,
                           white, nullptr, readyForPageTurn());
        }
        if (letters_ == page.text.size()) {
            const bool lowerChoices = session_.reactLayout() && page.window == Window::Lower;
            if (!page.choices.empty() && !lowerChoices) {
                canvas.FillRectangle(&panel, 36, 320, 888, 164);
                for (size_t i = 0; i < page.choices.size(); ++i) {
                    const auto label = std::to_wstring(i + 1) + L"  " + page.choices[i].label;
                    const float y = 326.0f + 36.0f * static_cast<float>(i);
                    if (i == choiceSelection_) canvas.FillRectangle(&highlight, RectF(50, y, 860, 34));
                    canvas.DrawString(label.c_str(), -1, &labelFont, PointF(62, y), &white);
                }
            } else if (simulateBattles_ && !page.battleResults.empty()) {
                const wchar_t* results[] = {ui("win"), ui("loss"), ui("interrupt")};
                for (size_t i = 0; i < _countof(results); ++i) {
                    const float x = 62.0f + 136.0f * static_cast<float>(i);
                    if (i == choiceSelection_) canvas.FillRectangle(&highlight, RectF(x - 5, battlePromptY, 114, 31));
                    canvas.DrawString(results[i], -1, &labelFont, PointF(x, battlePromptY), &title);
                }
            }
        }
        if (shift.x || shift.y) canvas.ResetTransform();
        const auto tint = sceneOnly ? session_.presentation().screenTint : activeTint_;
        if (tint >> 24) {
            const SolidBrush screen{Color(tint)};
            canvas.FillRectangle(&screen, 0, 0, static_cast<INT>(Width), static_cast<INT>(Height));
        }
        if (!sceneOnly && (!nativeBattle || battleHandoff_ == BattleHandoff::Idle)) {
            if (nativeBattle) {
                // Battle saves can end on a flat transition frame. Use the story menu artwork for confirmation.
                drawBackground(entryBackground_.bitmap.get(), 1.0f);
                paintBattlePrompt(canvas);
            }
            if (hintVisible_) paintControls(canvas);
        }
    }

    // --- D3D9 Texture Upload & Quad Presentation ---

    bool upload(IDirect3DDevice9* device) {
        // A managed texture cannot survive a different device, even when it can survive Reset.
        if (device != owner_) { releaseTexture(); owner_ = device; }
        if (!dirty_) return true;
        if (!texture_ && (FAILED(device->CreateTexture(1024, 1024, 1, 0, D3DFMT_A8R8G8B8,
                                                      D3DPOOL_MANAGED, &texture_, nullptr)) ||
                          !texture_)) return false;
        if (!scratchFrame_) {
            scratchFrame_ = std::make_unique<Gdiplus::Bitmap>(Width, Height, PixelFormat32bppARGB);
            if (!scratchFrame_ || scratchFrame_->GetLastStatus() != Gdiplus::Ok) {
                scratchFrame_.reset();
                return false;
            }
        }
        auto* frame = scratchFrame_.get();
        paint(*frame);
        if (menuFadeUntil_) {
            using namespace Gdiplus;
            Graphics canvas(frame);
            const float opacity = menuTime_ < menuFadeUntil_
                ? (std::clamp)(static_cast<float>(menuFadeUntil_ - menuTime_) / MenuFadeDuration, 0.0f, 1.0f)
                : 0.0f;
            if (previousMenuFrame_) {
                drawImageAlpha(canvas, previousMenuFrame_.get(), Rect(0, 0, Width, Height),
                               0, 0, static_cast<INT>(Width), static_cast<INT>(Height), opacity);
            } else if (opacity > 0.0f) {
                const SolidBrush dim(Color(static_cast<BYTE>(opacity * 255.0f), 0, 0, 0));
                canvas.FillRectangle(&dim, 0, 0, static_cast<INT>(Width), static_cast<INT>(Height));
            }
        }
        if (!player_common::uploadBitmapToTexture(*frame, texture_, Width, Height, [this] { releaseTexture(); }))
            return false;
        dirty_ = false;
        if (animateMenus_) std::swap(scratchFrame_, menuFrame_);
        return true;
    }

    static Gdiplus::RectF canvasRect(const D3DVIEWPORT9& viewport) {
        const float w = static_cast<float>(viewport.Width), h = static_cast<float>(viewport.Height);
        const float scaleX = w / Width, scaleY = h / Height;
        const float scale = scaleX < scaleY ? scaleX : scaleY;
        return {viewport.X + (w - Width * scale) / 2, viewport.Y + (h - Height * scale) / 2,
                Width * scale, Height * scale};
    }

    bool drawTexture(IDirect3DDevice9* device, const D3DVIEWPORT9& viewport) const {
        const auto box = canvasRect(viewport);
        const float left = box.X - 0.5f, top = box.Y - 0.5f;
        const float right = box.GetRight() - 0.5f, bottom = box.GetBottom() - 0.5f;
        constexpr float u = Width / 1024.0f, v = Height / 1024.0f;
        player_common::begin2DPass(device, false, D3DTEXF_POINT);
        device->SetTexture(0, texture_);
        return player_common::drawTexturedQuad(device, left, top, right, bottom, 0.0f, 0.0f, u, v);
    }

    // --- Overlay State ---

    Session session_;
    Picture portrait_, background_, dialogueFrame_, lowerDialogueFrame_, sceneLayer_, pageTurn_;
    Picture entryLogo_, entryBackground_, creditsStaff_, creditsEnd_, creditsArt_;
    unsigned rollFrame_ = 0, creditStartFrame_ = 0;
    unsigned creditsAppear_ = 0, creditsY_ = 0;
    bool creditsSkipped_ = false;
    std::string localeCode_;
    const wchar_t* uiFace_ = nullptr;
    const wchar_t* storyFace_ = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> scratchFrame_, menuFrame_, previousMenuFrame_;
    MenuScreen paintedMenu_ = MenuScreen::Story;
    ULONGLONG menuTime_ = 0, menuFadeUntil_ = 0, lastMenuFadeTime_ = 0;
    bool hasPaintedMenuFade_ = false;
    bool animateMenus_ = false;
    int pageTurnFrame_ = 0;
    std::unique_ptr<Gdiplus::Bitmap> outgoingBackground_;
    std::unique_ptr<Gdiplus::Bitmap> outgoingLayer_;
    std::uint32_t activeTint_ = 0, previousTint_ = 0;
    unsigned shakeFrame_ = 0;
    ULONGLONG fadeStarted_ = 0;
    unsigned fadeDuration_ = 0;
    unsigned backgroundFadeMode_ = 0;
    float fadeOpacity_ = 1.0f;
    float layerOpacity_ = 1.0f;
    bool layerFading_ = false;
    std::array<Picture, 3> panelPortraits_{};
    float cueGain(const std::filesystem::path& cue) const {
        const auto level = audioGains_.find(cue);
        return level == audioGains_.end() ? 1.0f : level->second;
    }
    std::unordered_map<std::filesystem::path, float> audioGains_;
    Track music_, voice_, sound_;
    std::filesystem::path currentMusic_;
    IDirect3DTexture9* texture_ = nullptr;
    IDirect3DDevice9* owner_ = nullptr;
    ULONG_PTR graphicsToken_ = 0;
    ULONGLONG since_ = 0, advanceAt_ = 0, historyOpenedAt_ = 0;
    size_t letters_ = 0, historyEnd_ = 0;
    std::vector<size_t> historyEntries_;
    ULONGLONG padMenuSince_ = 0;
    size_t padSelection_ = 0, choiceSelection_ = 0;
    unsigned slot_ = 1;
    bool padMenu_ = false;
    std::filesystem::path preferences_;
    bool hintVisible_ = true, entryOpen_ = false, endingsOpen_ = false;
    size_t entrySelection_ = 0;
    BattleHandoff battleHandoff_ = BattleHandoff::Idle;
    Action saveMode_ = Action::None;
    ULONGLONG saveOpenedAt_ = 0;
    std::array<std::optional<SaveSlot>, SlotsPerPage> slotCards_{};
    std::wstring saveStatus_;
    bool confirmOverwrite_ = false;
    bool auto_ = false, skip_ = false, enteredRead_ = false, history_ = false, simulateBattles_ = false;
    bool dirty_ = true, active_ = false;
};

} // namespace vn_ingame
