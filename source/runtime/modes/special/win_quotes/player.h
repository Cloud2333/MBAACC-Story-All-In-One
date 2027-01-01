#pragma once
// Win Quote Player menu session: fighter/edition/quote navigation, VS portrait cache, and binding.
#include "native_demo.h"
#include "../../../ui/gallery_image.h"
#include <map>

namespace special::win_quotes {

// --- Navigation State & Localized UI Strings ---

// The host owns screen 25's pages and screen 20's CCharaSelect.
// Keep the per-fighter cursors, localized rows and VS portrait cache here.
enum class Level { Closed, Characters, Editions, Quotes };

struct Position {
    Filter filter{};
    expui::Cursor item{};
};

struct Navigation {
    Level level{};
    expui::Cursor edition{}, actor{};
    Position quote;
    bool failed{};
};

struct Row {
    std::wstring label, detail;
    bool enabled{};
};

namespace ui {
using Text = std::array<const wchar_t*, std::size(i18n::locales)>;
inline constexpr Text title{L"WIN QUOTE PLAYER", L"WIN QUOTE PLAYER", L"胜利台词播放器",
                            L"승리 대사 재생", L"ПОБЕДНЫЕ РЕПЛИКИ",
                            L"PHRASES DE VICTOIRE", L"FRASES DE VICTORIA"};
inline constexpr Text missing{L"データがありません", L"No quotes available", L"暂无胜利台词",
                              L"대사가 없습니다", L"Нет доступных реплик",
                              L"Aucune phrase disponible", L"No hay frases disponibles"};
inline constexpr Text failed{L"読み込み失敗", L"Could not load quote", L"台词加载失败",
                             L"대사 불러오기 실패", L"Ошибка загрузки реплики",
                             L"Impossible de charger la phrase", L"No se pudo cargar la frase"};
inline constexpr Text characters{L"%zu件 · 特殊 %zu", L"%zu quotes · %zu special",
                                 L"%zu 条 · 特殊 %zu 条", L"%zu개 · 특수 %zu개",
                                 L"%zu репл. · спец. %zu",
                                 L"%zu phrases · %zu spéciales", L"%zu frases · %zu especiales"};
inline constexpr Text filters[] = {
    {L"すべて", L"All", L"全部", L"전체", L"Все", L"Tout", L"Todo"},
    {L"アーケード・特殊", L"Arcade & Special", L"街机与特殊", L"아케이드 · 특수",
     L"Аркада и особые", L"Arcade et spéciales", L"Arcade y especiales"},
    {L"対戦相手別", L"Vs. Opponent", L"指定对手", L"상대별", L"По сопернику", L"Par adversaire", L"Por rival"},
    {L"汎用", L"Generic", L"通用", L"일반", L"Общие", L"Génériques", L"Genéricas"}};

inline constexpr Text groupOpponents{L"VS 複数相手 (%zu)", L"VS Group (%zu)",
                                     L"VS 特定对手 (%zu)", L"VS 다수 상대 (%zu)",
                                     L"VS группа (%zu)", L"VS groupe (%zu)", L"VS grupo (%zu)"};
inline constexpr Text tagStory{L"アーケード", L"Arcade", L"街机剧情", L"아케이드", L"Аркада",
                               L"Arcade", L"Arcade"};
inline constexpr Text tagSpecial{L"特殊", L"Special", L"街机特殊", L"특수", L"Особая", L"Spécial",
                                 L"Especial"};
inline constexpr Text tagRare{L"レア", L"Rare", L"稀有", L"희귀", L"Редкая", L"Rare", L"Rara"};

inline std::wstring stripVs(const std::wstring& name) {
    return name.compare(0, 3, L"VS ") == 0 ? name.substr(3) : name;
}

inline std::wstring target(const data::Entry& entry, unsigned l) {
    if (entry.hasGeneric || entry.targets.empty()) {
        return filters[size_t(Filter::Generic)][l];
    }
    if (entry.targets.size() == 1) {
        const auto& name = entry.targets[0][l];
        if (name.empty()) {
            return L"VS #" + std::to_wstring(entry.opponentIds[0]);
        }
        return name.compare(0, 3, L"VS ") == 0 ? name : L"VS " + name;
    }
    if (entry.targets.size() == 2) {
        const auto nameFor = [&](size_t i) {
            return entry.targets[i][l].empty() ? L"#" + std::to_wstring(entry.opponentIds[i])
                                               : stripVs(entry.targets[i][l]);
        };
        return L"VS " + nameFor(0) + L" / " + nameFor(1);
    }
    wchar_t buf[64]{};
    swprintf_s(buf, groupOpponents[l], entry.targets.size());
    return buf;
}

inline const wchar_t* tag(const data::Entry& entry, unsigned l) noexcept {
    if (entry.hasSpecial) {
        return tagSpecial[l];
    }
    if (entry.hasArcade) {
        return tagStory[l];
    }
    if (entry.hasRare) {
        return tagRare[l];
    }
    return nullptr;
}
inline const wchar_t* editionLabel(const Edition& e, unsigned l) noexcept {
    if (e.id == "react") {
        return L"Re-ACT";
    }
    if (e.id == "mbac") {
        return L"Act Cadenza";
    }
    if (e.id == "mbaacc") {
        return L"Actress Again Current Code";
    }
    return e.labels[l].c_str();
}
} // namespace ui

// --- Player Session & Queries ---

struct Player {
    Editions editions;
    data::Roster fighters;
    Navigation nav;
    std::map<size_t, expui::Cursor> works;
    std::map<std::pair<size_t, size_t>, Position> positions;
    std::vector<const data::Entry*> filtered;

