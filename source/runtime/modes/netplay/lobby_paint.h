#pragma once
// Drawing primitives, DBGFNT02 match HUD atlas, cached persona/name shaping,
// and native skin paint adapters for Custom Online screens and battle overlays.
#include "lobby_labels.h"

namespace custom_online::ui {
// --- Formatting helpers & palette constants ---
template <size_t N>
inline size_t widenTo(const Code& c, wchar_t (&dst)[N]) noexcept {
    static_assert(N > sizeof(c.text));
    size_t n = 0;
    for (; n < sizeof(c.text) && c.text[n]; ++n) {
        dst[n] = wchar_t(static_cast<unsigned char>(c.text[n]));
    }
    dst[n] = 0;
    return n;
}
inline std::wstring widen(const Code& c) {
    wchar_t buf[sizeof(c.text) + 1];
    const size_t n = widenTo(c, buf);
    return std::wstring(buf, n);
}
inline std::wstring persona(const Player& p) {
    wchar_t display[129]{};
    sanitizeName(p.name, display);
    return display;
}
enum class Align { Left, Center, Right };
inline int placed(int x, int w, int width, Align align) noexcept {
    return x + (align == Align::Left ? 0 : align == Align::Right ? w - width : (w - width) / 2);
}
inline constexpr DWORD white = 0xfff7f8fc, muted = 0xffadbbd2, ice = 0xffa6d9fc;
inline constexpr DWORD gold = 0xffffd290, green = 0xff93e8cb, warning = 0xffffadaf;
inline constexpr int panelLayer = 0x108;
inline void (*ensureMatchDevice)() noexcept = nullptr;

// --- DBGFNT02 match HUD atlas ---
// Static pre-uploaded DBGFNT02 ASCII atlas (94 printable glyphs 0x21..0x7E in 20x20 padded
// cells inside one 256x256 D3DPOOL_MANAGED texture, uploaded once per device epoch).
// Eliminates DirectWrite rasterization, std::wstring allocation, and CreateTexture thrash
// on battle frames when ping or rollback depth changes every frame.
struct MatchHudAtlas {
    mbaa::Texture tex;
    mbaa::NativeTexture native{};
    mbaa::NativeTexture* handle = nullptr;
    IDirect3DDevice9* dev = nullptr;
    uint64_t epoch = 0;

    void release() noexcept {
        handle = nullptr;
        native = {};
        tex.Reset();
        dev = nullptr;
        epoch = 0;
    }

