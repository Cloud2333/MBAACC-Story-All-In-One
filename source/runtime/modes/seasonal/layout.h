#pragma once
// Screen-25 menu row measurement and safe-region calculation for seasonal overlays and snow.
#include "../../i18n/menu.h"

namespace seasonal_menu::detail {
struct Rect {
    int x, y, w, h;
};

constexpr Rect fanRect{284, 4, 72, 40};
constexpr int bottom = 370, margin = 432;

inline Rect fit(int width, int height, int top) noexcept {
    if (width <= 0 || height <= 0 || top >= bottom) {
        return {};
    }
    const double scale = (std::min)({1.0, 192.0 / width, double(bottom - top) / height});
    const int w = int(width * scale + .5), h = int(height * scale + .5);
    return {632 - w, bottom - h, w, h};
}

// Both pages can submit rows while the native 16-tick transition is in flight.
inline bool visible(BYTE* page) noexcept {
    const int in = i18n::field<int>(page, 0x5c);
    const int out = i18n::field<int>(page, 0x60);
    return (in ? (std::min)(in, 16) : 16) > (std::min)(out, 16);
}

struct Span {
    BYTE** data{};
    unsigned count{};

    bool read(void* object, DWORD offset) noexcept {
        data = i18n::field<BYTE**>(object, offset);
        const auto first = uintptr_t(data), end = i18n::field<uintptr_t>(object, offset + 4);
        if (end < first || (end - first) % sizeof(BYTE*) || (!first && end)) {
            return false;
        }
        count = unsigned((end - first) / sizeof(BYTE*));
        return count <= 1024;
    }
};

struct Layout {
    int safeTop = 218;
    // Rightmost text pixel (exclusive) on each scanline, including value arrows.
    std::array<int, bottom> right{};
    bool compact{};

    void record(int y, int h, int edge) noexcept {
        if (edge > margin) {
            safeTop = (std::max)(safeTop, y + h + 8);
        }
        const int end = (std::min)(bottom, y + h);
        for (int i = (std::max)(0, y); i < end; ++i) {
            right[i] = (std::max)(right[i], edge);
        }
    }

    bool intersects(int x, int y, int w, int h) const noexcept {
        if (x + w <= 0) {
            return false;
        }
        const int end = (std::min)(bottom, y + h);
        for (int i = (std::max)(0, y); i < end; ++i) {
            if (right[i] && x < right[i]) {
                return true;
            }
        }
        return false;
    }

    bool rows(const i18n::LocaleSnapshot& snap, void* manager, BYTE* page) {
        Span items;
        if (!items.read(page, 0x40)) {
            return false;
        }
        const int x = i18n::field<int>(manager, 0x44), size = i18n::field<int>(manager, 0xb0);
        const int height = i18n::field<int>(manager, 0xb4);
        int y = i18n::field<int>(manager, 0x3c);
        if (x < 0 || x > margin || y < 48 || size < 1 || size > 64 || height < 1 || height > 64) {
            return false;
        }
        // Same resolution and advances as 074370, including tokenized labels,
        // dynamic Special rows and the native suffix of a TAG button name.
        const auto measure = [&](const char* text, int& baseline) {
            if (!text || !*text) {
                return 0;
            }
            const auto label = i18n::resolveLabel(snap, i18n::menuContext, text);
            if (label.kind == i18n::LabelKind::Missing) {
                return -1;
            }
            int width = 0;
            if (label.sprite) {
                width = i18n::scaledAdvance(*label.sprite, size);
                baseline = label.sprite->baseline * height / 16;
            }
            if (label.text && *label.text) {
                width += i18n::stockMenuMeasure(label.text, size);
            }
            return width;
        };
        BYTE* const optionVtbl = i18n::image + 0x1835B4;
        int leftArrow = 0, rightArrow = 0;
        bool hasLeftArrow = false, hasRightArrow = false;
        for (unsigned i = 0; i < items.count && y < bottom; ++i) {
            auto* row = items.data[i];
            if (!row) {
                return false;
            }
            int baseline = 0;
            const int width = measure(i18n::stringData(row + 0x20), baseline);
            if (width < 0) {
                return false;
            }
            if (width) {
                record(y + baseline, height, x + width);
            }

            // Only OptionValueRow has +50..+60. Base rows end at +50.
            if (i18n::field<BYTE*>(row, 0) == optionVtbl) {
                Span values;
                if (!values.read(row, 0x58)) {
                    return false;
                }
                const auto selected = i18n::field<unsigned>(row, 0x50);
                if (selected < values.count) {
                    if (!values.data[selected]) {
                        return false;
                    }
                    baseline = 0;
                    const int w = measure(i18n::stringData(values.data[selected]), baseline);
                    const int offset = i18n::field<int>(row, 0x54);
                    if (w < 0 || offset < 0 || offset > 640) {
                        return false;
                    }
                    const int center = x + offset;
                    record(y + baseline, height, center + w - w / 2);
                    // 1291C0..129264 centers both arrows, including their animation.
                    const int gap =
                        w / 2 + size + static_cast<int>((i18n::field<unsigned>(row, 0x10) & 15u) / 2u);
                    if (selected) {
                        if (!hasLeftArrow) {
                            const int aw = i18n::stockMenuMeasure("<", size);
                            leftArrow = aw - aw / 2;
                            hasLeftArrow = true;
                        }
                        record(y, height, center - gap + leftArrow);
                    }
                    if (selected + 1 < values.count) {
                        if (!hasRightArrow) {
                            const int aw = i18n::stockMenuMeasure(">", size);
                            rightArrow = aw - aw / 2;
                            hasRightArrow = true;
                        }
                        record(y, height, center + gap + rightArrow);
                    }
                }
            }
            const auto step = i18n::field<int>(row, 0x18);
            if (step < 0 || step > 480) {
                return false;
            }
            y += step; // even a separator consumes its native spacing
        }
        return true;
    }

    bool resolve(const i18n::LocaleSnapshot& snap, void* manager, bool rightColumnActive) {
        Span pages;
        if (!pages.read(manager, 0x0c)) {
            return false;
        }
        const auto active = i18n::field<unsigned>(manager, 4);
        if (active >= pages.count || !pages.data[active]) {
            return false;
        }
        bool found = false;
        for (unsigned i = 0; i < pages.count; ++i) {
            BYTE* page = pages.data[i];
            if (!page || !visible(page)) {
                continue;
            }
            const auto name = i18n::stringData(page + 8);
            if (!name || !*name || (rightColumnActive && !strcmp(name, "SPECIAL_LIST"))) {
                return false;
            }
            if (!strcmp(name, "MENU_TAG") || !strcmp(name, "MENU_TEAM")) {
                compact = true;
                safeTop = (std::max)(safeTop, 272);
            }
            if (!rows(snap, manager, page)) {
                return false;
            }
            found = true;
        }
        return found;
    }
};
} // namespace seasonal_menu::detail
