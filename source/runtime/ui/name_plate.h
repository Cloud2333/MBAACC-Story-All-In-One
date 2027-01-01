#pragma once
#include "../contracts/locale.h"
#include "../core/font_runtime.h"
#include <cstdlib>
#include <limits>

// Two-line CJK/Western name-plate text wrapping and rounded stroke halo
// rasterization for team HUD combo plates.
namespace name_plate {
using mbaa::font::Ink;
using mbaa::font::NameDc;

struct Lines {
    std::wstring_view first, second;
    Ink a{}, b{};
};

inline bool space(wchar_t c) noexcept {
    return c == L' ' || c == L'　';
}

inline bool alnumAscii(wchar_t c) noexcept {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9');
}

inline bool legalBreak(std::wstring_view text, size_t i, bool wordWrap, std::wstring_view& left,
                       std::wstring_view& right) noexcept {
    constexpr std::wstring_view opening = L"([{（［｛「『〈《【〔〖〘〚“‘«¡¿";
    constexpr std::wstring_view closing =
        L")]}）］｝」』〉》】〕〗〙〛”’»、。，．：；？！・·ー…‥!?.,:;／"
        L"ぁぃぅぇぉっゃゅょゎゕゖァィゥェォッャュョヮヵヶヽヾゝゞ々";
    constexpr std::wstring_view dashes = L"-‐–—";
    if (i == 0 || i >= text.size() || space(text[i - 1])) {
        return false;
    }
    left = text.substr(0, i);
    right = text.substr(i);
    if (left.back() >= 0xD800 && left.back() <= 0xDBFF) {
        return false;
    }
    while (!right.empty() && space(right.front())) {
        right.remove_prefix(1);
    }
    if (right.empty() || opening.find(left.back()) != opening.npos ||
        closing.find(right.front()) != closing.npos || dashes.find(right.front()) != dashes.npos) {
        return false;
    }
    const bool allowHere = space(text[i]) || dashes.find(left.back()) != dashes.npos ||
                           (!wordWrap && !(alnumAscii(left.back()) && alnumAscii(right.front())));
    if (!allowHere) {
        return false;
    }
    auto allEllipsis = [](std::wstring_view s) noexcept {
        for (wchar_t c : s) {
            if (c != L'…' && c != L'‥' && c != L'.' && !space(c)) {
                return false;
            }
        }
        return !s.empty();
    };
    return !allEllipsis(left) && !allEllipsis(right);
}

inline bool clauseBreakChar(wchar_t c) noexcept {
    constexpr std::wstring_view preferred = L"・·，、：；—–×！？）」』】〉》)]}»";
    return preferred.find(c) != preferred.npos;
}

// All sizes, ink bounds and line spacing are in texture pixels. Prefer a single
// line down to the two-line size, then balance legal breaks at each smaller size.
template <class Plate>
inline bool layout(NameDc& canvas, const Plate& plate, std::wstring_view text, i18n::AppLang lang,
                   int size, Lines& lines) noexcept {
    const bool wordWrap = i18n::isWesternLang(lang);
    lines = {};
    SIZE fullSize{};
    if (!canvas.extent(text, fullSize)) {
        return false;
    }
    Ink a, b;
    if (!canvas.scan(text, a, &fullSize)) {
        return false;
    }
    if (a.w && a.w <= plate.inkWidth() && a.h <= plate.inkHeight()) {
        lines = {text, {}, a, {}};
        return true;
    }
    if (size > plate.height || fullSize.cx > 2 * plate.texWidth() + size) {
        return true;
    }
    bool korHasBreak = false;
    size_t startIdx = 1;
    if (lang == i18n::AppLang::Kor) {
        for (size_t i = 1; i < text.size(); ++i) {
            std::wstring_view left, right;
            if ((space(text[i]) || clauseBreakChar(text[i - 1])) &&
                legalBreak(text, i, wordWrap, left, right)) {
                korHasBreak = true;
                startIdx = i;
                break;
            }
        }
    }
    constexpr int kMaxInt = (std::numeric_limits<int>::max)();
    int bestRank = kMaxInt, score = kMaxInt, imbalance = kMaxInt;
    auto search = [&](bool preferredOnly, size_t from) -> bool {
        for (size_t i = from; i < text.size(); ++i) {
            const bool isPreferred = space(text[i]) || clauseBreakChar(text[i - 1]);
            if (preferredOnly && !isPreferred) {
                continue;
            }
            if (!preferredOnly && korHasBreak && isPreferred) {
                continue;
            }
            std::wstring_view left, right;
            if (!legalBreak(text, i, wordWrap, left, right)) {
                continue;
            }
            SIZE leftSize{}, rightSize{};
            if (!canvas.extent(left, leftSize) || !canvas.extent(right, rightSize)) {
                return false;
            }
            if (leftSize.cx > canvas.width - 2 || leftSize.cy > canvas.height - 2 ||
                rightSize.cx > canvas.width - 2 || rightSize.cy > canvas.height - 2) {
                continue;
            }
            if (!canvas.scan(left, a, &leftSize)) {
                return false;
            }
            if (!a.w || a.w > plate.inkWidth()) {
                continue;
            }
            if (!canvas.scan(right, b, &rightSize)) {
                return false;
            }
            if (!b.w || b.w > plate.inkWidth() ||
                a.h + b.h + 2 * Plate::stroke > plate.inkHeight()) {
                continue;
            }
            const int cost = (std::max)(a.w, b.w), diff = std::abs(a.w - b.w);
            const int shorter = (std::min)(a.w, b.w);
            // Keep Latin and Cyrillic words intact. Korean can also break at a
            // syllable when no space or clause boundary fits the available width.
            const bool lopsided = shorter * 3 < cost;
            if (lopsided && size > 6 * Plate::scale) {
                continue;
            }
            const bool preferred = (!wordWrap && clauseBreakChar(left.back())) ||
                                   (lang == i18n::AppLang::Kor && space(text[i]));
            const int rank = preferred ? 0 : (lopsided ? 2 : 1);
            if (rank < bestRank ||
                (rank == bestRank && (cost < score || (cost == score && diff < imbalance)))) {
                lines = {left, right, a, b};
                bestRank = rank;
                score = cost;
                imbalance = diff;
            }
        }
        return true;
    };
    if (korHasBreak) {
        if (!search(true, startIdx)) {
            return false;
        }
        if (lines.first.empty() && !search(false, 1)) {
            return false;
        }
    } else if (!search(false, startIdx)) {
        return false;
    }
    return true;
}

template <class Plate> inline void outline(Plate& plate, const std::vector<uint32_t>& mask) {
    static_assert(Plate::stroke >= 0 && Plate::inset >= Plate::stroke);
    const int w = plate.texWidth(), h = plate.texHeight();
    if (w <= 0 || h <= 0 || size_t(w) > (std::numeric_limits<size_t>::max)() / size_t(h) ||
        mask.size() < size_t(w) * size_t(h)) {
        plate.pixels.clear();
        return;
    }
    const size_t stride = size_t(w);
    const size_t total = stride * size_t(h);
    plate.pixels.assign(total, 0);
    // Dilate grayscale coverage by two texels, rounding off the four corners.
    // Every source pixel has room for the entire stroke and a transparent guard.
    constexpr int r = Plate::stroke;
    int minY = h, maxY = -1;
    for (int y = Plate::inset; y < h - Plate::inset; ++y) {
        const uint32_t* maskRow = mask.data() + size_t(y) * stride;
        for (int x = Plate::inset; x < w - Plate::inset; ++x) {
            const uint32_t a = (std::min)(255u, maskRow[size_t(x)]);
            if (!a) {
                continue;
            }
            if (y < minY) {
                minY = y;
            }
            maxY = y;
            for (int j = -r; j <= r; ++j) {
                const int span = std::abs(j) == r ? (std::max)(0, r - 1) : r;
                auto* dst = plate.pixels.data() + size_t(y + j) * stride + size_t(x);
                for (int i = -span; i <= span; ++i) {
                    dst[i] = (std::max)(a, dst[i]);
                }
            }
        }
    }
    if (maxY < minY) {
        return;
    }
    // Straight alpha for the native sprite blend. The halo is pure black.
    const size_t beginP = size_t(minY - r) * stride;
    const size_t endP = size_t(maxY + r + 1) * stride;
    for (size_t p = beginP; p < endP; ++p) {
        const uint32_t a = plate.pixels[p];
        if (a) {
            const uint32_t m = (std::min)(a, mask[p]);
            plate.pixels[p] = (a << 24) | (((m * 255u + a / 2) / a) * 0x010101u);
        }
    }
}
} // namespace name_plate
