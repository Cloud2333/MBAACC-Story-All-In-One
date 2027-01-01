#pragma once
// Menu label tokenization, dynamic alias lookup, sprite atlas resolution,
// and native menu measure/draw hooks with quad emission.
#include "../core/d3d_quad.h"
#include "api.h"

namespace i18n {
// --- Stock label operand table ---
struct LabelOperand { DWORD operand, literal; const char* stock; };
inline constexpr LabelOperand kLabels[] = {
    {0x03620A, 0x1834E4, "DEFAULT"},
    {0x0362B0, 0x183508, "EXIT"},
    {0x03749A, 0x1834E4, "DEFAULT"},
    {0x037540, 0x183508, "EXIT"},
    {0x04CC62, 0x184550, "CREATE ROOM"},
    {0x04CD29, 0x18455C, "ROOM NAME"},
    {0x04CDF0, 0x1845E0, "ROOM CAPACITY"},
    {0x04D029, 0x1845C8, "PRIVATE SLOT(s)"},
    {0x04D2A5, 0x18465C, "WIN COUNT"},
    {0x04D458, 0x184630, "TIMER SPEED"},
    {0x04D64E, 0x1846C8, "ROTATION TYPE"},
    {0x04D801, 0x1846D8, "PLAYER SKILL"},
    {0x04D9F7, 0x184760, "LATENCY"},
    {0x04EA4C, 0x1848C4, "BEGIN SEARCH"},
    {0x04EB09, 0x18465C, "WIN COUNT"},
    {0x04ECE9, 0x184630, "TIMER SPEED"},
    {0x04EF09, 0x1846D8, "PLAYER SKILL"},
    {0x04F0E9, 0x1848F4, "LATENCY FILTER"},
    {0x055A2C, 0x185044, "BEGIN MATCHING"},
    {0x055AE9, 0x185028, "AREA SETTINGS"},
    {0x055C49, 0x185074, "RP SETTINGS"},
    {0x055DE9, 0x1850BC, "CONNECTION FILTER"},
    {0x056009, 0x18514C, "COMPLETION RATE"},
    {0x056169, 0x185138, "TRAINING STANDBY"},
    {0x0838A1, 0x186860, "VERSUS"},
    {0x084215, 0x18684C, "ARCADE"},
    {0x0842BB, 0x186868, "TRAINING"},
    {0x084318, 0x1868DC, "OPTION"},
    {0x084375, 0x1868E4, "RANKING"},
    {0x0843D2, 0x183B74, "NETWORK MODE"},
    {0x08448C, 0x1868EC, "RETURN TITLE"},
    {0x0844E9, 0x1868FC, "EXIT GAME"},
    {0x08459B, 0x1868A4, "PLAYER VS PLAYER"},
    {0x0845FF, 0x1868B8, "PLAYER VS CPU"},
    {0x084663, 0x1868C8, "CPU VS CPU"},
    {0x0846C7, 0x1868D4, "REPLAY"},
    {0x08478F, 0x184F28, "RETURN"},
    {0x084F3C, 0x186908, "MAIN MENU"},
    {0x086D4E, 0x186BE8, "DIFFICULTY"},
    {0x086DB8, 0x186BA0, "EASIEST"},
    {0x086DF5, 0x186BA8, "EASY"},
    {0x086E32, 0x184680, "NORMAL"},
    {0x086E6F, 0x186BB0, "HARD"},
    {0x086EAC, 0x186BB8, "HARDEST"},
    {0x086F08, 0x186C2C, "DAMAGE LEVEL"},
    {0x086F72, 0x186C3C, "LOWEST"},
    {0x086FAF, 0x186C44, "LOW"},
    {0x087029, 0x186BF4, "HIGH"},
    {0x087066, 0x186BFC, "HIGHEST"},
    {0x0870B9, 0x18465C, "WIN COUNT"},
    {0x0871F0, 0x186C6C, "WIN COUNT(VS)"},
    {0x087327, 0x184630, "TIMER SPEED"},
    {0x087391, 0x186C94, "INFINITY"},
    {0x08753C, 0x186CEC, "BGM VOLUME"},
    {0x0875A6, 0x185188, "OFF"},
    {0x0876FD, 0x186D04, "SE VOLUME"},
    {0x087767, 0x185188, "OFF"},
    {0x087AC9, 0x186CB0, "STAGE ANIMATION"},
    {0x087D21, 0x186CCC, "CHARACTER FILTER"},
    {0x087F40, 0x186D10, "REPLAY SAVE"},
    {0x087FAA, 0x186D24, "MANUAL"},
    {0x087FE7, 0x186D8C, "AUTO"},
    {0x08803A, 0x186D9C, "VIEW FPS"},
    {0x088134, 0x186DA8, "FRAME RATE"},
    {0x088292, 0x186D6C, "SCREEN FILTER"},
    {0x08838C, 0x186DF4, "SELECT LANGUAGE"},
    {0x0883F6, 0x186E0C, "JAPANESE"},
    {0x088433, 0x186E18, "ENGLISH"},
    {0x088486, 0x186DB4, "KEYBOARD SETTING"},
    {0x0884E3, 0x186DC8, "CONTROLLER SETTING"},
    {0x0885A4, 0x186DE8, "RESOLUTION"},
    {0x088715, 0x186E5C, "SCREEN MODE"},
    {0x0887BC, 0x186E20, "WINDOW"},
    {0x08880F, 0x186E30, "V-SYNC"},
    {0x088909, 0x186E38, "CHANGE SCREEN"},
    {0x0889CA, 0x1834E4, "DEFAULT"},
    {0x088A27, 0x183508, "EXIT"},
    {0x0A33B0, 0x187C9C, "CONTINUE"},
    {0x0A3474, 0x187DCC, "COMMAND LIST"},
    {0x0A34D1, 0x187DC0, "VIEW SCREEN"},
    {0x0A352E, 0x186DB4, "KEYBOARD SETTING"},
    {0x0A358B, 0x186DC8, "CONTROLLER SETTING"},
    {0x0A366F, 0x187DE8, "RESET ROUND"},
    {0x0A36FE, 0x187DDC, "NEXT ROUND"},
    {0x0A3765, 0x187D88, "PREVIOUS ROUND"},
    {0x0A3826, 0x187D6C, "RETURN REPLAY FILE SELECT"},
    {0x0A38D6, 0x187DAC, "CHARACTER SELECT"},
    {0x0A39C6, 0x1853F0, "RETURN MAIN MENU"},
    {0x0D3FAB, 0x188B18, "REPLAY TIME DISPLAY"},
    {0x0D4097, 0x188B04, "REPLAY TYPE"},
    {0x0D41BD, 0x188AD8, "REPLAY SLOT"},
    {0x0D4305, 0x1834E4, "DEFAULT"},
    {0x0D43B6, 0x184F28, "RETURN"},
    {0x0D48FB, 0x188BC4, "ENEMY ACTION"},
    {0x0D4BDA, 0x188BA4, "ENEMY DEFENCE"},
    {0x0D4DAD, 0x188C88, "ENEMY DEFENCE TYPE"},
    {0x0D4F2D, 0x188C64, "AIR RECOVERY"},
    {0x0D5100, 0x188C44, "DOWN RECOVERY"},
    {0x0D532E, 0x188C24, "THROW RECOVERY"},
    {0x0D5596, 0x188CBC, "REDUCE DAMAGE"},
    {0x0D5716, 0x1834E4, "DEFAULT"},
    {0x0D57C5, 0x184F28, "RETURN"},
    {0x0D63F5, 0x188DD8, "BATTLE SETTING"},
    {0x0D64B9, 0x188DA4, "ENEMY STATUS"},
    {0x0D66A7, 0x188DB4, "ENEMY SETTING"},
    {0x0D6768, 0x188D7C, "DUMMY SETTING"},
    {0x0D67CB, 0x188D8C, "DUMMY RECORDING SLOT"},
    {0x0D6930, 0x188E40, "DUMMY RECORDING START"},
    {0x0D6A83, 0x188E58, "TRAINING DISPLAY"},
    {0x0D6BD6, 0x187DCC, "COMMAND LIST"},
    {0x0D6D29, 0x186DB4, "KEYBOARD SETTING"},
    {0x0D6DCF, 0x186DC8, "CONTROLLER SETTING"},
    {0x0D6F22, 0x187DC0, "VIEW SCREEN"},
    {0x0D7075, 0x187DAC, "CHARACTER SELECT"},
    {0x0D7165, 0x1853F0, "RETURN MAIN MENU"},
    {0x0D7230, 0x188E18, "RETURN NETWORK MENU"},
    {0x0D72A1, 0x188E2C, "RETURN TO THE ROOM"},
    {0x0D73D7, 0x188724, "RESTART"},
    {0x0D747D, 0x187C9C, "CONTINUE"},
    {0x0D91DB, 0x188F6C, "LIFE"},
    {0x0D9377, 0x188FE8, "MAGIC CIRCUIT"},
    {0x0D9531, 0x188FCC, "GUARD GAUGE"},
    {0x0D96CA, 0x188FB0, "GUARD QUALITY"},
    {0x0D98BE, 0x188F94, "COUNTER HIT"},
    {0x0D9ACB, 0x188FF8, "CRITICAL HIT"},
    {0x0D9C11, 0x1834E4, "DEFAULT"},
    {0x0D9CC0, 0x184F28, "RETURN"},
    {0x0DA21B, 0x1890F4, "ATTACK DISPLAY"},
    {0x0DA309, 0x1890CC, "INPUT DISPLAY"},
    {0x0DA44F, 0x1834E4, "DEFAULT"},
    {0x0DA4FE, 0x184F28, "RETURN"},
    {0x0DB869, 0x189178, "ONCE AGAIN"},
    {0x0DB906, 0x187DAC, "CHARACTER SELECT"},
    {0x0DB964, 0x189184, "SAVE REPLAY"},
    {0x0DB9F3, 0x1853F0, "RETURN MAIN MENU"},
    {0x12982C, 0x18B9F4, "YES"},
    {0x129881, 0x18B9F8, "NO"},
    {0x12994F, 0x18CC44, "  OK  "},
};
static_assert(std::size(kLabels) == 138);

// --- Dynamic menu alias tables ---
struct MenuAlias { std::string_view original; unsigned id; };
inline constexpr MenuAlias kSettingsAliases[] = {
    {"- None -", 139},
    {"1/2", 140},
    {"1P CONTROLLER SETTING", 141},
    {"1P KEYBOARD SETTING", 142},
    {"2P CONTROLLER SETTING", 143},
    {"2P KEYBOARD SETTING", 144},
    {"3P CONTROLLER SETTING", 145},
    {"3P KEYBOARD SETTING", 146},
    {"4P CONTROLLER SETTING", 147},
    {"4P KEYBOARD SETTING", 148},
    {"Axis_RX(+)", 149},
    {"Axis_RX(-)", 150},
    {"Axis_RY(+)", 151},
    {"Axis_RY(-)", 152},
    {"Axis_RZ(+)", 153},
    {"Axis_RZ(-)", 154},
    {"Axis_X(+)", 155},
    {"Axis_X(-)", 156},
    {"Axis_Y(+)", 157},
    {"Axis_Y(-)", 158},
    {"Axis_Z(+)", 159},
    {"Axis_Z(-)", 160},
    {"BORDERLESS", 161},
    {"Button11", 162},
    {"Button12", 163},
    {"Button13", 164},
    {"Button14", 165},
    {"Button15", 166},
    {"Button16", 167},
    {"DOWN", 168},
    {"EDGE", 169},
    {"FAST", 170},
    {"FASTEST", 171},
    {"FULL", 172},
    {"FULL SCREEN", 173},
    {"LEFT", 174},
    {"LINEAR", 175},
    {"Left Alt", 176},
    {"Left Ctrl", 177},
    {"Left Shift", 178},
    {"NORMAL", 179},
    {"Num *", 180},
    {"Num +", 181},
    {"Num -", 182},
    {"Num .", 183},
    {"Num /", 184},
    {"Num 0", 185},
    {"Num 1", 186},
    {"Num 2", 187},
    {"Num 3", 188},
    {"Num 4", 189},
    {"Num 5", 190},
    {"Num 6", 191},
    {"Num 7", 192},
    {"Num 8", 193},
    {"Num 9", 194},
    {"Num Enter", 195},
    {"OFF", 196},
    {"ON", 197},
    {"OPTION", 198},
    {"POV_0", 199},
    {"POV_180", 200},
    {"POV_270", 201},
    {"POV_90", 202},
    {"RIGHT", 203},
    {"Right Alt", 204},
    {"Right Ctrl", 205},
    {"Right Shift", 206},
    {"SLOW", 207},
    {"Slider(+)", 208},
    {"Slider(-)", 209},
    {"Space", 210},
    {"UP", 211},
};
inline constexpr MenuAlias kBindingAliases[] = {
    {"A", 212},
    {"A+B", 213},
    {"B", 214},
    {"C", 215},
    {"D", 216},
    {"DOWN", 217},
    {"FN1", 218},
    {"FN2", 219},
    {"LEFT", 220},
    {"QA", 221},
    {"RIGHT", 222},
    {"UP", 223},
};
inline constexpr MenuAlias kTrainingAliases[] = {
    {"(NO DATA)", 224},
    {"ACTION A", 225},
    {"ACTION B", 226},
    {"ACTION C", 227},
    {"ACTION D", 228},
    {"ALL", 229},
    {"ALL GUARD", 230},
    {"ALL SHIELD", 231},
    {"ALL-FAST FRAME", 232},
    {"ALL-LATE FRAME", 233},
    {"ALL-RANDOM FRAME", 234},
    {"BACK", 235},
    {"BATTLE SETTING MENU", 236},
    {"COMBO", 237},
    {"CPU", 238},
    {"CROUCH", 239},
    {"Check", 240},
    {"DODGE", 241},
    {"DUMMY", 242},
    {"DUMMY SETTING MENU", 243},
    {"ENEMY SETTING MENU", 244},
    {"FIRST HIT", 245},
    {"FORWARD", 246},
    {"HIGH COUNTER", 247},
    {"Immediately MAX", 248},
    {"JUMP", 249},
    {"LOW COUNTER", 250},
    {"MANUAL", 251},
    {"MAX", 252},
    {"NEUTRAL", 253},
    {"NO RECOVER", 254},
    {"NORMAL", 255},
    {"OFF", 256},
    {"ON", 257},
    {"RANDOM", 258},
    {"RANDOM HIGH", 259},
    {"RANDOM LOW", 260},
    {"RANDOM-FAST FRAME", 261},
    {"RANDOM-LATE FRAME", 262},
    {"RANDOM-RANDOM FRAME", 263},
    {"RANDOM1", 264},
    {"RANDOM2", 265},
    {"RECOVER", 266},
    {"RECOVER  25%", 267},
    {"RECOVER  50%", 268},
    {"RECOVER  75%", 269},
    {"RECOVER 100%", 270},
    {"RECOVER A", 271},
    {"RECOVER B", 272},
    {"RECOVER C", 273},
    {"RECOVER D", 274},
    {"SELECT SLOT", 275},
    {"SLOT 01 ", 276},
    {"SLOT 02 ", 277},
    {"SLOT 03 ", 278},
    {"SLOT 04 ", 279},
    {"SLOT 05 ", 280},
    {"SLOT 06 ", 281},
    {"SLOT 07 ", 282},
    {"SLOT 08 ", 283},
    {"SLOT 09 ", 284},
    {"SLOT 10 ", 285},
    {"STAND", 286},
    {"STATUS GUARD", 287},
    {"STATUS SHIELD", 288},
    {"TRAINING DISPLAY MENU", 289},
    {"TRAINING MENU", 290},
    {"UNLIMITED", 291},
    {"WAIT", 292},
};

enum class MenuContext { None, Settings, Binding, Training };
struct MenuAliases {
    const MenuAlias* data;
    size_t count;
    const MenuAlias* lookup(std::string_view text) const noexcept {
        if (!count) return nullptr;
        auto end = data + count;
        auto found = std::lower_bound(data, end, text, [](const MenuAlias& a, std::string_view b) {
            return a.original < b;
        });
        return found != end && found->original == text ? found : nullptr;
    }
};
template<size_t N> constexpr bool sortedAliases(const MenuAlias (&items)[N]) {
    for (size_t i = 1; i < N; ++i)
        if (items[i-1].original >= items[i].original || items[i-1].id+1 != items[i].id)
            return false;
    return true;
}
static_assert(sortedAliases(kSettingsAliases) && sortedAliases(kBindingAliases) &&
              sortedAliases(kTrainingAliases) &&
              kTrainingAliases[std::size(kTrainingAliases) - 1].id < 1000);
inline constexpr MenuAliases aliasesFor(AppLang, MenuContext context) {
    switch (context) {
    case MenuContext::Settings: return {kSettingsAliases, std::size(kSettingsAliases)};
    case MenuContext::Binding: return {kBindingAliases, std::size(kBindingAliases)};
    case MenuContext::Training: return {kTrainingAliases, std::size(kTrainingAliases)};
    default: return {};
    }
}

// --- Token generation & label hook installation ---
inline constexpr auto menuTokens = [] {
    std::array<std::array<char,5>,1000> tokens{};
    for (unsigned i = 0; i < tokens.size(); ++i)
        tokens[i] = {'\x1F', char('0'+i/100), char('0'+i/10%10), char('0'+i%10), 0};
    return tokens;
}();
inline int menuTokenId(const char* text) {
    if (!text || *text++ != '\x1F') return -1;
    int id = 0;
    for (int i = 0; i < 3; ++i) {
        if (*text < '0' || *text > '9') return -1;
        id = id*10 + *text++ - '0';
    }
    return *text ? -1 : id;
}
// The replacements are process-lifetime storage, independent of language.
inline void appendLabelHooks(const mbaa::StockImage& stock, std::vector<Hook>& hooks) {
    for (size_t i = 0; i < std::size(kLabels); ++i) {
        const auto& label = kLabels[i];
        mbaa::require(stock.live[label.operand - 1] == 0x68, "Menu operand is not push imm32");
        stock.operand(label.operand, label.literal);
        stock.match(label.literal, DWORD(strlen(label.stock) + 1));
        hooks.push_back(pointer(label.operand, menuTokens[i].data(), label.literal));
    }
}
// --- Sprite atlas structures & label resolution ---
struct SpritePlacement {
    unsigned page;
    int x, y, width, height; // source pixels
    int baseline, advance;   // design pixels at 16px
};
struct GlyphRun {
    const uint16_t* origins;
    size_t count;
};
struct MenuLocale {
    std::vector<void*> pages;
    std::vector<SpritePlacement> sprites;
    const GlyphRun* runs = nullptr;
};
struct MenuCatalog {
    uint64_t deviceEpoch{};
    MenuLocale languages[std::size(locales)];
};
enum class LabelKind { NativeBytes, SpritePlacement, Missing };
struct LabelResult {
    LabelKind kind;
    const char* text; // full native value, or native suffix for a sprite
    const SpritePlacement* sprite = nullptr;
    void* texture = nullptr;
    GlyphRun run{};
};
// TAG has two variable values outside the generated atlas. The row retains
// a printable stock fallback after its marker if a device is unavailable.
inline LabelResult (*tagBindSprite)(AppLang, bool) noexcept = nullptr;
inline LabelResult (*specialSprite)(const LocaleSnapshot&, const char*) noexcept = nullptr;
inline LabelResult (*voiceFolderSprite)(const char*) noexcept = nullptr;
inline LabelResult (*extraMenuSprite)(const LocaleSnapshot&, const char*) noexcept = nullptr;
// Unhooked stock menu labels (e.g. Network Mode RETURN/RETURN MAIN MENU, dialog YES/NO/RETURN)
// that already exist in menu_atlas_*.dds and never collide with unpaused battle HUD strings.
inline constexpr MenuAlias kStockFallbackAtlas[] = {
    {"  OK  ", 137},
    {"CREATE ROOM", 4},
    {"DEFAULT", 0},
    {"EXIT", 1},
    {"NO", 136},
    {"OK", 137},
    {"RETURN", 36},
    {"RETURN MAIN MENU", 87},
    {"RETURN NET VS MENU", 115},
    {"RETURN NETWORK MENU", 115},
    {"YES", 135},
};
static_assert([] {
    for (size_t i = 1; i < std::size(kStockFallbackAtlas); ++i) {
        if (kStockFallbackAtlas[i - 1].original >= kStockFallbackAtlas[i].original) {
            return false;
        }
    }
    return true;
}());
inline const MenuAlias* lookupStockFallback(std::string_view text) noexcept {
    constexpr MenuAliases table{kStockFallbackAtlas, std::size(kStockFallbackAtlas)};
    return table.lookup(text);
}
inline constexpr unsigned kBorderlessAliasId = 161;
inline constexpr unsigned kFirstExtensionLabelId = 293;
static_assert(kSettingsAliases[22].id == kBorderlessAliasId &&
              kSettingsAliases[22].original == "BORDERLESS");
static_assert(kTrainingAliases[std::size(kTrainingAliases) - 1].id + 1 == kFirstExtensionLabelId);
inline const char* nativeLabel(unsigned id) noexcept {
    if (id >= kFirstExtensionLabelId) return nullptr;
    if (id < std::size(kLabels)) return kLabels[id].stock;
    // ID 138 is reserved for the language option. Alias groups are contiguous.
    static_assert(kSettingsAliases[0].id == std::size(kLabels) + 1);
    static_assert(kBindingAliases[0].id == kSettingsAliases[0].id + std::size(kSettingsAliases));
    static_assert(kTrainingAliases[0].id == kBindingAliases[0].id + std::size(kBindingAliases));
    if (id < kSettingsAliases[0].id) return nullptr;
    if (id < kBindingAliases[0].id) return kSettingsAliases[id - kSettingsAliases[0].id].original.data();
    if (id < kTrainingAliases[0].id) return kBindingAliases[id - kBindingAliases[0].id].original.data();
    return kTrainingAliases[id - kTrainingAliases[0].id].original.data();
}
inline bool allowFallbackMenuLookup(MenuContext context) noexcept {
    if (context != MenuContext::None || !image) return true;
    // Isolate live unpaused battle HUD (DBGFNT02: Attack Display, Input Display, FPS, etc.)
    // from fallback menu atlas and extra menu label lookups. Local battle pause sets 0x1C441F;
    // stock Steam online battle (0x3E9C4C == 1) can open its pause menu without pausing sim.
    return global<DWORD>(mbaa::rva::menu::kScreen) != 1u ||
           global<BYTE>(0x1C441F) != 0 ||
           global<DWORD>(0x3E9C4C) == 1u;
}
inline bool isNativeFastPath(const char* text, MenuContext context, bool allowFallback) noexcept {
    if (!text) return false;
    const unsigned char c = static_cast<unsigned char>(*text);
    if (!c) return true;
    if (c == 0x1D || c == 0x1E || c == 0x1F) return false;
    if (!allowFallback && context == MenuContext::None) return true;
    if (!isLocalizedSpriteLang(currentLang())) {
        return context != MenuContext::Settings || c != 'B' || strcmp(text, "BORDERLESS") != 0;
    }
    return false;
}
inline LabelResult resolveLabel(const LocaleSnapshot& snapshot, MenuContext context,
                                const char* text, bool allowFallback = true) {
    constexpr LabelResult missing{LabelKind::Missing, ""};
    if (!text) return missing;
    if (*text == '\x1D') {
        if (specialSprite && text[1] == 'S') return specialSprite(snapshot, text);
        if (voiceFolderSprite && text[1] >= '0' && text[1] <= '9') return voiceFolderSprite(text);
        return missing;
    }
    if (*text == '\x1E') {
        const bool pad = strncmp(text + 1, "PAD B", 5) == 0;
        if (!pad && strcmp(text + 1, "CUSTOM") != 0) return missing;
        if (tagBindSprite && isLocalizedSpriteLang(snapshot.lang) && snapshot.menu &&
            snapshot.menu->deviceEpoch == snapshot.deviceEpoch) {
            auto result = tagBindSprite(snapshot.lang, pad);
            if (result.kind == LabelKind::SpritePlacement) {
                result.text = pad ? text + 4 : nullptr;
                return result;
            }
        }
        return {LabelKind::NativeBytes, text + 1};
    }
    unsigned id;
    const char* suffix = nullptr;
    if (*text == '\x1F') {
        int parsed = menuTokenId(text);
        if (parsed < 0) return missing;
        id = unsigned(parsed);
    } else if (!isLocalizedSpriteLang(snapshot.lang)) {
        if (context == MenuContext::Settings && strcmp(text, "BORDERLESS") == 0) {
            id = kBorderlessAliasId;
        } else {
            return {LabelKind::NativeBytes, text};
        }
    } else {
        const std::string_view sv(text);
        const auto aliases = aliasesFor(snapshot.lang, context);
        const MenuAlias* entry = aliases.lookup(sv);
        if (!entry && context == MenuContext::Training && sv.size() > 8 &&
                sv.compare(0, 5, "SLOT ") == 0 && sv[7] == ' ' && sv[8] == '(') {
            entry = aliases.lookup(sv.substr(0, 8));
            suffix = text + 8;
        }
        if (!entry && allowFallback && snapshot.menu &&
            snapshot.menu->deviceEpoch == snapshot.deviceEpoch) {
            entry = lookupStockFallback(sv);
        }
        if (!entry) {
            if (allowFallback && extraMenuSprite) {
                auto extra = extraMenuSprite(snapshot, text);
                if (extra.kind == LabelKind::SpritePlacement) return extra;
            }
            return {LabelKind::NativeBytes, text};
        }
        id = entry->id;
    }
    const auto stock = nativeLabel(id);
    if (id < std::size(kLabels)) {
        auto site = kLabels[id].operand;
        if (site == 0x0883F6 || site == 0x088433)
            return {LabelKind::NativeBytes, stock};
    }
    if (stock && !isLocalizedSpriteLang(snapshot.lang) && id != kBorderlessAliasId)
        return {LabelKind::NativeBytes, stock};
    // All extension rows stay tokenized, including Japanese ASCII titles.
    // Their atlas cells carry the stock glyphs with pair-specific spacing.
    const auto fallbackBorderless = [&]() noexcept -> LabelResult {
        return id == kBorderlessAliasId ? LabelResult{LabelKind::NativeBytes, "BORDERLESS"}
                                        : missing;
    };
    if (!snapshot.menu || snapshot.menu->deviceEpoch != snapshot.deviceEpoch ||
        static_cast<unsigned>(snapshot.lang) >= std::size(snapshot.menu->languages))
        return fallbackBorderless();
    const auto& locale = snapshot.menu->languages[int(snapshot.lang)];
    if (id >= locale.sprites.size()) return fallbackBorderless();
    const auto& s = locale.sprites[id];
    if (s.page >= locale.pages.size() || !locale.pages[s.page] ||
        s.width <= 0 || s.height <= 0 || s.advance <= 0) return fallbackBorderless();
    const GlyphRun run = locale.runs ? locale.runs[id] : GlyphRun{};
    if (run.count && (!run.origins || s.height != 16 || unsigned(s.width) % 16u != 0u ||
        run.count != unsigned(s.width) / 16u ||
        run.origins[run.count-1]+16 != s.advance)) return missing;
    return {LabelKind::SpritePlacement, suffix, &s, locale.pages[s.page], run};
}

// --- Native menu measure/draw hooks & quad emission ---
inline thread_local MenuContext menuContext = MenuContext::None;
inline BYTE* menuDrawResume = image + 0x0740F6;
inline BYTE* menuMeasureResume = image + 0x074376;
__declspec(naked) inline int __fastcall stockMenuMeasure(const char*, int) {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 14h
        jmp [menuMeasureResume]
    }
}
__declspec(naked) inline void stockMenuDraw() {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 2Ch
        jmp [menuDrawResume]
    }
}
inline int scaledAdvance(const SpritePlacement& placement, int size) {
    // Advances are in 16-unit layout coordinates for both the stock 16-texel
    // bitmaps and the 48-texel localized cells.
    return int((int64_t(placement.advance) * (size > 0 ? size : 16) + 8) / 16);
}
inline int __fastcall measureLabel(const char* text, int size) {
    const auto context = menuContext;
    const bool allowFallback = allowFallbackMenuLookup(context);
    if (isNativeFastPath(text, context, allowFallback)) {
        return stockMenuMeasure(text, size);
    }
    const auto snap = current();
    auto result = resolveLabel(*snap, context, text, allowFallback);
    if (result.kind == LabelKind::Missing) { report("Missing menu token (measure)"); return 0; }
    if (result.kind == LabelKind::NativeBytes) return stockMenuMeasure(result.text, size);
    return scaledAdvance(*result.sprite, size) + (result.text ? stockMenuMeasure(result.text, size) : 0);
}
__declspec(noinline) inline void drawNativeLabel(int x, int y, const char* text, const DWORD* args) {
    __asm {
        mov ecx, x
        mov edx, y
        mov eax, args
        push [eax+36]
        push [eax+32]
        push [eax+28]
        push [eax+24]
        push [eax+20]
        push [eax+16]
        push [eax+12]
        push [eax+8]
        push [eax+4]
        push text
        call stockMenuDraw
        add esp, 40
    }
}
using mbaa::ScopedSpriteState;
inline bool drawableTexture(void* handle) noexcept {
    const auto* texture = handle ? *reinterpret_cast<mbaa::NativeTexture* const*>(handle) : nullptr;
    return texture && texture->texture && texture->w && texture->h;
}
// The host's layered quad queue (0x06C160) takes context in ECX and texture in EDX, caller-cleanup.
// MUST be noinline: MSVC /O2 cannot see that inline __asm { call fn } clobbers volatile XMM0..XMM7,
// so inlining this into floating-point callers corrupts live XMM registers across drawHostQuad calls!
__declspec(noinline) inline void drawHostQuad(BYTE* base, void* texture, const int* box) {
    if (texture && !drawableTexture(texture)) {
        return; // A null handle is a solid fill, a null inner texture is never drawable.
    }
    const auto fn = base + mbaa::rva::d3d::kDrawQuad;
    __asm {
        xor ecx, ecx
        mov edx, texture
        mov eax, box
        push [eax+40]
        push [eax+36]
        push [eax+32]
        push [eax+28]
        push [eax+24]
        push [eax+20]
        push [eax+16]
        push [eax+12]
        push [eax+8]
        push [eax+4]
        push [eax]
        call fn
        add esp, 44
    }
}
inline void menuQuad(void* texture, const int* box) {
    drawHostQuad(image, texture, box);
}
template <class Draw>
inline void emitMenuQuads(const LabelResult& result, int x, int y, int size, int height,
                          DWORD color, int layer, Draw draw) {
    const auto& s = *result.sprite;
    mbaa::Quad box = {x,
                      y + s.baseline * height / 16,
                      scaledAdvance(s, size),
                      height,
                      s.x,
                      s.y,
                      s.width,
                      s.height,
                      int(color),
                      0,
                      layer};
    if (!result.run.count) {
        draw(result.texture, box);
        return;
    }
    // 06D300 applies a half-texel offset per quad. Give each glyph the
    // original 16x16 sampling rectangle, including on the 14px Options row.
    const int width = size > 0 ? size : 16;
    box[2] = width;
    box[6] = 16;
    for (size_t i = 0; i < result.run.count; ++i) {
        box[0] = x + (result.run.origins[i] * width + 8) / 16;
        box[4] = s.x + int(i) * 16;
        draw(result.texture, box);
    }
}
inline void __stdcall drawLabel(int x, int y, const DWORD* args) {
    const auto* text = reinterpret_cast<const char*>(args[0]);
    const auto context = menuContext;
    const bool allowFallback = allowFallbackMenuLookup(context);
    if (isNativeFastPath(text, context, allowFallback)) {
        return drawNativeLabel(x, y, text, args);
    }
    const auto snap = current();
    auto result = resolveLabel(*snap, context, text, allowFallback);
    if (result.kind == LabelKind::Missing) { report("Missing menu token (draw)"); return; }
    if (result.kind == LabelKind::NativeBytes) return drawNativeLabel(x, y, result.text, args);
    const int size = short(args[6]);
    int height = short(args[7]);
    if (height < 0) height = args[5] ? field<WORD>(reinterpret_cast<void*>(args[5]), 0x40C) : 16;
    const DWORD color = ((args[3]&255) << 24) | ((args[2]&255)*0x010101);
    {
        ScopedSpriteState spriteState(image, 2, 1);
        emitMenuQuads(result, x, y, size, height, color, short(args[4])+0x100, menuQuad);
    }
    if (result.text) drawNativeLabel(x+scaledAdvance(*result.sprite, size), y, result.text, args);
}
__declspec(naked) inline void menuDraw() {
    __asm {
        lea eax, [esp+4]
        push eax
        push edx
        push ecx
        call drawLabel
        ret
    }
}
template<DWORD original, MenuContext context> inline void __fastcall drawPage(void* page, void*) {
    ScopedResolveMode frame(current(), resolveContext.mode, resolveContext.forceStock);
    struct MenuContextGuard {
        MenuContext saved;
        explicit MenuContextGuard(MenuContext next) noexcept : saved(menuContext) { menuContext = next; }
        ~MenuContextGuard() noexcept { menuContext = saved; }
    } ctx(context);
    host<void(__thiscall*)(void*)>(original)(page);
}
inline void* __fastcall bindingRow(void* row, void*, const char* display, const char* key, int flags) {
    // Tokenize the display even on JP/EN so a surviving row can change language.
    const auto aliases = aliasesFor(AppLang::Jpn, MenuContext::Binding);
    if (display) if (const auto* a = aliases.lookup(display)) display = menuTokens[a->id].data();
    return host<void*(__thiscall*)(void*, const char*, const char*, int)>(0x035100)(row, display, key, flags);
}
inline const Hook menuHooks[] = {
    jump(0x0740F0, 6, menuDraw), jump(0x074370, 6, measureLabel),
    call(0x0360A2, 0x035100, bindingRow), call(0x037333, 0x035100, bindingRow),
    pointer(0x186F68, drawPage<0x089520,MenuContext::Settings>, 0x089520),
    pointer(0x183598, drawPage<0x036A00,MenuContext::Settings>, 0x036A00),
    pointer(0x18375C, drawPage<0x036A00,MenuContext::Settings>, 0x036A00),
    pointer(0x188B7C, drawPage<0x0D4690,MenuContext::Training>, 0x0D4690),
    pointer(0x188CE4, drawPage<0x0D4690,MenuContext::Training>, 0x0D4690),
    pointer(0x188F04, drawPage<0x0D7DA0,MenuContext::Training>, 0x0D7DA0),
    pointer(0x189058, drawPage<0x0D4690,MenuContext::Training>, 0x0D4690),
    pointer(0x1890A4, drawPage<0x0D4690,MenuContext::Training>, 0x0D4690)
};
} // namespace i18n
