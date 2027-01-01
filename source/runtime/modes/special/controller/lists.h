#pragma once
// Special Mode list/grid state model, catalog projection, gallery navigation, and menu binding.
#include "../movie/native_movie.h"
#include "../scenario/native_dialogue.h"
#include "../gallery/grid.h"
#include "../music/player.h"

namespace special::lists {
using catalog::library;

// --- Localized Labels & Metadata ---

struct Text {
    const wchar_t* value[std::size(i18n::locales)];
};

inline const wchar_t* tr(const Text& t) noexcept {
    return t.value[session.nav.lang];
}

inline constexpr Text all{{L"すべて", L"All", L"全部", L"전체", L"Все", L"Tout", L"Todo"}};
inline constexpr Text unavailable{
    {L"利用できません", L"Unavailable", L"暂无可用内容", L"이용할 수 없습니다", L"Недоступно",
     L"Indisponible", L"No disponible"}};
inline constexpr Text problem{{L"読み込み失敗", L"Could not open this item", L"无法加载此项",
                               L"불러오기 실패", L"Ошибка загрузки", L"Impossible d'ouvrir cet élément",
                               L"No se pudo abrir este elemento"}};
inline constexpr Text scenarioTitle{
    {L"SCENARIO PLAY", L"SCENARIO PLAY", L"剧情回放", L"시나리오", L"СЦЕНЫ",
     L"SCÈNES D'HISTOIRE", L"ESCENAS DE HISTORIA"}};
inline constexpr Text sceneCount{{L"シーン数", L"Scenes", L"场景数", L"장면 수", L"Сцен",
                                  L"Scènes", L"Escenas"}};
inline constexpr Text artCount{{L"画像数", L"Images", L"图片数", L"이미지 수", L"Изображений",
                                L"Images", L"Imágenes"}};
inline constexpr Text bossRush{{L"ボスラッシュ", L"Boss Rush", L"首领挑战", L"보스 러시",
                                L"Босс-раш", L"Boss Rush", L"Boss Rush"}};
inline constexpr Text categories[] = {
    {{L"キャラクター選択", L"Character Select", L"战前选人立绘", L"캐릭터 선택",
      L"Выбор персонажа", L"Choix du personnage", L"Selección de personaje"}},
    {{L"対戦", L"VS", L"VS切入", L"대전", L"Бой", L"VS", L"VS"}},
    {{L"勝利", L"Victory", L"胜利立绘", L"승리", L"Победа", L"Victoire", L"Victoria"}},
    {{L"カットイン", L"Cut-in", L"战斗切入", L"컷인", L"Вставка", L"Inserts de combat", L"Viñetas de ataque"}},
    {{L"シナリオ", L"Story Portrait", L"剧情立绘", L"표정", L"Лицо",
      L"Portraits de l'histoire", L"Retratos de la historia"}},
    {{L"エンディング", L"Ending", L"结局", L"엔딩", L"Финал", L"Fin", L"Final"}},
    {{L"スペシャル", L"Special", L"特典", L"스페셜", L"Особое", L"Bonus", L"Especial"}}};
static_assert(std::size(catalog::artCategories) == std::size(categories));

inline const wchar_t* category(std::string_view key) noexcept {
    const int i = i18n::indexOf(catalog::artCategories, key);
    return i < 0 ? tr(all) : tr(categories[i]);
}

inline const wchar_t* edition(std::string_view id) noexcept {
    if (id == "mb2002") {
        return L"MELTY BLOOD";
    }
    if (id == "react") {
        return L"Re-ACT";
    }
    if (id == "mbac") {
        return L"Act Cadenza";
    }
    if (id == "mbaa") {
        return L"Actress Again";
    }
    if (id == "boss_rush") {
        return tr(bossRush);
    }
    if (id == "mbaacc") {
        return L"Actress Again Current Code";
    }
    return tr(all);
}

// --- Story Roster & Page Model ---

// Scenario Play starts on the native character grid. Each CID links to
// its works, and each work keeps its own scene cursor.
struct Work {
    size_t edition, actor;
    expui::Cursor item{};
};

struct StoryActor {
    int cid;
    std::vector<Work> works;
    size_t scenes{};
    expui::Cursor edition{};
};

inline std::vector<StoryActor> storyActors() {
    std::vector<StoryActor> result;
    std::array<int, 100> byCid;
    byCid.fill(-1);
    for (size_t j = 0; j < library.editions.size(); ++j) {
        const auto& cast = library.editions[j].characters;
        for (size_t k = 0; k < cast.size(); ++k) {
            const auto& actor = cast[k];
            if (actor.items.empty()) {
                continue;
            }
            if (unsigned(actor.cid) >= byCid.size()) {
                continue;
            }
            size_t slot = result.size();
            if (byCid[unsigned(actor.cid)] >= 0) {
                slot = size_t(byCid[unsigned(actor.cid)]);
            } else {
                result.push_back({actor.cid, {}});
                byCid[unsigned(actor.cid)] = int(slot);
            }
            result[slot].works.push_back({j, k});
            result[slot].scenes += actor.items.size();
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.cid < b.cid;
    });
    return result;
}

struct Model {
    Page entry{};
    std::vector<StoryActor> stories;
    std::wstring title;
    std::vector<expui::Row> rows;
    expui::grid::Layout grid;
    std::vector<std::wstring> counts;
    std::vector<const catalog::Art*> art;
    std::vector<std::string_view> editions, kinds;
};

inline Model model;

inline expui::Cursor& cursor() noexcept {
    auto& n = session.nav;
    if (n.page == Page::Editions) {
        return n.edition;
    }
    if (n.page == Page::Actors || n.page == Page::Artists) {
        return n.actor;
    }
    return n.item;
}

// --- Catalog Projection & Rebuild ---

struct OrderedFilterSet {
    const std::string_view* preferred{};
    size_t preferredCount{};
    uint32_t presentMask{};
    std::vector<std::string_view> extra;

