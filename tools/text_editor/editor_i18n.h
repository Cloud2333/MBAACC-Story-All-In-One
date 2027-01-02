#pragma once

// 7-language UI string table, registry language persistence, and localized mode/file labels
// for the standalone modded-game-folder-direct MBAACC Localization Tool (zero source repo needed).

#include "editor_utf8.h"

#include <string>

namespace loctool {

// --- UI language detection & registry persistence ---

enum class UiLang : int {
    Zh = 0,
    Jpn = 1,
    Eng = 2,
    Kor = 3,
    Rus = 4,
    Fra = 5,
    Spa = 6,
    Count = 7
};

inline UiLang detectSystemUiLang() {
    LANGID lid = GetUserDefaultUILanguage();
    WORD primary = PRIMARYLANGID(lid);
    switch (primary) {
    case LANG_CHINESE:  return UiLang::Zh;
    case LANG_JAPANESE: return UiLang::Jpn;
    case LANG_KOREAN:   return UiLang::Kor;
    case LANG_RUSSIAN:  return UiLang::Rus;
    case LANG_FRENCH:   return UiLang::Fra;
    case LANG_SPANISH:  return UiLang::Spa;
    default:            return UiLang::Eng;
    }
}

inline UiLang loadSavedUiLang() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\MBAACC\\LocTool", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, val = 0, sz = sizeof(val);
        LONG qr = RegQueryValueExW(hKey, L"UiLang", nullptr, &type, reinterpret_cast<LPBYTE>(&val), &sz);
        RegCloseKey(hKey);
        if (qr == ERROR_SUCCESS && type == REG_DWORD && sz == sizeof(val) &&
            val < static_cast<DWORD>(UiLang::Count)) {
            return static_cast<UiLang>(val);
        }
    }
    return detectSystemUiLang();
}

inline void saveUiLang(UiLang lang) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\MBAACC\\LocTool", 0, nullptr, 0,
                        KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        DWORD val = static_cast<DWORD>(lang);
        RegSetValueExW(hKey, L"UiLang", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
        RegCloseKey(hKey);
    }
}

inline const char* uiLangDisplayName(UiLang l) {
    switch (l) {
    case UiLang::Zh:  return "简体中文";
    case UiLang::Jpn: return "日本語";
    case UiLang::Eng: return "English";
    case UiLang::Kor: return "한국어";
    case UiLang::Rus: return "Русский";
    case UiLang::Fra: return "Français";
    case UiLang::Spa: return "Español";
    default:          return "English";
    }
}

// --- Localized string table ---

struct UiStrings {
    // Window & shared top bar
    const char* appTitle;
    const char* unsavedTag;
    const char* tabText;
    const char* tabImage;
    const char* lblUiLang;
    const char* btnGuide;
    const char* lblGameDir;
    const char* btnPickGame;
    const char* btnReload;

    // Text tab controls
    const char* lblMode;
    const char* lblFile;
    const char* lblLeftLang;
    const char* lblRightLang;
    const char* lblSearch;
    const char* chkModified;
    const char* chkWarnings;
    const char* btnSave;
    const char* btnDiscardAll;
    const char* btnRestoreFile;
    const char* btnExportCsv;
    const char* btnExportModeCsv;
    const char* btnImportCsv;
    const char* colStatus;
    const char* colKey;
    const char* colRefText;
    const char* colTargetText;
    const char* stOk;
    const char* stMod;
    const char* stWarn;
    const char* stModWarn;
    const char* stErr;
    const char* stModErr;
    const char* lblLeftDefault;
    const char* lblRightDefault;
    const char* btnPrev;
    const char* btnNext;
    const char* btnNewline;
    const char* btnCopyLeft;
    const char* btnRevertEntry;

    // Image tab controls
    const char* lblImgMode;
    const char* allModesItem;
    const char* lblImgLeft;
    const char* lblImgRight;
    const char* lblFilter;
    const char* chkOverridden;
    const char* btnExpOne;
    const char* btnExpBatch;
    const char* btnImpOne;
    const char* btnImpBatch;
    const char* btnRevOne;
    const char* colImgStatus;
    const char* colImgMode;
    const char* colImgPath;
    const char* colImgExt;
    const char* colImgSize;
    const char* stStock;
    const char* stReplaced;
    const char* lblImgLeftDefault;
    const char* lblImgRightDefault;
    const char* imgHintRight;

    // Mode names (11 release-direct modes)
    const char* modeHeroine12;
    const char* modeVn;
    const char* modeDrama;
    const char* modeBossRush;
    const char* modeMbac;
    const char* modeReact;
    const char* modeVs;
    const char* modeBaseStory;
    const char* modeBaseMoves;
    const char* modeBaseIni;
    const char* modeSpecial;

    // Target language display labels (jpn, zh, eng, kor, rus, fra, spa)
    const char* langNames[7];

    // Status & common labels
    const char* lblLines;
    const char* lblChars;
    const char* lblWidth;
    const char* lblPipes;
    const char* lblReadOnly;
    const char* lblTotal;
    const char* lblShown;
    const char* lblModified;
    const char* lblAlerts;
    const char* lblLeftPrefix;
    const char* lblRightPrefix;
    const char* noSelection;
    const char* noLeftImg;
    const char* decodeFailed;
    const char* gameNotFound;

    // Dialog titles & messages
    const char* dlgInfo;
    const char* dlgWarn;
    const char* dlgErr;
    const char* dlgConfirm;
    const char* dlgGuideTitle;
    const char* msgUnsavedPrompt;
    const char* msgDiscardAllPrompt;
    const char* msgReadOnly;
    const char* msgNoChangesToSave;
    const char* msgSavedNotice;
    const char* msgExportCsvDone;
    const char* msgExportModeCsvDone;
    const char* msgBatchCsvPrompt;
    const char* msgBatchCsvDone;
    const char* msgSingleCsvPrompt;
    const char* msgCsvNoChanges;
    const char* msgPickGameTitle;
    const char* msgInvalidGame;
    const char* msgExportImgDone;
    const char* msgPickExpDir;
    const char* msgDdsPngPrompt;
    const char* msgRefImgPrompt;
    const char* msgBatchExpDone;
    const char* msgReplaceDone;
    const char* msgPickImpDir;
    const char* msgBatchImpDone;
    const char* msgNoBackup;
    const char* msgRevertConfirm;
    const char* msgRevertDone;
    const char* msgRestoreFileConfirm;
    const char* msgRestoreFileDone;
    const char* msgDimWarnPrefix;
    const char* msgFileMissingForLang;
    const char* msgReadOnlyRefSource;

    // Validation phrases
    const char* valPass;
    const char* valErrTag;
    const char* valWarnTag;
    const char* valTabChar;
    const char* valForbiddenCtrl;
    const char* valExceedLines;
    const char* valManualWidth;
    const char* valAutoWrapEst;
    const char* valLongLatin;
    const char* valPipeMismatch;
    const char* valRubyUnpaired;
    const char* valVnLinesWarn;
    const char* valH12LinesWarn;
    const char* valH12CutsBad;
    const char* valH12CutsNote;
    const char* valDramaOver100;
    const char* valDramaNear100;
    const char* valDramaFwAscii;
    const char* valDramaEdgeSpace;
    const char* valDramaOver3Lines;
    const char* valDramaRevealWarn;
    const char* valDramaRevealErr;
    const char* valCommentNewline;
    const char* valCommentLong;
    const char* valPlaceholderMismatch;

    // 1-line rule hints (9 WrapRuleKind entries)
    const char* ruleHints[9];

    // Full F1 guide text
    const char* fullGuide;
};