    bool ensure() noexcept {
        const auto& frame = expui::detail::frame;
        if (!frame.dev) {
            return false;
        }
        if (dev == frame.dev && epoch == frame.epoch) {
            return handle != nullptr;
        }
        release();
        dev = frame.dev;
        epoch = frame.epoch;
        auto& dbg = mbaa::menu_font::DbgFont::instance();
        if (!dbg.ensure()) {
            return false;
        }
        try {
            std::vector<uint32_t> pixels(256u * 256u, 0u);
            for (int t = 0; t < mbaa::menu_font::DbgFont::kAsciiCount; ++t) {
                const int ox = (t % 12) * 20 + 2;
                const int oy = (t / 12) * 20 + 2;
                const auto& tile = dbg.tiles[size_t(t)];
                for (int y = 0; y < 16; ++y) {
                    for (int x = 0; x < 16; ++x) {
                        const uint8_t raw = tile.alpha[size_t(y) * 16u + size_t(x)];
                        const int a = std::clamp(int((float(raw) - 18.0f) * 1.15f + 0.5f), 0, 255);
                        if (a > 0) {
                            pixels[size_t(oy + y) * 256u + size_t(ox + x)] =
                                (uint32_t(a) << 24) | 0x00FEFEFEu;
                        }
                    }
                }
            }
            tex = expui::detail::upload({reinterpret_cast<const BYTE*>(pixels.data()), 256u, 256u,
                                         256u * 4u, 0, pixels.size() * sizeof(uint32_t)});
        } catch (...) {
            return false;
        }
        if (!tex) {
            return false;
        }
        native.texture = tex.Get();
        native.w = 256u;
        native.h = 256u;
        handle = &native;
        return true;
    }
};

inline MatchHudAtlas& matchHudAtlas() noexcept {
    static MatchHudAtlas atlas;
    return atlas;
}

inline void releaseMatchHud() noexcept {
    matchHudAtlas().release();
}

// --- Text/rect queue & cached name shaping ---
struct Queue {
    int layer;
    void rect(int x, int y, int w, int h, DWORD color, int z) const {
        const mbaa::Quad box = {x, y, w, h, 0, 0, 0, 0, int(color), 0, layer + z};
        i18n::menuQuad(nullptr, box);
    }
    bool asciiHudText(int x, int y, int w, int h, int glyphH, DWORD color, Align align,
                      std::string_view s) const {
        if (s.empty() || w <= 0 || h <= 0 || glyphH <= 0) {
            return true;
        }
        auto& atlas = matchHudAtlas();
        if (!atlas.ensure()) {
            return false;
        }
        const auto& dbg = mbaa::menu_font::DbgFont::instance();
        int tileIdx[64]{};
        int posX[64]{};
        unsigned count = 0;
        int cursor = 0;
        int prevIdx = -1;
        int prevX = 0;
        int pendingSpaces = 0;
        bool hasGlyph = false;
        for (char ch : s) {
            if (ch == ' ') {
                ++pendingSpaces;
                continue;
            }
            const unsigned char uc = static_cast<unsigned char>(ch);
            if (uc < 0x21u || uc > 0x7Eu || count >= std::size(tileIdx)) {
                return false;
            }
            const int idx = int(uc - 0x21u);
            if (!hasGlyph) {
                cursor = pendingSpaces * 8;
            } else if (pendingSpaces > 0) {
                const auto& pt = dbg.tiles[size_t(prevIdx)];
                const auto& nt = dbg.tiles[size_t(idx)];
                const int wordGap = 8 + (std::min)(14, pt.right + 2 - nt.left);
                cursor = prevX + wordGap + (pendingSpaces - 1) * 8;
            } else {
                cursor += dbg.pairStepIdx(prevIdx, idx);
            }
            tileIdx[count] = idx;
            posX[count] = cursor;
            ++count;
            prevIdx = idx;
            prevX = cursor;
            pendingSpaces = 0;
            hasGlyph = true;
        }
        if (!hasGlyph) {
            return true;
        }
        const int natW = prevX + 16 + pendingSpaces * 8;
        if (natW <= 0) {
            return true;
        }
        const int drawH = (std::min)(h, glyphH);
        const int rawW = (natW * drawH + 8) / 16;
        const int drawW = (std::min)(w, (std::max)(1, rawW));
        const int startX = placed(x, w, drawW, align);
        const int yOff = (h - drawH) / 2;
        const int glyphW = (std::max)(1, (16 * drawW + natW / 2) / natW);
        for (unsigned i = 0; i < count; ++i) {
            const int t = tileIdx[i];
            const int gx = startX + (posX[i] * drawW + natW / 2) / natW;
            const int u = (t % 12) * 20 + 2;
            const int v = (t / 12) * 20 + 2;
            const mbaa::Quad box = {gx, y + yOff, glyphW, drawH,      u,       v,
                                    16, 16,       int(color), 0, layer + 5};
            i18n::menuQuad(&atlas.handle, box);
        }
        return true;
    }
    void text(int x, int y, int w, int h, int px, DWORD color, Align align, std::wstring_view s,
              mbaa::menu_font::Style style = mbaa::menu_font::Style::Menu,
              bool forceDbg = false) const {
        if (s.empty() || w <= 0 || h <= 0) {
            return;
        }
        const auto lang = forceDbg ? Lang::Eng : i18n::currentLang();
        if (auto* g = expui::detail::lookupCell(s, 2048, px * 3, h * 3, style, lang)) {
            const int width = (std::min)(w, g->placement.advance);
            const mbaa::Quad box = {placed(x, w, width, align),
                                    y,
                                    width,
                                    h,
                                    0,
                                    0,
                                    g->width,
                                    g->height,
                                    int(color),
                                    0,
                                    layer + 5};
            i18n::menuQuad(&g->handle, box);
        }
    }
    void uiText(int x, int y, int w, int h, int px, DWORD color, Align align,
                std::wstring_view s) const {
        text(x, y, w, h, px, color, align, s, mbaa::menu_font::Style::Ui, false);
    }
};
namespace na = netplay::art;
inline constexpr Words settings{
    {L"ROOM SETTINGS", L"ROOM SETTINGS", L"房间设置", L"방 설정", L"НАСТРОЙКИ КОМНАТЫ",
     L"RÉGLAGES DU SALON", L"AJUSTES DE LA SALA"}};
inline constexpr Words postMatch{
    {L"POST-MATCH", L"POST-MATCH", L"对战结束", L"대전 종료", L"БОЙ ОКОНЧЕН",
     L"APRÈS LE COMBAT", L"FIN DEL COMBATE"}};
inline constexpr Words nextAction{
    {L"NEXT ACTION", L"NEXT ACTION", L"赛后选择", L"다음 행동", L"ЧТО ДАЛЬШЕ?",
     L"ACTION SUIVANTE", L"SIGUIENTE ACCIÓN"}};
inline constexpr Words votes{{L"VOTES IN", L"VOTES IN", L"已选择", L"선택 완료", L"ПРОГОЛОСОВАЛИ",
                              L"VOTES REÇUS", L"VOTOS RECIBIDOS"}};
inline constexpr Words players{{L"PLAYERS", L"PLAYERS", L"对战席位", L"참가자", L"ИГРОКИ",
                                L"JOUEURS", L"JUGADORES"}};
inline constexpr Words change{
    {L"設定変更", L"Change settings", L"调整选项", L"설정 변경", L"Изменить",
     L"Modifier les réglages", L"Cambiar ajustes"}};
inline constexpr Words confirm{{L"決定", L"Confirm", L"确认", L"확인", L"Выбор", L"Valider", L"Confirmar"}};
inline constexpr Words cancel{{L"戻る", L"Back", L"返回", L"뒤로", L"Назад", L"Retour", L"Volver"}};
inline constexpr Words unreadyGuide{{L"準備取消", L"Unready", L"取消准备", L"준비 취소",
                                     L"Не готов", L"Pas prêt", L"No listo"}};
inline const wchar_t* seatTag(unsigned i) noexcept {
    static constexpr const wchar_t* tags[] = {L"A1", L"A2", L"B1", L"B2"};
    return tags[i & 3];
}
inline constexpr DWORD accent(unsigned side) noexcept {
    return side ? 0xffa6d9ff : 0xffffaba8;
}

// Fit the shaped run at the queue’s threefold scale. Rasterize only the chosen label.
struct NameRun {
    Id member{};
    std::string bytes;
    std::wstring display;
    const std::wstring& player(const Player& user, Lang lang, int w, int px, int h) {
        const std::string_view raw(user.name, strnlen_s(user.name, sizeof user.name));
        if (member != user.id || bytes != raw || display.empty()) {
            display = persona(user);
            bytes = raw;
            member = user.id;
        }
        return fit(display, lang, w, px, h);
    }
    std::wstring source, result;
    int width{}, size{}, height{};
    Lang language{};
    const std::wstring& fit(std::wstring_view name, Lang lang, int w, int px, int h) {
        if (w <= 0 || name.empty()) {
            result.clear();
            source.clear();
            return result;
        }
        if (width == w && size == px && height == h && language == lang && name == source) {
            return result;
        }
        const auto measureWidth = [&](std::wstring_view s) {
            return expui::detail::measure(s, 2048, px * 3, h * 3, lang, mbaa::menu_font::Style::Ui);
        };
        const int full = measureWidth(name);
        if (full <= 0) {
            result.assign(name);
            source.clear();
            return result;
        }
        const auto fits = [&](std::wstring_view s) {
            const int measured = measureWidth(s);
            return measured > 0 && (measured + 2) / 3 <= w;
        };
        std::wstring out;
        if ((full + 2) / 3 > w) {
            std::vector<size_t> cuts;
            cuts.reserve(name.size());
            cuts.push_back(0);
            for (size_t i = 1; i < name.size(); ++i) {
                const auto c = name[i];
                WORD type{};
                if ((c >= 0xdc00 && c <= 0xdfff) || c == 0x200d || name[i - 1] == 0x200d ||
                    (c >= 0xfe00 && c <= 0xfe0f) ||
                    (GetStringTypeW(CT_CTYPE3, &c, 1, &type) &&
                     (type & (C3_NONSPACING | C3_DIACRITIC | C3_VOWELMARK)))) {
                    continue;
                }
                cuts.push_back(i);
            }
            std::wstring probe;
            probe.reserve(name.size() + 1);
            size_t lo = 0, hi = cuts.size();
            while (lo + 1 < hi) {
                const auto mid = (lo + hi) / 2;
                probe.assign(name.data(), cuts[mid]);
                probe += L'…';
                if (fits(probe)) {
                    lo = mid;
                } else {
                    hi = mid;
                }
            }
            out.assign(name.data(), cuts[lo]);
            out += L'…';
        } else {
            out.assign(name);
        }
        source = name;
        result = std::move(out);
        language = lang;
        width = w;
        size = px;
        height = h;
        return result;
    }
};
// Steam strings are sampled at the callback boundary. Keep a bounded copy
// of the original bytes, including the UTF-8 lookahead at the 128-byte cut.
struct Persona {
    Id member{};
    char raw[130]{};
    char display[129]{};
    void assign(Player& player, const char* src) noexcept {
        const size_t bytes = src ? strnlen_s(src, 129) : 0;
        if (!display[0] || member != player.id || raw[bytes] ||
            (bytes && std::memcmp(raw, src, bytes))) {
            member = player.id;
            if (bytes) {
                std::memcpy(raw, src, bytes);
            }
            raw[bytes] = 0;
            wchar_t safe[129]{};
            sanitizeName(raw, safe);
            if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, safe, -1, display,
                                     sizeof display, nullptr, nullptr)) {
                strcpy_s(display, "-");
            }
        }
        strcpy_s(player.name, display);
    }
};
struct RoomAnim {
    Phase phase{};
    float cursorY{};
    bool primed{};
    uint64_t lastTime{};
};
struct Skin {
    na::Bank art;
    NameRun names[8]{};
    Persona personas[8]{};
    unsigned nextPersona{};
    const char* tagLabel{};
    uint32_t teamOutlineUi = 1;
    RoomAnim anim{};
    void leave() noexcept {
        art.leave();
        static_assert(std::size(personas) == std::size(names));
        for (size_t i = 0; i < std::size(personas); ++i) {
            personas[i] = {};
            names[i] = {};
        }
        nextPersona = 0;
        tagLabel = nullptr;
        anim = {};
    }
};

