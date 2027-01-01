#pragma once
// Menu information panel sync, extra stock-menu sprite localization, gallery/seasonal/page draw hooks.
#include "menu_list.h"

namespace training {
bool isToken(const char* key) noexcept;
i18n::LabelResult resolveLabel(const i18n::LocaleSnapshot& snap, const char* key) noexcept;
void onFramePresent() noexcept;
} // namespace training

inline namespace mbaacc {
namespace expansion {
// --- Native Information Panel Save/Restore & Update ---
// Keep the original direct text and geometry on the manager's own object.
// Its lifetime ends at 0858DF. The CSS object has a separate GPU fence.
struct Information {
    BYTE* owner{};
    int mode{};
    DWORD geometry[5]{};
    std::string lines[2];

    void reset() noexcept {
        if (!owner) {
            return;
        }
        owner = nullptr;
        mode = 0;
        memset(geometry, 0, sizeof(geometry));
        lines[0].clear();
        lines[1].clear();
    }

    void save(BYTE* info) {
        mode = field<int>(info, 0x50);
        memcpy(geometry, info + 0xec, sizeof(geometry));
        for (int i = 0; i < 2; ++i) {
            auto* s = info + 0x54 + i * 0x18;
            const auto* data = i18n::stringData(s);
            const auto len = field<size_t>(s, 0x10);
            if (data && len) {
                lines[i].assign(data, len);
            } else {
                lines[i].clear();
            }
        }
        owner = info;
    }

    void restore(BYTE* info) {
        if (owner != info) {
            return;
        }
        field<int>(info, 0x50) = mode;
        memcpy(info + 0xec, geometry, sizeof(geometry));
        for (int i = 0; i < 2; ++i) {
            i18n::assign(info + 0x54 + i * 0x18, lines[i].c_str(), lines[i].size());
            lines[i].clear();
        }
        owner = nullptr;
    }
};

Information information;

bool visibleList() noexcept {
    return (!selecting() || css.form) && !galleryCanvas() && menu.used == skin::menu.used;
}

void __fastcall updateInfo(BYTE* info) {
    auto* manager = i18n::global<void*>(mbaa::rva::menu::kManager);
    auto* list = special::active() ? pageIfNamed(manager, listPage) : nullptr;
    // 084D24 runs after CMenu consumes +18 (08524E), before 084E93
    // queues the curtain. Finish only this exit, leaving the current
    // rows and VS intact through Draw. 0858DA still dispatches and
    // 0858DF still destroys the manager, both on this same tick.
    if (list && menu.leaving == gridAction && field<int>(manager, 0x78) == 3) {
        field<float>(manager, 0xBC) = 0.f;
        field<int>(manager, 0x78) = 4;
    }
    if (!info) {
        return;
    }
    try {
        if (auto& coord = online(); coord.ownsScreen25()) {
            if (information.owner != info) {
                information.save(info);
            }
            if (!coord.onMenuInfo(info)) {
                information.restore(info);
            }
        } else if (list && visibleList()) {
            if (information.owner != info) {
                information.save(info);
            }
            const size_t row = field<DWORD>(list, 0x38);
            const auto& w = skin::menu;
            const auto& text =
                row < w.used && row < std::size(w.lines) && w.lines[row].info ? w.lines[row].info
                                                                              : w.fallback;
            if (text) {
                skin::applyInfo(info, *text, i18n::assign);
            }
        } else {
            information.restore(info);
        }
    } catch (...) {
        i18n::report("Special menu Information unavailable");
    }
    i18n::updateInfo(info);
}

// --- Sprite Label & Unhooked Stock Menu Localization ---

void bindDevice() noexcept {
    auto& frame = expui::detail::frame;
    const mbaa::DeviceView next{teamHudDevice(), i18n::currentDeviceEpoch()};
    if (deviceLost || !next.dev || frame.matches(next)) {
        return;
    }
    special::lost();
    // Native labels and VS only need managed uploads. Never open a D3D scene here.
    static_cast<mbaa::DeviceView&>(frame) = next;
}

i18n::LabelResult resolveLabel(const LocaleSnapshot& snapshot, const char* key) noexcept {
    if (training::isToken(key)) {
        return training::resolveLabel(snapshot, key);
    }
    if (auto& coord = online(); coord.ownsScreen25() && !deviceLost) {
        bindDevice();
        if (auto label = coord.resolveLabel(snapshot, key)) {
            return *label;
        }
    }
    if (special::active() && visibleList() && !deviceLost) {
        bindDevice();
        if (auto label = skin::menu.resolve(snapshot, key)) {
            return *label;
        }
    }
    return {i18n::LabelKind::NativeBytes, ""};
}

// Localize unhooked stock Network Mode, Battle Pause, Post-Match, and Ranking menu strings
// across all five localized sprite languages (zh/kor/rus/fra/spa) without altering kLabels.
i18n::LabelResult resolveExtraMenuLabel(const LocaleSnapshot& snapshot, const char* text) noexcept {
    const i18n::LabelResult passthrough{i18n::LabelKind::NativeBytes, text ? text : ""};
    if (!text || !*text || !i18n::isLocalizedSpriteLang(snapshot.lang) || deviceLost) {
        return passthrough;
    }
    const std::string_view sv(text);
    const bool inBattle = engine::screen() == 1u;
    // Network Mode option values that already live in menu_atlas_*.dds (only outside live battle).
    if (!inBattle && snapshot.menu && snapshot.menu->deviceEpoch == snapshot.deviceEpoch) {
        static constexpr i18n::MenuAlias kNonBattleAtlas[] = {
            {"FAST", 170},    {"FASTEST", 171}, {"NORMAL", 179}, {"OFF", 196},
            {"ON", 197},      {"RANDOM", 258},  {"SLOW", 207},
        };
        static_assert([]() constexpr {
            for (size_t i = 1; i < std::size(kNonBattleAtlas); ++i) {
                if (kNonBattleAtlas[i - 1].original >= kNonBattleAtlas[i].original) {
                    return false;
                }
            }
            return true;
        }());
        constexpr i18n::MenuAliases table{kNonBattleAtlas, std::size(kNonBattleAtlas)};
        if (const auto* hit = table.lookup(sv)) {
            const auto& locale = snapshot.menu->languages[int(snapshot.lang)];
            if (hit->id < locale.sprites.size()) {
                const auto& s = locale.sprites[hit->id];
                if (s.page < locale.pages.size() && locale.pages[s.page] && s.width > 0 &&
                    s.height > 0 && s.advance > 0) {
                    const i18n::GlyphRun run = locale.runs ? locale.runs[hit->id] : i18n::GlyphRun{};
                    return {i18n::LabelKind::SpritePlacement, nullptr, &s, locale.pages[s.page],
                            run};
                }
            }
        }
    }

    struct ExtraEntry {
        std::string_view stock;
        std::wstring_view loc[5]; // Zh, Kor, Rus, Fra, Spa
    };
    static constexpr ExtraEntry kPauseExtra[] = {
        {"1P PAUSE MENU",
         {L"1P 暂停菜单", L"1P 일시 정지", L"ПАУЗА (1P)", L"PAUSE (J1)", L"PAUSA (J1)"}},
        {"2P PAUSE MENU",
         {L"2P 暂停菜单", L"2P 일시 정지", L"ПАУЗА (2P)", L"PAUSE (J2)", L"PAUSA (J2)"}},
        {"EXIT VS GAME",
         {L"结束对战", L"대전 종료", L"Завершить бой", L"Quitter le match", L"Salir del combate"}},
        {"PAUSE MENU",
         {L"暂停菜单", L"일시 정지 메뉴", L"МЕНЮ ПАУЗЫ", L"MENU PAUSE", L"MENÚ DE PAUSA"}},
    };
    static constexpr ExtraEntry kNonBattleExtra[] = {
        {"A:ModeChange B:Exit",
         {L"A:切换模式  B:返回", L"A:모드 변경  B:나가기", L"A:Режим  B:Выход",
          L"A:Mode  B:Quitter", L"A:Modo  B:Salir"}},
        {"ABOUT THE SAME",
         {L"实力相近", L"비슷한 실력", L"Примерно равные", L"Niveau proche", L"Nivel similar"}},
        {"ANY REGION",
         {L"任意地区", L"모든 지역", L"Любой регион", L"Toutes régions", L"Cualquier región"}},
        {"ANYONE", {L"不限", L"누구나", L"Любой", L"Tous", L"Cualquiera"}},
        {"BEGINNERS", {L"新手", L"초보자", L"Новички", L"Débutants", L"Principiantes"}},
        {"CREATE", {L"创建", L"생성", L"Создать", L"Créer", L"Crear"}},
        {"CUSTOM MATCH",
         {L"自定义匹配", L"커스텀 매치", L"Свой матч", L"Match perso", L"Partida personalizada"}},
        {"DOESN'T MATTER", {L"不限", L"상관없음", L"Неважно", L"Peu importe", L"Indiferente"}},
        {"HIGHER", {L"高于自己", L"더 높은 실력", L"Выше", L"Plus fort", L"Más alto"}},
        {"LOSER SWITCHES",
         {L"败者轮换", L"패자 교체", L"Меняется проигравший", L"Perdant remplacé",
          L"Sale el perdedor"}},
        {"MODERATELY",
         {L"进阶", L"중급자", L"Средний уровень", L"Intermédiaires", L"Intermedios"}},
        {"NETWORK MODE SELECT",
         {L"网络模式选择", L"네트워크 모드 선택", L"ВЫБОР СЕТЕВОГО РЕЖИМА", L"MODE EN LIGNE",
          L"MODO EN LÍNEA"}},
        {"NONE", {L"无", L"없음", L"Нет", L"Aucun", L"Ninguno"}},
        {"ONLY HIGH RATIOS",
         {L"仅限高完赛率", L"높은 완료율만", L"Высокий рейтинг", L"Taux élevé",
          L"Solo tasa alta"}},
        {"ONLY UNLIMITED",
         {L"仅限不限", L"무제한만", L"Без ограничений", L"Illimité", L"Solo ilimitado"}},
        {"PLAYER INFO",
         {L"玩家信息", L"플레이어 정보", L"Профиль игрока", L"Infos joueur", L"Info del jugador"}},
        {"PLAYER INFO MENU",
         {L"玩家信息菜单", L"플레이어 정보 메뉴", L"ПРОФИЛЬ ИГРОКА", L"INFOS JOUEUR",
          L"INFO DEL JUGADOR"}},
        {"PLAYER MATCH",
         {L"玩家对战", L"플레이어 매치", L"Обычный матч", L"Match amical",
          L"Partida de jugador"}},
        {"PLAYER MATCH CREATE MENU",
         {L"创建玩家房间", L"플레이어 방 생성", L"СОЗДАНИЕ КОМНАТЫ", L"CRÉER UN SALON",
          L"CREAR SALA"}},
        {"PLAYER MATCH CUSTOM MENU",
         {L"玩家对战筛选", L"플레이어 매치 검색", L"ПОИСК КОМНАТЫ", L"RECHERCHE DE SALON",
          L"BUSCAR SALA"}},
        {"PLAYER MATCH ROOM",
         {L"玩家对战房间", L"플레이어 매치 방", L"КОМНАТА ИГРОКА", L"SALON AMICAL",
          L"SALA DE JUGADOR"}},
        {"PLAYER MATCH ROOM LIST",
         {L"玩家房间列表", L"플레이어 방 목록", L"СПИСОК КОМНАТ", L"LISTE DES SALONS",
          L"LISTA DE SALAS"}},
        {"PROS", {L"高手", L"고수", L"Профи", L"Experts", L"Expertos"}},
        {"QUICK MATCH",
         {L"快速匹配", L"빠른 대전", L"Быстрый матч", L"Match rapide", L"Partida rápida"}},
        {"RANK MATCH",
         {L"排位赛", L"랭크 매치", L"Рейтинговый матч", L"Match classé", L"Partida igualada"}},
        {"RANK MATCH CUSTOM MENU",
         {L"排位赛筛选", L"랭크 매치 설정", L"НАСТРОЙКИ РЕЙТИНГА", L"FILTRES CLASSÉS",
          L"FILTROS IGUALADAS"}},
        {"RANK MATCH ROOM",
         {L"排位赛房间", L"랭크 매치 방", L"РЕЙТИНГОВАЯ КОМНАТА", L"SALON CLASSÉ",
          L"SALA IGUALADA"}},
        {"RANKING BOARD",
         {L"排行榜", L"랭킹 보드", L"Таблица рекордов", L"Classement", L"Clasificación"}},
        {"SAME REGION",
         {L"同地区", L"같은 지역", L"Тот же регион", L"Même région", L"Misma región"}},
        {"SEARCH", {L"搜索", L"검색", L"Поиск", L"Rechercher", L"Buscar"}},
        {"WINNER SWITCHES",
         {L"胜者轮换", L"승자 교체", L"Меняется победитель", L"Vainqueur remplacé",
          L"Sale el ganador"}},
    };
    constexpr auto sorted = [](const auto& table) constexpr {
        for (size_t i = 1; i < std::size(table); ++i) {
            if (table[i - 1].stock >= table[i].stock) {
                return false;
            }
        }
        return true;
    };
    static_assert(sorted(kPauseExtra));
    static_assert(sorted(kNonBattleExtra));
    auto findIn = [&](const ExtraEntry* first, const ExtraEntry* last) -> const ExtraEntry* {
        const auto it = std::lower_bound(first, last, sv,
                                         [](const ExtraEntry& e, std::string_view key) {
                                             return e.stock < key;
                                         });
        return (it != last && it->stock == sv) ? it : nullptr;
    };
    const ExtraEntry* hit = findIn(std::begin(kPauseExtra), std::end(kPauseExtra));
    if (!hit && !inBattle) {
        hit = findIn(std::begin(kNonBattleExtra), std::end(kNonBattleExtra));
    }
    if (!hit) {
        return passthrough;
    }
    const unsigned idx = unsigned(snapshot.lang) - unsigned(AppLang::Zh);
    if (idx >= 5u) {
        return passthrough;
    }
    try {
        bindDevice();
        if (expui::detail::frame.dev && expui::detail::frame.epoch == snapshot.deviceEpoch) {
            if (auto* g = expui::detail::lookupCell(hit->loc[idx], 1632, 40, 48,
                                                    mbaa::menu_font::Style::Menu, snapshot.lang)) {
                return {i18n::LabelKind::SpritePlacement, nullptr, &g->placement, &g->handle};
            }
        }
    } catch (...) {
        i18n::report("Extra menu label unavailable");
    }
    return passthrough;
}

// --- Gallery, Seasonal Menu & Page Draw Dispatch ---

struct GalleryInfoCache {
    uint64_t generation{};
    Page page{};
    unsigned lang{};
    size_t actor{}, group{}, category{}, index{}, count{};
    const special::catalog::Art* art{};
    std::wstring text;
    bool valid{};

    void reset() noexcept {
        valid = false;
        art = nullptr;
        text.clear();
    }
};

GalleryInfoCache galleryInfoCache;

void drawGallery() noexcept {
    if (deviceLost || !teamHudDevice() || !galleryCanvas() || session.awaitingMenu ||
        engine::screen() != 25 || special::scenario::owns() || special::movie::owns()) {
        return;
    }
    bindDevice();
    if (session.nav.viewing) {
        special::gallery::viewer.draw();
        return;
    }
    const auto& art = lists::model.art;
    const size_t index = session.nav.item.index;
    std::wstring_view info;
    if (art.empty()) {
        info = lists::tr(lists::unavailable);
    } else {
        const auto& n = session.nav;
        const auto* item = index < art.size() ? art[index] : nullptr;
        auto& c = galleryInfoCache;
        if (!c.valid || c.generation != session.generation || c.page != n.page ||
            c.lang != n.lang || c.actor != n.actor.index || c.group != n.group ||
            c.category != n.category || c.index != index || c.count != art.size() ||
            c.art != item) {
            c.valid = false;
            try {
                c.text = lists::formatArtInfo(index);
                c.generation = session.generation;
                c.page = n.page;
                c.lang = n.lang;
                c.actor = n.actor.index;
                c.group = n.group;
                c.category = n.category;
                c.index = index;
                c.count = art.size();
                c.art = item;
                c.valid = true;
            } catch (...) {
            }
        }
        if (c.valid) {
            info = c.text;
        }
    }
    special::gallery::grid.draw(art, index, info);
}

// 084F1F calls 11EBE0 outside 128EA0. Its first test skips a zero
// animation amount. Restore it immediately after the native 085760 tick.
BYTE* suppressedInfo{};
std::optional<float> onlineInfoAmount;

void clearSuppressedInfo() noexcept {
    suppressedInfo = nullptr;
    onlineInfoAmount.reset();
}

void restoreOnlineInfo(void* manager) noexcept {
    if (!onlineInfoAmount) {
        suppressedInfo = nullptr;
        return;
    }
    if (manager) {
        if (auto* info = field<BYTE*>(manager, 0xC0); info && info == suppressedInfo) {
            field<float>(info, 0x100) = *onlineInfoAmount;
        }
    }
    clearSuppressedInfo();
}

void suppressOnlineInfo(void* manager) noexcept {
    if (!manager) {
        return;
    }
    if (auto* info = field<BYTE*>(manager, 0xC0)) {
        if (!onlineInfoAmount || suppressedInfo != info) {
            suppressedInfo = info;
            onlineInfoAmount = field<float>(info, 0x100);
        }
        field<float>(info, 0x100) = 0.f;
    }
}

void __fastcall drawPage(void* manager) {
    const auto original = host<void(__thiscall*)(void*)>(0x128EA0);
    // Entry frame: 084D10 selected the gallery grid/picture before 084EF6. Subsequent
    // frames use tickExclusive, which replaces the entire menu tick.
    if (galleryCanvas()) {
        suppressOnlineInfo(manager);
        return drawGallery();
    }
    auto& coord = online();
    if (coord.ownsScreen25()) {
        if (deviceLost) {
            return;
        }
        bindDevice();
        bool roomDrawn = false;
        if (coord.onMenuDraw(manager, original, &roomDrawn)) {
            if (roomDrawn) {
                suppressOnlineInfo(manager);
            }
            return;
        }
    }
    const bool specialActive = special::active();
    if (!coord.suppressSeasonal() && !deviceLost && seasonal_menu::active() && teamHudDevice()) {
        bindDevice();
        const bool exclusive = special::movie::owns() || special::scenario::owns() ||
                               quotes::native::owns() ||
                               (specialActive && selecting() && !css.form);
        // Keep the portrait reserved through exit. Layout checks fading SPECIAL_LIST pages too.
        seasonal_menu::draw(manager, specialActive && skin::menu.right, exclusive, 0);
    }
    if (!specialActive || !onPage(manager, listPage) || deviceLost) {
        return original(manager);
    }
    if (!visibleList()) {
        return;
    }
    bindDevice();
    if (skin::menu.right) {
        if (victory() && !css.form) {
            quotes::queueVs();
        } else {
            const int cid = css.form ? formPortrait() : lists::portraitId();
            if (auto* handle = quotes::texture(cid, false)) {
                i18n::ScopedSpriteState sprite(gameImage, 2, 1);
                skin::queueVs(cid, handle, i18n::menuQuad);
            }
        }
    }
    skin::ListLayout guard(manager, skin::menu.right);
    original(manager);
}

void present(IDirect3DDevice9* dev) noexcept {
    if (dev && galleryCanvas()) {
        special::gallery::grid.observeViewport(dev);
    }
    seasonal_menu::drained();
    special::media::drained(); // host has consumed its CPU sprite queue
    training::onFramePresent();
}
} // namespace expansion
} // namespace mbaacc
