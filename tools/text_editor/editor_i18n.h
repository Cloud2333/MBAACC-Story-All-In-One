#pragma once

// 7-language UI string table, registry language persistence, and localized mode/file labels.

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
    // Window & top bar
    const char* appTitle;
    const char* unsavedTag;
    const char* tabText;
    const char* tabImage;
    const char* lblUiLang;
    const char* btnGuide;
    const char* btnPickRepo;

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
    const char* lblRelease;
    const char* btnPickRelease;
    const char* btnReload;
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

    // Mode names (7)
    const char* modeHeroine12;
    const char* modeVn;
    const char* modeDrama;
    const char* modeBossRush;
    const char* modeMbac;
    const char* modeReact;
    const char* modeBase;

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
    const char* repoNotFound;
    const char* releaseNotFound;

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
    const char* msgPickRepoTitle;
    const char* msgInvalidRepo;
    const char* msgPickRelTitle;
    const char* msgInvalidRel;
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
            "MBAACC 多语言本地化矫正器 (文本 + 图片)", "未保存",
            "  文本多语言矫正  ", "  本地化图片矫正 (导出/导回替换)  ",
            "UI语言:", "换行/图片规范 (F1)", "源码目录...",
            "模式:", "文件:", "左侧参考:", "右侧矫正:", "搜索:",
            "仅已修改", "仅告警", "保存 (Ctrl+S)", "放弃全部",
            "导出CSV", "整模式CSV", "导入CSV",
            "状态", "条目 Key", "左侧参考原文", "右侧目标译文",
            "OK", "*已改", "警", "*警", "错!", "*错!",
            "左侧参考原文 (只读)", "右侧目标译文 (可编辑)",
            "上一条 (Alt+↑)", "下一条 (Alt+↓)", "插入换行", "复制左侧", "恢复本条",
            "资源包:", "浏览...", "刷新", "模式:", "全部模式 (all)",
            "左图参考:", "右图目标:", "筛选:", "仅已替换",
            "导出当前图", "批量导出", "导回替换", "批量导回", "恢复原图",
            "状态", "模式", "本地化图片相对路径", "格式", "大小",
            "原版", "已替换", "左侧参考原图", "右侧目标本地化图",
            "DDS 自动转透明 PNG 导出；导回自动按原格式编码并重签 manifest / active.json。",
            "十二宫模式 (Heroine 12)", "视觉小说模式 (VN)", "广播剧与电台 (Drama & Radio)",
            "Boss Rush 模式 (137条)", "MBAC 街机模式", "Re-ACT 街机 / 结局 / 胜利台词",
            "AACC 本体剧情 / E-Boss / 系统UI",
            {"日语 (jpn)", "简体中文 (zh)", "英语 (eng)", "韩语 (kor)", "俄语 (rus)", "法语 (fra)", "西语 (spa)"},
            "行", "字", "宽", "竖线|", "(只读)", "共", "显示", "已改", "告警",
            "左侧", "右侧", "未选中条目",
            "参考语言无对应独立覆写图（使用游戏原版包内图）", "解码失败",
            "未自动检测到源码目录 (source/content)，请点击右上角「选择源码目录...」",
            "未找到游戏资源包 (需要 active.json 与 releases 目录)，请点击「浏览...」",
            "提示", "注意", "错误", "确认", "MBAACC 多语言换行与本地化图片替换规范",
            "当前文件有未保存的修改，是否先保存？",
            "确定放弃当前文件的全部未保存修改吗？",
            "当前目标语言为只读参考源或文件不存在，无法直接保存。",
            "当前没有需要保存的修改。",
            "已保存修改（文本修改需运行 build.cmd 重编生效）: ",
            "CSV 导出成功（UTF-8 BOM，可直接用 Excel / WPS 打开校对 target_text 列后再导回）：\n",
            "整模式 CSV 合并导出成功：\n",
            "检测到跨文件整模式 CSV，确认直接写入这些源文件吗？",
            "批量导回完成！",
            "是否将 CSV 中的变更应用到编辑区？（应用后可按 Ctrl+S 保存）",
            "没有检测到可应用的文本变更。",
            "选择 MBAACC_CN 源码根目录（包含 source\\content）",
            "所选目录不包含 source\\content 与 source\\data。",
            "选择游戏资源包目录（如 Steam 下的 MBAACC_CN 或 .build\\stage\\v2_release）",
            "所选目录不含 active.json 与 releases 目录。",
            "图片已导出到：\n",
            "选择批量导出本地化图片的目标文件夹",
            "是否将 .dds 游戏贴图自动解码为带透明通道的 .png 导出？（推荐：PS/GIMP 可直接修图，导回自动转回原 DDS）",
            "是否同时在 _ref_<参考语言> 子目录导出对应参考原图以便对照修图？",
            "批量导出完成！",
            "图片替换成功！已自动重签 manifest.json 与 active.json，并备份原图与写入持久化覆盖。",
            "选择包含修好图片的文件夹（保持导出时的相对目录结构，PNG/原格式均可）",
            "批量导回替换完成！",
            "该图片尚无备份记录（尚未通过本工具替换过）。",
            "确定恢复该图片的原始版本并移除持久化覆盖吗？",
            "已恢复原图并重签资源包。",
            "[尺寸提醒] ",
            "该文件在目标语言下无独立可编辑文件（仅展示参考文本）",
            "目标语言为只读参考源（不可直接覆写）",
            "校验通过", "[错]", "[警]",
            "含制表符\\t", "含禁止控制符(\\, <, >, ■)", "超出框行数上限",
            "手动换行单行超宽", "自动折行预计超出行数上限", "字数偏长，请留意行数上限",
            "竖线|数量与日语不一致", "注音尖括号<>未成对", "显式换行较多",
            "超过常见3行框", "cuts 字节偏移越界或落入 UTF-8 字符内部", "含 cuts 停顿偏移，改字长请留意停顿点",
            "超出广播剧100字符上限", "接近100字符上限", "含全角ASCII(禁止)", "首尾含多余空格",
            "超过3行字幕上限", "可能超出逐字显示时长", "超出逐字显示时长上限",
            "电台弹幕必须单行，不可换行", "弹幕偏长", "占位符{}数量不一致",
            {
                "【十二宫】使用标准换行(\\n)，通常≤3行；含 cuts 节点改字长请避免偏移越界。",
                "【视觉小说】编辑区回车自动存为 \\u2028；严禁增删竖线 |（须与日语同数），注音保持 <正文,注音>。",
                "【视觉小说 UI/卡片】普通短文本；保持尖括号/占位符配对。",
                "【广播剧/电台】构建时自动折行（≤3行），单条≤100字、禁全角ASCII、受时长逐字速度限制。",
                "【电台弹幕】单行短文本，不可换行。",
                "【街机/BossRush/剧情】构建时自动换行（≤3行，中文23全角字/行，多语604px）；禁用 \\ < > ■。",
                "【胜利台词 WIN】最多4行（中文17~18字/行，多语516px）；直接用回车(\\n)，切勿手打 ■。",
                "【Re-ACT 结局字幕】时间轴 XM 字幕，最多3行（中文24字/行，多语604px）；禁用 \\ < > ■。",
                "【菜单/UI/招式/库】保留 {} 占位符；INI/简介中的字面 \\n（两字符）请按原样保留。"
            },
            "================ MBAACC 多语言本地化换行与图片替换规范 ================\r\n\r\n"
            "【一、各模式换行规则】\r\n"
            "1. Boss Rush / MBAC / Re-ACT 街机 / AACC 本体剧情（MD / XM）\r\n"
            "   - 构建时自动按字宽/像素宽换行，通常直接写一整段即可；需刻意分段时按回车插入普通 \\n。\r\n"
            "   - 上限：最多 3 行；中文 MD=46 半角单位(23 全角字)/行、XM=48 单位(24 字)/行；多语言 604px（末行 580px）。\r\n"
            "   - 严禁输入：\\ 、< 、> 、■ 、Tab(\\t)。\r\n\r\n"
            "2. 胜利台词（Re-ACT WIN / E-Boss 胜利台词）\r\n"
            "   - 最多 4 行；中文 34~36 半角单位(17~18 全角字)/行；多语言 516px。\r\n"
            "   - 换行直接按回车(\\n)，构建器自动转为底层 ■，切勿手打 ■。\r\n\r\n"
            "3. Re-ACT 结局视频字幕（react_ending_*.json）\r\n"
            "   - 时间轴 XM 字幕，最多 3 行，建议简洁以免遮挡画面。\r\n\r\n"
            "4. 视觉小说模式（VN：vn_*.json）\r\n"
            "   - 竖线「|」控制分段/停顿/选项，每条数量必须与日语原文完全一致！\r\n"
            "   - 源文件换行用 \\u2028（不可写裸 \\n）；本工具已自动双向转换：编辑区直接按回车，保存自动写回 \\u2028。\r\n"
            "   - 注音 <正文,注音> 请保持尖括号与逗号成对完整。\r\n\r\n"
            "5. 十二宫模式（Heroine 12：ch01~ch13.json）\r\n"
            "   - 直接用普通换行(\\n)显式排版，通常 ≤ 3 行。\r\n"
            "   - 注意：全作 108 个节点含 cuts（UTF-8 字节停顿偏移），工具会标出告警，修改时请留意不要导致偏移越界。\r\n\r\n"
            "6. 广播剧与电台字幕（Drama CD & Radio）\r\n"
            "   - 构建器按 1/2/3 栏像素宽自动折行（拉丁/俄语 568/280/180px，视频 764/364px；中日韩 480/240/180px），一般无需手动换行。\r\n"
            "   - 硬限制：单条 ≤ 100 字符、禁全角 ASCII、首尾勿留空格、不得超出 60Hz 逐字显示时长。\r\n"
            "   - 电台弹幕（*.comments.json）必须单行，不可换行。\r\n\r\n"
            "7. 菜单 / UI / 专辑简介（menu.json、drama/library.json 等）\r\n"
            "   - 保留 {} 占位符（如 Ch. {}）以及简介里的字面 \\n（反斜杠+n 两字符）。\r\n\r\n"
            "【二、文本与 CSV 生效流程】\r\n"
            "   - 文本保存直接写入源码目录 UTF-8 JSON（支持导出/导回 UTF-8 BOM CSV），改完后运行 build.cmd 即可生效。\r\n\r\n"
            "【三、本地化图片导出与导回替换】\r\n"
            "   - 切到「本地化图片矫正」页签可左右预览日语与目标语言图片（透明棋盘格）。\r\n"
            "   - DDS 自动解码为透明 PNG 导出（支持单张/整模式批量）；导回 PNG/JPG/BMP/DDS 自动按原图格式与 Alpha 预乘方式重编码。\r\n"
            "   - 替换会自动写入持久化覆盖（source\\content\\art_overrides）并重签游戏资源包 manifest.json / rev / active.json，\r\n"
            "     开游戏立即生效；原图自动备份，可随时一键「恢复原图」。\r\n"
        },

        // ==================== 1: 日本語 ====================
        {
            "MBAACC 多言語ローカライズ校正ツール (テキスト + 画像)", "未保存",
            "  多言語テキスト校正  ", "  ローカライズ画像校正 (出力/差替)  ",
            "UI言語:", "改行・画像ガイド (F1)", "ソースフォルダ...",
            "モード:", "ファイル:", "左(参照):", "右(編集):", "検索:",
            "変更のみ", "警告のみ", "保存 (Ctrl+S)", "変更を破棄",
            "CSV出力(現在)", "CSV出力(モード)", "CSV取込",
            "状態", "キー", "左(参照原文)", "右(対象テキスト)",
            "OK", "*変更", "警告", "*警告", "エラー", "*エラー",
            "左側 参照原文 (読み取り専用)", "右側 編集テキスト",
            "前へ (Alt+↑)", "次へ (Alt+↓)", "改行挿入", "左をコピー", "元に戻す",
            "リリース:", "参照...", "更新", "モード:", "全モード (all)",
            "左(参照画像):", "右(対象画像):", "絞込:", "差替済のみ",
            "画像を出力", "モード一括出力", "画像を差替", "フォルダ一括差替", "原本へ戻す",
            "状態", "モード", "画像相対パス", "形式", "サイズ",
            "原本", "差替済", "左(参照原本画像)", "右(対象ローカライズ画像)",
            "DDSは透過PNGへ自動デコード出力。取込時は元のDDS/BMP形式へ自動変換しmanifest/active.jsonを再署名します。",
            "ヒロイン十二宮編 (Heroine 12)", "ビジュアルノベル (VN)", "ドラマCD＆ラジオ (Drama & Radio)",
            "ボスラッシュ (137件)", "MBAC アーケード", "Re-ACT アーケード / ED字幕 / 勝利台詞",
            "AACC 本編ストーリー / E-Boss / システムUI",
            {"日本語 (jpn)", "簡体字中国語 (zh)", "英語 (eng)", "韓国語 (kor)", "ロシア語 (rus)", "フランス語 (fra)", "スペイン語 (spa)"},
            "行", "文字", "幅", "縦線|", "(読取専用)", "合計", "表示", "変更", "警告",
            "左側", "右側", "未選択",
            "参照言語に独立画像なし（原作パック内画像を使用）", "デコード失敗",
            "ソースフォルダ (source/content) が見つかりません。右上の「ソースフォルダ...」から選択してください。",
            "リリースフォルダ (active.json / releases) が見つかりません。「参照...」から選択してください。",
            "情報", "注意", "エラー", "確認", "MBAACC 改行・画像差替ガイド",
            "未保存の変更があります。先に保存しますか？",
            "現在のファイルの未保存変更をすべて破棄しますか？",
            "対象言語は読み取り専用のため直接保存できません。",
            "保存する変更はありません。",
            "保存しました（ゲーム反映には build.cmd の再ビルドが必要です）: ",
            "CSV を出力しました（UTF-8 BOM 形式。Excel 等で target_text 列を編集後に取込可能）:\n",
            "モード一括 CSV を出力しました:\n",
            "複数ファイルを含む CSV です。ソースファイルへ直接反映しますか？",
            "一括 CSV 取込が完了しました。",
            "CSV の変更を編集エリアに適用しますか？（適用後 Ctrl+S で保存）",
            "適用可能な変更はありませんでした。",
            "MBAACC_CN ソースルートを選択 (source\\content を含むフォルダ)",
            "選択されたフォルダに source\\content と source\\data がありません。",
            "リリースフォルダを選択 (Steam の MBAACC_CN または .build\\stage\\v2_release)",
            "選択されたフォルダに active.json と releases がありません。",
            "画像を出力しました:\n",
            "ローカライズ画像の一括出力先フォルダを選択",
            ".dds テクスチャを透過 PNG として出力しますか？（推奨：Photoshop/GIMP で編集し、取込時に元の DDS へ自動変換）",
            "比較用に _ref_<参照言語> サブフォルダへ参照画像も一緒に出力しますか？",
            "一括出力が完了しました。",
            "画像を差し替え、manifest.json と active.json を自動再署名しました（原本バックアップ・永続オーバーライド保存済）。",
            "編集済み画像が入ったフォルダを選択（出力時の相対パス構造を維持）",
            "一括差替が完了しました。",
            "この画像のバックアップが見つかりません。",
            "原本画像へ戻し、永続オーバーライドを削除しますか？",
            "原本画像へ復元し、リリースを再署名しました。",
            "[サイズ変更注意] ",
            "このファイルは対象言語に独立した編集ファイルがありません（参照のみ）",
            "対象言語は読み取り専用参照ソースです",
            "検証OK", "[エラー]", "[警告]",
            "タブ文字\\tを含む", "禁止制御文字(\\, <, >, ■)を含む", "最大行数超過",
            "手動改行の行幅超過", "自動折返しが最大行数を超過する見込み", "文字数が長めです（行数上限に注意）",
            "縦線|の数が日本語原文と不一致", "ルビ括弧<>が不一致", "明示改行が多めです",
            "標準3行枠を超過", "cuts バイトオフセットが範囲外またはUTF-8文字途中", "cuts 途中停止あり（文字長変更に注意）",
            "100文字上限超過", "100文字上限に近い", "全角ASCII禁止", "先頭/末尾に余分な空白",
            "3行上限超過", "表示時間に対して文字数が多い可能性", "60Hz表示文字数上限超過",
            "ラジオ弾幕は1行のみ（改行禁止）", "弾幕が長めです", "プレースホルダ{}の数不一致",
            {
                "【十二宮】通常の改行(\\n)を使用（目安3行以内）。cuts 付きノードはバイト境界に注意。",
                "【VN】編集欄の改行は保存時に \\u2028 へ自動変換。縦線 | の数は日本語原文と完全一致必須。",
                "【VN UI/カード】短いテキスト。括弧・プレースホルダの対を保持してください。",
                "【ドラマ/ラジオ】ビルド時に自動折返し（最大3行）。100文字以内・全角ASCII禁止・表示時間制限あり。",
                "【ラジオ弾幕】1行のみ、改行不可。",
                "【アーケード/BossRush/本編】ビルド時自動改行（最大3行、他言語604px）。\\ < > ■ 禁止。",
                "【勝利台詞 WIN】最大4行（516px）。改行は通常の \\n を使用（ビルド時に ■ へ自動変換）。",
                "【Re-ACT ED字幕】タイムラインXM字幕（最大3行）。\\ < > ■ 禁止。",
                "【メニュー/UI/技表】{} プレースホルダおよび説明文内の文字通りの \\n を保持してください。"
            },
            "================ MBAACC ローカライズ改行・画像差替ガイド ================\r\n\r\n"
            "【1. 各モードの改行ルール】\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC 本編会話 (MD / XM)\r\n"
            "   - ビルド時に自動折返し（最大3行、中国語 MD=46半角単位 / XM=48単位、他言語 604px・最終行 580px）。\r\n"
            "   - 通常は1段落で記述。意図的な改行は \\n を使用。禁止文字：\\ < > ■ Tab。\r\n\r\n"
            "2. 勝利台詞 (WIN / Re-ACT wins / E-Boss)\r\n"
            "   - 最大4行（中国語 34-36半角単位、他言語 516px）。\\n はビルド時に自動で ■ へ変換されます（■ を直接打たないこと）。\r\n\r\n"
            "3. Re-ACT エンディング字幕 (react_ending_*.json)\r\n"
            "   - 最大3行。映像を遮らない簡潔な文を推奨。\r\n\r\n"
            "4. ビジュアルノベル (VN: vn_*.json)\r\n"
            "   - 縦線「|」は改ページ/選択肢制御のため、日本語原文と同数を厳守！\r\n"
            "   - 改行は \\u2028 を使用します。本ツールは編集欄の Enter ⇔ \\u2028 を自動変換します。\r\n"
            "   - ルビ <本文,ルビ> の括弧ペアを維持してください。\r\n\r\n"
            "5. ヒロイン十二宮編 (Heroine 12: ch01~ch13.json)\r\n"
            "   - 通常の \\n で明示改行（目安3行以内）。108件の cuts ノードは UTF-8 バイト位置に注意。\r\n\r\n"
            "6. ドラマCD＆ラジオ (Drama & Radio)\r\n"
            "   - ビルド時に欄幅へ自動折返し（最大3行、100文字以内、全角ASCII禁止、60Hz表示速度上限あり）。\r\n"
            "   - ラジオ弾幕 (*.comments.json) は改行禁止（1行のみ）。\r\n\r\n"
            "【2. テキスト反映】保存した JSON は build.cmd 実行後にゲームへ反映されます。\r\n\r\n"
            "【3. ローカライズ画像の出力・差替】\r\n"
            "   - 「ローカライズ画像校正」タブで日本語原本と対象言語を並べてプレビュー可能。\r\n"
            "   - DDS は透過 PNG で出力可能。PNG/JPG/BMP/DDS を取り込むと元の DDS (DXT2/3/4/5/A8R8G8B8) や 24/32bit BMP に自動再エンコードし、\r\n"
            "     source\\content\\art_overrides への永続保存と manifest.json / rev / active.json の再署名を自動実行します（即ゲーム反映・原本復元可）。\r\n"
        },

        // ==================== 2: English ====================
        {
            "MBAACC Localization Proofreader (Text + Images)", "Unsaved",
            "  Text Proofreader  ", "  Localized Images (Export / Replace)  ",
            "UI Lang:", "Wrap / Image Guide (F1)", "Source Dir...",
            "Mode:", "File:", "Left Ref:", "Right:", "Search:",
            "Modified", "Alerts", "Save (Ctrl+S)", "Discard",
            "Export CSV", "Mode CSV", "Import CSV",
            "Status", "Key", "Left Reference", "Right Translation",
            "OK", "*Mod", "Warn", "*Warn", "Err!", "*Err!",
            "Left Reference (Read-only)", "Right Target (Editable)",
            "Prev (Alt+Up)", "Next (Alt+Down)", "Newline", "Copy Left", "Revert Entry",
            "Release:", "Browse...", "Refresh", "Mode:", "All Modes (all)",
            "Left Img:", "Right Img:", "Filter:", "Replaced",
            "Export Image", "Batch Export", "Replace Image", "Batch Replace", "Revert Orig.",
            "Status", "Mode", "Relative Image Path", "Ext", "Size",
            "Stock", "Replaced", "Left Reference Image", "Right Target Image",
            "DDS exports cleanly as transparent PNG; importing PNG/JPG/BMP/DDS auto-encodes to exact native format & re-signs manifest/active.json.",
            "Heroine 12 (Sanctuary)", "Visual Novel (VN)", "Drama CD & Radio",
            "Boss Rush (137 lines)", "MBAC Arcade", "Re-ACT Arcade / Endings / Wins",
            "AACC Base Story / E-Boss / System UI",
            {"Japanese (jpn)", "Chinese (zh)", "English (eng)", "Korean (kor)", "Russian (rus)", "French (fra)", "Spanish (spa)"},
            "lines", "chars", "width", "pipes|", "(Read-only)", "Total", "Shown", "Modified", "Alerts",
            "Left", "Right", "No selection",
            "No separate override image for reference language (uses stock pack asset)", "Decode failed",
            "Source directory (source/content) not detected. Click 'Source Folder...' at top-right.",
            "Release folder (active.json + releases) not detected. Click 'Browse...'.",
            "Info", "Warning", "Error", "Confirm", "MBAACC Line-Wrapping & Localized Image Guide",
            "You have unsaved text changes. Save before continuing?",
            "Discard all unsaved changes in the current file?",
            "Current target language is read-only or has no editable file.",
            "There are no changes to save.",
            "Saved changes (run build.cmd to rebuild texts into the game): ",
            "CSV exported (UTF-8 BOM — opens cleanly in Excel/WPS; edit target_text then import back):\n",
            "Mode batch CSV exported:\n",
            "Multi-file CSV detected. Write changes directly to these source files?",
            "Batch CSV import completed.",
            "Apply CSV changes to the editor? (Press Ctrl+S afterwards to save)",
            "No text changes detected in CSV.",
            "Select MBAACC_CN repository root (containing source\\content)",
            "Selected folder does not contain source\\content and source\\data.",
            "Select game release folder (e.g. Steam MBAACC_CN or .build\\stage\\v2_release)",
            "Selected folder does not contain active.json and releases.",
            "Image exported to:\n",
            "Select destination folder for batch image export",
            "Decode .dds game textures to transparent .png on export?\n(Recommended: edit in PS/GIMP/Aseprite, auto-encodes back to native DDS on import)",
            "Also export reference images into _ref_<lang> for side-by-side editing?",
            "Batch export completed.",
            "Image replaced! manifest.json & active.json re-signed automatically (original backed up + persistent override saved).",
            "Select folder containing edited images (preserving relative subfolder structure)",
            "Batch replace completed.",
            "No backup found for this image (it has not been replaced by this tool yet).",
            "Restore original image and remove persistent art override?",
            "Original image restored and release re-signed.",
            "[Size notice] ",
            "No standalone editable file for target language (reference view only)",
            "Target language is a read-only reference source",
            "OK", "[Err]", "[Warn]",
            "Contains tab \\t", "Forbidden control char (\\, <, >, ■)", "Exceeds max line limit",
            "Manual line exceeds box width", "Auto-wrap likely exceeds max lines", "Text may be too long for line limit",
            "Pipe | count differs from Japanese", "Unpaired ruby <> brackets", "Many explicit line breaks",
            "Exceeds standard 3-line box", "cuts UTF-8 byte offset out-of-range or mid-character", "Has cuts pause offsets — keep similar length",
            "Exceeds 100-char Drama limit", "Near 100-char limit", "Full-width ASCII forbidden", "Leading/trailing spaces",
            "Exceeds 3-line caption limit", "May exceed reveal duration", "Exceeds 60Hz reveal character limit",
            "Radio comment must be single-line", "Comment is long", "Placeholder {} count mismatch",
            {
                "[Heroine 12] Explicit \\n (<=3 lines typical). Watch UTF-8 byte cuts offsets on flagged nodes.",
                "[VN] Editor newlines save as \\u2028 automatically; NEVER add/remove '|' (must match JP count). Keep <text,ruby> paired.",
                "[VN UI/Cards] Short text; keep brackets and placeholders intact.",
                "[Drama/Radio] Auto-wrapped at build (<=3 lines), <=100 chars, no fullwidth ASCII, bounded by 60Hz reveal duration.",
                "[Radio Comments] Single line only — no line breaks.",
                "[Arcade/BossRush/Story] Auto-wrapped at build (<=3 lines; ZH 23 fullwidth chars, Latin/RU/KO 604px). No \\ < > ■.",
                "[Win Quotes] Up to 4 lines (ZH 17-18 chars, Latin/RU/KO 516px). Use normal \\n (auto-converted to ■ at build).",
                "[Re-ACT Endings] Timed XM captions, up to 3 lines (604px). No \\ < > ■.",
                "[Menus/UI/Moves] Preserve {} placeholders and literal \\n (two characters) inside menu descriptions."
            },
            "================ MBAACC Line-Wrapping & Localized Image Guide ================\r\n\r\n"
            "[1. Line-Wrapping Rules by Mode]\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC Base Story (MD / XM)\r\n"
            "   - Auto-wrapped at build time (max 3 lines; ZH: 46 half-width units MD / 48 XM; other langs: 604px, last line 580px).\r\n"
            "   - Usually write a single paragraph. For deliberate breaks use normal \\n (max 3 lines). Forbidden: \\ < > ■ Tab.\r\n\r\n"
            "2. Victory Quotes (WIN / Re-ACT wins / E-Boss)\r\n"
            "   - Max 4 lines (ZH 34-36 units; other langs 516px). Use normal \\n (builder converts to ■ automatically; never type ■).\r\n\r\n"
            "3. Re-ACT Ending Captions (react_ending_*.json)\r\n"
            "   - Timed XM captions, max 3 lines. Keep concise so artwork stays visible.\r\n\r\n"
            "4. Visual Novel Mode (VN: vn_*.json)\r\n"
            "   - '|' controls page/pause/choice splits: count MUST match Japanese 1:1!\r\n"
            "   - Line breaks use U+2028 (never raw \\n). This tool auto-converts Enter <-> \\u2028 on load/save.\r\n"
            "   - Keep ruby tags <base,reading> properly paired.\r\n\r\n"
            "5. Heroine 12 (ch01..ch13.json)\r\n"
            "   - Uses explicit \\n (typically <=3 lines). 108 nodes have 'cuts' UTF-8 byte offsets — watch flagged warnings.\r\n\r\n"
            "6. Drama CD & Radio\r\n"
            "   - Auto-wrapped to 1/2/3 columns at build (Latin/RU 568/280/180px, video 764/364px; CJK 480/240/180px).\r\n"
            "   - Hard limits: <=100 chars, no fullwidth ASCII, no leading/trailing spaces, must fit 60Hz reveal pace.\r\n"
            "   - Radio comments (*.comments.json) must be single-line.\r\n\r\n"
            "[2. Applying Text Changes] Saves directly to authoritative UTF-8 JSONs; run build.cmd to rebuild the game release.\r\n\r\n"
            "[3. Localized Images (Export & Replace)]\r\n"
            "   - Switch to the 'Localized Images' tab to preview JP original vs target image side-by-side over alpha checkerboard.\r\n"
            "   - DDS textures export cleanly as transparent PNG; importing PNG/JPG/BMP/DDS auto-encodes back to exact native DDS\r\n"
            "     (DXT2/DXT3/DXT4/DXT5/A8R8G8B8) or 24/32-bit BMP, saves persistent source\\content\\art_overrides, and atomically\r\n"
            "     re-signs manifest.json / rev / active.json so changes take effect immediately in-game (with 1-click Revert).\r\n"
        },

        // ==================== 3: 한국어 ====================
        {
            "MBAACC 다국어 현지화 교정기 (텍스트 + 이미지)", "미저장",
            "  다국어 텍스트 교정  ", "  현지화 이미지 교정 (내보내기/교체)  ",
            "UI 언어:", "줄바꿈·이미지 안내 (F1)", "소스 폴더...",
            "모드:", "파일:", "왼쪽 참고:", "오른쪽 편집:", "검색:",
            "수정됨만", "경고만", "저장 (Ctrl+S)", "변경 취소",
            "파일 CSV 내보내기", "모드 CSV 내보내기", "CSV 가져오기",
            "상태", "키(Key)", "왼쪽 원문 참고", "오른쪽 번역문",
            "OK", "*수정", "경고", "*경고", "오류!", "*오류!",
            "왼쪽 원문 참고 (읽기 전용)", "오른쪽 번역문 (편집 가능)",
            "이전 (Alt+↑)", "다음 (Alt+↓)", "줄바꿈", "왼쪽 복사", "항목 복원",
            "리소스 팩:", "찾아보기...", "새로고침", "모드:", "전체 모드 (all)",
            "왼쪽 이미지:", "오른쪽 이미지:", "필터:", "교체됨만",
            "이미지 내보내기", "모드 일괄 내보내기", "이미지 교체", "폴더 일괄 교체", "원본 복원",
            "상태", "모드", "상대 경로", "형식", "크기",
            "원본", "교체됨", "왼쪽 참고 이미지", "오른쪽 현지화 이미지",
            "DDS는 투명 PNG로 자동 변환 내보내기; 가져오기 시 원본 DDS/BMP 형식으로 자동 인코딩 후 manifest/active.json 재서명.",
            "히로인 십이궁편 (Heroine 12)", "비주얼 노벨 (VN)", "드라마 CD & 라디오",
            "보스 러시 (137줄)", "MBAC 아케이드", "Re-ACT 아케이드 / 엔딩 / 승리 대사",
            "AACC 본편 스토리 / E-Boss / 시스템 UI",
            {"일본어 (jpn)", "중국어 (zh)", "영어 (eng)", "한국어 (kor)", "러시아어 (rus)", "프랑스어 (fra)", "스페인어 (spa)"},
            "줄", "자", "폭", "세로선|", "(읽기전용)", "전체", "표시", "수정", "경고",
            "왼쪽", "오른쪽", "선택 없음",
            "참고 언어용 독립 이미지 없음 (원본 팩 이미지 사용)", "디코드 실패",
            "소스 폴더(source/content)를 찾지 못했습니다. 우측 상단 '소스 폴더...'를 클릭하세요.",
            "게임 리소스 팩(active.json + releases)을 찾지 못했습니다. '찾아보기...'를 클릭하세요.",
            "안내", "주의", "오류", "확인", "MBAACC 줄바꿈 및 현지화 이미지 교체 안내",
            "저장되지 않은 수정 사항이 있습니다. 먼저 저장할까요?",
            "현재 파일의 저장되지 않은 변경 사항을 모두 취소할까요?",
            "현재 대상 언어는 읽기 전용이거나 편집 가능한 파일이 없습니다.",
            "저장할 변경 사항이 없습니다.",
            "저장 완료 (텍스트 반영을 위해 build.cmd를 실행하세요): ",
            "CSV 내보내기 완료 (UTF-8 BOM — Excel에서 target_text 열 편집 후 다시 가져오기 가능):\n",
            "모드 전체 CSV 내보내기 완료:\n",
            "여러 파일이 포함된 CSV입니다. 소스 파일에 바로 반영할까요?",
            "일괄 CSV 가져오기 완료!",
            "CSV 변경 사항을 편집 영역에 적용할까요? (적용 후 Ctrl+S로 저장)",
            "적용할 변경 사항이 없습니다.",
            "MBAACC_CN 소스 루트 선택 (source\\content 포함)",
            "선택한 폴더에 source\\content 와 source\\data 가 없습니다.",
            "리소스 팩 폴더 선택 (Steam MBAACC_CN 또는 .build\\stage\\v2_release)",
            "선택한 폴더에 active.json 과 releases 가 없습니다.",
            "이미지 내보내기 완료:\n",
            "일괄 내보낼 대상 폴더 선택",
            ".dds 텍스처를 투명 .png로 자동 디코드하여 내보낼까요? (권장: PS/GIMP 편집 후 가져오기 시 원본 DDS 자동 변환)",
            "비교 편집용으로 _ref_<참고언어> 폴더에 참고 이미지도 함께 내보낼까요?",
            "일괄 내보내기 완료!",
            "이미지 교체 완료! manifest.json / active.json 자동 재서명 및 원본 백업·영구 덮어쓰기 저장됨.",
            "수정한 이미지 폴더 선택 (내보낸 상대 경로 구조 유지)",
            "일괄 교체 완료!",
            "이 이미지의 원본 백업이 없습니다.",
            "원본 이미지로 복원하고 영구 덮어쓰기를 제거할까요?",
            "원본 이미지 복원 및 재서명 완료.",
            "[크기 변경 주의] ",
            "대상 언어에 독립 편집 파일이 없습니다 (참고 전용)",
            "대상 언어는 읽기 전용 참고 소스입니다",
            "검증 통과", "[오류]", "[경고]",
            "탭(\\t) 포함", "금지 제어문자(\\, <, >, ■) 포함", "최대 줄 수 초과",
            "수동 줄바꿈 폭 초과", "자동 줄바꿈이 최대 줄 수를 초과할 수 있음", "글자 수가 길어 줄 수 초과 주의",
            "세로선(|) 개수가 일본어 원문과 불일치", "루비 괄호 <> 불일치", "명시적 줄바꿈이 많음",
            "기본 3줄 상자 초과", "cuts UTF-8 바이트 오프셋 범위 초과 또는 문자 중간", "cuts 정지 오프셋 포함 (길이 변경 주의)",
            "100자 상한 초과", "100자 상한 근접", "전각 ASCII 금지", "앞뒤 불필요한 공백",
            "3줄 자막 상한 초과", "표시 시간 대비 글자 수 초과 가능", "60Hz 표시 글자 수 상한 초과",
            "라디오 댓글은 한 줄만 허용", "댓글이 깁니다", "자리표시자 {} 개수 불일치",
            {
                "[십이궁] 일반 줄바꿈(\\n) 사용(보통 3줄 이하). cuts 노드는 UTF-8 바이트 위치 주의.",
                "[VN] 편집창 줄바꿈은 저장 시 \\u2028 자동 변환. 세로선 | 개수는 일본어 원문과 일치 필수!",
                "[VN UI/카드] 짧은 텍스트. 괄호와 자리표시자를 유지하세요.",
                "[드라마/라디오] 빌드 시 자동 줄바꿈(최대 3줄), 100자 이하, 전각 ASCII 금지, 표시 속도 제한.",
                "[라디오 댓글] 한 줄 전용(줄바꿈 금지).",
                "[아케이드/BossRush/본편] 빌드 시 자동 줄바꿈(최대 3줄, 604px). \\ < > ■ 금지.",
                "[승리 대사 WIN] 최대 4줄(516px). 일반 \\n 사용(빌드 시 ■ 자동 변환, ■ 직접 입력 금지).",
                "[Re-ACT 엔딩] 타임라인 XM 자막, 최대 3줄(604px). \\ < > ■ 금지.",
                "[메뉴/UI/기술명] {} 자리표시자와 설명 내 문자 그대로의 \\n을 유지하세요."
            },
            "================ MBAACC 줄바꿈 및 현지화 이미지 교체 안내 ================\r\n\r\n"
            "[1. 모드별 줄바꿈 규칙]\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC 본편 대화 (MD / XM): 빌드 시 자동 줄바꿈(최대 3줄, 604px). \\ < > ■ Tab 금지.\r\n"
            "2. 승리 대사 (WIN): 최대 4줄(516px). 일반 \\n 입력 시 빌드기가 ■로 자동 변환합니다.\r\n"
            "3. Re-ACT 엔딩 자막: 최대 3줄.\r\n"
            "4. 비주얼 노벨 (VN): 세로선 '|' 개수는 일본어 원문과 1:1 일치 필수! 편집창 Enter는 저장 시 \\u2028로 자동 변환됩니다.\r\n"
            "5. 히로인 십이궁편: 일반 \\n 명시 줄바꿈(보통 3줄 이하). cuts 표시된 108개 노드는 길이 급변 주의.\r\n"
            "6. 드라마 CD & 라디오: 자동 줄바꿈(최대 3줄, 100자 이하, 전각 ASCII 금지, 60Hz 표시 속도 제한). 댓글은 한 줄만.\r\n\r\n"
            "[2. 텍스트 반영] 저장 후 build.cmd를 실행하면 게임에 반영됩니다.\r\n\r\n"
            "[3. 현지화 이미지 내보내기 및 교체]\r\n"
            "   - DDS 텍스처를 투명 PNG로 내보내고, 수정한 PNG/JPG/BMP/DDS를 가져오면 원래 형식(DXT2/3/4/5/A8R8G8B8, 24/32bit BMP)으로\r\n"
            "     자동 변환 및 manifest.json/rev/active.json 재서명이 완료되어 게임에 즉시 반영됩니다.\r\n"
        },

        // ==================== 4: Русский ====================
        {
            "Корректор локализации MBAACC (Текст + Изображения)", "Не сохр.",
            "  Коррекция текста  ", "  Локализованные изображения (Экспорт / Замена)  ",
            "Язык UI:", "Справка (F1)", "Исходники...",
            "Режим:", "Файл:", "Слева:", "Справа:", "Поиск:",
            "Изм.", "Пред.", "Сохр. (Ctrl+S)", "Сброс",
            "CSV файла", "CSV режима", "Импорт CSV",
            "Статус", "Ключ", "Оригинал (слева)", "Перевод (справа)",
            "OK", "*Изм", "Пред", "*Пред", "Ош!", "*Ош!",
            "Оригинал слева (только чтение)", "Перевод справа (редактирование)",
            "Пред. (Alt+↑)", "След. (Alt+↓)", "Перенос", "Коп. слева", "Сброс строки",
            "Ресурсы:", "Обзор...", "Обн.", "Режим:", "Все режимы (all)",
            "Слева:", "Справа:", "Фильтр:", "Заменённые",
            "Экспорт", "Пакетный экспорт", "Заменить", "Пакетная замена", "Вернуть ориг.",
            "Статус", "Режим", "Относительный путь", "Тип", "Размер",
            "Ориг.", "Заменён", "Оригинал слева", "Локализованное изображение справа",
            "DDS декодируется в PNG с прозрачностью; при импорте авто-кодируется в исходный DDS/BMP и переподписывает manifest/active.json.",
            "Heroine 12 (Двенадцать дворцов)", "Визуальная новелла (VN)", "Drama CD и Радио",
            "Boss Rush (137 строк)", "Аркада MBAC", "Re-ACT Аркада / Концовки / Победы",
            "AACC Основной сюжет / E-Boss / UI",
            {"Японский (jpn)", "Китайский (zh)", "Английский (eng)", "Корейский (kor)", "Русский (rus)", "Французский (fra)", "Испанский (spa)"},
            "стр.", "симв.", "шир.", "черт|", "(только чтение)", "Всего", "Показано", "Изм.", "Предупр.",
            "Слева", "Справа", "Ничего не выбрано",
            "Нет отдельной картинки для языка-оригинала (используется ресурс из оригинального пака)", "Ошибка декодирования",
            "Папка исходников (source/content) не найдена. Нажмите «Папка исходников...».",
            "Папка релиза (active.json + releases) не найдена. Нажмите «Обзор...».",
            "Инфо", "Внимание", "Ошибка", "Подтверждение", "MBAACC — Правила переносов и замены изображений",
            "Есть несохранённые изменения. Сохранить перед продолжением?",
            "Отменить все несохранённые изменения в текущем файле?",
            "Целевой язык доступен только для чтения или файл отсутствует.",
            "Нет изменений для сохранения.",
            "Сохранено (для сборки текста в игру запустите build.cmd): ",
            "CSV экспортирован (UTF-8 BOM — открывается в Excel без искажений):\n",
            "CSV всего режима экспортирован:\n",
            "Обнаружен CSV для нескольких файлов. Записать изменения напрямую в исходники?",
            "Пакетный импорт CSV завершён.",
            "Применить изменения из CSV в редактор? (Затем нажмите Ctrl+S для сохранения)",
            "Изменений для применения не найдено.",
            "Выберите корень исходников MBAACC_CN (содержит source\\content)",
            "В выбранной папке нет source\\content и source\\data.",
            "Выберите папку ресурсов игры (MBAACC_CN в Steam или .build\\stage\\v2_release)",
            "В выбранной папке нет active.json и releases.",
            "Изображение экспортировано:\n",
            "Выберите папку для пакетного экспорта изображений",
            "Декодировать .dds в прозрачный .png при экспорте?\n(Рекомендуется: удобно править в PS/GIMP, при импорте авто-конвертация обратно в DDS)",
            "Также экспортировать оригиналы в подпапку _ref_<язык> для сверки?",
            "Пакетный экспорт завершён.",
            "Изображение заменено! manifest.json и active.json переподписаны, резервная копия и art_overrides сохранены.",
            "Выберите папку с исправленными изображениями (сохраняя структуру подпапок)",
            "Пакетная замена завершена.",
            "Резервная копия для этого изображения не найдена.",
            "Восстановить исходное изображение и удалить переопределение?",
            "Оригинал восстановлен, манифест переподписан.",
            "[Размер изменён] ",
            "Для целевого языка нет отдельного редактируемого файла (только просмотр)",
            "Целевой язык является справочным (только чтение)",
            "Проверка ОК", "[Ош]", "[Пред]",
            "Содержит табуляцию \\t", "Запрещённый спецсимвол (\\, <, >, ■)", "Превышен лимит строк",
            "Ручная строка шире окна", "Автоперенос может превысить лимит строк", "Текст слишком длинный для лимита строк",
            "Число черт | не совпадает с японским", "Непарные скобки руби <>", "Много явных переносов",
            "Больше стандартных 3 строк", "Смещение cuts вне границ или внутри символа UTF-8", "Есть паузы cuts — сохраняйте близкую длину",
            "Превышен лимит 100 симв. Drama", "Близко к лимиту 100 симв.", "Полноширинная ASCII запрещена", "Лишние пробелы по краям",
            "Больше 3 строк субтитров", "Возможен перебор по длительности", "Превышен лимит скорости вывода 60 Гц",
            "Комментарий радио — строго 1 строка", "Комментарий слишком длинный", "Несовпадение числа {}",
            {
                "[Heroine 12] Явные \\n (обычно <=3 строк). Следите за смещениями cuts.",
                "[VN] Enter в редакторе сохраняется как \\u2028; число '|' должно точно совпадать с японским!",
                "[VN UI/карты] Короткий текст; сохраняйте парность скобок и {}.",
                "[Drama/Radio] Автоперенос при сборке (<=3 строк), <=100 симв., без полноширинной ASCII, лимит скорости 60 Гц.",
                "[Комментарии радио] Строго одна строка, без переносов.",
                "[Аркада/BossRush/Сюжет] Автоперенос при сборке (<=3 строк, 604px). Запрещены \\ < > ■.",
                "[Победные фразы WIN] До 4 строк (516px). Используйте обычный \\n (сборка заменит на ■).",
                "[Концовки Re-ACT] Тайминговые XM-субтитры, до 3 строк (604px). Запрещены \\ < > ■.",
                "[Меню/UI/Приёмы] Сохраняйте {} и буквальные \\n (два символа) в описаниях."
            },
            "================ Правила переносов и замены изображений MBAACC ================\r\n\r\n"
            "[1. Правила переносов по режимам]\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC Сюжет (MD / XM): автоперенос при сборке (до 3 строк, 604px). Запрещены \\ < > ■ Tab.\r\n"
            "2. Победные реплики (WIN): до 4 строк (516px). Используйте \\n (сборщик сам заменит на ■).\r\n"
            "3. Субтитры концовок Re-ACT: до 3 строк.\r\n"
            "4. Визуальная новелла (VN): число вертикальных черт '|' должно 1:1 совпадать с японским оригиналом!\r\n"
            "   Enter в редакторе автоматически сохраняется как \\u2028.\r\n"
            "5. Heroine 12: явные \\n (обычно <=3 строк). В 108 узлах есть UTF-8 смещения cuts — не меняйте длину слишком сильно.\r\n"
            "6. Drama CD и Радио: автоперенос (до 3 строк, <=100 симв., без полноширинной ASCII, учёт скорости 60 Гц). Комментарии — 1 строка.\r\n\r\n"
            "[2. Применение текста] Изменения сохраняются в исходные JSON; запустите build.cmd для сборки в игру.\r\n\r\n"
            "[3. Экспорт и замена изображений]\r\n"
            "   - DDS автоматически декодируется в PNG с альфа-каналом; импорт PNG/JPG/BMP/DDS перекодирует обратно в исходный формат\r\n"
            "     (DXT2/3/4/5/A8R8G8B8, BMP 24/32-bit), сохраняет art_overrides и переподписывает manifest.json / rev / active.json (сразу работает в игре).\r\n"
        },

        // ==================== 5: Français ====================
        {
            "Correcteur de localisation MBAACC (Textes + Images)", "Non enr.",
            "  Correction de textes  ", "  Images localisées (Exporter / Remplacer)  ",
            "Langue UI:", "Guide / Règles (F1)", "Sources...",
            "Mode:", "Fichier:", "Gauche:", "Droite:", "Rech.:",
            "Modifiés", "Alertes", "Enreg. (Ctrl+S)", "Annuler",
            "CSV fichier", "CSV mode", "Importer CSV",
            "État", "Clé", "Référence (gauche)", "Traduction (droite)",
            "OK", "*Mod", "Alerte", "*Alerte", "Err!", "*Err!",
            "Référence gauche (lecture seule)", "Cible droite (éditable)",
            "Préc. (Alt+↑)", "Suiv. (Alt+↓)", "Saut ligne", "Copier G.", "Rétablir",
            "Pack jeu:", "Parcourir...", "Actual.", "Mode:", "Tous les modes (all)",
            "Img gauche:", "Img droite:", "Filtre:", "Remplacées",
            "Exporter image", "Export lot mode", "Remplacer image", "Import lot dossier", "Restaurer orig.",
            "État", "Mode", "Chemin relatif de l'image", "Ext", "Taille",
            "Orig.", "Rempl.", "Image de référence (gauche)", "Image localisée (droite)",
            "Les DDS sont exportés en PNG transparent ; l'import ré-encode au format DDS/BMP d'origine et re-signe manifest/active.json.",
            "Heroine 12 (Douze Palais)", "Visual Novel (VN)", "Drama CD & Radio",
            "Boss Rush (137 lignes)", "Arcade MBAC", "Re-ACT Arcade / Fins / Victoires",
            "AACC Histoire / E-Boss / UI Système",
            {"Japonais (jpn)", "Chinois (zh)", "Anglais (eng)", "Coréen (kor)", "Russe (rus)", "Français (fra)", "Espagnol (spa)"},
            "lignes", "car.", "larg.", "barres|", "(Lecture seule)", "Total", "Affichés", "Modifiés", "Alertes",
            "Gauche", "Droite", "Aucune sélection",
            "Aucune image dédiée pour la langue de référence (ressource d'origine utilisée)", "Échec décodage",
            "Dossier source (source/content) introuvable. Cliquez sur « Dossier sources... ».",
            "Pack du jeu (active.json + releases) introuvable. Cliquez sur « Parcourir... ».",
            "Info", "Attention", "Erreur", "Confirmation", "MBAACC — Guide des retours à la ligne et images",
            "Des modifications ne sont pas enregistrées. Enregistrer avant de continuer ?",
            "Annuler toutes les modifications non enregistrées du fichier courant ?",
            "La langue cible actuelle est en lecture seule ou sans fichier éditable.",
            "Aucune modification à enregistrer.",
            "Modifications enregistrées (lancez build.cmd pour recompiler les textes) : ",
            "CSV exporté (UTF-8 BOM — compatible Excel/LibreOffice ; modifiez target_text puis réimportez) :\n",
            "CSV complet du mode exporté :\n",
            "CSV multi-fichiers détecté. Écrire directement dans ces fichiers sources ?",
            "Import CSV par lot terminé.",
            "Appliquer les changements du CSV dans l'éditeur ? (Ctrl+S pour enregistrer ensuite)",
            "Aucune modification détectée dans le CSV.",
            "Sélectionner la racine du dépôt MBAACC_CN (contenant source\\content)",
            "Le dossier choisi ne contient pas source\\content et source\\data.",
            "Sélectionner le dossier du pack (MBAACC_CN dans Steam ou .build\\stage\\v2_release)",
            "Le dossier choisi ne contient pas active.json et releases.",
            "Image exportée vers :\n",
            "Choisir le dossier de destination pour l'export par lot",
            "Décoder les textures .dds en .png transparent à l'export ?\n(Recommandé : édition PS/GIMP, ré-encodage DDS auto à l'import)",
            "Exporter aussi les images de référence dans _ref_<langue> ?",
            "Export par lot terminé.",
            "Image remplacée ! manifest.json et active.json re-signés (sauvegarde + art_overrides créés).",
            "Choisir le dossier contenant les images modifiées (même arborescence relative)",
            "Remplacement par lot terminé.",
            "Aucune sauvegarde originale trouvée pour cette image.",
            "Restaurer l'image d'origine et supprimer la surcharge persistante ?",
            "Image d'origine restaurée et pack re-signé.",
            "[Changement de taille] ",
            "Pas de fichier éditable séparé pour la langue cible (consultation seule)",
            "La langue cible est une référence en lecture seule",
            "Valide", "[Err]", "[Alerte]",
            "Contient une tabulation \\t", "Caractère interdit (\\, <, >, ■)", "Dépasse le nombre max de lignes",
            "Ligne manuelle trop large", "Le retour auto risque de dépasser le max de lignes", "Texte long — vérifiez le max de lignes",
            "Nombre de '|' différent du japonais", "Balises ruby <> non appariées", "Beaucoup de sauts manuels",
            "Dépasse la boîte de 3 lignes", "Offset UTF-8 cuts hors limites ou au milieu d'un caractère", "Contient des pauses cuts — gardez une longueur proche",
            "Dépasse 100 car. (Drama)", "Proche de 100 caractères", "ASCII pleine chasse interdit", "Espaces en début/fin",
            "Dépasse 3 lignes de sous-titres", "Risque de dépasser la durée d'affichage", "Dépasse la limite d'affichage 60 Hz",
            "Commentaire radio : 1 ligne uniquement", "Commentaire un peu long", "Nombre de {} différent",
            {
                "[Heroine 12] Retours explicites \\n (<=3 lignes). Attention aux offsets UTF-8 cuts.",
                "[VN] Entrée dans l'éditeur = \\u2028 à la sauvegarde ; ne jamais changer le nombre de '|'.",
                "[VN UI/Cartes] Texte court ; préservez crochets et {}.",
                "[Drama/Radio] Retour auto (<=3 lignes), <=100 car., sans ASCII pleine chasse, limite de cadence 60 Hz.",
                "[Commentaires radio] Une seule ligne, sans retour à la ligne.",
                "[Arcade/BossRush/Histoire] Retour auto au build (<=3 lignes, 604px). Interdits : \\ < > ■.",
                "[Phrases de victoire WIN] Max 4 lignes (516px). Utilisez \\n (converti en ■ au build).",
                "[Fins Re-ACT] Sous-titres XM minutés, max 3 lignes (604px). Interdits : \\ < > ■.",
                "[Menus/UI/Coups] Gardez {} et les \\n littéraux (2 caractères) dans les descriptions."
            },
            "================ Guide des retours à la ligne et images MBAACC ================\r\n\r\n"
            "[1. Règles de retour à la ligne]\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC Histoire (MD / XM) : retour auto au build (3 lignes max, 604px). Interdits : \\ < > ■ Tab.\r\n"
            "2. Victoires (WIN) : 4 lignes max (516px). Saisissez \\n (le builder convertit automatiquement en ■).\r\n"
            "3. Fins Re-ACT : 3 lignes max.\r\n"
            "4. Visual Novel (VN) : le nombre de '|' doit être STRICTEMENT identique au japonais ! Entrée <-> \\u2028 géré automatiquement.\r\n"
            "5. Heroine 12 : \\n explicites (<=3 lignes). 108 nœuds ont des offsets UTF-8 cuts signalés.\r\n"
            "6. Drama CD & Radio : retour auto (<=3 lignes, <=100 car., sans ASCII pleine chasse, cadence 60 Hz). Commentaires : 1 ligne.\r\n\r\n"
            "[2. Textes] Sauvegarde directe dans les JSON sources ; exécutez build.cmd pour recompiler.\r\n\r\n"
            "[3. Images localisées]\r\n"
            "   - Les DDS s'exportent en PNG transparent ; l'import PNG/JPG/BMP/DDS ré-encode au format exact (DXT2/3/4/5/A8R8G8B8, BMP 24/32 bits),\r\n"
            "     enregistre source\\content\\art_overrides et re-signe manifest.json / rev / active.json (effet immédiat en jeu).\r\n"
        },

        // ==================== 6: Español ====================
        {
            "Corrector de localización MBAACC (Texto + Imágenes)", "Sin guardar",
            "  Corrección de texto  ", "  Imágenes localizadas (Exportar / Reemplazar)  ",
            "Idioma UI:", "Guía / Reglas (F1)", "Fuentes...",
            "Modo:", "Archivo:", "Izq.:", "Der.:", "Buscar:",
            "Modif.", "Alertas", "Guardar (Ctrl+S)", "Descartar",
            "CSV archivo", "CSV modo", "Importar CSV",
            "Estado", "Clave", "Referencia (izq.)", "Traducción (der.)",
            "OK", "*Mod", "Aviso", "*Aviso", "Err!", "*Err!",
            "Referencia izquierda (solo lectura)", "Traducción derecha (editable)",
            "Ant. (Alt+↑)", "Sig. (Alt+↓)", "Salto línea", "Copiar izq.", "Restaurar",
            "Paquete:", "Examinar...", "Recarg.", "Modo:", "Todos los modos (all)",
            "Img izq.:", "Img der.:", "Filtro:", "Reemplazadas",
            "Exportar img", "Exportar lote", "Reemplazar img", "Reemplazar lote", "Restaurar orig.",
            "Estado", "Modo", "Ruta relativa de imagen", "Ext", "Tamaño",
            "Orig.", "Reempl.", "Imagen de referencia (izq.)", "Imagen localizada (der.)",
            "DDS se exporta como PNG transparente; al importar se recodifica al DDS/BMP exacto y firma de nuevo manifest/active.json.",
            "Heroine 12 (Doce Palacios)", "Novela Visual (VN)", "Drama CD y Radio",
            "Boss Rush (137 líneas)", "Arcade MBAC", "Re-ACT Arcade / Finales / Victorias",
            "AACC Historia / E-Boss / UI Sistema",
            {"Japonés (jpn)", "Chino (zh)", "Inglés (eng)", "Coreano (kor)", "Ruso (rus)", "Francés (fra)", "Español (spa)"},
            "lín.", "car.", "ancho", "barras|", "(Solo lectura)", "Total", "Mostrados", "Modif.", "Alertas",
            "Izquierda", "Derecha", "Sin selección",
            "Sin imagen separada para el idioma de referencia (usa recurso original)", "Error al decodificar",
            "No se detectó la carpeta fuente (source/content). Pulse 'Carpeta fuentes...'.",
            "No se detectó el paquete del juego (active.json + releases). Pulse 'Examinar...'.",
            "Aviso", "Atención", "Error", "Confirmar", "MBAACC — Guía de saltos de línea e imágenes",
            "Hay cambios sin guardar. ¿Guardar antes de continuar?",
            "¿Descartar todos los cambios sin guardar de este archivo?",
            "El idioma destino actual es de solo lectura o no tiene archivo editable.",
            "No hay cambios para guardar.",
            "Cambios guardados (ejecute build.cmd para recompilar los textos): ",
            "CSV exportado (UTF-8 BOM — abre bien en Excel; edite target_text y vuelva a importar):\n",
            "CSV completo del modo exportado:\n",
            "Se detectó un CSV multi-archivo. ¿Escribir cambios directamente en los archivos fuente?",
            "Importación CSV por lote completada.",
            "¿Aplicar los cambios del CSV al editor? (Luego pulse Ctrl+S para guardar)",
            "No se detectaron cambios en el CSV.",
            "Seleccionar raíz de fuentes MBAACC_CN (con source\\content)",
            "La carpeta elegida no contiene source\\content y source\\data.",
            "Seleccionar carpeta del paquete (MBAACC_CN en Steam o .build\\stage\\v2_release)",
            "La carpeta elegida no contiene active.json y releases.",
            "Imagen exportada a:\n",
            "Seleccionar carpeta destino para exportación por lote",
            "¿Decodificar texturas .dds como .png transparente al exportar?\n(Recomendado: edite en PS/GIMP y al importar se reconvierte a DDS)",
            "¿Exportar también las imágenes de referencia en _ref_<idioma>?",
            "Exportación por lote completada.",
            "¡Imagen reemplazada! manifest.json y active.json firmados de nuevo (copia original y art_overrides guardados).",
            "Seleccionar carpeta con imágenes editadas (manteniendo estructura relativa)",
            "Reemplazo por lote completado.",
            "No se encontró copia de respaldo original para esta imagen.",
            "¿Restaurar la imagen original y eliminar la sustitución persistente?",
            "Imagen original restaurada y paquete firmado de nuevo.",
            "[Cambio de tamaño] ",
            "No hay archivo editable separado para el idioma destino (solo consulta)",
            "El idioma destino es una referencia de solo lectura",
            "Correcto", "[Err]", "[Aviso]",
            "Contiene tabulación \\t", "Carácter prohibido (\\, <, >, ■)", "Supera el máximo de líneas",
            "Línea manual demasiado ancha", "El ajuste automático puede superar el límite", "Texto largo — revise límite de líneas",
            "Cantidad de '|' distinta al japonés", "Etiquetas ruby <> sin pareja", "Muchos saltos explícitos",
            "Supera el cuadro de 3 líneas", "Offset UTF-8 cuts fuera de rango o mitad de carácter", "Tiene pausas cuts — mantenga longitud similar",
            "Supera 100 caracteres (Drama)", "Cerca de 100 caracteres", "ASCII de ancho completo prohibido", "Espacios al inicio/final",
            "Supera 3 líneas de subtítulos", "Puede superar la duración de mostrado", "Supera límite de velocidad 60 Hz",
            "Comentario de radio: solo 1 línea", "Comentario largo", "Cantidad de {} no coincide",
            {
                "[Heroine 12] Saltos \\n explícitos (<=3 líneas). Revise offsets UTF-8 cuts.",
                "[VN] Enter en el editor se guarda como \\u2028; nunca añada/quite '|' (debe igualar al japonés).",
                "[VN UI/Tarjetas] Texto corto; mantenga corchetes y {}.",
                "[Drama/Radio] Ajuste automático (<=3 líneas), <=100 car., sin ASCII ancho completo, límite 60 Hz.",
                "[Comentarios radio] Solo una línea, sin saltos.",
                "[Arcade/BossRush/Historia] Ajuste auto al compilar (<=3 líneas, 604px). Prohibidos: \\ < > ■.",
                "[Frases victoria WIN] Hasta 4 líneas (516px). Use \\n normal (se convierte a ■ al compilar).",
                "[Finales Re-ACT] Subtítulos XM sincronizados, max 3 líneas (604px). Prohibidos: \\ < > ■.",
                "[Menús/UI/Movimientos] Conserve {} y los \\n literales (2 caracteres) en descripciones."
            },
            "================ Guía de saltos de línea e imágenes MBAACC ================\r\n\r\n"
            "[1. Reglas de salto de línea]\r\n"
            "1. Boss Rush / MBAC / Re-ACT / AACC Historia (MD / XM): ajuste automático (max 3 líneas, 604px). Prohibidos: \\ < > ■ Tab.\r\n"
            "2. Victorias (WIN): max 4 líneas (516px). Use \\n (el compilador lo convierte a ■ automáticamente).\r\n"
            "3. Finales Re-ACT: max 3 líneas.\r\n"
            "4. Novela Visual (VN): la cantidad de '|' DEBE coincidir 1:1 con el japonés. Enter <-> \\u2028 se convierte automáticamente.\r\n"
            "5. Heroine 12: \\n explícitos (<=3 líneas). 108 nodos tienen pausas UTF-8 cuts marcadas.\r\n"
            "6. Drama CD y Radio: ajuste auto (<=3 líneas, <=100 car., sin ASCII ancho completo, ritmo 60 Hz). Comentarios: 1 línea.\r\n\r\n"
            "[2. Textos] Se guardan en los JSON fuente; ejecute build.cmd para recompilar.\r\n\r\n"
            "[3. Imágenes localizadas]\r\n"
            "   - Los DDS se exportan en PNG transparente; al importar PNG/JPG/BMP/DDS se recodifica al formato original (DXT2/3/4/5/A8R8G8B8, BMP 24/32-bit),\r\n"
            "     guarda source\\content\\art_overrides y vuelve a firmar manifest.json / rev / active.json (efecto inmediato en el juego).\r\n"
        }
    };
    int idx = static_cast<int>(lang);
    if (idx < 0 || idx >= static_cast<int>(UiLang::Count)) idx = static_cast<int>(UiLang::Eng);
    return kTable[idx];
}