    void add(std::string_view value) {
        for (size_t i = 0; i < preferredCount; ++i) {
            if (value == preferred[i]) {
                presentMask |= (1u << i);
                return;
            }
        }
        if (!value.empty() && std::find(extra.begin(), extra.end(), value) == extra.end()) {
            extra.push_back(value);
        }
    }

    void finish(std::vector<std::string_view>& out) const {
        out.clear();
        out.reserve(1 + preferredCount + extra.size());
        out.push_back("");
        for (size_t i = 0; i < preferredCount; ++i) {
            if (presentMask & (1u << i)) {
                out.push_back(preferred[i]);
            }
        }
        out.insert(out.end(), extra.begin(), extra.end());
    }
};

inline void buildGallery() {
    auto& n = session.nav;
    const bool chars = n.page == Page::Illustrations;
    const auto& items = chars ? library.characters.at(n.actor.index).items : library.endings;
    static constexpr std::string_view kEditions[] = {"mb2002", "react", "mbac", "mbaa", "mbaacc"};
    static constexpr std::string_view kKinds[] = {
        "portrait", "vs", "cutin", "win", "story_face", "ending", "special"};
    static_assert(std::size(kEditions) <= 32 && std::size(kKinds) <= 32);

    const bool allEditions = n.group == 0;
    const bool allKinds = !chars || n.category == 0;
    OrderedFilterSet editionSet{kEditions, std::size(kEditions)};
    OrderedFilterSet kindSet{kKinds, std::size(kKinds)};

    if (allEditions && allKinds) {
        model.art.reserve(items.size());
        model.rows.reserve(items.size());
        for (const auto& item : items) {
            editionSet.add(item.edition);
            if (chars) {
                kindSet.add(item.category);
            }
            model.art.push_back(&item);
            model.rows.push_back({item.titles[n.lang], edition(item.edition), true});
        }
        editionSet.finish(model.editions);
        if (chars) {
            kindSet.finish(model.kinds);
        } else {
            model.kinds = {""};
        }
    } else if (allEditions) {
        for (const auto& item : items) {
            editionSet.add(item.edition);
            kindSet.add(item.category);
        }
        editionSet.finish(model.editions);
        kindSet.finish(model.kinds);
        n.category %= model.kinds.size();
        const auto type = model.kinds[n.category];
        for (const auto& item : items) {
            if (!type.empty() && item.category != type) {
                continue;
            }
            model.art.push_back(&item);
            model.rows.push_back({item.titles[n.lang], edition(item.edition), true});
        }
    } else {
        for (const auto& item : items) {
            editionSet.add(item.edition);
        }
        editionSet.finish(model.editions);
        n.group %= model.editions.size();
        const auto key = model.editions[n.group];
        const auto detailFor = [&](const catalog::Art& item) noexcept -> const wchar_t* {
            return key.empty() ? edition(item.edition) : L"";
        };
        if (allKinds) {
            for (const auto& item : items) {
                if (!key.empty() && item.edition != key) {
                    continue;
                }
                if (chars) {
                    kindSet.add(item.category);
                }
                model.art.push_back(&item);
                model.rows.push_back({item.titles[n.lang], detailFor(item), true});
            }
            if (chars) {
                kindSet.finish(model.kinds);
            } else {
                model.kinds = {""};
            }
        } else {
            for (const auto& item : items) {
                if (!key.empty() && item.edition != key) {
                    continue;
                }
                kindSet.add(item.category);
                model.art.push_back(&item);
            }
            kindSet.finish(model.kinds);
            n.category %= model.kinds.size();
            const auto type = model.kinds[n.category];
            size_t write = 0;
            model.rows.reserve(model.art.size());
            for (const catalog::Art* item : model.art) {
                if (!type.empty() && item->category != type) {
                    continue;
                }
                model.art[write++] = item;
                model.rows.push_back({item->titles[n.lang], detailFor(*item), true});
            }
            model.art.resize(write);
        }
    }

    n.group %= model.editions.size();
    n.category %= model.kinds.size();
    const auto activeKey = model.editions[n.group];
    const auto activeType = model.kinds[n.category];
    model.title = chars ? library.characters[n.actor.index].names[n.lang] : L"CG";
    model.title += L"  /  ";
    model.title += edition(activeKey);
    if (chars && !activeType.empty()) {
        model.title += L"  /  ";
        model.title += category(activeType);
    }
}

inline bool picking(Page page) noexcept {
    return page == Page::Actors || page == Page::Artists;
}

inline void galleryActors() {
    const auto& actors = library.characters;
    model.grid = expui::char_grid(actors);
    model.counts.reserve(actors.size());
    model.rows.reserve(actors.size());
    const auto prefix = tr(artCount);
    for (const auto& c : actors) {
        model.counts.push_back(std::wstring(prefix) + L"   " + std::to_wstring(c.items.size()));
        model.rows.push_back({c.names[session.nav.lang], model.counts.back(), !c.items.empty()});
    }
}

inline bool actorFirst() noexcept {
    return model.entry == Page::Actors;
}

inline Work storySource() {
    const auto& n = session.nav;
    return model.stories.at(n.actor.index).works.at(n.edition.index);
}

inline void scenarioActors() {
    const auto& n = session.nav;
    model.title = tr(scenarioTitle);
    model.grid = expui::char_grid(model.stories);
    model.counts.reserve(model.stories.size());
    model.rows.reserve(model.stories.size());
    const auto prefix = tr(sceneCount);
    for (const auto& actor : model.stories) {
        const auto& w = actor.works.front();
        const auto& name = library.editions.at(w.edition).characters.at(w.actor).names[n.lang];
        model.counts.push_back(std::wstring(prefix) + L"   " + std::to_wstring(actor.scenes));
        model.rows.push_back({name, model.counts.back(), true});
    }
}

inline void scenarioEditions() {
    const auto& n = session.nav;
    const auto& actor = model.stories.at(n.actor.index);
    model.counts.reserve(actor.works.size());
    model.rows.reserve(actor.works.size());
    const auto prefix = tr(sceneCount);
    if (!actor.works.empty()) {
        const auto& firstWork = actor.works.front();
        const auto& firstChar = library.editions.at(firstWork.edition).characters.at(firstWork.actor);
        model.title = std::wstring(tr(scenarioTitle)) + L"  /  " + firstChar.names[n.lang];
    }
    for (const auto& w : actor.works) {
        const auto& e = library.editions.at(w.edition);
        const auto& c = e.characters.at(w.actor);
        model.counts.push_back(std::wstring(prefix) + L"   " + std::to_wstring(c.items.size()));
        model.rows.push_back({e.labels[n.lang], model.counts.back(), true});
    }
}

inline void bindMenu() noexcept;

inline void rebuild() {
    auto& n = session.nav;
    // media::open clears Model once. Preserve the per-character work and
    // per-work scene cursors across native page changes and script returns.
    const auto entry = model.entry == Page::None ? n.page : model.entry;
    auto roster = std::move(model.stories);
    model = {};
    model.entry = entry;
    if (actorFirst()) {
        model.stories = roster.empty() ? storyActors() : std::move(roster);
    }
    const auto l = n.lang;
    auto& rows = model.rows;
    switch (n.page) {
    case Page::Editions:
        scenarioEditions();
        break;
    case Page::Actors:
        scenarioActors();
        break;
    case Page::Scenes: {
        const auto source = storySource();
        auto& e = library.editions.at(source.edition);
        auto& c = e.characters.at(source.actor);
        model.title = e.labels[l] + L"  /  " + c.names[l];
        rows.reserve(c.items.size());
        for (auto& s : c.items) {
            rows.push_back({s.labels[l], {}, true});
        }
        break;
    }
    case Page::Movies:
        model.title = tr({{L"オープニング", L"Opening Movies", L"片头动画", L"오프닝 영상",
                           L"Вступительные ролики",
                           L"Cinématiques d'ouverture", L"Videos de apertura"}});
        rows.reserve(library.movies.size());
        for (auto& m : library.movies) {
            rows.push_back({m.titles[l], {}, true});
        }
        break;
    case Page::Artists:
        model.title =
            tr({{L"キャラクター", L"Character Art", L"角色画廊", L"캐릭터", L"Персонажи",
                 L"Illustrations des personnages", L"Arte de personajes"}});
        galleryActors();
        break;
    case Page::Illustrations:
    case Page::Endings:
        buildGallery();
        break;
    case Page::Music: {
        if (library.albums.empty()) {
            model.title = L"BGM";
            break;
        }
        n.group %= library.albums.size();
        auto& album = library.albums[n.group];
        model.title = L"BGM  /  " + album.labels[l];
        rows.reserve(album.tracks.size());
        for (auto& t : album.tracks) {
            rows.push_back({t.titles[l], album.id == t.edition ? L"" : edition(t.edition), true});
        }
        break;
    }
    default:
        return;
    }
    if (picking(n.page) && model.grid.used) {
        expui::fitGridCursor(cursor(), model.grid);
    } else {
        expui::fitCursor(cursor(), rows.size(), expui::visible);
    }
    bindMenu();
}

// --- Navigation, Actions & Gallery Pages ---

inline size_t gridPageOrigin(size_t index) noexcept {
    return (index / gallery::Grid::perPage) * gallery::Grid::perPage;
}

inline bool back() {
    auto& n = session.nav;
    if (n.viewing) {
        n.viewing = false;
        n.enter(n.page);
        gallery::grid.resetInput();
        return true;
    }
    switch (n.page) {
    case Page::Editions:
        if (n.actor.index < model.stories.size()) {
            model.stories[n.actor.index].edition = n.edition;
        }
        n.enter(Page::Actors);
        break;
    case Page::Scenes:
        if (n.actor.index < model.stories.size() &&
            n.edition.index < model.stories[n.actor.index].works.size()) {
            model.stories[n.actor.index].works[n.edition.index].item = n.item;
        }
        n.enter(Page::Editions);
        break;
    case Page::Illustrations:
        n.enter(Page::Artists);
        break;
    default:
        return false;
    }
    rebuild();
    return true;
}

inline std::wstring formatArtInfo(size_t index) {
    if (index >= model.art.size()) {
        return model.title;
    }
    constexpr std::wstring_view kSep = L"  ·  ";
    const auto& n = session.nav;
    const auto& item = *model.art[index];
    const auto& title = item.titles[n.lang];
    std::wstring_view actorPrefix;
    if (n.page == Page::Illustrations && n.actor.index < library.characters.size()) {
        const auto& actor = library.characters[n.actor.index].names[n.lang];
        if (!actor.empty() && title.rfind(actor, 0) != 0) {
            actorPrefix = actor;
        }
    }
    const std::wstring_view edLabel =
        item.edition.empty() ? std::wstring_view{} : std::wstring_view(edition(item.edition));
    wchar_t countBuf[64];
    const int countLen = swprintf_s(countBuf, L"   (%zu / %zu)", index + 1, model.art.size());
    const size_t suffixLen = countLen > 0 ? size_t(countLen) : 0;
    std::wstring out;
    out.reserve((actorPrefix.empty() ? 0 : actorPrefix.size() + kSep.size()) + title.size() +
                (edLabel.empty() ? 0 : kSep.size() + edLabel.size()) + suffixLen);
    if (!actorPrefix.empty()) {
        out.append(actorPrefix);
        out.append(kSep);
    }
    out.append(title);
    if (!edLabel.empty()) {
        out.append(kSep);
        out.append(edLabel);
    }
    if (suffixLen) {
        out.append(countBuf, suffixLen);
    }
    return out;
}

inline bool show(size_t index) {
    auto& n = session.nav;
    if (!gallery::viewer.show(*model.art.at(index))) {
        return false;
    }
    n.item.index = index;
    n.item.first = gridPageOrigin(index);
    n.viewing = true;
    n.latch = {};
    gallery::grid.resetInput();
    // Prefetch only a single small adjacent file on the menu thread, never Present.
    if (model.art.size() > 1 && gallery::viewer.used < 8u * 1024 * 1024) {
        try {
            gallery::viewer.cache(*model.art[(index + 1) % model.art.size()], true);
        } catch (...) {
        }
    }
    return true;
}

inline bool confirm(long db) {
    auto& n = session.nav;
    const auto index = cursor().index;
    if (index >= model.rows.size() || !model.rows[index].enabled) {
        return false;
    }
    switch (n.page) {
    case Page::Editions:
        n.item = model.stories.at(n.actor.index).works.at(index).item;
        n.enter(Page::Scenes);
        break;
    case Page::Actors:
        n.edition = model.stories.at(index).edition;
        n.enter(Page::Editions);
        break;
    case Page::Scenes: {
        const auto source = storySource();
        auto& e = library.editions.at(source.edition);
        music::player.close();
        return scenario::queue(e, e.characters.at(source.actor).items.at(index));
    }
    case Page::Movies:
        music::player.close();
        return movie::queue(library.movies.at(index));
    case Page::Artists:
        n.group = n.category = 0;
        n.item = {};
        n.enter(Page::Illustrations);
        break;
    case Page::Illustrations:
    case Page::Endings:
        return show(index);
    case Page::Music: {
        auto& t = library.albums.at(n.group).tracks.at(index);
        auto& p = music::player;
        if (p.track && p.track->source == t.source) {
            return p.stop();
        }
        if (p.start(t, db)) {
            return true;
        }
        p.close();
        return false;
    }
    default:
        return false;
    }
    rebuild();
    return true;
}

// Consume a frozen selection only if it still identifies the current page.
inline bool selectActor(const expui::grid::Slot& pick, bool alternate = false) {
    auto& n = session.nav;
    const int row = alternate ? pick.alternate : pick.index;
    if (!picking(n.page) || row < 0 || size_t(row) >= model.rows.size() ||
        !model.rows[row].enabled) {
        return false;
    }
    const int at = model.grid.find(size_t(row));
    if (at < 0) {
        return false;
    }
    const auto active = model.grid.cell[at];
    if (active.cid != pick.cid || active.index != pick.index ||
        active.alternate != pick.alternate) {
        return false;
    }
    n.actor = {0, size_t(row)};
    return confirm(0);
}

// Supply the live hovered row, not the last confirmed actor. A separate
// native Information object is created and retired by the screen owner.
inline bool actorInfo(size_t row, std::wstring& primary, std::wstring& secondary) {
    if (!picking(session.nav.page) || row >= model.rows.size()) {
        return false;
    }
    const auto& actor = model.rows[row];
    primary = model.title + L"  /  ";
    primary += actor.text;
    secondary = actor.detail;
    return true;
}

inline int portraitId() noexcept {
    const auto& n = session.nav;
    if (n.page == Page::Illustrations && n.actor.index < library.characters.size()) {
        return library.characters[n.actor.index].cid;
    }
    if (n.page == Page::Editions || n.page == Page::Scenes) {
        return n.actor.index < model.stories.size() ? model.stories[n.actor.index].cid : -1;
    }
    return -1;
}

// Native type-3 links select an edition, an optional category and an image.
// Full-screen viewing preserves these indices for the return to the list.
struct GalleryPages {
    enum class Level { Editions, Categories, Items };
    Level level = Level::Editions;

