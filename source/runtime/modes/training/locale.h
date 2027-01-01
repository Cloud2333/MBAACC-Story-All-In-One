#pragma once
// 7-language TRAINING DISPLAY menu labels and 63 InformationWindow hint strings.

namespace training {

inline constexpr unsigned kLocaleCount = 7;
inline constexpr unsigned kHintSlotCount = 3;

// Dynamic menu tokens routed through i18n::specialSprite -> expansion::resolveLabel.
inline constexpr char kTokDual[] = "\x1dSTI";
inline constexpr char kTokBox[] = "\x1dSTB";
inline constexpr char kTokMeter[] = "\x1dSTF";

// Action keys registered on native OptionValueRow objects inside TRAINING DISPLAY.
inline constexpr char kActDual[] = "CN_TR_DUAL";
inline constexpr char kActBox[] = "CN_TR_BOX";
inline constexpr char kActMeter[] = "CN_TR_METER";

enum class MenuRow : unsigned {
    DualInput = 0,
    HitboxViewer = 1,
    FrameMeter = 2,
    Count = 3,
};

inline constexpr unsigned kRowCount = static_cast<unsigned>(MenuRow::Count);

inline int tokenToRow(const char* key) noexcept {
    // Fast-reject non-training keys on byte 0 (called on every menu label lookup).
    if (!key || key[0] != '\x1d' || key[1] != 'S' || key[2] != 'T' || key[3] == '\0' ||
        key[4] != '\0') {
        return -1;
    }
    switch (key[3]) {
    case 'I':
        return static_cast<int>(MenuRow::DualInput);
    case 'B':
        return static_cast<int>(MenuRow::HitboxViewer);
    case 'F':
        return static_cast<int>(MenuRow::FrameMeter);
    default:
        return -1;
    }
}

inline bool isToken(const char* key) noexcept {
    return tokenToRow(key) >= 0;
}

inline const char* asciiFallback(MenuRow row) noexcept {
    switch (row) {
    case MenuRow::DualInput:
        return "DUAL INPUT";
    case MenuRow::HitboxViewer:
        return "HITBOX VIEWER";
    case MenuRow::FrameMeter:
        return "FRAME METER";
    default:
        return "";
    }
}

inline const wchar_t* menuLabel(unsigned langIdx, MenuRow row) noexcept {
    // Locale order matches i18n::AppLang: Jpn, Eng, Chs, Kor, Rus, Fra, Esp.
    static constexpr const wchar_t* kLabels[kLocaleCount][kRowCount] = {
        {L"DUAL INPUT", L"HITBOX VIEWER", L"FRAME METER"},
        {L"DUAL INPUT", L"HITBOX VIEWER", L"FRAME METER"},
        {L"双方输入显示", L"判定框显示", L"帧数表"},
        {L"양쪽 입력 표시", L"판정 박스", L"프레임 미터"},
        {L"Ввод обоих", L"Зоны удара", L"Шкала кадров"},
        {L"Entrées J1/J2", L"Zones de frappe", L"Barre d’images"},
        {L"Entradas J1/J2", L"Cajas de impacto", L"Barra de cuadros"},
    };
    const unsigned l = langIdx < kLocaleCount ? langIdx : 1u;
    const unsigned r = static_cast<unsigned>(row);
    return r < kRowCount ? kLabels[l][r] : L"";
}

// Native Training.ini [Information] hints for the 3 custom TRAINING DISPLAY rows.
// Key slots: 0 = row header (TD_<act>), 1 = OFF (TD_<act>_0), 2 = ON (TD_<act>_1).
// Every character is strictly representable in its locale's Windows ANSI codepage
// (cp932 / cp932 / gbk / cp949 / cp1251 / cp1252 / cp1252).
inline const char* infoHintKey(MenuRow row, unsigned slot) noexcept {
    static constexpr const char* kKeys[kRowCount][kHintSlotCount] = {
        {"TD_CN_TR_DUAL", "TD_CN_TR_DUAL_0", "TD_CN_TR_DUAL_1"},
        {"TD_CN_TR_BOX", "TD_CN_TR_BOX_0", "TD_CN_TR_BOX_1"},
        {"TD_CN_TR_METER", "TD_CN_TR_METER_0", "TD_CN_TR_METER_1"},
    };
    const unsigned r = static_cast<unsigned>(row);
    return (r < kRowCount && slot < kHintSlotCount) ? kKeys[r][slot] : "";
}

inline const wchar_t* infoHintText(unsigned langIdx, MenuRow row, unsigned slot) noexcept {
    // Locale order matches i18n::AppLang: Jpn, Eng, Zh, Kor, Rus, Fra, Spa.
    static constexpr const wchar_t* kHints[kLocaleCount][kRowCount][kHintSlotCount] = {
        // Jpn (cp932)
        {
            {
                L"\\@COLOR@<015,183,255,255>1P\u30FB2P\u4E21\u5074\u306E\u5165\u529B\u5C65\u6B74\\@COLOR@<255,255,255,255>\u3092\u8A2D\u5B9A\u3057\u307E\u3059\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u8868\u793A\u3057\u307E\u305B\u3093\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u5DE6\u53F3\u306B1P\u30FB2P\u53CC\u65B9\u306E\u5165\u529B\u3068\u6301\u7D9A\u30D5\u30EC\u30FC\u30E0\u3092\u8868\u793A\u3057\u307E\u3059\u3002",
            },
            {
                L"\\@COLOR@<015,183,255,255>\u5224\u5B9A\u30DC\u30C3\u30AF\u30B9\u306E\u8868\u793A\\@COLOR@<255,255,255,255>\u3092\u8A2D\u5B9A\u3057\u307E\u3059\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u8868\u793A\u3057\u307E\u305B\u3093\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u62BC\u3057\u5408\u3044\u30FB\u55B0\u3089\u3044\u30FB\u653B\u6483\u30FB\u76F8\u6BBA\u306A\u3069\u306E\u5224\u5B9A\u67A0\u3092\u8868\u793A\u3057\u307E\u3059\u3002",
            },
            {
                L"\\@COLOR@<015,183,255,255>\u30D5\u30EC\u30FC\u30E0\u30E1\u30FC\u30BF\u30FC\u306E\u8868\u793A\\@COLOR@<255,255,255,255>\u3092\u8A2D\u5B9A\u3057\u307E\u3059\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u8868\u793A\u3057\u307E\u305B\u3093\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u767A\u751F\u30FB\u6301\u7D9A\u30FB\u786C\u76F4\u3068\u6709\u5229\u4E0D\u5229\u30D5\u30EC\u30FC\u30E0\u3092\u8868\u793A\u3057\u307E\u3059\u3002",
            },
        },
        // Eng (cp932)
        {
            {
                L"Set \\@COLOR@<015,183,255,255>1P & 2P dual input history\\@COLOR@<255,255,255,255> display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Do not display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Display 1P and 2P inputs with frame counts.",
            },
            {
                L"Set \\@COLOR@<015,183,255,255>hitbox & hurtbox viewer\\@COLOR@<255,255,255,255> display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Do not display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Display push, hurt, hit, clash, and projectile boxes.",
            },
            {
                L"Set \\@COLOR@<015,183,255,255>frame meter timeline\\@COLOR@<255,255,255,255> display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Do not display.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>Display startup, active, recovery, and advantage bars.",
            },
        },
        // Zh (gbk)
        {
            {
                L"\u8BBE\u7F6E\\@COLOR@<015,183,255,255>1P/2P\u53CC\u4FA7\u8F93\u5165\u6307\u4EE4\u663E\u793A\\@COLOR@<255,255,255,255>\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u4E0D\u663E\u793A\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u5728\u5DE6\u53F3\u4E24\u4FA7\u540C\u65F6\u663E\u793A1P\u4E0E2P\u8F93\u5165\u5386\u53F2\u53CA\u5E27\u6570\u3002",
            },
            {
                L"\u8BBE\u7F6E\\@COLOR@<015,183,255,255>\u89D2\u8272\u4E0E\u653B\u51FB\u5224\u5B9A\u6846\u663E\u793A\\@COLOR@<255,255,255,255>\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u4E0D\u663E\u793A\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u663E\u793A\u78B0\u649E(\u767D)\u3001\u53D7\u51FB(\u7EFF)\u3001\u653B\u51FB(\u7EA2)\u53CA\u98DE\u884C\u9053\u5177\u5224\u5B9A\u6846\u3002",
            },
            {
                L"\u8BBE\u7F6E\\@COLOR@<015,183,255,255>\u5E27\u6570\u8868\u65F6\u95F4\u8F74\u663E\u793A\\@COLOR@<255,255,255,255>\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u4E0D\u663E\u793A\u3002",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\u663E\u793A\u53D1\u751F(S)\u3001\u6301\u7EED(A)\u3001\u6536\u62DB(R)\u4E0E\u6709\u5229\u5E27\u5DEE(ADV)\u3002",
            },
        },
        // Kor (cp949)
        {
            {
                L"\\@COLOR@<015,183,255,255>1P/2P \uC591\uCABD \uC785\uB825 \uD45C\uC2DC\\@COLOR@<255,255,255,255>\uB97C \uC124\uC815\uD569\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uD45C\uC2DC\uD558\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uC88C\uC6B0\uC5D0 1P\u00B72P \uC785\uB825 \uAE30\uB85D\uACFC \uC720\uC9C0 \uD504\uB808\uC784\uC744 \uD45C\uC2DC\uD569\uB2C8\uB2E4.",
            },
            {
                L"\\@COLOR@<015,183,255,255>\uD310\uC815 \uBC15\uC2A4 \uD45C\uC2DC\\@COLOR@<255,255,255,255>\uB97C \uC124\uC815\uD569\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uD45C\uC2DC\uD558\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uCDA9\uB3CC\u00B7\uD53C\uACA9\u00B7\uACF5\uACA9\u00B7\uC0C1\uC1C4 \uBC0F \uC7A5\uD48D \uD310\uC815 \uBC15\uC2A4\uB97C \uD45C\uC2DC\uD569\uB2C8\uB2E4.",
            },
            {
                L"\\@COLOR@<015,183,255,255>\uD504\uB808\uC784 \uBBF8\uD130 \uD45C\uC2DC\\@COLOR@<255,255,255,255>\uB97C \uC124\uC815\uD569\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uD45C\uC2DC\uD558\uC9C0 \uC54A\uC2B5\uB2C8\uB2E4.",
                L"\\@COLOR@<128,128,128,255>\uFF1E\\@COLOR@<255,255,255,255>\uBC1C\uC0DD\u00B7\uC9C0\uC18D\u00B7\uD6C4\uB51C\uB808\uC774\uC640 \uC720\uB9AC/\uBD88\uB9AC \uD504\uB808\uC784\uC744 \uD45C\uC2DC\uD569\uB2C8\uB2E4.",
            },
        },
        // Rus (cp1251)
        {
            {
                L"\u041D\u0430\u0441\u0442\u0440\u043E\u0439\u043A\u0430 \\@COLOR@<015,183,255,255>\u043E\u0442\u043E\u0431\u0440\u0430\u0436\u0435\u043D\u0438\u044F \u0432\u0432\u043E\u0434\u0430 1P/2P\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041D\u0435 \u043E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C \u0438\u0441\u0442\u043E\u0440\u0438\u044E \u0432\u0432\u043E\u0434\u0430 \u0438 \u043A\u0430\u0434\u0440\u044B 1P \u0438 2P.",
            },
            {
                L"\u041D\u0430\u0441\u0442\u0440\u043E\u0439\u043A\u0430 \\@COLOR@<015,183,255,255>\u043E\u0442\u043E\u0431\u0440\u0430\u0436\u0435\u043D\u0438\u044F \u0437\u043E\u043D \u0443\u0434\u0430\u0440\u0430\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041D\u0435 \u043E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C \u0437\u043E\u043D\u044B \u0443\u0434\u0430\u0440\u0430, \u0443\u0440\u043E\u043D\u0430, \u043A\u043B\u044D\u0448\u0430 \u0438 \u0441\u043D\u0430\u0440\u044F\u0434\u043E\u0432.",
            },
            {
                L"\u041D\u0430\u0441\u0442\u0440\u043E\u0439\u043A\u0430 \\@COLOR@<015,183,255,255>\u0448\u043A\u0430\u043B\u044B \u043A\u0430\u0434\u0440\u043E\u0432\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041D\u0435 \u043E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>\u041E\u0442\u043E\u0431\u0440\u0430\u0436\u0430\u0442\u044C \u0441\u0442\u0430\u0440\u0442\u0430\u043F, \u0430\u043A\u0442\u0438\u0432\u043D\u043E\u0441\u0442\u044C, \u0432\u043E\u0441\u0441\u0442\u0430\u043D\u043E\u0432\u043B\u0435\u043D\u0438\u0435 \u0438 ADV.",
            },
        },
        // Fra (cp1252)
        {
            {
                L"R\u00E9glez l'affichage des \\@COLOR@<015,183,255,255>entr\u00E9es J1/J2\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Masquez les entr\u00E9es J1/J2.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Affichez les entr\u00E9es et dur\u00E9es J1/J2.",
            },
            {
                L"R\u00E9glez l'affichage des \\@COLOR@<015,183,255,255>zones de frappe\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Masquez les zones de frappe.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Affichez les zones d'impact, garde et projectiles.",
            },
            {
                L"R\u00E9glez l'affichage de la \\@COLOR@<015,183,255,255>barre d'images\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Masquez la barre d'images.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Affichez d\u00E9marrage, actif, r\u00E9cup\u00E9ration et avantage.",
            },
        },
        // Spa (cp1252)
        {
            {
                L"Configura las \\@COLOR@<015,183,255,255>entradas de J1 y J2\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>No mostrar.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Muestra el historial y cuadros de J1 y J2.",
            },
            {
                L"Configura las \\@COLOR@<015,183,255,255>cajas de impacto\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>No mostrar.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Muestra cajas de empuje, da\u00F1o, ataque y proyectiles.",
            },
            {
                L"Configura la \\@COLOR@<015,183,255,255>barra de cuadros\\@COLOR@<255,255,255,255>.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>No mostrar.",
                L"\\@COLOR@<128,128,128,255>>\\@COLOR@<255,255,255,255>Muestra inicio, activo, recuperaci\u00F3n y ventaja.",
            },
        },
    };
    const unsigned l = langIdx < kLocaleCount ? langIdx : 1u;
    const unsigned r = static_cast<unsigned>(row);
    return (r < kRowCount && slot < kHintSlotCount) ? kHints[l][r][slot] : L"";
}

} // namespace training
