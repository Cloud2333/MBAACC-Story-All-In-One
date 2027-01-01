#pragma once
// Mode-aware virtual asset routing, committed online-roster asset gating, and BGM loop callbacks.
#include "../modes/arcade/css_music.h"
#include "battle_rules.h"
#include "special_adapter.h"

inline namespace mbaacc {
// --- Online Committed-Roster Asset Authorization ---
// Only private lookup keys for a committed fighter may cross into the
// extension banks. File2 profiles follow the staged charaselect.txt.
bool onlineAsset(std::string_view path, bool data) noexcept {
    if (!customBound.load()) {
        return true;
    }
    auto& coord = online();
    uint64_t generation{};
    const auto m = coord.activeMatchSetup(&generation);
    if (!m || !onlineRoster(*m, generation)) {
        return false;
    }
    // Partner HUD icon sheets are pixel-identical to stock on all 35 stock tiles and add
    // tile 36 (G666). Authorize them for any committed online match so a cached sheet from
    // a non-G666 match never hides G666's partner portrait in the next rematch.
    if (!data &&
        (path == "grp/c_sel_aa/csel_icon00.png" || path == "grp/c_sel_aa/csel_icon01.png")) {
        return true;
    }
    const unsigned slotCount = netplay::bridge::activeSlotCount(*m);
    const auto has = [&](unsigned cid, int moon = -1) noexcept {
        for (unsigned i = 0; i < slotCount; ++i) {
            const auto p = m->seats[netplay::bridge::seatForSlot(m->mode, i)];
            if (p.cid == cid && (moon < 0 || int(p.moon) == moon) &&
                coord.authorizesPick(i, cid, p.moon, generation)) {
                return true;
            }
        }
        return false;
    };
    const auto startsWith = [](std::string_view s, std::string_view prefix) noexcept {
        return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
    };
    if (data && startsWith(path, "data/g_chaos_")) {
        const auto tail = path.substr(13);
        if (tail.size() >= 5 &&
            (tail[0] == '0' || tail[0] == '1' || tail[0] == '2' || tail[0] == '9')) {
            const auto rest = tail.substr(1);
            if (rest == ".txt" || rest == "_c.txt") {
                return has(27, tail[0] - '0');
            }
        }
    }
    if (isG666Asset(path)) {
        return has(27);
    }
    if (data) {
        if (!startsWith(path, "data/")) {
            return false;
        }
        const auto leaf = path.substr(5);
        const auto stripSuffix = [](std::string_view s, std::string_view suffix,
                                    std::string_view& out) noexcept {
            if (s.size() <= suffix.size() ||
                s.compare(s.size() - suffix.size(), suffix.size(), suffix) != 0) {
                return false;
            }
            out = s.substr(0, s.size() - suffix.size());
            return true;
        };
        std::string_view wantStem;
        int wantMoon = -1;
        if (stripSuffix(leaf, "_9.txt", wantStem) || stripSuffix(leaf, "_9_c.txt", wantStem)) {
            wantMoon = 9;
        } else if (stripSuffix(leaf, "_0_c.txt", wantStem)) {
            wantMoon = 0;
        } else if (m->mode != netplay::bridge::Mode::Tag ||
                   (!stripSuffix(leaf, "_0.ha6", wantStem) &&
                    !stripSuffix(leaf, "_1.ha6", wantStem) &&
                    !stripSuffix(leaf, ".ha6", wantStem))) {
            return false;
        }
        static constexpr std::string_view kStems[] = {
            "sion",    "arc",     "ciel",    "akiha",   "",        "hisui",  "kohaku",
            "shiki",   "miyako",  "warakia", "nero",    "v_sion",  "warc",   "akaakiha",
            "m_hisui", "nanaya",  "g_akiha", "satsuki", "len",     "p_ciel", "neco",
            "",        "aoko",    "wlen",    "",        "nechaos", "",       "g_chaos",
            "kishima", "s_akiha", "ries",    "roa",     "hermes",  "ryougi"};
        const auto stemMatches = [&](unsigned cid) noexcept {
            if (cid == 4) {
                return wantStem == "hisui" || wantStem == "kohaku";
            }
            if (cid == 34) {
                return wantStem == "m_hisui_m" || wantStem == "neco_p";
            }
            if (cid == 35) {
                return wantStem == "kohaku_m" || wantStem == "m_hisui_p";
            }
            if (cid == 51) {
                return wantStem == "p_arc";
            }
            return cid < std::size(kStems) && !kStems[cid].empty() && wantStem == kStems[cid];
        };
        for (unsigned i = 0; i < slotCount; ++i) {
            const auto p = m->seats[netplay::bridge::seatForSlot(m->mode, i)];
            if ((wantMoon < 0 || int(p.moon) == wantMoon) && stemMatches(p.cid) &&
                coord.authorizesPick(i, p.cid, p.moon, generation)) {
                return true;
            }
        }
        return false;
    }
    const auto stripLang = [&](std::string_view s) noexcept {
        if (startsWith(s, "eng/") || startsWith(s, "jpn/")) {
            s.remove_prefix(4);
        }
        return s;
    };
    const auto parse2 = [](std::string_view s, unsigned& out) noexcept {
        if (s.size() < 2 || s[0] < '0' || s[0] > '9' || s[1] < '0' || s[1] > '9') {
            return false;
        }
        out = unsigned(s[0] - '0') * 10u + unsigned(s[1] - '0');
        return true;
    };
    constexpr std::string_view vs = "grp/vsdemo_aa/vs_command/";
    if (startsWith(path, vs)) {
        const auto tail = stripLang(path.substr(vs.size()));
        unsigned cid{};
        if (tail.size() == 14 && startsWith(tail, "vs_com") && parse2(tail.substr(6), cid) &&
            tail[8] == '_' && tail[9] >= '0' && tail[9] <= '3' &&
            (tail.substr(10) == ".dds" || tail.substr(10) == ".png")) {
            const unsigned rawMoon = tag::displayIndexToRawMoon(unsigned(tail[9] - '0'));
            return has(cid, int(rawMoon)) || (rawMoon == 0u && has(cid, 9));
        }
        return false;
    }
    constexpr std::string_view storyBattle = "story/battle/";
    if (startsWith(path, storyBattle)) {
        auto tail = path.substr(storyBattle.size());
        if (startsWith(tail, "eng/") || startsWith(tail, "jpn/")) {
            tail.remove_prefix(4);
        } else if (startsWith(tail, "vs/")) {
            tail.remove_prefix(3);
        } else {
            return false;
        }
        if (tail == "g_akiha_win.txt" || tail == "gakiha_win.txt") {
            return has(16);
        }
        return tail == "g_chaos_win.txt" && has(27);
    }
    constexpr std::string_view comName = "grp/command/com_cname/";
    if (startsWith(path, comName)) {
        const auto tail = stripLang(path.substr(comName.size()));
        unsigned cid{};
        return tail.size() == 15 && startsWith(tail, "com_cname") &&
               parse2(tail.substr(9), cid) && tail.substr(11) == ".bmp" && has(cid);
    }
    constexpr std::string_view comTxt = "grp/command/com_txt/";
    if (startsWith(path, comTxt)) {
        const auto tail = stripLang(path.substr(comTxt.size()));
        if (tail == "_cl_g_akiha_9.txt") {
            return has(16, 9);
        }
        if (tail.size() == 17 && startsWith(tail, "_cl_g_chaos_") &&
            tail.substr(13) == ".txt") {
            const char moonChar = tail[12];
            return (moonChar == '0' || moonChar == '1' || moonChar == '2' || moonChar == '9') &&
                   has(27, moonChar - '0');
        }
        return (tail == "_cl_hermes_0.txt" && has(32, 0)) ||
               (tail == "_cl_hermes_9.txt" && has(32, 9));
    }
    return false;
}

// --- Active Scene Mode & Stack Key Builder ---

const char* sceneMode() {
    if (auto mode = special::scenario::mode()) {
        return mode;
    }
    if (auto mode = special::win_quotes::native::mode()) {
        return mode;
    }
    if (i18n::resolveContext.snapshot && ownsCssMusic()) {
        return i18n::resolveContext.mode;
    }
    if (isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire)) {
        return "vs";
    }
    if (i18n::resolveContext.snapshot) {
        return i18n::resolveContext.mode;
    }
    if (g_vn.menuPaused || g_vn.battle.active()) {
        return "vn";
    }
    if (g_drama.stageLoading || g_drama.playing >= 0 || g_drama.audioPath[0]) {
        return "drama";
    }
    if (isHeroine12Active()) {
        return "heroine12";
    }
    if (isArcadeMode()) {
        if (g_storyEdition == boss_rush::edition) {
            return "boss_rush";
        }
        if (g_storyEdition == 1) {
            return "mbac";
        }
        if (g_storyEdition == 2) {
            return "react";
        }
    }
    return (vsSelected || isTagBattleActive()) ? "vs" : "base";
}