inline const UiStrings& getUiStrings(UiLang lang) {
    static const UiStrings kTable[static_cast<int>(UiLang::Count)] = {
        // ==================== 0: 简体中文 ====================
        {
            "MBAACC 本地化修改工具 (直连游戏目录 · 文本 + 图片)", "未保存",
            "  文本直接修改  ", "  本地化图片修改 (导出/替换)  ",
            "UI语言:", "使用说明 (F1)", "游戏目录:", "浏览...", "刷新",
            "模式:", "文件:", "左侧参考:", "右侧修改:", "搜索:",
            "仅已改", "仅告警", "保存生效 (Ctrl+S)", "放弃改动", "恢复原文件",
            "导出CSV", "整模式CSV", "导入CSV",
            "状态", "条目 Key", "左侧参考原文", "右侧目标译文",
            "OK", "*已改", "警", "*警", "错!", "*错!",
            "左侧参考原文 (只读)", "右侧目标译文 (可编辑)",
            "上一条 (Alt+↑)", "下一条 (Alt+↓)", "插入换行", "复制左侧", "恢复本条",
            "模式:", "全部模式 (all)",
            "左图参考:", "右图目标:", "筛选:", "仅已替换",
            "导出当前图", "批量导出", "导回替换", "批量导回", "恢复原图",
            "状态", "模式", "本地化图片相对路径", "格式", "大小",
            "原版", "已替换", "左侧参考原图", "右侧目标本地化图",
            "直接修改游戏内 MBAACC_CN 资源包；DDS 自动转透明 PNG，保存/导回后自动重签 manifest / active.json 即刻生效。",
            "十二宫模式 (Heroine 12)", "视觉小说模式 (VN)", "广播剧与电台 (Drama & Radio)",
            "Boss Rush 剧本", "MBAC 街机剧本", "Re-ACT 街机 / 结局 / 胜利台词",
            "VS 合并胜利台词", "AACC 本体街机剧本", "出招表招式名 (Command List)",
            "菜单说明与训练面板 (.ini)", "特殊鉴赏画廊目录 (Special)",
            {"日语 (jpn)", "简体中文 (zh)", "英语 (eng)", "韩语 (kor)", "俄语 (rus)", "法语 (fra)", "西语 (spa)"},
            "行", "字", "宽", "竖线|", "(只读)", "共", "显示", "已改", "告警",
            "左侧", "右侧", "未选中条目",
            "参考语言无对应独立覆写图（使用游戏原版包内图）", "解码失败",
            "未自动检测到已安装补丁的游戏目录，请点击上方「浏览...」选择游戏文件夹（含 MBAACC_CN）",
            "提示", "注意", "错误", "确认", "MBAACC 本地化修改工具使用说明与换行规范",
            "当前文件有未保存的修改，是否先保存并写入游戏？",
            "确定放弃当前文件的全部未保存修改吗？",
            "当前目标文件不可编辑或不存在。",
            "当前没有需要保存的修改。",
            "已直接写入游戏并自动重签 manifest / active.json（启动游戏即生效）: ",
            "CSV 导出成功（UTF-8 BOM，可直接用 Excel / WPS 校对 target_text 列后再导回）：\n",
            "整模式 CSV 合并导出成功：\n",
            "检测到跨文件整模式 CSV，确认直接写入游戏资源包并重签生效吗？",
            "批量 CSV 写入并重签完成！",
            "是否将 CSV 中的变更应用到编辑区？（应用后按 Ctrl+S 保存生效）",
            "没有检测到可应用的文本变更。",
            "选择已安装 Mod 的 MBAACC 游戏目录（或直接选择其中的 MBAACC_CN 文件夹）",
            "所选目录内未找到 MBAACC_CN\\active.json 与 releases 目录，请确认已正确安装补丁。",
            "图片已导出到：\n",
            "选择批量导出本地化图片的目标文件夹",
            "是否将 .dds 游戏贴图自动解码为带透明通道的 .png 导出？（推荐：PS/GIMP 直接修图，导回自动转回原 DDS）",
            "是否同时在 _ref_<参考语言> 子目录导出对应参考原图以便对照修图？",
            "批量导出完成！",
            "图片替换成功！已自动备份原图并重签 manifest.json 与 active.json，启动游戏立即生效。",
            "选择包含修好图片的文件夹（保持导出时的相对目录结构，PNG/原格式均可）",
            "批量导回替换完成！",
            "该文件尚无原始备份记录（尚未通过本工具修改过）。",
            "确定恢复该图片的原始版本并重签资源包吗？",
            "已恢复原图并重签资源包。",
            "确定将当前文本文件恢复为修改前的原始版本并重签资源包吗？",
            "已恢复原文本文件并重签资源包。",
            "[尺寸提醒] ",
            "该文件在目标语言下不存在独立文件（仅展示参考文本）",
            "目标语言为只读参考源",
            "校验通过", "[错]", "[警]",
            "含制表符\\t", "含禁止控制符(\\, <, >, ■)", "超出框行数上限",
            "单行超宽，请适当换行", "预计超出行数上限", "字数偏长，请留意行数上限",
            "竖线|数量与日语不一致", "注音尖括号<>未成对", "显式换行较多",
            "超过常见3行框", "cuts 字节偏移越界或落入 UTF-8 字符内部", "含 cuts 停顿偏移，改字长请留意停顿点",
            "超出广播剧100字符上限", "接近100字符上限", "含全角ASCII(禁止)", "首尾含多余空格",
            "超过3行字幕上限", "可能超出逐字显示时长", "超出逐字显示时长上限",
            "电台弹幕必须单行，不可换行", "弹幕偏长", "占位符{}数量不一致",
            {
                "【十二宫】使用标准换行(\\n)，通常≤3行；含 cuts 节点请留意字节偏移。",
                "【视觉小说】编辑区回车自动存为 \\u2028；严禁增删竖线 |（须与日语同数），注音保持 <正文,注音>。",
                "【视觉小说 UI/标题】普通短文本；保持尖括号/占位符配对。",
                "【广播剧/电台】单条≤100字、禁全角ASCII、最多3行、受60Hz逐字速度限制。",
                "【电台弹幕】单行短文本，不可换行。",
                "【街机/BossRush/剧情】最多3行（直接按回车控制断行），禁用 \\ < > ■；输入字库未收录的新字会自动补字！",
                "【胜利台词 WIN】最多4行；直接按回车(\\n)，保存自动转为 ■，切勿手打 ■。",
                "【Re-ACT 结局字幕】时间轴 XM 字幕，最多3行；禁用 \\ < > ■。",
                "【菜单/UI/出招表/画廊】保留 {} 占位符与 INI 中的字面 \\n（两字符）。"
            },
            "================ MBAACC 本地化修改工具使用说明 ================\r\n\r\n"
            "【无需源码 · 无需 Python · 直接修改已打 Mod 的 Steam 游戏目录】\r\n"
            "1. 在顶部「游戏目录」选择你的 Steam 游戏根目录（含 MBAA.exe 与 MBAACC_CN）或直接选 MBAACC_CN。\r\n"
            "   软件启动时会自动从 Steam 注册表检测已安装的游戏目录。\r\n"
            "2. 修改前请先关闭正在运行的 MBAA.exe，以免文件被占用。\r\n"
            "3. 文本修改覆盖全部 11 大类（十二宫 / 视觉小说 / 广播剧与电台 / Boss Rush / MBAC / Re-ACT /\r\n"
            "   VS 胜利台词 / AACC 本体剧情 / 出招表 / 菜单与训练 INI / 特殊鉴赏画廊目录），支持全部 7 种语言！\r\n"
            "4. 按「保存生效 (Ctrl+S)」会直接写入游戏资源包、自动备份原文件到 MBAACC_CN\\backups\\ 并自动重签\r\n"
            "   manifest.json 与 active.json——重新打开游戏立即生效，无需编译！\r\n"
            "5. 在街机/胜利台词/出招表(.txt)中输入当前位图字库尚未收录的生僻汉字/韩文/符号时，\r\n"
            "   本工具会自动用系统字体光栅化新字并写入对应 .fnt 字库文件（记录保存在 MBAACC_CN\\loctool_glyphs.json）。\r\n"
            "6. 如需撤销，点击「恢复原文件」或「恢复原图」即可一键还原原始版本并重签。\r\n\r\n"
            "【各模式关键格式规则】\r\n"
            "- 街机剧情 (MD/XM)：最多 3 行，直接按回车手动断行；严禁输入 \\ < > ■ Tab。\r\n"
            "- 胜利台词 (WIN)：最多 4 行，直接按回车(\\n)，保存自动转为 ■。\r\n"
            "- 视觉小说 (VN)：竖线「|」数量必须与日语原文完全一致；回车自动转换 \\u2028；注音 <正文,注音> 成对。\r\n"
            "- 十二宫 (Heroine 12)：标准换行(\\n)，带 cuts 标记的条目请留意停顿偏移不越界。\r\n"
            "- 广播剧与电台：单条 ≤ 100 字、禁全角 ASCII、最多 3 行；电台弹幕必须单行。\r\n"
            "- 菜单 INI / 画廊目录：保留 {} 占位符与字面 \\n（两字符）。\r\n"
        },

        // ==================== 1: 日本語 ====================
        {
            "MBAACC ローカライズ編集ツール (ゲームフォルダ直接編集 · テキスト + 画像)", "未保存",
            "  テキスト直接編集  ", "  ローカライズ画像編集 (出力/差替)  ",
            "UI言語:", "ガイド (F1)", "ゲームフォルダ:", "参照...", "更新",
            "モード:", "ファイル:", "左(参照):", "右(編集):", "検索:",
            "変更のみ", "警告のみ", "保存して反映 (Ctrl+S)", "変更破棄", "原本へ戻す",
            "CSV出力", "モードCSV", "CSV取込",
            "状態", "キー", "左(参照原文)", "右(編集対象)",
            "OK", "*変更", "警告", "*警告", "エラー", "*エラー",
            "左側 参照原文 (読み取り専用)", "右側 編集テキスト",
            "前へ (Alt+↑)", "次へ (Alt+↓)", "改行挿入", "左をコピー", "行を戻す",
            "モード:", "全モード (all)",
            "左(参照画像):", "右(対象画像):", "絞込:", "差替済のみ",
            "画像を出力", "一括出力", "画像を差替", "一括差替", "原本へ戻す",
            "状態", "モード", "画像相対パス", "形式", "サイズ",
            "原本", "差替済", "左(参照原本画像)", "右(対象ローカライズ画像)",
            "Mod導入済みゲームフォルダを直接編集。DDS透過PNG変換・manifest/active.json自動再署名で即ゲーム反映。",
            "ヒロイン十二宮編 (Heroine 12)", "ビジュアルノベル (VN)", "ドラマCD＆ラジオ (Drama & Radio)",
            "ボスラッシュ (.txt)", "MBAC アーケード (.txt)", "Re-ACT アーケード / ED / 勝利台詞",
            "VS 統合勝利台詞", "AACC 本編ストーリー (.txt)", "コマンド表 (Command List)",
            "メニュー説明・トレモ (.ini)", "スペシャル＆ギャラリー目録",
            {"日本語 (jpn)", "簡体字中国語 (zh)", "英語 (eng)", "韓国語 (kor)", "ロシア語 (rus)", "フランス語 (fra)", "スペイン語 (spa)"},
            "行", "文字", "幅", "縦線|", "(読取専用)", "合計", "表示", "変更", "警告",
            "左側", "右側", "未選択",
            "参照言語に独立画像なし（原作パック内画像を使用）", "デコード失敗",
            "Mod導入済みゲームフォルダが見つかりません。上部の「参照...」から選択してください。",
            "情報", "注意", "エラー", "確認", "MBAACC ローカライズ編集ガイド",
            "未保存の変更があります。保存してゲームへ反映しますか？",
            "現在のファイルの未保存変更をすべて破棄しますか？",
            "現在の対象ファイルは編集できません。",
            "保存する変更はありません。",
            "ゲームへ保存し manifest / active.json を再署名しました（起動後すぐ反映）: ",
            "CSV を出力しました（UTF-8 BOM、Excel 等で target_text 列を編集後に取込可能）:\n",
            "モード一括 CSV を出力しました:\n",
            "複数ファイルを含む CSV です。ゲームへ直接保存して再署名しますか？",
            "一括 CSV 反映と再署名が完了しました。",
            "CSV の変更を編集エリアに適用しますか？（適用後 Ctrl+S で保存反映）",
            "適用可能な変更はありませんでした。",
            "Mod導入済みの MBAACC ゲームフォルダ（または MBAACC_CN フォルダ）を選択",
            "選択フォルダに MBAACC_CN\\active.json と releases が見つかりません。",
            "画像を出力しました:\n",
            "ローカライズ画像の一括出力先フォルダを選択",
            ".dds テクスチャを透過 PNG として出力しますか？（推奨：編集後の取込時に元 DDS へ自動変換）",
            "比較用に _ref_<参照言語> サブフォルダへ参照画像も出力しますか？",
            "一括出力が完了しました。",
            "画像を差し替え、原本バックアップと manifest.json / active.json 再署名を完了しました。",
            "編集済み画像フォルダを選択（出力時の相対パス構造を維持）",
            "一括差替が完了しました。",
            "このファイルの原本バックアップがありません。",
            "原本画像へ戻して再署名しますか？",
            "原本画像へ復元し再署名しました。",
            "このテキストファイルを変更前の原本へ戻して再署名しますか？",
            "原本テキストへ復元し再署名しました。",
            "[サイズ変更注意] ",
            "対象言語に独立ファイルがありません（参照のみ）",
            "対象言語は読み取り専用です",
            "検証OK", "[エラー]", "[警告]",
            "タブ文字\\tを含む", "禁止制御文字(\\, <, >, ■)を含む", "最大行数超過",
            "行幅超過（適宜改行してください）", "最大行数超過の見込み", "文字数が長めです",
            "縦線|の数が日本語原文と不一致", "ルビ括弧<>が不一致", "明示改行が多めです",
            "標準3行枠を超過", "cuts バイトオフセットが範囲外または文字途中", "cuts 途中停止あり（文字長に注意）",
            "100文字上限超過", "100文字上限に近い", "全角ASCII禁止", "先頭/末尾に余分な空白",
            "3行上限超過", "表示時間に対して文字数が多い可能性", "60Hz表示文字数上限超過",
            "ラジオ弾幕は1行のみ（改行禁止）", "弾幕が長めです", "プレースホルダ{}の数不一致",
            {
                "【十二宮】通常改行(\\n)、3行以内目安。cuts ノードはバイト境界に注意。",
                "【VN】Enter は保存時に \\u2028 自動変換。縦線 | の数は日本語原文と一致必須。",
                "【VN UI/タイトル】括弧・プレースホルダを保持。",
                "【ドラマ/ラジオ】100文字以内・3行以内・全角ASCII禁止・60Hz表示速度上限。",
                "【ラジオ弾幕】1行のみ、改行不可。",
                "【アーケード/BossRush/本編】最大3行、\\ < > ■ 禁止。未収録文字は自動で .fnt へ追加されます。",
                "【勝利台詞 WIN】最大4行。通常 \\n を入力（保存時に ■ へ自動変換）。",
                "【Re-ACT ED字幕】最大3行。\\ < > ■ 禁止。",
                "【メニュー/技表/ギャラリー】{} プレースホルダと INI 内の文字通り \\n を保持。"
            },
            "================ MBAACC ローカライズ編集ツール ガイド ================\r\n\r\n"
            "【ソース不要・Python不要：Mod導入済みSteamゲームフォルダを直接編集】\r\n"
            "1. 上部の「ゲームフォルダ」で Steam の MBAACC フォルダ（または MBAACC_CN）を選択してください。\r\n"
            "2. 保存前に実行中の MBAA.exe を終了してください。\r\n"
            "3. 全11カテゴリ（十二宮・VN・ドラマ/ラジオ・Boss Rush・MBAC・Re-ACT・VS勝利台詞・AACC本編・\r\n"
            "   コマンド表・INI・ギャラリー目録）と全ローカライズ画像を直接編集・保存でき、manifest.json / active.json\r\n"
            "   を自動再署名するため、次回起動時から即座にゲームへ反映されます。\r\n"
            "4. .txt 編集時に未収録文字を入力した場合、対応する .fnt フォントへ自動で字形を追加します。\r\n"
            "5. 原本は MBAACC_CN\\backups\\ へ自動バックアップされ、「原本へ戻す」でいつでも復元可能です。\r\n"
        },

        // ==================== 2: English ====================
        {
            "MBAACC Localization Tool (Direct Game Folder · Text + Images)", "Unsaved",
            "  Direct Text Editor  ", "  Localized Images (Export / Replace)  ",
            "UI Lang:", "Guide (F1)", "Game Folder:", "Browse...", "Reload",
            "Mode:", "File:", "Left Ref:", "Right Edit:", "Search:",
            "Modified", "Alerts", "Save & Apply (Ctrl+S)", "Discard", "Restore File",
            "Export CSV", "Mode CSV", "Import CSV",
            "Status", "Key", "Left Reference", "Right Translation",
            "OK", "*Mod", "Warn", "*Warn", "Err!", "*Err!",
            "Left Reference (Read-only)", "Right Target (Editable)",
            "Prev (Alt+Up)", "Next (Alt+Down)", "Newline", "Copy Left", "Revert Entry",
            "Mode:", "All Modes (all)",
            "Left Img:", "Right Img:", "Filter:", "Replaced",
            "Export Image", "Batch Export", "Replace Image", "Batch Replace", "Revert Orig.",
            "Status", "Mode", "Relative Image Path", "Ext", "Size",
            "Stock", "Replaced", "Left Reference Image", "Right Target Image",
            "Edits your installed Steam MBAACC_CN folder directly — auto-backups originals & re-signs manifest/active.json for instant in-game effect.",
            "Heroine 12 (Sanctuary)", "Visual Novel (VN)", "Drama CD & Radio",
            "Boss Rush Scripts", "MBAC Arcade Scripts", "Re-ACT Arcade / Endings / Wins",
            "Merged VS Win Quotes", "AACC Base Story Scripts", "Move Lists (Command List)",
            "Menu Info & Training (.ini)", "Special & Gallery Catalogs",
            {"Japanese (jpn)", "Chinese (zh)", "English (eng)", "Korean (kor)", "Russian (rus)", "French (fra)", "Spanish (spa)"},
            "lines", "chars", "width", "pipes|", "(Read-only)", "Total", "Shown", "Modified", "Alerts",
            "Left", "Right", "No selection",
            "No separate override image for reference language (uses stock pack asset)", "Decode failed",
            "Modded MBAACC game folder not detected. Click 'Browse...' above to select your game folder (containing MBAACC_CN).",
            "Info", "Warning", "Error", "Confirm", "MBAACC Direct Localization Guide",
            "You have unsaved text changes. Save directly to the game before continuing?",
            "Discard all unsaved changes in the current file?",
            "Current target file is not editable.",
            "There are no changes to save.",
            "Saved directly to game & re-signed manifest/active.json (live on next launch): ",
            "CSV exported (UTF-8 BOM — opens cleanly in Excel; edit target_text then import back):\n",
            "Mode batch CSV exported:\n",
            "Multi-file CSV detected. Save all changes directly to the game & re-sign now?",
            "Batch CSV saved & re-signed!",
            "Apply CSV changes to the editor? (Press Ctrl+S afterwards to save & apply)",
            "No text changes detected in CSV.",
            "Select your modded Steam MBAACC game folder (or its MBAACC_CN subfolder)",
            "Selected folder does not contain MBAACC_CN\\active.json and releases.",
            "Image exported to:\n",
            "Select destination folder for batch image export",
            "Decode .dds game textures to transparent .png on export?\n(Recommended: edit in PS/GIMP, auto-encodes back to native DDS on import)",
            "Also export reference images into _ref_<lang> for side-by-side editing?",
            "Batch export completed.",
            "Image replaced! Original backed up and manifest.json / active.json re-signed — live immediately on next launch.",
            "Select folder containing edited images (preserving relative subfolder structure)",
            "Batch replace completed.",
            "No backup found for this file (it has not been modified by this tool yet).",
            "Restore original image and re-sign release?",
            "Original image restored and release re-signed.",
            "Restore this text file to its original backup (or stock archive) and re-sign?",
            "Original text file restored and release re-signed.",
            "[Size notice] ",
            "No file present for target language (reference view only)",
            "Target language is read-only",
            "OK", "[Err]", "[Warn]",
            "Contains tab \\t", "Forbidden control char (\\, <, >, ■)", "Exceeds max line limit",
            "Line exceeds box width — consider breaking", "Likely exceeds max line limit", "Text may be too long for line limit",
            "Pipe | count differs from Japanese", "Unpaired ruby <> brackets", "Many explicit line breaks",
            "Exceeds standard 3-line box", "cuts UTF-8 byte offset out-of-range or mid-character", "Has cuts pause offsets — keep similar length",
            "Exceeds 100-char Drama limit", "Near 100-char limit", "Full-width ASCII forbidden", "Leading/trailing spaces",
            "Exceeds 3-line caption limit", "May exceed reveal duration", "Exceeds 60Hz reveal character limit",
            "Radio comment must be single-line", "Comment is long", "Placeholder {} count mismatch",
            {
                "[Heroine 12] Explicit \\n (<=3 lines typical). Watch UTF-8 byte cuts offsets on flagged nodes.",
                "[VN] Editor newlines save as \\u2028 automatically; NEVER add/remove '|' (must match JP count). Keep <text,ruby> paired.",
                "[VN UI/Titles] Short text; keep brackets and placeholders intact.",
                "[Drama/Radio] <=100 chars, <=3 lines, no fullwidth ASCII, bounded by 60Hz reveal duration.",
                "[Radio Comments] Single line only — no line breaks.",
                "[Arcade/BossRush/Story] Up to 3 lines (break lines with Enter). No \\ < > ■. New chars auto-patch into .fnt!",
                "[Win Quotes] Up to 4 lines. Use normal \\n (auto-converted to ■ on save; never type ■).",
                "[Re-ACT Endings] Timed XM captions, up to 3 lines. No \\ < > ■.",
                "[Menus/INI/Moves/Gallery] Preserve {} placeholders and literal \\n (two characters) in INI descriptions."
            },
            "================ MBAACC Direct Localization Tool Guide ================\r\n\r\n"
            "[NO SOURCE REPO · NO PYTHON · EDITS YOUR MODDED STEAM GAME FOLDER DIRECTLY]\r\n"
            "1. Select your modded Steam MBAACC folder (containing MBAA.exe & MBAACC_CN) or MBAACC_CN directly at the top.\r\n"
            "   Installed Steam copies are auto-detected on startup.\r\n"
            "2. Make sure MBAA.exe is closed before saving.\r\n"
            "3. Covers ALL 11 text categories (Heroine 12, Visual Novel, Drama & Radio, Boss Rush, MBAC, Re-ACT,\r\n"
            "   VS Win Quotes, AACC Base Story, Command Lists, Menu/Training INIs, Special & Gallery Catalogs) plus\r\n"
            "   ALL localized images across all 7 languages.\r\n"
            "4. Pressing 'Save & Apply (Ctrl+S)' backs up the original to MBAACC_CN\\backups\\, writes directly to the game,\r\n"
            "   and atomically re-signs manifest.json & active.json — launch the game and your edits appear immediately!\r\n"
            "5. If you type a brand-new character in a .txt script that isn't yet in the bitmap font, this tool automatically\r\n"
            "   rasterizes and appends it to the language's .fnt files (tracked in MBAACC_CN\\loctool_glyphs.json).\r\n"
            "6. Click 'Restore File' or 'Revert Orig.' anytime to roll back cleanly to the original mod/stock file.\r\n"
        },

        // ==================== 3: 한국어 ====================
        {
            "MBAACC 현지화 편집 도구 (게임 폴더 직접 수정 · 텍스트 + 이미지)", "미저장",
            "  텍스트 직접 수정  ", "  현지화 이미지 수정 (내보내기/교체)  ",
            "UI 언어:", "사용 안내 (F1)", "게임 폴더:", "찾아보기...", "새로고침",
            "모드:", "파일:", "왼쪽 참고:", "오른쪽 수정:", "검색:",
            "수정됨만", "경고만", "저장 적용 (Ctrl+S)", "변경 취소", "원본 복원",
            "CSV 내보내기", "모드 CSV", "CSV 가져오기",
            "상태", "키(Key)", "왼쪽 원문 참고", "오른쪽 번역문",
            "OK", "*수정", "경고", "*경고", "오류!", "*오류!",
            "왼쪽 원문 참고 (읽기 전용)", "오른쪽 번역문 (편집 가능)",
            "이전 (Alt+↑)", "다음 (Alt+↓)", "줄바꿈", "왼쪽 복사", "항목 복원",
            "모드:", "전체 모드 (all)",
            "왼쪽 이미지:", "오른쪽 이미지:", "필터:", "교체됨만",
            "이미지 내보내기", "일괄 내보내기", "이미지 교체", "일괄 교체", "원본 복원",
            "상태", "모드", "상대 경로", "형식", "크기",
            "원본", "교체됨", "왼쪽 참고 이미지", "오른쪽 현지화 이미지",
            "모드가 설치된 Steam 게임 폴더를 직접 수정합니다. 저장/교체 시 원본 백업 및 manifest/active.json 자동 재서명.",
            "히로인 십이궁편 (Heroine 12)", "비주얼 노벨 (VN)", "드라마 CD & 라디오",
            "보스 러시 스크립트", "MBAC 아케이드 스크립트", "Re-ACT 아케이드 / 엔딩 / 승리 대사",
            "VS 통합 승리 대사", "AACC 본편 스토리", "커맨드 리스트 (기술명)",
            "메뉴 설명 & 트레이닝 (.ini)", "스페셜 & 갤러리 카탈로그",
            {"일본어 (jpn)", "중국어 (zh)", "영어 (eng)", "한국어 (kor)", "러시아어 (rus)", "프랑스어 (fra)", "스페인어 (spa)"},
            "줄", "자", "폭", "세로선|", "(읽기전용)", "전체", "표시", "수정", "경고",
            "왼쪽", "오른쪽", "선택 없음",
            "참고 언어용 독립 이미지 없음 (원본 팩 이미지 사용)", "디코드 실패",
            "모드가 설치된 게임 폴더를 찾지 못했습니다. 상단 '찾아보기...'에서 게임 폴더(MBAACC_CN 포함)를 선택하세요.",
            "안내", "주의", "오류", "확인", "MBAACC 현지화 편집 도구 안내",
            "저장되지 않은 수정 사항이 있습니다. 게임에 저장하고 적용할까요?",
            "현재 파일의 저장되지 않은 변경 사항을 모두 취소할까요?",
            "현재 대상 파일은 편집할 수 없습니다.",
            "저장할 변경 사항이 없습니다.",
            "게임에 직접 저장하고 manifest / active.json을 재서명했습니다 (실행 즉시 반영): ",
            "CSV 내보내기 완료 (UTF-8 BOM):\n",
            "모드 전체 CSV 내보내기 완료:\n",
            "여러 파일이 포함된 CSV입니다. 게임 폴더에 바로 저장하고 재서명할까요?",
            "일괄 CSV 저장 및 재서명 완료!",
            "CSV 변경 사항을 편집 영역에 적용할까요? (적용 후 Ctrl+S로 저장)",
            "적용할 변경 사항이 없습니다.",
            "모드가 설치된 MBAACC 게임 폴더(또는 MBAACC_CN 폴더) 선택",
            "선택한 폴더에 MBAACC_CN\\active.json 과 releases 가 없습니다.",
            "이미지 내보내기 완료:\n",
            "일괄 내보낼 대상 폴더 선택",
            ".dds 텍스처를 투명 .png로 변환해 내보낼까요? (가져오기 시 원본 DDS 자동 재인코딩)",
            "비교용 참고 이미지도 _ref_<언어> 폴더에 함께 내보낼까요?",
            "일괄 내보내기 완료!",
            "이미지 교체 완료! 원본 백업 및 manifest.json / active.json 자동 재서명 완료.",
            "수정한 이미지 폴더 선택 (상대 경로 구조 유지)",
            "일괄 교체 완료!",
            "이 파일의 원본 백업이 없습니다.",
            "원본 이미지로 복원하고 재서명할까요?",
            "원본 이미지 복원 및 재서명 완료.",
            "이 텍스트 파일을 원본으로 복원하고 재서명할까요?",
            "원본 텍스트 파일 복원 및 재서명 완료.",
            "[크기 변경 주의] ",
            "대상 언어에 파일이 없습니다 (참고 전용)",
            "대상 언어는 읽기 전용입니다",
            "검증 통과", "[오류]", "[경고]",
            "탭(\\t) 포함", "금지 제어문자(\\, <, >, ■) 포함", "최대 줄 수 초과",
            "줄 폭 초과", "최대 줄 수 초과 예상", "글자 수가 깁니다",
            "세로선(|) 개수가 일본어 원문과 불일치", "루비 괄호 <> 불일치", "명시적 줄바꿈이 많음",
            "기본 3줄 상자 초과", "cuts UTF-8 바이트 오프셋 오류", "cuts 정지 오프셋 포함",
            "100자 상한 초과", "100자 상한 근접", "전각 ASCII 금지", "앞뒤 불필요한 공백",
            "3줄 자막 상한 초과", "표시 시간 초과 가능", "60Hz 표시 글자 수 상한 초과",
            "라디오 댓글은 한 줄만 허용", "댓글이 깁니다", "자리표시자 {} 개수 불일치",
            {
                "[십이궁] 일반 줄바꿈(\\n), 3줄 이하 권장. cuts 오프셋 주의.",
                "[VN] Enter는 저장 시 \\u2028 자동 변환. 세로선 | 개수 일치 필수!",
                "[VN UI/제목] 괄호와 자리표시자 유지.",
                "[드라마/라디오] 100자·3줄 이하, 전각 ASCII 금지, 60Hz 속도 제한.",
                "[라디오 댓글] 한 줄 전용.",
                "[아케이드/BossRush/본편] 최대 3줄, \\ < > ■ 금지. 미수록 글자는 .fnt에 자동 추가!",
                "[승리 대사 WIN] 최대 4줄. 일반 \\n 입력 시 저장 때 ■ 자동 변환.",
                "[Re-ACT 엔딩] 최대 3줄. \\ < > ■ 금지.",
                "[메뉴/INI/기술명/갤러리] {} 자리표시자와 문자 그대로의 \\n 유지."
            },
            "================ MBAACC 현지화 편집 도구 안내 ================\r\n\r\n"
            "[소스 저장소·Python 불필요 — 모드가 설치된 Steam 게임 폴더를 직접 수정]\r\n"
            "1. 상단 '게임 폴더'에서 MBAACC 게임 폴더(또는 MBAACC_CN)를 선택하세요.\r\n"
            "2. 저장 전 실행 중인 MBAA.exe를 종료하세요.\r\n"
            "3. 11개 텍스트 카테고리 전체와 로컬라이즈 이미지를 직접 수정 후 Ctrl+S로 저장하면\r\n"
            "   원본 자동 백업(MBAACC_CN\\backups\\) 및 manifest.json / active.json 재서명이 완료되어 즉시 게임에 반영됩니다.\r\n"
            "4. .txt에 폰트 미수록 글자를 입력하면 해당 언어 .fnt에 자동으로 글리프를 추가합니다.\r\n"
        },

        // ==================== 4: Русский ====================
        {
            "Редактор локализации MBAACC (Папка игры · Текст + Изображения)", "Не сохр.",
            "  Редактор текста  ", "  Локализованные изображения (Экспорт / Замена)  ",
            "Язык UI:", "Справка (F1)", "Папка игры:", "Обзор...", "Обновить",
            "Режим:", "Файл:", "Слева:", "Справа:", "Поиск:",
            "Изм.", "Пред.", "Сохр. (Ctrl+S)", "Сброс", "Вернуть файл",
            "CSV файла", "CSV режима", "Импорт CSV",
            "Статус", "Ключ", "Оригинал (слева)", "Перевод (справа)",
            "OK", "*Изм", "Пред", "*Пред", "Ош!", "*Ош!",
            "Оригинал слева (только чтение)", "Перевод справа (редактирование)",
            "Пред. (Alt+↑)", "След. (Alt+↓)", "Перенос", "Коп. слева", "Сброс строки",
            "Режим:", "Все режимы (all)",
            "Слева:", "Справа:", "Фильтр:", "Заменённые",
            "Экспорт", "Пакетный экспорт", "Заменить", "Пакетная замена", "Вернуть ориг.",
            "Статус", "Режим", "Относительный путь", "Тип", "Размер",
            "Ориг.", "Заменён", "Оригинал слева", "Локализованное изображение справа",
            "Редактирует папку игры MBAACC_CN напрямую: бэкапы, переподпись manifest/active.json и авто-патчинг .fnt.",
            "Heroine 12 (Двенадцать дворцов)", "Визуальная новелла (VN)", "Drama CD и Радио",
            "Скрипты Boss Rush", "Скрипты аркады MBAC", "Re-ACT Аркада / Концовки / Победы",
            "Объединённые реплики VS", "AACC Основной сюжет", "Списки приёмов (Command List)",
            "Меню и тренировка (.ini)", "Каталоги Special и Галереи",
            {"Японский (jpn)", "Китайский (zh)", "Английский (eng)", "Корейский (kor)", "Русский (rus)", "Французский (fra)", "Испанский (spa)"},
            "стр.", "симв.", "шир.", "черт|", "(только чтение)", "Всего", "Показано", "Изм.", "Предупр.",
            "Слева", "Справа", "Ничего не выбрано",
            "Нет отдельной картинки для языка-оригинала (используется оригинал из .p)", "Ошибка декодирования",
            "Папка игры с модом не найдена. Нажмите «Обзор...» сверху и выберите папку игры (с MBAACC_CN).",
            "Инфо", "Внимание", "Ошибка", "Подтверждение", "MBAACC — Справка редактора локализации",
            "Есть несохранённые изменения. Сохранить прямо в игру перед продолжением?",
            "Отменить все несохранённые изменения в текущем файле?",
            "Текущий целевой файл недоступен для редактирования.",
            "Нет изменений для сохранения.",
            "Сохранено напрямую в игру, manifest / active.json переподписаны (работает сразу): ",
            "CSV экспортирован (UTF-8 BOM):\n",
            "CSV всего режима экспортирован:\n",
            "Обнаружен CSV для нескольких файлов. Записать изменения напрямую в игру и переподписать?",
            "Пакетный импорт CSV завершён и переподписан.",
            "Применить изменения из CSV в редактор? (Затем Ctrl+S для сохранения)",
            "Изменений для применения не найдено.",
            "Выберите папку установленной игры MBAACC (или подпапку MBAACC_CN)",
            "В выбранной папке не найдены MBAACC_CN\\active.json и releases.",
            "Изображение экспортировано:\n",
            "Выберите папку для пакетного экспорта изображений",
            "Декодировать .dds в прозрачный .png при экспорте?\n(При импорте авто-кодируется обратно в DDS)",
            "Также экспортировать оригиналы в _ref_<язык> для сверки?",
            "Пакетный экспорт завершён.",
            "Изображение заменено! Резервная копия создана, manifest.json и active.json переподписаны.",
            "Выберите папку с исправленными изображениями (сохраняя структуру подпапок)",
            "Пакетная замена завершена.",
            "Резервная копия для этого файла не найдена.",
            "Восстановить исходное изображение и переподписать пакет?",
            "Оригинал восстановлен, манифест переподписан.",
            "Восстановить исходный текстовый файл и переподписать пакет?",
            "Исходный текстовый файл восстановлен и переподписан.",
            "[Размер изменён] ",
            "Нет файла для целевого языка (только просмотр)",
            "Целевой язык только для чтения",
            "Проверка ОК", "[Ош]", "[Пред]",
            "Содержит табуляцию \\t", "Запрещённый спецсимвол (\\, <, >, ■)", "Превышен лимит строк",
            "Строка шире окна", "Возможен перебор строк", "Текст слишком длинный",
            "Число черт | не совпадает с японским", "Непарные скобки руби <>", "Много явных переносов",
            "Больше стандартных 3 строк", "Смещение cuts вне границ UTF-8", "Есть паузы cuts — сохраняйте длину",
            "Превышен лимит 100 симв. Drama", "Близко к лимиту 100 симв.", "Полноширинная ASCII запрещена", "Лишние пробелы по краям",
            "Больше 3 строк субтитров", "Возможен перебор по длительности", "Превышен лимит скорости 60 Гц",
            "Комментарий радио — строго 1 строка", "Комментарий слишком длинный", "Несовпадение числа {}",
            {
                "[Heroine 12] Явные \\n (<=3 строк). Следите за смещениями cuts.",
                "[VN] Enter сохраняется как \\u2028; число '|' должно совпадать с японским!",
                "[VN UI/Заголовки] Сохраняйте парность скобок и {}.",
                "[Drama/Radio] <=100 симв., <=3 строк, без полноширинной ASCII, лимит 60 Гц.",
                "[Комментарии радио] Строго одна строка.",
                "[Аркада/BossRush/Сюжет] До 3 строк, запрещены \\ < > ■. Новые символы авто-добавляются в .fnt!",
                "[Победные фразы WIN] До 4 строк. Используйте \\n (сохраняется как ■).",
                "[Концовки Re-ACT] До 3 строк. Запрещены \\ < > ■.",
                "[Меню/INI/Приёмы/Галерея] Сохраняйте {} и буквальные \\n."
            },
            "================ Справка редактора локализации MBAACC ================\r\n\r\n"
            "[БЕЗ ИСХОДНИКОВ И PYTHON — ПРЯМОЕ РЕДАКТИРОВАНИЕ ПАПКИ ИГРЫ]\r\n"
            "1. Выберите сверху папку игры Steam (с MBAA.exe и MBAACC_CN) или саму папку MBAACC_CN.\r\n"
            "2. Закройте MBAA.exe перед сохранением.\r\n"
            "3. Редактируются все 11 категорий текста и все локализованные изображения. Ctrl+S создаёт резервную копию\r\n"
            "   в MBAACC_CN\\backups\\ и переподписывает manifest.json / active.json — изменения сразу видны в игре!\r\n"
            "4. Новые символы в .txt автоматически растеризуются и добавляются в .fnt шрифты.\r\n"
        },

        // ==================== 5: Français ====================
        {
            "Outil de localisation MBAACC (Dossier jeu direct · Textes + Images)", "Non enr.",
            "  Édition de textes  ", "  Images localisées (Exporter / Remplacer)  ",
            "Langue UI:", "Guide (F1)", "Dossier jeu:", "Parcourir...", "Actual.",
            "Mode:", "Fichier:", "Gauche:", "Droite:", "Rech.:",
            "Modifiés", "Alertes", "Enreg. (Ctrl+S)", "Annuler", "Restaurer",
            "CSV fichier", "CSV mode", "Importer CSV",
            "État", "Clé", "Référence (gauche)", "Traduction (droite)",
            "OK", "*Mod", "Alerte", "*Alerte", "Err!", "*Err!",
            "Référence gauche (lecture seule)", "Cible droite (éditable)",
            "Préc. (Alt+↑)", "Suiv. (Alt+↓)", "Saut ligne", "Copier G.", "Rétablir",
            "Mode:", "Tous les modes (all)",
            "Img gauche:", "Img droite:", "Filtre:", "Remplacées",
            "Exporter img", "Export lot", "Remplacer img", "Import lot", "Restaurer orig.",
            "État", "Mode", "Chemin relatif de l'image", "Ext", "Taille",
            "Orig.", "Rempl.", "Image de référence (gauche)", "Image localisée (droite)",
            "Modifie directement votre dossier Steam MBAACC_CN — sauvegardes auto et re-signature manifest/active.json.",
            "Heroine 12 (Douze Palais)", "Visual Novel (VN)", "Drama CD & Radio",
            "Scripts Boss Rush", "Scripts Arcade MBAC", "Re-ACT Arcade / Fins / Victoires",
            "Phrases de victoire VS", "AACC Histoire de base", "Listes de coups (Command List)",
            "Menus & Entraînement (.ini)", "Catalogues Spécial & Galerie",
            {"Japonais (jpn)", "Chinois (zh)", "Anglais (eng)", "Coréen (kor)", "Russe (rus)", "Français (fra)", "Espagnol (spa)"},
            "lignes", "car.", "larg.", "barres|", "(Lecture seule)", "Total", "Affichés", "Modifiés", "Alertes",
            "Gauche", "Droite", "Aucune sélection",
            "Aucune image dédiée pour la référence (ressource d'origine utilisée)", "Échec décodage",
            "Dossier du jeu moddé introuvable. Cliquez sur « Parcourir... » en haut pour choisir le dossier du jeu.",
            "Info", "Attention", "Erreur", "Confirmation", "MBAACC — Guide de localisation directe",
            "Des modifications ne sont pas enregistrées. Enregistrer directement dans le jeu ?",
            "Annuler toutes les modifications non enregistrées du fichier courant ?",
            "Le fichier cible actuel n'est pas éditable.",
            "Aucune modification à enregistrer.",
            "Enregistré dans le jeu et manifest / active.json re-signés (effet immédiat) : ",
            "CSV exporté (UTF-8 BOM) :\n",
            "CSV complet du mode exporté :\n",
            "CSV multi-fichiers détecté. Écrire directement dans le jeu et re-signer ?",
            "Import CSV par lot enregistré et re-signé.",
            "Appliquer les changements du CSV dans l'éditeur ? (Ctrl+S ensuite pour enregistrer)",
            "Aucune modification détectée dans le CSV.",
            "Sélectionner votre dossier Steam MBAACC (ou son sous-dossier MBAACC_CN)",
            "Le dossier choisi ne contient pas MBAACC_CN\\active.json et releases.",
            "Image exportée vers :\n",
            "Choisir le dossier de destination pour l'export par lot",
            "Décoder les .dds en .png transparent à l'export ?\n(Ré-encodage DDS auto à l'import)",
            "Exporter aussi les images de référence dans _ref_<langue> ?",
            "Export par lot terminé.",
            "Image remplacée ! Sauvegarde originale créée et manifest.json / active.json re-signés.",
            "Choisir le dossier contenant les images modifiées",
            "Remplacement par lot terminé.",
            "Aucune sauvegarde originale trouvée pour ce fichier.",
            "Restaurer l'image d'origine et re-signer ?",
            "Image d'origine restaurée et pack re-signé.",
            "Restaurer ce fichier texte à son état d'origine et re-signer ?",
            "Fichier texte d'origine restauré et pack re-signé.",
            "[Changement de taille] ",
            "Pas de fichier pour la langue cible (consultation seule)",
            "La langue cible est en lecture seule",
            "Valide", "[Err]", "[Alerte]",
            "Contient une tabulation \\t", "Caractère interdit (\\, <, >, ■)", "Dépasse le max de lignes",
            "Ligne trop large", "Risque de dépasser le max de lignes", "Texte long",
            "Nombre de '|' différent du japonais", "Balises ruby <> non appariées", "Beaucoup de sauts manuels",
            "Dépasse la boîte de 3 lignes", "Offset UTF-8 cuts invalide", "Contient des pauses cuts",
            "Dépasse 100 car. (Drama)", "Proche de 100 car.", "ASCII pleine chasse interdit", "Espaces en début/fin",
            "Dépasse 3 lignes", "Risque de dépasser la durée", "Dépasse la limite 60 Hz",
            "Commentaire radio : 1 ligne uniquement", "Commentaire long", "Nombre de {} différent",
            {
                "[Heroine 12] Retours explicites \\n (<=3 lignes). Attention aux offsets cuts.",
                "[VN] Entrée = \\u2028 à la sauvegarde ; nombre de '|' identique au japonais.",
                "[VN UI/Titres] Préservez crochets et {}.",
                "[Drama/Radio] <=100 car., <=3 lignes, sans ASCII pleine chasse, cadence 60 Hz.",
                "[Commentaires radio] Une seule ligne.",
                "[Arcade/BossRush/Histoire] Max 3 lignes, interdits : \\ < > ■. Nouveaux glyphes ajoutés auto au .fnt !",
                "[Victoires WIN] Max 4 lignes. Saisissez \\n (converti en ■ à la sauvegarde).",
                "[Fins Re-ACT] Max 3 lignes. Interdits : \\ < > ■.",
                "[Menus/INI/Coups/Galerie] Gardez {} et les \\n littéraux."
            },
            "================ Guide de l'outil de localisation MBAACC ================\r\n\r\n"
            "[SANS DÉPÔT SOURCE · SANS PYTHON · MODIFIE DIRECTEMENT VOTRE DOSSIER DE JEU]\r\n"
            "1. Sélectionnez votre dossier Steam MBAACC (ou MBAACC_CN) en haut.\r\n"
            "2. Fermez MBAA.exe avant d'enregistrer.\r\n"
            "3. Modifiez directement les 11 catégories de textes et toutes les images. Ctrl+S crée une sauvegarde\r\n"
            "   dans MBAACC_CN\\backups\\ et re-signe manifest.json / active.json : effet immédiat au lancement !\r\n"
            "4. Tout nouveau caractère saisi dans un .txt est automatiquement ajouté à la police bitmap .fnt.\r\n"
        },

        // ==================== 6: Español ====================
        {
            "Herramienta de localización MBAACC (Carpeta juego · Texto + Imágenes)", "Sin guardar",
            "  Editor de texto  ", "  Imágenes localizadas (Exportar / Reemplazar)  ",
            "Idioma UI:", "Guía (F1)", "Carpeta juego:", "Examinar...", "Recargar",
            "Modo:", "Archivo:", "Izq.:", "Der.:", "Buscar:",
            "Modif.", "Alertas", "Guardar (Ctrl+S)", "Descartar", "Restaurar",
            "CSV archivo", "CSV modo", "Importar CSV",
            "Estado", "Clave", "Referencia (izq.)", "Traducción (der.)",
            "OK", "*Mod", "Aviso", "*Aviso", "Err!", "*Err!",
            "Referencia izquierda (solo lectura)", "Traducción derecha (editable)",
            "Ant. (Alt+↑)", "Sig. (Alt+↓)", "Salto línea", "Copiar izq.", "Restaurar",
            "Modo:", "Todos los modos (all)",
            "Img izq.:", "Img der.:", "Filtro:", "Reemplazadas",
            "Exportar img", "Exportar lote", "Reemplazar img", "Reemplazar lote", "Restaurar orig.",
            "Estado", "Modo", "Ruta relativa de imagen", "Ext", "Tamaño",
            "Orig.", "Reempl.", "Imagen de referencia (izq.)", "Imagen localizada (der.)",
            "Edita directamente tu carpeta de Steam MBAACC_CN — copias de seguridad y firma automática de manifest/active.json.",
            "Heroine 12 (Doce Palacios)", "Novela Visual (VN)", "Drama CD y Radio",
            "Guiones Boss Rush", "Guiones Arcade MBAC", "Re-ACT Arcade / Finales / Victorias",
            "Frases de victoria VS", "AACC Historia base", "Listas de movimientos",
            "Menús y Entrenamiento (.ini)", "Catálogos Especial y Galería",
            {"Japonés (jpn)", "Chino (zh)", "Inglés (eng)", "Coreano (kor)", "Ruso (rus)", "Francés (fra)", "Español (spa)"},
            "lín.", "car.", "ancho", "barras|", "(Solo lectura)", "Total", "Mostrados", "Modif.", "Alertas",
            "Izquierda", "Derecha", "Sin selección",
            "Sin imagen separada para referencia (usa recurso original)", "Error al decodificar",
            "No se detectó la carpeta del juego con mod. Pulse 'Examinar...' arriba y elija su carpeta de MBAACC.",
            "Aviso", "Atención", "Error", "Confirmar", "MBAACC — Guía de localización directa",
            "Hay cambios sin guardar. ¿Guardar directamente en el juego antes de continuar?",
            "¿Descartar todos los cambios sin guardar de este archivo?",
            "El archivo destino actual no es editable.",
            "No hay cambios para guardar.",
            "Guardado directamente en el juego y manifest / active.json firmados (efecto inmediato): ",
            "CSV exportado (UTF-8 BOM):\n",
            "CSV completo del modo exportado:\n",
            "Se detectó un CSV multi-archivo. ¿Guardar todos los cambios directamente en el juego y firmar?",
            "Importación CSV por lote guardada y firmada.",
            "¿Aplicar cambios del CSV al editor? (Luego Ctrl+S para guardar)",
            "No se detectaron cambios en el CSV.",
            "Seleccionar tu carpeta de Steam MBAACC (o su subcarpeta MBAACC_CN)",
            "La carpeta elegida no contiene MBAACC_CN\\active.json y releases.",
            "Imagen exportada a:\n",
            "Seleccionar carpeta destino para exportación por lote",
            "¿Decodificar .dds como .png transparente al exportar?\n(Al importar se reconvierte a DDS)",
            "¿Exportar también las imágenes de referencia en _ref_<idioma>?",
            "Exportación por lote completada.",
            "¡Imagen reemplazada! Copia original guardada y manifest.json / active.json firmados.",
            "Seleccionar carpeta con imágenes editadas",
            "Reemplazo por lote completado.",
            "No se encontró copia original para este archivo.",
            "¿Restaurar la imagen original y firmar de nuevo?",
            "Imagen original restaurada y paquete firmado.",
            "¿Restaurar este archivo de texto a su versión original y firmar de nuevo?",
            "Archivo de texto original restaurado y paquete firmado.",
            "[Cambio de tamaño] ",
            "No hay archivo para el idioma destino (solo consulta)",
            "El idioma destino es de solo lectura",
            "Correcto", "[Err]", "[Aviso]",
            "Contiene tabulación \\t", "Carácter prohibido (\\, <, >, ■)", "Supera el máximo de líneas",
            "Línea demasiado ancha", "Puede superar el límite de líneas", "Texto largo",
            "Cantidad de '|' distinta al japonés", "Etiquetas ruby <> sin pareja", "Muchos saltos explícitos",
            "Supera el cuadro de 3 líneas", "Offset UTF-8 cuts inválido", "Tiene pausas cuts",
            "Supera 100 car. (Drama)", "Cerca de 100 car.", "ASCII ancho completo prohibido", "Espacios al inicio/final",
            "Supera 3 líneas", "Puede superar la duración", "Supera límite 60 Hz",
            "Comentario de radio: solo 1 línea", "Comentario largo", "Cantidad de {} no coincide",
            {
                "[Heroine 12] Saltos \\n explícitos (<=3 líneas). Revise offsets cuts.",
                "[VN] Enter se guarda como \\u2028; nunca cambie el número de '|'.",
                "[VN UI/Títulos] Mantenga corchetes y {}.",
                "[Drama/Radio] <=100 car., <=3 líneas, sin ASCII ancho completo, ritmo 60 Hz.",
                "[Comentarios radio] Solo una línea.",
                "[Arcade/BossRush/Historia] Max 3 líneas, prohibidos: \\ < > ■. ¡Nuevos caracteres se añaden auto al .fnt!",
                "[Victorias WIN] Max 4 líneas. Use \\n (se convierte a ■ al guardar).",
                "[Finales Re-ACT] Max 3 líneas. Prohibidos: \\ < > ■.",
                "[Menús/INI/Movimientos/Galería] Conserve {} y los \\n literales."
            },
            "================ Guía de la herramienta de localización MBAACC ================\r\n\r\n"
            "[SIN REPOSITORIO NI PYTHON — EDITA DIRECTAMENTE TU CARPETA DEL JUEGO]\r\n"
            "1. Elija arriba su carpeta de Steam MBAACC (o MBAACC_CN).\r\n"
            "2. Cierre MBAA.exe antes de guardar.\r\n"
            "3. Edite las 11 categorías de texto y todas las imágenes. Ctrl+S guarda copia en MBAACC_CN\\backups\\\r\n"
            "   y vuelve a firmar manifest.json / active.json: ¡los cambios aparecen de inmediato al abrir el juego!\r\n"
            "4. Cualquier carácter nuevo en .txt se rasteriza y añade automáticamente a las fuentes .fnt.\r\n"
        }
    };
    int idx = static_cast<int>(lang);
    if (idx < 0 || idx >= static_cast<int>(UiLang::Count)) idx = static_cast<int>(UiLang::Eng);
    return kTable[idx];
}