    bool bind() const {
        auto& n = session.nav;
        const bool art = n.page == Page::Illustrations;
        if ((!art && n.page != Page::Endings) || n.viewing) {
            return false;
        }
        if (level == Level::Items) {
            bindMenu();
            return true;
        }
        const bool versions = level == Level::Editions;
        if (!versions && !art) {
            return false;
        }
        const auto& keys = versions ? model.editions : model.kinds;
        std::vector<expui::Row> rows;
        rows.reserve(keys.size());
        for (auto key : keys) {
            rows.push_back({versions ? edition(key) : category(key), {}, true});
        }
        const std::wstring_view title =
            art ? std::wstring_view(library.characters.at(n.actor.index).names[n.lang])
                : std::wstring_view(L"CG");
        expui::bindList({title, {}, rows.data(), rows.size(), 0, versions ? n.group : n.category},
                        art);
        return true;
    }

    bool choose(size_t row) {
        auto& n = session.nav;
        const bool art = n.page == Page::Illustrations;
        if ((!art && n.page != Page::Endings) || n.viewing) {
            return false;
        }
        if (level == Level::Items) {
            return row < model.art.size() && show(row);
        }
        if (level == Level::Editions) {
            if (row >= model.editions.size()) {
                return false;
            }
            if (n.group != row) {
                n.group = row;
                n.category = 0;
                n.item = {};
            }
            level = art ? Level::Categories : Level::Items;
        } else {
            if (!art || row >= model.kinds.size()) {
                return false;
            }
            if (n.category != row) {
                n.category = row;
                n.item = {};
            }
            level = Level::Items;
        }
        rebuild();
        if (level == Level::Items) {
            if (n.item.index >= model.art.size()) {
                n.item = {};
            } else {
                n.item.first = gridPageOrigin(n.item.index);
            }
            n.latch = {};
            gallery::grid.resetInput();
            return true;
        }
        return bind();
    }