template <size_t N, class... Parts>
std::string_view joinKey(char (&buf)[N], Parts... parts) noexcept {
    size_t len = 0;
    bool ok = true;
    const auto append = [&](std::string_view sv) noexcept {
        if (!ok || sv.size() >= N - len) {
            ok = false;
            return;
        }
        if (!sv.empty()) {
            memcpy(buf + len, sv.data(), sv.size());
        }
        len += sv.size();
    };
    (append(std::string_view(parts)), ...);
    if (!ok) {
        buf[0] = '\0';
        return {};
    }
    buf[len] = '\0';
    return {buf, len};
}

// --- Main Scene Asset Router & BGM Loop Observer ---

i18n::Route routeScene(const Snapshot& s, std::string_view pview, i18n::Operation op) {
    using namespace i18n;
    if (!s || !s->catalog) {
        return {};
    }
    const auto& catalog = *s->catalog;
    const auto starts = [&](std::string_view prefix) noexcept {
        return pview.size() >= prefix.size() && pview.compare(0, prefix.size(), prefix) == 0;
    };
    if (pview.empty() || stockArchive(pview) || starts("system/") || starts("saves/") ||
        starts("mbaacc_cn/")) {
        return {};
    }
    if (auto route = expansion::resolve(*s, pview, op)) {
        return *route;
    }
    const std::string_view mode = sceneMode();
    const int modeIdx = indexOf(modes, mode);
    if (modeIdx < 0 || static_cast<unsigned>(s->lang) >= std::size(locales)) {
        return {Action::Error};
    }
    const int langIdx = static_cast<int>(s->lang);
    const char* lang = locales[langIdx];
    char keyBuf[MAX_PATH * 2];
    const auto file = [&](std::string_view key) {
        return key.empty() ? Route{Action::Absent} : checkedFile(catalog, catalog.listed(key), op);
    };
    const auto declared = [&](std::string_view key) {
        return key.empty() ? nullptr : matchNormalizedIndexed(catalog, modeIdx, langIdx, key);
    };
    const auto resolvePrivate = [&](std::string_view prefix) -> std::optional<Route> {
        const auto key = joinKey(keyBuf, prefix, pview);
        if (key.empty()) {
            return {};
        }
        if (const auto* match = declared(key)) {
            return resolveMatch(catalog, match, op);
        }
        if (const auto* match =
                matchNormalizedIndexed(catalog, modeIdx, langIdx, key, true)) {
            return resolveMatch(catalog, match, op);
        }
        return {};
    };
    // Only the owner may synthesize an eboss key. Never resolve a literal one.
    if (starts("eboss/") || starts("prebattle/") || starts("common/base/prebattle/")) {
        return {Action::Absent};
    }
    const auto folderEnd = pview.find('/');
    const auto folder = pview.substr(0, folderEnd == pview.npos ? 0 : folderEnd);
    const bool background = folder == "bg";
    const bool musicPath = folder == "bgm";
    const bool data = folder == "data";
    const bool battleStory = folder == "story" && starts("story/battle/");
    const bool menuAtlas = folder == "grp" && starts("grp/menu_atlas_");
    const bool vnVoice = folder == "se" && starts("se/battle_se/vn_gakiha");
    if (g_drama.stageLoading && background) {
        return {};
    }
    static const auto dramaVirtualPath = normalize(kDramaVirtualMusic);
    if (pview == dramaVirtualPath) {
        if (!g_drama.audioPath[0] || !g_drama.audioRecord ||
            g_drama.audioRecord->physical != g_drama.audioPath) {
            return {Action::Absent};
        }
        return checkedFile(catalog, g_drama.audioRecord, op);
    }
    if (mode == "vn") {
        if (battleStory || starts("se/story_se/") || starts("se/windemo_se/")) {
            return {};
        }
        if (g_vn.battle.active()) {
            if (g_vn.gakihaBattle && (pview == "data/g_akiha_selist.txt" || vnVoice)) {
                return file(joinKey(keyBuf, "common/vn/battle/", pview));
            }
            if ((g_vn.stageOverride && pview == g_vn.battleStageNorm) ||
                (g_vn.musicOverride && pview == g_vn.battleMusicNorm)) {
                return file(joinKey(keyBuf, "common/vn/battle/", pview));
            }
        }
        if (background || musicPath || vnVoice || pview == "data/g_akiha_selist.txt") {
            return {};
        }
    }
    std::optional<bool> onlineAllowed;
    const auto allowOnline = [&]() noexcept {
        if (!onlineAllowed) {
            onlineAllowed = onlineAsset(pview, data);
        }
        return *onlineAllowed;
    };
    if (isTagBattleActive() && data && allowOnline()) {
        const bool giant = pview == "data/g_akiha.ha6" || pview == "data/g_chaos.ha6" ||
                           pview == "data/hermes.ha6";
        if (giant && !isAuthorizedBossPlayMode()) {
            return {};
        }
        if (const auto* f = catalog.listed(joinKey(keyBuf, "common/base/tag/", pview))) {
            return checkedFile(catalog, f, op);
        }
    }
    const bool privateVoice = folder == "se" && starts("se/battle_se/pb_");
    if ((mode == "base" || mode == "vs") && (privateVoice || data) &&
        isAuthorizedPrebattleAssetRoute() && s->epoch == g_introWorker.load.locale &&
        prebattleAssetForSlot(pview)) {
        if (pview == "se/battle_se/pb_gakiha95.ogg" || pview == "se/battle_se/pb_gakiha95.wav") {
            // 52100B and 52104B choose different decoders by extension. A
            // legacy WAV-only package must miss the actual Vorbis open.
            const auto* ogg = catalog.listed("common/vn/battle/se/battle_se/vn_gakiha95.ogg");
            if (ogg && (op == Operation::Probe || endsWith(pview, ".ogg"))) {
                return checkedFile(catalog, ogg, op);
            }
            if (op == Operation::Probe || endsWith(pview, ".wav")) {
                return checkedFile(
                    catalog, catalog.listed("common/vn/battle/se/battle_se/vn_gakiha95.wav"), op);
            }
            return {Action::Absent};
        }
        if (auto route = resolvePrivate("prebattle/")) {
            return *route;
        }
    }
    if (privateVoice) {
        return {Action::Absent};
    }
    if ((mode == "base" || mode == "vs") && isAuthorizedBossAssetRoute() && allowOnline()) {
        // Private keys are declared under base with allowed_modes {base, vs}.
        // A VS lookup must inherit them before trying any public or blank DDS.
        if (auto route = resolvePrivate("eboss/")) {
            return *route;
        }
        if (isG666Asset(pview)) {
            if (pview == "data/g_chaos.pat") {
                return file(joinKey(keyBuf, lang, "/mbac/", pview));
            }
            if (const auto* f = catalog.listed(joinKey(keyBuf, "common/mbac/", pview))) {
                return checkedFile(catalog, f, op);
            }
        }
        if (battleStory && (pview == "story/battle/eng/g_chaos_win.txt" ||
                            pview == "story/battle/jpn/g_chaos_win.txt" ||
                            pview == "story/battle/vs/g_chaos_win.txt")) {
            return file(joinKey(keyBuf, lang, "/mbac/scripts/g_chaos_win.txt"));
        }
    }
    if (battleStory) {
        const auto slash = pview.find('/', 13);
        if (slash == std::string_view::npos ||
            pview.find('/', slash + 1) != std::string_view::npos) {
            return {};
        }
        const auto origin = pview.substr(13, slash - 13);
        const bool native = origin == "jpn" || origin == "eng";
        if (!native && origin != mode) {
            return {Action::Absent};
        }
        if (mode == "base") {
            return native ? resolveMatch(catalog, declared(pview), op) : Route{Action::Absent};
        }
        const auto leaf = pview.substr(slash + 1);
        const bool victory = endsWith(leaf, "_win.txt");
        if (mode == "vs" && !victory) {
            return {};
        }
        if (mode != "vs" && mode != "mbac" && mode != "react" && mode != "boss_rush") {
            return {};
        }
        std::string_view name = leaf;
        if (mode == "boss_rush" && !victory) {
            if (!gameImage) {
                return {Action::Absent};
            }
            name = boss_rush::script(leaf, arcadeFighter(arcadePlayerSide())[2]);
            if (name.empty()) {
                return {Action::Absent};
            }
        }
        const auto scriptFile = [&](std::string_view target) {
            if (endsWith(target, "_table.txt")) {
                return file(joinKey(keyBuf, "common/", mode, "/routes/", target));
            }
            return file(joinKey(keyBuf, lang, "/", mode, mode == "vs" ? "/" : "/scripts/", target));
        };
        if (mode == "vs" && victory &&
            (isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire))) {
            const auto* row = catalog.listed(joinKey(keyBuf, lang, "/vs/", name));
            if (row && row->bytes > 5) {
                return checkedFile(catalog, row, op);
            }
            return scriptFile("common_win.txt");
        }
        if (mode != "boss_rush" && native) {
            if (const auto* match = declared(pview)) {
                return resolveMatch(catalog, match, op);
            }
        }
        if (const auto* match = declared(joinKey(keyBuf, "story/battle/", mode, "/", name))) {
            return resolveMatch(catalog, match, op);
        }
        auto r = scriptFile(name);
        if (r.action != Action::Absent || mode == "boss_rush") {
            return r;
        }
        const char* fallback = victory                        ? "common_win.txt"
                               : endsWith(leaf, "_table.txt") ? "common_table.txt"
                                                              : nullptr;
        if (!fallback || name == fallback) {
            return r;
        }
        if (const auto* match = declared(joinKey(keyBuf, "story/battle/", mode, "/", fallback))) {
            return resolveMatch(catalog, match, op);
        }
        return scriptFile(fallback);
    }
    if (menuAtlas &&
        (mode != "base" || pview != joinKey(keyBuf, "grp/menu_atlas_", lang, ".dds"))) {
        return {Action::Absent};
    }
    if (const auto* match = declared(pview)) {
        return resolveMatch(catalog, match, op);
    }
    if (menuAtlas) {
        if (const auto* f =
                catalog.listed(joinKey(keyBuf, lang, "/base/menu_atlas_", lang, ".dds"))) {
            return checkedFile(catalog, f, op);
        }
        return file(joinKey(keyBuf, lang, "/base/menu_atlas_", lang, ".png"));
    }
    if (mode == "base" && folder == "information") {
        const auto leaf = pview.substr(pview.rfind('/') + 1);
        if (leaf == "gamemenuinfo.ini" || leaf == "system_info.ini" || leaf == "optioninfo.ini") {
            if (const auto* f =
                    catalog.listed(joinKey(keyBuf, lang, "/base/information/", leaf))) {
                return checkedFile(catalog, f, op);
            }
            if (leaf == "optioninfo.ini") {
                if (const auto* f = catalog.listed(
                        joinKey(keyBuf, lang, "/base/information/system_info.ini"))) {
                    return checkedFile(catalog, f, op);
                }
            }
        }
    }
    if ((folder == "ui_mbac" && mode != "mbac") || (folder == "ui_react" && mode != "react") ||
        (musicPath && ((starts("bgm/mbac_") && mode != "mbac") ||
                       (starts("bgm/react_") && mode != "react")))) {
        return {Action::Absent};
    }
    // An edition-local name can never select another mode implicitly. The shared
    // stage slots use their AC/RE prefixes only for explicitly authorized records.
    const bool bgRe = background && starts("bg/re");
    if (bgRe || (background && starts("bg/ac")) || pview == "bgm/bgac28.ogg") {
        const char* owner = bgRe ? "react" : "mbac";
        const auto key = musicPath ? joinKey(keyBuf, "common/", owner, "/bgm/bgmme28.ogg")
                                   : joinKey(keyBuf, "common/", owner, "/bg/bg", pview.substr(5));
        const auto* f = catalog.listed(key);
        if (f && (f->allowedModeMask & (1u << static_cast<unsigned>(modeIdx)))) {
            return checkedFile(catalog, f, op);
        }
    }
    if (mode == "mbac" || mode == "react") {
        if (musicPath && (pview == "bgm/bgmme98.ogg" || pview == "bgm/bgmme99.ogg")) {
            if (const auto* f = catalog.listed(joinKey(keyBuf, "common/", mode, "/bgm/", mode,
                                                       "_special/", pview.substr(4)))) {
                return checkedFile(catalog, f, op);
            }
        }
        const bool artPath = folder == "grp" || starts("ui_");
        if (background || musicPath || folder == "se" || artPath) {
            if (const auto* f = catalog.listed(joinKey(keyBuf, "common/", mode, "/", pview))) {
                return checkedFile(catalog, f, op);
            }
        }
        // Graphics generated by the edition builders have a separate art directory.
        if (artPath) {
            if (const auto* f = catalog.listed(joinKey(keyBuf, lang, "/", mode, "/art/", pview))) {
                return checkedFile(catalog, f, op);
            }
        }
    } else if (mode == "boss_rush" &&
               (folder == "grp" || starts("story/st_name/") || data || folder == "se" ||
                musicPath)) {
        std::string_view localHead = pview;
        std::string_view localTail;
        for (std::string_view prefix : {"story/st_name/", "grp/nextstage_aa/c_name/"}) {
            if (!starts(prefix)) {
                continue;
            }
            const auto offset = prefix.size();
            if (pview.size() >= offset + 4 &&
                (pview.compare(offset, 4, "jpn/") == 0 || pview.compare(offset, 4, "eng/") == 0)) {
                localHead = prefix;
                localTail = pview.substr(offset + 4);
            }
            break;
        }
        const auto locKey = localTail.empty()
                                ? joinKey(keyBuf, lang, "/", mode, "/", localHead)
                                : joinKey(keyBuf, lang, "/", mode, "/", localHead, localTail);
        if (const auto* f = catalog.listed(locKey)) {
            return checkedFile(catalog, f, op);
        }
        if (const auto* f = catalog.listed(joinKey(keyBuf, "common/", mode, "/", pview))) {
            return checkedFile(catalog, f, op);
        }
    }
    return resolveMatch(catalog,
                        matchNormalizedIndexed(catalog, modeIdx, langIdx, pview, true), op);
}