    const data::Fighter* actor() const noexcept {
        return nav.actor.index < fighters.size() ? &fighters[nav.actor.index] : nullptr;
    }

    const data::Work* work() const noexcept {
        auto f = actor();
        return f && nav.edition.index < f->works.size() ? &f->works[nav.edition.index] : nullptr;
    }

    void filter(Filter f) {
        std::vector<const data::Entry*> next;
        if (const auto* w = work()) {
            next.reserve(w->items.size());
            for (const auto& entry : w->items) {
                if (entry.matches(f)) {
                    next.push_back(&entry);
                }
            }
        }
        filtered = std::move(next);
        nav.quote = {f, {}};
    }

    void change(Level next) noexcept {
        nav.level = next;
        nav.failed = false;
    }
};

inline Player player;

inline const Navigation& cursor() noexcept {
    return player.nav;
}

inline unsigned language() noexcept {
    return unsigned(i18n::activeLang());
}

inline size_t count() noexcept {
    switch (cursor().level) {
    case Level::Characters:
        return player.fighters.size();
    case Level::Editions:
        return player.actor() ? player.actor()->works.size() : 0;
    case Level::Quotes:
        return player.filtered.size();
    default:
        return 0;
    }
}

inline const wchar_t* title() noexcept {
    const auto l = language();
    if (cursor().level == Level::Editions && player.actor()) {
        return player.actor()->actor->names[l].c_str();
    }
    if (cursor().level == Level::Quotes && player.work()) {
        return ui::editionLabel(*player.work()->edition, l);
    }
    return ui::title[l];
}

inline const wchar_t* filterLabel() noexcept {
    return ui::filters[size_t(cursor().quote.filter)][language()];
}

inline const wchar_t* notice() noexcept {
    if (cursor().failed || session.nav.failed) {
        return ui::failed[language()];
    }
    return count() ? L"" : ui::missing[language()];
}

// Native 9x7 slots preserve aliases via Slot::alternate. The caller owns
// CCharaSelect, consumes its Visit, and passes the chosen ordinal to choose.
inline expui::grid::Layout layout() noexcept {
    return expui::char_grid(player.fighters);
}

// --- VS Portrait Cache & Win Demo Transition ---

inline std::string vsCut() noexcept {
    if (!player.actor() || (cursor().level != Level::Editions && cursor().level != Level::Quotes)) {
        return {};
    }
    try {
        const int cid = player.actor()->cid;
        auto source = expui::skin::vsSource(cid);
        if (cid == 27 && catalog::physical(source.substr(8), i18n::active()).empty()) {
            return "release:common/base/eboss/grp/c_sel_aa/chara/csel_c27.png";
        }
        return source;
    } catch (...) {
        return {};
    }
}

// Exactly one existing VS sprite is submitted inside the game's own page
// draw. Device ownership stays with the shared host, not with the selection.
struct Portrait {
    expui::detail::Texture texture;
    expui::detail::NativeTexture handle;
    expui::detail::NativeTexture* handlePtr = nullptr;
    int cid = -1;
    bool intro{}, mirror{};
    uint64_t epoch{};
    IDirect3DDevice9* device{};
};

// A dispatch may close the list after 084EF6 has submitted this frame's VS.
// Splice instead of moving or releasing the COM owner before the queue drains.
inline std::list<Portrait> portraits, retiredPortraits;

inline void lost() noexcept {
    retiredPortraits.splice(retiredPortraits.end(), portraits);
}

inline expui::detail::NativeTexture** portraitTexture(int cid, bool quote, bool intro,
                                                      bool mirror) noexcept {
    if (cid < 0) {
        return nullptr;
    }
    const auto& frame = expui::detail::frame;
    const auto snap = i18n::active();
    if (!frame.dev || !snap || frame.epoch != snap->deviceEpoch) {
        lost();
        return nullptr;
    }
    for (auto& portrait : portraits) {
        if (portrait.cid == cid && portrait.epoch == frame.epoch && portrait.device == frame.dev &&
            portrait.intro == intro && portrait.mirror == mirror) {
            return &portrait.handlePtr;
        }
    }
    if (!intro) {
        lost();
    }
    try {
        catalog::Bytes bytes;
        gallery::Bitmap b;
        if (!catalog::bytes(quote ? vsCut() : expui::skin::vsSource(cid), bytes) ||
            !gallery::decode(bytes, b) || b.height != 512 ||
            (b.width != 256 && !(cid == 27 && b.width == 512))) {
            return nullptr;
        }
        if (!expui::skin::composeVs(cid, b, !intro)) {
            return nullptr;
        }
        const size_t offset = 4u * ((b.width - 256u) / 2u);
        if (intro) {
            const auto toGray = [](BYTE* p) noexcept {
                p[0] = p[1] = p[2] = BYTE((29 * p[0] + 150 * p[1] + 77 * p[2]) >> 8);
            };
            for (unsigned y = 0; y < b.height; ++y) {
                auto* line = b.pixels.data() + size_t(y) * b.width * 4u + offset;
                if (mirror) {
                    for (unsigned x = 0; x < 128; ++x) {
                        auto* lhs = line + size_t(x) * 4u;
                        auto* rhs = line + size_t(255u - x) * 4u;
                        toGray(lhs);
                        toGray(rhs);
                        std::swap_ranges(lhs, lhs + 4, rhs);
                    }
                } else {
                    for (unsigned x = 0; x < 256; ++x) {
                        toGray(line + size_t(x) * 4u);
                    }
                }
            }
        }
        auto uploaded = expui::detail::upload(
            {b.pixels.data() + offset, 256, 512, b.width * 4, 0, b.pixels.size() - offset});
        if (!uploaded) {
            return nullptr;
        }
        auto& portrait = portraits.emplace_front();
        portrait.texture = std::move(uploaded);
        portrait.handlePtr = &portrait.handle;
        portrait.handle.texture = portrait.texture.Get();
        portrait.handle.w = 256;
        portrait.handle.h = 512;
        portrait.epoch = frame.epoch;
        portrait.device = frame.dev;
        portrait.cid = cid;
        portrait.intro = intro;
        portrait.mirror = mirror;
        return &portrait.handlePtr;
    } catch (...) {
        lost();
        return nullptr;
    }
}

inline expui::detail::NativeTexture** texture(int cid, bool quote) noexcept {
    if (native::owns() || session.awaitingMenu || engine::screen() != 25) {
        return nullptr;
    }
    return portraitTexture(cid, quote, false, false);
}

// 0932BE fades the last captured battle (1BB5D4) behind CWinDemo.
// It can contain an unrelated attract-mode VS screen. 0DDB20 loads only
// the winner's color, flash and name, so changing fighter slots cannot
// fix that image. Never sample the capture in a standalone quote.
inline void __cdecl transition(void* capture, const int* box) noexcept {
    if (!native::live()) {
        return i18n::menuQuad(capture, box);
    }
    const DWORD alpha = DWORD(box[8]) & 0xff000000;
    if (!alpha) {
        return;
    }
    const auto& p = native::play.selected;
    if (!p.actor) {
        return;
    }
    i18n::ScopedSpriteState sprite(i18n::image, 2, 1);
    const auto side = [&](int cid, bool mirror) {
        auto handle = portraitTexture(cid, false, true, mirror);
        if (!handle) {
            return;
        }
        const int x = mirror ? 384 : 0;
        const int cut[]={x,0,256,480,0,expui::skin::vsTop(cid),256,480,int(alpha|0x909090),0,box[10]};
        i18n::menuQuad(handle, cut);
    };
    side(p.actor->cid, false);
    if (p.row.opponent != 255) {
        side(p.row.opponent, true);
    }
}

__declspec(naked) inline void drawTransition() {
    __asm {
        lea eax,[esp+4]
        push eax
        push edx
        call transition
        add esp,8
        ret
    }
}

inline expui::detail::NativeTexture** texture() noexcept {
    if (!player.actor() || (cursor().level != Level::Editions && cursor().level != Level::Quotes)) {
        return nullptr;
    }
    return texture(player.actor()->cid, true);
}

inline void queueVs() noexcept {
    if (auto handle = texture()) {
        i18n::ScopedSpriteState sprite(i18n::image, 2, 1);
        expui::skin::queueVs(player.actor()->cid, handle, i18n::menuQuad);
    }
}

// --- Row Formatting & Native Menu Binding ---

inline Row row(size_t index) noexcept {
    if (index >= count()) {
        return {};
    }
    try {
        const unsigned l = language();
        wchar_t buf[128]{};
        if (cursor().level == Level::Characters) {
            const auto& f = player.fighters[index];
            swprintf_s(buf, ui::characters[l], f.total, f.specials);
            return {f.actor->names[l], buf, true};
        }
        if (cursor().level == Level::Editions) {
            const auto* actor = player.actor();
            if (!actor || index >= actor->works.size()) {
                return {};
            }
            const auto& w = actor->works[index];
            swprintf_s(buf, ui::characters[l], w.items.size(), w.specials);
            return {ui::editionLabel(*w.edition, l), buf, true};
        }
        const auto& entry = *player.filtered[index];
        swprintf_s(buf, L"%02zu  ", index + 1);
        const auto tgt = ui::target(entry, l);
        auto label = buf + tgt;
        if (const auto* badge = ui::tag(entry, l)) {
            label += L"  ·  ";
            label += badge;
        }
        if (entry.secondaryVariant) {
            label += L"  /  " + entry.actor->names[l];
        }
        return {label, tgt, true};
    } catch (...) {
        return {};
    }
}

inline expui::Cursor& selection() noexcept {
    auto& n = player.nav;
    return n.level == Level::Characters ? n.actor
           : n.level == Level::Quotes   ? n.quote.item
                                        : n.edition;
}

inline void clampWindow(expui::Cursor& c, size_t total) noexcept {
    if (!total) {
        c = {};
        return;
    }
    c.index = (std::min)(c.index, total - 1);
    c.first = (std::min)(c.first, c.index);
    if (c.index - c.first >= expui::visible) {
        c.first = c.index - expui::visible + 1;
    }
}

// The common native menu adapter copies the visible rows. Never replace the
// stock Information frame or draw a menu in Present. Rebind on language change.
inline void bindMenu() noexcept {
    if (cursor().level == Level::Closed || native::owns() || session.awaitingMenu) {
        return;
    }
    const size_t total = count();
    if (cursor().level == Level::Characters && total) {
        return;
    }
    try {
        const bool quotes = cursor().level == Level::Quotes;
        std::wstring header = title();
        if (quotes) {
            header += L"  /  ";
            header += filterLabel();
        }
        std::wstring info = notice();
        if (!total) {
            const expui::Row empty{info, {}, false};
            expui::bindList({header, info, &empty, 1, 0, 0}, quotes);
            return;
        }
        std::vector<expui::Row> rows(total);
        auto& c = selection();
        clampWindow(c, total);
        std::array<Row, expui::visible> visible;
        for (size_t i = c.first; i < total && i - c.first < visible.size(); ++i) {
            auto& r = visible[i - c.first];
            r = row(i);
            rows[i] = {r.label, quotes ? std::wstring_view{} : std::wstring_view(r.detail),
                       r.enabled};
        }
        expui::bindList({header, info, rows.data(), total, c.first, c.index}, true);
    } catch (...) {
        i18n::report("Victory menu binding failed");
    }
}

// --- Lifecycle & Navigation Actions ---

inline void close() noexcept {
    if (player.nav.level != Level::Closed && expui::skin::menu.right) {
        expui::skin::menu = {};
    }
    native::reset();
    lost();
    player.filtered.clear();
    player.positions.clear();
    player.works.clear();
    player.nav = {};
}

inline void shutdown() noexcept {
    close();
    player = {};
}

inline bool init(const wchar_t* modDir) noexcept {
    if (native::owns() || !modDir || !*modDir) {
        return false;
    }
    shutdown();
    try {
        const auto doc = catalog::document("win_quotes_catalog", true);
        if (!doc.is_null()) {
            player.editions = data::parse(doc);
        }
        player.fighters = data::roster(player.editions);
        return true;
    } catch (...) {
        shutdown();
        i18n::report("Invalid optional victory catalog");
        return false;
    }
}

inline bool open(std::string_view action, unsigned lang) noexcept {
    if (action != catalog::winQuotesAction || lang >= std::size(i18n::locales) || native::owns()) {
        return false;
    }
    close();
    player.change(Level::Characters);
    return true;
}

inline bool highlight(size_t index) noexcept {
    if (index >= count() || native::owns() || session.awaitingMenu) {
        return false;
    }
    auto& item = selection();
    item.index = index;
    // A partial final page keeps its origin through focus, playback and return.
    if (index < item.first || index - item.first >= expui::visible) {
        expui::fitCursor(item, count(), expui::visible);
    }
    player.nav.failed = session.nav.failed = false;
    return true;
}

inline bool choose(size_t index) noexcept {
    if (!highlight(index)) {
        return false;
    }
    auto& n = player.nav;
    try {
        switch (n.level) {
        case Level::Characters:
            n.edition = player.works[index];
            player.change(Level::Editions);
            clampWindow(n.edition, count());
            return true;
        case Level::Editions: {
            auto p = player.positions[std::make_pair(n.actor.index, index)];
            player.filter(p.filter);
            n.quote = p;
            clampWindow(n.quote.item, player.filtered.size());
            player.change(Level::Quotes);
            return true;
        }
        case Level::Quotes: {
            const auto* w = player.work();
            if (!w || !w->edition) {
                n.failed = true;
                return false;
            }
            const auto& entry = *player.filtered[index];
            n.failed = !native::queue(*w->edition, *entry.actor, *entry.quote);
            if (!n.failed) {
                lost();
            }
            return !n.failed;
        }
        default:
            return false;
        }
    } catch (...) {
        n.failed = true;
        return false;
    }
}

inline bool back() noexcept {
    auto& n = player.nav;
    if (native::owns() || session.awaitingMenu) {
        return true;
    }
    session.nav.failed = false;
    if (n.level == Level::Quotes) {
        auto pos = player.positions.find({n.actor.index, n.edition.index});
        if (pos != player.positions.end()) {
            pos->second = n.quote;
        }
        player.filtered.clear();
        n.quote = {};
        player.change(Level::Editions);
    } else if (n.level == Level::Editions) {
        lost();
        auto pos = player.works.find(n.actor.index);
        if (pos != player.works.end()) {
            pos->second = n.edition;
        }
        expui::skin::menu = {};
        n.edition = {};
        player.change(Level::Characters);
    } else {
        close();
        return false;
    }
    return true;
}
} // namespace special::win_quotes
