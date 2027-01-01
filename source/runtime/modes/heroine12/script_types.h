#pragma once
// Heroine12 AdSphere VM state structures, cubic-bezier spline, text wrapping / kinsoku rules, and legacy UI labels.

#include <array>
#include <cwchar>
#include <functional>
#include <utility>

#include "expression.h"

namespace heroine12 {

// --- Animation & Layer State ---

struct KeySpline {
    double x1 = 0, y1 = 0, x2 = 1, y2 = 1;

    double get(double t) const {
        if (x1 == y1 && x2 == y2) {
            return t;
        }
        const double ax = 1.0 - 3.0 * x2 + 3.0 * x1;
        const double bx = 3.0 * x2 - 6.0 * x1;
        const double cx = 3.0 * x1;
        double u = t;
        for (int i = 0; i < 4; ++i) {
            const double slope = (3.0 * ax * u + 2.0 * bx) * u + cx;
            if (std::fabs(slope) < 1e-9) {
                break;
            }
            const double x = ((ax * u + bx) * u + cx) * u - t;
            u -= x / slope;
        }
        return (((1.0 - 3.0 * y2 + 3.0 * y1) * u + (3.0 * y2 - 6.0 * y1)) * u + 3.0 * y1) * u;
    }
};

struct MoveWaypoint {
    double left = 0.0;
    double top = 0.0;
    double opacity = 1.0;
    bool hasZoom = false;
    double zoom = 1.0;
    bool hasRotate = false;
    double rotate = 0.0;
};

struct MoveAnim {
    bool active = false;
    bool stopGame = false;
    bool canSkip = false;
    double delayMs = 0.0;
    double elapsedMs = 0.0;
    double durationMs = 0.0; // segmentTime * waypoints.size()
    double accel = 0.0;
    bool spline = false;
    MoveWaypoint start{};
    std::vector<MoveWaypoint> points;
};

struct ImageLayerState {
    bool visible = false;
    std::string storage; // lowercase imagelist key
    uint32_t fillColor = 0xFF333333u;
    bool hasFill = false;
    double x = 0.0, y = 0.0;
    double opacity = 1.0;
    double zoom = 1.0;
    double rotate = 0.0; // note adSphere dor = -1 -> screen rotates by -rotate deg!
    double afx = 0.0, afy = 0.0;
    MoveAnim move;
};

// --- Typography & Text Layout ---

inline constexpr int MaxFontPixels = 256;

inline int fontPixels(double size) {
    if (!std::isfinite(size)) {
        return 1;
    }
    return static_cast<int>((std::clamp)(size, 1.0, double(MaxFontPixels)));
}

struct FontState {
    int size = 24;
    uint32_t color = 0xFFFFFFFFu;
    // Keep the current locale's bold face, including after [er].
    bool bold = true;
    bool italic = false;
    std::wstring face;
    int rubySize = 10;
    int rubyOffset = 0;
    bool shadow = true;
    uint32_t shadowColor = 0xFF000000u;
    int shadowX = 0, shadowY = 0, shadowBlur = 5;
    bool edge = false;
    uint32_t edgeColor = 0xFF000000u;
};

// Drawing and ink measurement share the same canvas-to-GDI+ origins.
inline float baseTop(const FontState& f) {
    return -0.36f * f.size;
}

inline float rubyTop(const FontState& f) {
    return -0.18f * f.size - 1.18f * f.rubySize - f.rubyOffset - 2.0f;
}

struct StyleState {
    enum class Align { Left, Center, Right };
    Align align = Align::Left;
    int lineSpacing = 6;
    int pitch = 0;
    int lineSize = 0;
    bool autoReturn = true;
};

struct DrawnSegment {
#ifdef HEROINE12_VM_AUDIT
    bool autoWrapped = false;
#endif
    std::wstring text;
    std::wstring ruby;
    double x = 0.0;
    double y = 0.0;
    FontState font;
    double width = 0.0;
    double baseWidth = 0.0, rubyWidth = 0.0;
};

struct TextCell {
    std::wstring ch, ruby;
    double width = 0, baseWidth = 0, rubyWidth = 0;
    double x = 0;
    int fittedSize = 0;
    bool wrap = false;
    size_t revealed = 0;
};

struct TextRow {
    size_t begin, end;
    double width;
};

inline size_t nextCharacter(const std::wstring& s, size_t i) {
    if (i + 1 < s.size() && s[i] >= 0xD800 && s[i] <= 0xDBFF && s[i + 1] >= 0xDC00 &&
        s[i + 1] <= 0xDFFF) {
        return i + 2;
    }
    return i + 1;
}

inline bool westernLocale(std::string_view code) noexcept {
    return player_common::isWesternLocale(code);
}

inline bool hangulSyllable(wchar_t ch) {
    return ch >= 0xAC00 && ch <= 0xD7A3;
}

inline bool isOpeningBreakPunct(wchar_t ch) noexcept {
    switch (ch) {
    case L'「':
    case L'『':
    case L'（':
    case L'〈':
    case L'【':
    case L'《':
    case L'［':
    case L'〔':
    case L'“':
    case L'«':
    case L'｛':
    case L'‘':
    case L'(':
    case L'[':
    case L'{':
    case L'¡':
    case L'¿':
        return true;
    default:
        return false;
    }
}

inline bool isClosingBreakPunct(wchar_t ch) noexcept {
    switch (ch) {
    case L'。':
    case L'，':
    case L'、':
    case L'！':
    case L'？':
    case L'…':
    case L'」':
    case L'』':
    case L'）':
    case L'〉':
    case L'】':
    case L'》':
    case L'］':
    case L'〕':
    case L'”':
    case L'»':
    case L'｝':
    case L'’':
    case L'：':
    case L'；':
    case L'—':
    case L',':
    case L'.':
    case L'!':
    case L'?':
    case L':':
    case L';':
    case L')':
    case L']':
    case L'}':
        return true;
    default:
        return false;
    }
}

inline bool legalBreak(wchar_t left, wchar_t right) {
    if (!left || !right) {
        return true;
    }
    if (right == L' ' || right == L'\t' || isOpeningBreakPunct(left) ||
        isClosingBreakPunct(right)) {
        return false;
    }
    // Prefer separators between words and Korean eojeol. Keep punctuation,
    // numbers and combining accents with the surrounding word.
    const auto wordChar = [](wchar_t ch) noexcept {
        return (ch >= L'!' && ch <= L'~') || (ch >= 0x00C0 && ch <= 0x024F) ||
               (ch >= 0x0400 && ch <= 0x052F) || hangulSyllable(ch) || ch == L'«' || ch == L'»' ||
               ch == L'ª' || ch == L'º' || (ch >= 0x0300 && ch <= 0x036F) || ch == L'’' ||
               ch == L'‘' || ch == L'“' || ch == L'”' || ch == L'…' || ch == L'‐';
    };
    return left == L'-' || left == L'‐' || !wordChar(left) || !wordChar(right);
}

inline bool isSingleChar(const std::wstring& s, wchar_t c) noexcept {
    return s.size() == 1 && s[0] == c;
}

template <class Cells>
inline bool isProtectedSpaceBreak(const Cells& cells, size_t rowStart, size_t pos,
                                  std::wstring& scratch) {
    if (pos == 0 || !isSingleChar(cells[pos - 1].ch, L' ')) {
        return false;
    }
    if (pos >= 2 && isSingleChar(cells[pos - 2].ch, L'«')) {
        return true;
    }
    if (pos < 3) {
        return false;
    }
    size_t lo = pos - 1;
    while (lo > rowStart && !isSingleChar(cells[lo - 1].ch, L' ') &&
           !isSingleChar(cells[lo - 1].ch, L'\n')) {
        --lo;
    }
    scratch.clear();
    for (size_t k = lo; k < pos - 1; ++k) {
        scratch += cells[k].ch;
    }
    size_t first = 0;
    while (first < scratch.size() &&
           (scratch[first] == L'«' || scratch[first] == L'¡' || scratch[first] == L'¿' ||
            scratch[first] == L'(' || scratch[first] == L'"')) {
        ++first;
    }
    const std::wstring_view view(scratch.data() + first, scratch.size() - first);
    return view == L"M." || view == L"Mme" || view == L"Mlle" || view == L"Dr" ||
           view == L"Dra." || view == L"Sr." || view == L"Sra." || view == L"Srta." ||
           view == L"n°" || view == L"n.°" || view == L"N°" || view == L"N.°";
}

// adSphere.js:34-38 looks one character ahead. Keep entire runs such as
// 「……！」 together, including when the visible text is still being typed.
template <class Cells>
inline void wrapRowsInto(const Cells& cells, double width, double used, int pitch, bool wrap,
                         std::vector<TextRow>& rows) {
    rows.clear();
    std::wstring tok;

    size_t start = 0;
    for (;;) {
        size_t end = start, lastBreak = start, lastSyllableBreak = start;
        double w = 0, atBreak = 0, atSyllable = 0;
        while (end < cells.size() && !isSingleChar(cells[end].ch, L'\n')) {
            const double next = w + (end == start ? 0 : pitch) + cells[end].width;
            // A trailing space may cross the measure. Keep it with the
            // preceding word instead of moving that word or indenting the next.
            if (wrap && next + used >= width && !isSingleChar(cells[end].ch, L' ') &&
                !isSingleChar(cells[end].ch, L'\t')) {
                if (lastBreak > start) {
                    end = lastBreak;
                    w = atBreak;
                    break;
                }
                if (used > 0) {
                    end = start;
                    w = 0;
                    break;
                }
                // Only split a Korean run after retrying it on an empty line.
                // Saving the measured width also keeps closing quotes on that line.
                if (lastSyllableBreak > start && next > width) {
                    end = lastSyllableBreak;
                    w = atSyllable;
                    break;
                }
                // An indivisible group wider than an empty row must still
                // make progress. Do not strand its closing punctuation.
            }
            w = next;
            ++end;
            if (end < cells.size()) {
                const wchar_t leftCh = cells[end - 1].ch.back();
                const wchar_t rightCh = cells[end].ch.front();
                if (legalBreak(leftCh, rightCh)) {
                    if (!isProtectedSpaceBreak(cells, start, end, tok)) {
                        lastBreak = end;
                        atBreak = w;
                    }
                } else if (hangulSyllable(leftCh) && hangulSyllable(rightCh)) {
                    lastSyllableBreak = end;
                    atSyllable = w;
                }
            }
        }
        rows.push_back({start, end, w});
        if (end == cells.size()) {
            break;
        }
        start = end + (isSingleChar(cells[end].ch, L'\n') ? 1 : 0);
        used = 0;
    }
}

template <class Cells>
inline std::vector<TextRow> wrapRows(const Cells& cells, double width, double used, int pitch,
                                     bool wrap) {
    std::vector<TextRow> rows;
    wrapRowsInto(cells, width, used, pitch, wrap, rows);
    return rows;
}

// --- Message Layer, Transitions & Quake ---

struct ButtonItem {
    std::string graphic; // lowercase imagelist key (3-state strip)
    std::string target;
    std::string exUrl;
    bool call = false;
    double x = 0.0, y = 0.0;
    double w = 423.0, h = 77.0;
};

struct MsgLayerState {
    bool visible = false;
    double x = 16.0, y = 16.0;
    int width = 608, height = 448;
    bool frameImage = false;
    std::string frameStorage;
    uint32_t bgColor = 0xFF000000u;
    double opacity = 0.5;
    double textOpacity = 1.0;
    int marginL = 8, marginT = 8, marginR = 8, marginB = 8;
    FontState defaultFont;
    FontState nowFont;
    StyleState defaultStyle;
    StyleState nowStyle;
    double curX = 8.0, curY = 8.0;
    bool dialogueFrame = false;
    bool anchored = false;
    std::wstring pendingHistory; // Revealed glyphs only. Back pages are private until presented.
    std::wstring numericRuby;