// Pack validation starts from a virtual wide path. Host opens already supplied a key.
i18n::Route routeScene(const Snapshot& s, const std::wstring& raw, i18n::Operation op) {
    if (i18n::resolveContext.forceStock || !s || !s->catalog) {
        return {};
    }
    return routeScene(s, i18n::normalize(raw, s->catalog->normalizedGameDir, true), op);
}

void mediaWasOpened(std::string_view path, const i18n::FileRecord* record) {
    if (path.compare(0, 9, "bgm/bgmme")) {
        return;
    }
    if (g_vn.battle.active() && g_vn.musicOverride && path == g_vn.battleMusicNorm && record &&
        record->rel_path.size() == 17 + path.size() &&
        record->rel_path.compare(0, 17, "common/vn/battle/") == 0 &&
        record->rel_path.compare(17, path.size(), path) == 0) {
        setVnBattleLoop();
        return;
    }
    const int track = path == "bgm/bgmme28.ogg"   ? 28
                      : path == "bgm/bgmme98.ogg" ? 98
                      : path == "bgm/bgmme99.ogg" ? 99
                                                  : 0;
    if (!track) {
        return;
    }
    const int edition = !record ? 0 : record->mode == "mbac" ? 1 : record->mode == "react" ? 2 : 0;
    setSharedBgmLoop(track, edition);
}
} // namespace mbaacc