inline const char* localizedModeName(const std::string& modeId, UiLang ui) {
    const auto& s = getUiStrings(ui);
    if (modeId == "heroine12") return s.modeHeroine12;
    if (modeId == "vn") return s.modeVn;
    if (modeId == "drama") return s.modeDrama;
    if (modeId == "boss_rush") return s.modeBossRush;
    if (modeId == "mbac") return s.modeMbac;
    if (modeId == "react") return s.modeReact;
    if (modeId == "vs") return s.modeVs;
    if (modeId == "base_story") return s.modeBaseStory;
    if (modeId == "base_moves") return s.modeBaseMoves;
    if (modeId == "base_ini") return s.modeBaseIni;
    if (modeId == "special") return s.modeSpecial;
    return modeId.c_str();
}

inline std::string localizedFileName(const std::string& modeId,
                                     const std::string& fileId,
                                     const std::string& defaultName,
                                     UiLang ui) {
    if (ui == UiLang::Zh) {
        if (modeId == "heroine12") {
            if (fileId == "manifest") return "界面与目录 (manifest.json)";
            if (fileId.rfind("ch", 0) == 0 && fileId.size() > 2) return "第 " + fileId.substr(2) + " 话 (" + fileId.substr(2) + ".json)";
        }
        if (modeId == "vn") {
            if (fileId == "story") return "正篇剧情 / 选项 / 标题 (story.json)";
            if (fileId == "text") return "剧情覆写文本 (text.json)";
            if (fileId == "prologue") return "序章剧情 (prologue/story.json)";
            if (fileId == "ui") return "界面 / 角色名 / 职员表 (ui.json)";
        }
        if (modeId == "drama") {
            if (fileId == "drama_menu") return "菜单标签与提示 (drama_menu.json)";
            if (fileId == "library") return "专辑 / 章节 / 角色目录 (library.json)";
            if (fileId.rfind("ladies_", 0) == 0) return "水中的女士们 第" + fileId.substr(7) + "轨";
            if (fileId.rfind("pyramid_", 0) == 0) return "小巷子金字塔之夜 第" + fileId.substr(8) + "轨";
            if (fileId.rfind("radio_", 0) == 0) return "小巷子广播 第" + fileId.substr(6) + "回 (字幕+弹幕)";
        }
    }
    return defaultName;
}

} // namespace loctool