    std::wstring revealedHistory() const {
        return numericRuby.empty() ? pendingHistory : pendingHistory + L"（" + numericRuby + L"）";
    }

    void finishNumericRuby() {
        if (numericRuby.empty()) {
            return;
        }
        pendingHistory.push_back(L'（');
        pendingHistory += numericRuby;
        pendingHistory.push_back(L'）');
        numericRuby.clear();
    }

    double zoom = 1.0, rotate = 0.0, afx = 0.0, afy = 0.0;
    int fittedLineHeight = 0;
    int fittedLineSpacing = -1;
    std::vector<DrawnSegment> segments;
    std::vector<ButtonItem> buttons;
    MoveAnim move;

    void clearTextAndButtons() {
        segments.clear();
        buttons.clear();
        curX = marginL;
        curY = marginT;
        anchored = false;
        fittedLineHeight = 0;
        fittedLineSpacing = -1;
        pendingHistory.clear();
        numericRuby.clear();
    }

    int lineHeight() const {
        return (std::max)(nowFont.size, nowStyle.lineSize);
    }

    int activeLineHeight() const {
        return fittedLineHeight > 0 ? fittedLineHeight : lineHeight();
    }

    int activeLineSpacing() const {
        return fittedLineSpacing >= 0 ? fittedLineSpacing : nowStyle.lineSpacing;
    }