    bool up() {
        auto& n = session.nav;
        if (n.page != Page::Illustrations && n.page != Page::Endings) {
            return false;
        }
        if (n.viewing || level == Level::Editions) {
            return back();
        }
        level = level == Level::Items && n.page == Page::Illustrations ? Level::Categories
                                                                       : Level::Editions;
        return bind();
    }
};

// --- Gallery Grid & Fullscreen Input ---

enum class GridAction { None, Move, Pick, Back };

inline GridAction tickGrid(expui::Input input) {
    using namespace expui;
    auto& n = session.nav;
    const auto in = n.latch.accept(input, GetTickCount64());
    const auto mouse = gallery::grid.sampleMouse(in.focused);
    bool pgUp = false, pgDn = false;
    gallery::grid.pageKeyEdges(in.focused, pgUp, pgDn);
    if (!in.focused) {
        return GridAction::None;
    }
    if ((in.edge & Cancel) || (mouse.rightClick && !n.latch.blocked)) {
        return GridAction::Back;
    }
    const size_t total = model.art.size();
    if (!total) {
        return GridAction::None;
    }
    if (n.item.index >= total) {
        n.item.index = total - 1;
    }
    constexpr size_t cols = gallery::Grid::cols;
    constexpr size_t perPage = gallery::Grid::perPage;
    const size_t page = n.item.index / perPage;
    const size_t pageCount = (total + perPage - 1) / perPage;
    const size_t first = page * perPage;
    const size_t pageItems = (std::min)(perPage, total - first);
    const auto syncFirst = [&]() noexcept {
        n.item.first = gridPageOrigin(n.item.index);
    };
    const auto stepPage = [&](bool forward) noexcept {
        return forward ? (page + 1) % pageCount : (page ? page - 1 : pageCount - 1);
    };

    if (mouse.inViewport) {
        gallery::grid.hoverArrow = gallery::Grid::hitArrow(mouse.vx, mouse.vy, pageCount > 1);
        const int hit = gallery::Grid::hitCard(mouse.vx, mouse.vy, pageItems);
        if (mouse.leftClick && !n.latch.blocked) {
            if (hit >= 0) {
                n.item.index = first + size_t(hit);
                syncFirst();
                n.failed = !show(n.item.index);
                return GridAction::Pick;
            }
            if (gallery::grid.hoverArrow != 0 && pageCount > 1) {
                const size_t nextPage = stepPage(gallery::grid.hoverArrow > 0);
                n.item.index = (std::min)(nextPage * perPage, total - 1);
                syncFirst();
                return GridAction::Move;
            }
        }
        if (mouse.moved && hit >= 0 && n.item.index != first + size_t(hit)) {
            n.item.index = first + size_t(hit);
            syncFirst();
            return GridAction::Move;
        }
    } else {
        gallery::grid.hoverArrow = 0;
    }

    if (in.edge) {
        n.failed = false;
    }
    const unsigned fresh = in.edge & input.edge;
    if (fresh & Aux) {
        gallery::viewer.background = (gallery::viewer.background + 1) % 3;
        return GridAction::Move;
    }
    if (fresh & Ok) {
        n.failed = !show(n.item.index);
        return GridAction::Pick;
    }
    if (pageCount > 1) {
        const bool allowPg = !n.latch.blocked;
        const bool prevPage = (allowPg && pgUp) || (!pgDn && (fresh & (Prev | ZoomOut)) != 0);
        const bool nextPage = (allowPg && pgDn) || (!pgUp && (fresh & (Next | ZoomIn)) != 0);
        if (prevPage != nextPage) {
            const size_t targetPage = stepPage(nextPage);
            n.item.index = (std::min)(targetPage * perPage + (n.item.index % perPage), total - 1);
            syncFirst();
            return GridAction::Move;
        }
    }
    const size_t prior = n.item.index;
    if (in.edge & Left) {
        n.item.index = n.item.index ? n.item.index - 1 : total - 1;
    } else if (in.edge & Right) {
        n.item.index = (n.item.index + 1) % total;
    } else if (in.edge & Up) {
        if (n.item.index >= cols) {
            n.item.index -= cols;
        } else {
            const size_t col = n.item.index % cols;
            const size_t lastRowStart = ((total - 1) / cols) * cols;
            n.item.index = (std::min)(lastRowStart + col, total - 1);
        }
    } else if (in.edge & Down) {
        if (n.item.index + cols < total) {
            n.item.index += cols;
        } else {
            n.item.index = (std::min)(n.item.index % cols, total - 1);
        }
    }
    if (n.item.index != prior) {
        syncFirst();
        return GridAction::Move;
    }
    return GridAction::None;
}

inline void updateMusic(long db, bool focused) {
    if (!music::player.update(db, focused)) {
        music::player.close();
        session.nav.failed = true;
    }
}

// Screen 25 routes only full-screen artwork here. Without native widgets,
// the same cursor and page boundaries also serve standalone navigation.
inline bool tick(expui::Input input, long db) {
    using namespace expui;
    auto& n = session.nav;
    if (n.page == Page::None) {
        return false;
    }
    if (n.page == Page::Music) {
        updateMusic(db, input.focused);
    }
    const auto in = n.latch.accept(input, GetTickCount64());
    if (!in.edge && !in.held && !in.stick.active()) {
        return true;
    }
    if (in.edge) {
        n.failed = false;
    }
    if (in.edge & Cancel) {
        return back();
    }
    if (n.viewing) {
        // Only a new press at fit can switch pictures. A held pan cannot
        // become a page repeat when reset or zoom-out returns to fit.
        const auto fresh = in.edge & input.edge;
        const bool atFit = !gallery::viewer.zoom;
        const bool prev = (fresh & Prev) || (atFit && (fresh & Left));
        const bool next = (fresh & Next) || (atFit && (fresh & Right));
        if (prev != next && !(fresh & (ZoomIn | ZoomOut | Ok | Aux | ToggleHud))) {
            const auto count = model.art.size();
            n.failed = !count || !show((n.item.index + (next ? 1 : count - 1)) % count);
        } else {
            gallery::viewer.control(in);
        }
    } else if (in.edge & pageKeys) {
        pageList(cursor(), model.rows.size(), cursor().first, (in.edge & forwardKeys) != 0);
        bindMenu();
    }
    return true;
}

// --- Native Menu Binding ---

inline void bindMenu() noexcept {
    auto& n = session.nav;
    // The grid uses these rows for hit testing and Information only. In
    // particular, rebuild() must never publish them to the type-3 widgets.
    if (picking(n.page)) {
        return;
    }
    auto& c = cursor();
    const auto& p = music::player;
    const wchar_t* footer = L"";
    wchar_t now[2200];
    if (n.failed) {
        footer = tr(problem);
    } else if (model.rows.empty()) {
        footer = tr(unavailable);
    } else if (n.page == Page::Music && p.track) {
        auto secs = p.seconds;
        const auto& name = p.track->titles[n.lang];
        const wchar_t* playing = edition(p.track->edition);
        try {
            if (!expui::skin::infoBytes(name, i18n::currentLang()).empty()) {
                playing = name.c_str();
            }
        } catch (...) {
        }
        now[0] = L'\0';
        _snwprintf_s(now, _TRUNCATE, L"BGM  /  %s    %u:%02u    %s", playing, secs / 60, secs % 60,
                     p.repeat ? L"LOOP" : L"x1");
        footer = now;
    }
    expui::bindList({model.title, footer, model.rows.data(), model.rows.size(), c.first, c.index},
                    n.page == Page::Scenes || n.page == Page::Illustrations ||
                        n.page == Page::Editions);
}
} // namespace special::lists
