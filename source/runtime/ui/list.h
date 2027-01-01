#pragma once
#include "menu_skin.h"
#include "char_grid.h"

// Paginated 10-row submenu projection from Special catalog lists into the host's
// native submenu window and Information banner.
namespace expui {
struct Row {
    std::wstring_view text, detail;
    bool enabled{};
};

struct List {
    std::wstring_view title, footer;
    const Row* rows{};
    size_t count{}, first{}, cursor{};
};

inline constexpr size_t visible = 10;
inline constexpr unsigned forwardKeys = Next | Right;
inline constexpr unsigned pageKeys = Prev | Left | forwardKeys;
static_assert(visible == std::size(skin::tokens));

// Jump to the start of each page, including a partial last page.
inline void pageList(Cursor& cursor, size_t count, size_t first, bool forward) noexcept {
    if (count <= visible) {
        return;
    }
    if (first >= count) {
        first = count - 1;
    }
    const auto start =
        forward ? (count - first <= visible ? 0 : first + visible)
                : (first ? first - (std::min)(first, visible) : (count - 1) / visible * visible);
    cursor = {start, start};
}

// Project a catalog window into native submenu labels. No UI is drawn in
// Present. The host reuses its page, row widgets, highlight, audio and Info.
inline void bindList(const List& view, bool right) noexcept {
    try {
        skin::Window win;
        win.right = right;
        win.title = view.title;
        win.hint = view.footer;
        auto title = skin::infoBytes(win.title, win.language);
        if (win.title.empty() || !title.empty()) {
            win.fallback = skin::Information{
                std::move(title), {}, skin::infoWidth(win.title, {}, win.language)};
        }
        if (view.rows && view.count) {
            const size_t index = (std::min)(view.cursor, view.count - 1);
            win.first = (std::min)(view.first, index);
            if (index - win.first >= visible) {
                win.first = index - visible + 1;
            }
            win.used = (std::min)(visible, view.count - win.first);
            win.selected = index - win.first;
            const bool hasHint = !win.hint.empty();
            const std::string hintBytes =
                hasHint ? skin::infoBytes(win.hint, win.language) : std::string{};
            const bool validLang = unsigned(win.language) < std::size(i18n::locales);
            for (size_t j = 0; j < win.used; ++j) {
                const auto& row = view.rows[win.first + j];
                auto& line = win.lines[j];
                if (!row.detail.empty()) {
                    line.text.reserve(row.text.size() + 4 + row.detail.size());
                    line.text.assign(row.text);
                    line.text += L"    ";
                    line.text += row.detail;
                } else {
                    line.text = row.text;
                }
                // Mixed-script song titles stay intact in the Unicode label.
                // The original Information renderer accepts only one codepage.
                auto encoded = skin::infoBytes(line.text, win.language);
                if (!line.text.empty() && encoded.empty()) {
                    const std::string detailEncoded =
                        row.detail.empty() ? std::string{} : skin::infoBytes(row.detail, win.language);
                    if (!detailEncoded.empty()) {
                        line.context = std::wstring(row.detail) + L"    ";
                    }
                    line.context +=
                        std::to_wstring(win.first + j + 1) + L" / " + std::to_wstring(view.count);
                    if (validLang && line.context.size() <= 4096) {
                        const std::string indexText =
                            std::to_string(win.first + j + 1) + " / " + std::to_string(view.count);
                        encoded =
                            detailEncoded.empty() ? indexText : detailEncoded + "    " + indexText;
                    }
                }
                line.enabled = row.enabled;
                win.prepareInfo(j, std::move(encoded), hasHint ? &hintBytes : nullptr);
            }
        }
        skin::menu = std::move(win);
        // If the device is already bound, prime the visible labels before the
        // native measure/draw passes. Resolve also handles cold start and Reset.
        if (detail::frame.dev) {
            for (size_t j = 0; j < skin::menu.used; ++j) {
                skin::menu.label(j, detail::frame.epoch);
            }
        }
    } catch (...) {
        skin::menu = {};
        i18n::report("Special menu labels unavailable");
    }
}
} // namespace expui