    void breakLine() {
        if (segments.empty()) {
            anchored = true; // Explicit leading [r], e.g. final ED caption
        }
        curX = marginL;
        curY += activeLineHeight() + activeLineSpacing();
    }
};

struct TransState {
    bool active = false;
    bool stopGame = false;
    bool canSkip = true;
    uint64_t generation = 0;
    std::string method = "crossfade"; // crossfade, blinddown, slidein
    double elapsedMs = 0.0;
    double durationMs = 0.0;
    bool singleLayer = false;
    std::string layerName;
    // Snapshotted "from" visual state for faithful rendering
    ImageLayerState fromBase;
    std::array<ImageLayerState, 8> fromImages;
    std::array<MsgLayerState, 3> fromMsgs;
};

struct QuakeState {
    bool active = false;
    bool stopGame = false;
    bool canSkip = true;
    double elapsedMs = 0.0;
    double durationMs = 0.0;
    int hmax = 10, vmax = 10;
    double curX = 0.0, curY = 0.0;
    std::vector<std::pair<double, double>> keyframes;
};

// --- Script AST, Providers & Legacy UI Labels ---

struct ScriptArg {
    std::string val;
    std::string type = "normal"; // normal, entity, var
    bool hasDefault = false;
    std::string defaultVal;
};

struct ScriptNode {
    std::string name; // lowercase
    std::unordered_map<std::string, ScriptArg> vars;
};

struct ImageDimsProvider {
    std::function<std::pair<int, int>(const std::string& storageKey)> getImageSize;
    std::function<double(const std::wstring& text, const FontState& font)> measureText;
};

// The original single-root package predates the manifest UI table.
inline const std::unordered_map<std::string, std::wstring>& legacyPlayerLabels() {
    static const std::unordered_map<std::string, std::wstring> labels = {
        {"prologue", L"───────────────　正篇前传　───────────────"},
        {"close", L"× 关闭"},
        {"back", L"← 返回"},
        {"story", L"剧情背景"},
        {"characters", L"角色介绍"},
        {"battle", L"战斗  "},
        {"cleared", L"★ 已通关  "},
        {"fast_forward", L"快进 >>"},
        {"auto", L"自动播放"},
        {"history", L"对话履历"},
        {"history_help", L"↑↓ 或滚轮翻阅　取消关闭"},
        {"pause", L"暂停菜单 — 第 %d 话"},
        {"resume", L"继续游戏"},
        {"auto_on", L"自动播放：开"},
        {"auto_off", L"自动播放：关"},
        {"open_history", L"查看对话履历"},
        {"hide_text", L"隐藏对话框"},
        {"skip_wait", L"跳过当前等待"},
        {"return_clock", L"返回十二宫时钟"},
        {"return_story", L"返回故事菜单"},
        {"controls", L"局内快捷：←自动播放　↑履历　按住→/Ctrl快进"},
        {"confirm_clock", L"退出本话并返回十二宫时钟？"},
        {"confirm_story", L"退出本话并返回故事菜单？"},
        {"ok", L"确定"},
        {"cancel", L"取消"},
    };
    return labels;
}

} // namespace heroine12