// --- Native skin paint adapter & match indicator ---
inline constexpr float clamp01(float v) noexcept {
    return v > 0.f ? (v < 1.f ? v : 1.f) : 0.f;
}
struct NativePaint {
    Skin& skin;
    int layer;
    uint64_t time;
    float alpha = 1.f, brightness = 1.f;
    DWORD shade(DWORD color) const noexcept {
        const float clampedA = clamp01(alpha);
        const float clampedB = clamp01(brightness);
        if (clampedA >= .999f && clampedB >= .999f) {
            return color;
        }
        const auto a = unsigned(((color >> 24) & 255u) * clampedA + .5f);
        const auto ch = [clampedB, color](unsigned shift) {
            return unsigned(((color >> shift) & 255u) * clampedB + .5f);
        };
        return (a << 24) | (ch(16) << 16) | (ch(8) << 8) | ch(0);
    }
    static void quad(void* handle, int x, int y, int w, int h, na::UV uv, DWORD tint, int z) {
        const mbaa::Quad box = {x, y, w, h, uv.u, uv.v, uv.w, uv.h, int(tint), 0, z};
        i18n::menuQuad(handle, box);
    }
    void rect(int x, int y, int w, int h, DWORD color, int z) const {
        quad(nullptr, x, y, w, h, {}, shade(color), layer + z);
    }
    bool art(unsigned id, int x, int y, int w, int h, na::UV uv, int z,
             DWORD tint = 0xffffffff) const {
        auto* image = skin.art.find(id);
        if (!image) {
            return false;
        }
        quad(&image->handle, x, y, w, h, uv, shade(tint), layer + z);
        return true;
    }
    void avatar(Id id, int x, int y, int size) const {
        if (auto* image = skin.art.avatars.get(id, time)) {
            quad(&image->handle, x, y, size, size,
                 {0, 0, int(image->native.w), int(image->native.h)}, shade(0xffffffff), layer + 6);
        }
    }
    void text(int x, int y, int w, int h, int px, DWORD color, Align a, std::wstring_view s,
              mbaa::menu_font::Style style = mbaa::menu_font::Style::Menu,
              bool forceDbg = false) const {
        if (s.empty() || w <= 0 || h <= 0) {
            return;
        }
        const auto lang = forceDbg ? Lang::Eng : i18n::currentLang();
        auto* g = expui::detail::lookupCell(s, 2048, px * 3, h * 3, style, lang);
        if (!g) {
            return;
        }
        if (g->placement.advance > w && px > 11) {
            px = (std::max)(11, px * w / g->placement.advance);
            g = expui::detail::lookupCell(s, 2048, px * 3, h * 3, style, lang);
            if (!g) {
                return;
            }
        }
        const int width = (std::min)(w, g->placement.advance);
        const int at = placed(x, w, width, a);
        const na::UV uv{0, 0, g->width, g->height};
        quad(&g->handle, at + 1, y + 1, width, h, uv, shade(0xdb030410), layer + 7);
        quad(&g->handle, at, y, width, h, uv, shade(color), layer + 8);
    }
    void uiText(int x, int y, int w, int h, int px, DWORD color, Align a,
                std::wstring_view s) const {
        text(x, y, w, h, px, color, a, s, mbaa::menu_font::Style::Ui, false);
    }
    void dbgText(int x, int y, int w, int h, int px, DWORD color, Align a,
                 std::wstring_view s) const {
        text(x, y, w, h, px, color, a, s, mbaa::menu_font::Style::Menu, true);
    }
};
template <class Paint>
inline void accountAt(Paint& q, const View& v, const Player& user, unsigned nameIdx, int x, int y,
                      int size, int width, int px) {
    q.rect(x - 1, y - 1, size + 2, size + 2,
           user.id && user.id == v.local ? gold : 0xffbbbdcc, 4);
    q.rect(x, y, size, size, 0xff101323, 5);
    if (!user.id) {
        return;
    }
    q.avatar(user.id, x, y, size);
    const auto& label = q.skin.names[nameIdx & 7].player(user, v.lang, width, px, size);
    q.uiText(x + size + 5, y, width, size, px, white, Align::Left, label);
}
template <class Paint>
inline void account(Paint& q, const View& v, unsigned seat, int x, int y, int size, int width,
                    int px) {
    accountAt(q, v, v.room.seats[seat], seat, x, y, size, width, px);
}
template <class Paint>
inline void button(Paint& q, Lang l, unsigned key, int x, int y, int width,
                   const wchar_t* labelOverride = nullptr) {
    q.art(na::Buttons, x, y, 21, 21, {int(key) * 25, 25, 25, 25}, 5);
    q.uiText(x + 24, y, width, 21, 14, white, Align::Left,
             labelOverride ? labelOverride : (key ? cancel : confirm)[l]);
}
// Local presentation thresholds only. No estimate enters matchmaking or MCN1.
inline constexpr RECT faultPanel{178, 421, 462, 447};
template <class Paint>
inline void indicator(const Match& m, Paint& p) {
    if (m.spectator) {
        p.rect(200, 447, 240, 17, 0x4d0b1224, 0);
        p.uiText(204, 447, 232, 17, 11, 0xffebf3ff, Align::Center, spectatorHudBadge[m.lang]);
        return;
    }
    const bool bad =
        m.fault == Status::Waiting || m.fault == Status::Lost || m.fault == Status::Desync;
    if (!bad && !m.always && m.frames >= 180) {
        return;
    }
    if (bad) {
        p.rect(faultPanel.left, faultPanel.top, faultPanel.right - faultPanel.left,
               faultPanel.bottom - faultPanel.top, 0xd073191e, 0);
        p.rect(178, 421, 284, 1, 0xe6ffb7ac, 1);
        p.rect(178, 446, 284, 1, 0xbfd76668, 1);
        p.uiText(184, 424, 272, 20, 14, m.fault == Status::Waiting ? gold : warning, Align::Center,
                 message(m.fault, m.lang));
    } else {
        char stats[64]{};
        int len = 0;
        if (m.syncMode == SyncMode::Rollback) {
            len = _snprintf_s(stats, sizeof(stats), _TRUNCATE, "RB %uF  |  %ums  |  D:%uF",
                              unsigned(m.depth), unsigned(m.pingMs), unsigned(m.delay));
        } else {
            len = _snprintf_s(stats, sizeof(stats), _TRUNCATE, "DELAY  |  %ums  |  D:%uF",
                              unsigned(m.pingMs), unsigned(m.delay));
        }
        const size_t n = len > 0 ? size_t(len) : strnlen_s(stats, sizeof(stats));
        // Bottom-aligned with the Magic Circuit gauge frame (y = 447..464), ~30% opacity, no side bar.
        p.rect(238, 447, 164, 17, 0x4d0b1224, 0);
        if (n > 0 &&
            !p.asciiHudText(240, 447, 160, 17, 11, 0xffebf3ff, Align::Center,
                            std::string_view(stats, n))) {
            wchar_t wide[64]{};
            for (size_t i = 0; i < n; ++i) {
                wide[i] = wchar_t(static_cast<unsigned char>(stats[i]));
            }
            p.uiText(240, 447, 160, 17, 11, 0xffebf3ff, Align::Center,
                     std::wstring_view(wide, n));
        }
    }
}
inline void drawMatch(const Match& m) noexcept {
    if (m.lang != i18n::currentLang()) {
        return;
    }
    if (ensureMatchDevice) {
        ensureMatchDevice();
    }
    if (!expui::detail::frame.dev) {
        return;
    }
    try {
        i18n::ScopedSpriteState sprite(i18n::image, 2, 1);
        Queue q{0x300};
        indicator(m, q);
    } catch (...) {
        i18n::report("Custom online indicator unavailable");
    }
}

} // namespace custom_online::ui