// --- Mode & file display names ---

inline const char* localizedModeName(const std::string& modeId, UiLang ui) {
    const auto& s = getUiStrings(ui);
    if (modeId == "heroine12") return s.modeHeroine12;
    if (modeId == "vn") return s.modeVn;
    if (modeId == "drama") return s.modeDrama;
    if (modeId == "boss_rush") return s.modeBossRush;
    if (modeId == "mbac") return s.modeMbac;
    if (modeId == "react") return s.modeReact;
    if (modeId == "base") return s.modeBase;
    return modeId.c_str();
}

inline std::string localizedFileName(const std::string& modeId, const std::string& fileId, const std::string& zhDefault, UiLang ui) {
    if (ui == UiLang::Zh) return zhDefault;
    if (modeId == "heroine12") {
        if (fileId == "ui_and_hub") return "UI & Hub (ui_and_hub.json)";
        if (fileId.rfind("ch", 0) == 0 && fileId.size() > 2)
            return "Chapter " + fileId.substr(2) + " (" + fileId + ".json)";
        return fileId;
    }
    if (modeId == "vn") {
        if (fileId == "story") return "Story (vn.story · 4663)";
        if (fileId == "overrides") return "Overrides (vn.overrides · 249)";
        if (fileId == "prologue") return "Prologue (vn.prologue · 254)";
        if (fileId == "ui") return "UI (vn.ui · 95)";
        if (fileId == "speakers") return "Speakers (vn.speakers · 13)";
        if (fileId == "credits") return "Credits (vn.credits · 41)";
        if (fileId == "bg_cards") return "BG Cards (vn_bg_cards)";
    }
    if (modeId == "drama") {
        if (fileId == "library") return "Library / Menu (library.json)";
        if (fileId.rfind("ladies_", 0) == 0 && fileId.size() > 7) return "Ladies in the water #" + fileId.substr(7);
        if (fileId.rfind("pyramid_", 0) == 0 && fileId.size() > 8) return "Pyramid Night #" + fileId.substr(8);
        if (fileId.rfind("radio_", 0) == 0) {
            size_t cpos = fileId.find("_comments");
            if (cpos != std::string::npos && cpos > 6)
                return "Radio Ep." + fileId.substr(6, cpos - 6) + " Comments & Sign";
            if (fileId.size() > 6)
                return "Radio Ep." + fileId.substr(6) + " Subtitles";
        }
    }
    if (modeId == "boss_rush") return "Boss Rush Story (137)";
    if (modeId == "mbac") return (fileId == "mbac_story") ? "MBAC Arcade Story (1020)" : "MBAC Art & Stage Names";
    if (modeId == "react") {
        if (fileId == "react_story") return "Re-ACT Arcade Story (624)";
        if (fileId == "react_ending") return "Re-ACT Ending Captions (18)";
        if (fileId == "react_wins") return "Re-ACT Victory Quotes (21 chars)";
    }
    if (modeId == "base") {
        if (fileId == "story") return "AACC Base Story (3095)";
        if (fileId == "eboss") return "E-Boss Names / Moves / Wins";
        if (fileId == "gametext") return "Battle & Training Text (gametext)";
        if (fileId == "menu") return "Menus & Training Help (menu)";
        if (fileId == "moves") return "Command List Moves (moves)";
        if (fileId == "team_names") return "Team Names (496)";
        if (fileId == "ui_labels") return "UI Labels (ui_labels)";
    }
    return fileId;
}

} // namespace loctool
