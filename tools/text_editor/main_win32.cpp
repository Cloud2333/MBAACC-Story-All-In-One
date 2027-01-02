// Win32 GUI entry point for the standalone MBAACC Localization Tool (Direct Game Folder: Text + Images).
// Edits an installed modded Steam game folder (MBAACC_CN) directly — zero source repo, Python, or build step required.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <shellapi.h>

#include "editor_utf8.h"
#include "editor_i18n.h"
#include "editor_dds.h"
#include "editor_filepac.h"
#include "editor_release.h"
#include "editor_bitmap_tables.h"
#include "editor_fnt.h"
#include "editor_script_codec.h"
#include "editor_rules.h"
#include "editor_csv.h"
#include "editor_core.h"
#include "editor_images.h"
#include "editor_selftest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")

namespace loctool {

enum ControlId : int {
    ID_TAB_MAIN = 100,
    ID_UI_LANG,
    ID_BTN_GUIDE,

    // Shared Game / Mod Folder bar
    ID_TOP_GAME_COMBO,
    ID_TOP_BTN_PICK_GAME,
    ID_TOP_BTN_RELOAD,

    // Text tab controls
    ID_TXT_MODE,
    ID_TXT_FILE,
    ID_TXT_LEFT_LANG,
    ID_TXT_RIGHT_LANG,
    ID_TXT_SEARCH,
    ID_TXT_CHK_MODIFIED,
    ID_TXT_CHK_WARNINGS,
    ID_TXT_BTN_SAVE,
    ID_TXT_BTN_DISCARD,
    ID_TXT_BTN_RESTORE_FILE,
    ID_TXT_BTN_EXPORT_CSV,
    ID_TXT_BTN_EXPORT_MODE_CSV,
    ID_TXT_BTN_IMPORT_CSV,
    ID_TXT_LIST,
    ID_TXT_SPLITTER,
    ID_TXT_LEFT_LABEL,
    ID_TXT_RIGHT_LABEL,
    ID_TXT_LEFT_EDIT,
    ID_TXT_RIGHT_EDIT,
    ID_TXT_BTN_PREV,
    ID_TXT_BTN_NEXT,
    ID_TXT_BTN_NEXT_WARN,
    ID_TXT_BTN_NEWLINE,
    ID_TXT_BTN_COPY_LEFT,
    ID_TXT_BTN_REVERT_ENTRY,

    // Image tab controls
    ID_IMG_MODE,
    ID_IMG_LEFT_LANG,
    ID_IMG_RIGHT_LANG,
    ID_IMG_SEARCH,
    ID_IMG_CHK_OVERRIDDEN,
    ID_IMG_BTN_EXPORT_ONE,
    ID_IMG_BTN_EXPORT_BATCH,
    ID_IMG_BTN_IMPORT_ONE,
    ID_IMG_BTN_IMPORT_BATCH,
    ID_IMG_BTN_REVERT_ONE,
    ID_IMG_BTN_ZOOM_FIT,
    ID_IMG_BTN_ZOOM_100,
    ID_IMG_BTN_ZOOM_200,
    ID_IMG_BTN_BG_TOGGLE,
    ID_IMG_LIST,
    ID_IMG_SPLITTER,
    ID_IMG_LEFT_LABEL,
    ID_IMG_RIGHT_LABEL,
    ID_IMG_LEFT_CANVAS,
    ID_IMG_RIGHT_CANVAS,

    ID_STATUS_BAR = 300,
};

class MainApp;

struct CanvasView {
    MainApp* app = nullptr;
    ImageRGBA source;
    HBITMAP cachedBmp = nullptr;
    int cachedW = 0;
    int cachedH = 0;
    double effectiveZoom = 1.0;
    std::wstring placeholder;
    bool dragging = false;
    int dragLastX = 0;
    int dragLastY = 0;

    void clearBmp() {
        if (cachedBmp) {
            DeleteObject(cachedBmp);
            cachedBmp = nullptr;
        }
        cachedW = 0;
        cachedH = 0;
    }
    void clearAll() {
        clearBmp();
        source = ImageRGBA{};
        placeholder.clear();
    }
    ~CanvasView() { clearBmp(); }
};

class MainApp {
public:
    HINSTANCE hInst = nullptr;
    HWND hwnd = nullptr;
    HFONT uiFont = nullptr;
    HFONT editFont = nullptr;
    HFONT boldFont = nullptr;
    HBRUSH brReadOnly = nullptr;
    HBRUSH brOkBg = nullptr;
    HBRUSH brWarnBg = nullptr;
    HBRUSH brErrBg = nullptr;
    HBRUSH brSplitterGrip = nullptr;
    HBRUSH brCanvasLight = nullptr;
    HBRUSH brCanvasDark = nullptr;
    HBRUSH brBadgeBg = nullptr;
    int dpi = 96;

    UiLang uiLang = UiLang::Zh;

    // Top shared controls
    HWND hTab = nullptr;
    HWND hLblUiLang = nullptr;
    HWND hUiLangCombo = nullptr;
    HWND hBtnGuide = nullptr;
    HWND hTopLblGame = nullptr;
    HWND hTopGameCombo = nullptr;
    HWND hTopBtnPickGame = nullptr;
    HWND hTopBtnReload = nullptr;
    HWND hStatus = nullptr;

    // Text tab controls
    HWND hTxtLblMode = nullptr, hTxtMode = nullptr;
    HWND hTxtLblFile = nullptr, hTxtFile = nullptr;
    HWND hTxtLblLeft = nullptr, hTxtLeftLang = nullptr;
    HWND hTxtLblRight = nullptr, hTxtRightLang = nullptr;
    HWND hTxtLblSearch = nullptr, hTxtSearch = nullptr;
    HWND hTxtChkMod = nullptr, hTxtChkWarn = nullptr;
    HWND hTxtBtnSave = nullptr, hTxtBtnDiscard = nullptr, hTxtBtnRestoreFile = nullptr;
    HWND hTxtBtnExpCsv = nullptr, hTxtBtnExpModeCsv = nullptr, hTxtBtnImpCsv = nullptr;
    HWND hTxtList = nullptr;
    HWND hTxtSplitter = nullptr;
    HWND hTxtLeftLabel = nullptr, hTxtRightLabel = nullptr;
    HWND hTxtLeftEdit = nullptr, hTxtRightEdit = nullptr;
    HWND hTxtBtnPrev = nullptr, hTxtBtnNext = nullptr, hTxtBtnNextWarn = nullptr;
    HWND hTxtBtnNewline = nullptr, hTxtBtnCopyLeft = nullptr, hTxtBtnRevertEntry = nullptr;

    // Image tab controls
    HWND hImgLblMode = nullptr, hImgMode = nullptr;
    HWND hImgLblLeft = nullptr, hImgLeftLang = nullptr;
    HWND hImgLblRight = nullptr, hImgRightLang = nullptr;
    HWND hImgLblSearch = nullptr, hImgSearch = nullptr, hImgChkOverride = nullptr;
    HWND hImgBtnExpOne = nullptr, hImgBtnExpBatch = nullptr;
    HWND hImgBtnImpOne = nullptr, hImgBtnImpBatch = nullptr, hImgBtnRevOne = nullptr;
    HWND hImgBtnZoomFit = nullptr, hImgBtnZoom100 = nullptr, hImgBtnZoom200 = nullptr, hImgBtnBgToggle = nullptr;
    HWND hImgList = nullptr;
    HWND hImgSplitter = nullptr;
    HWND hImgLeftLabel = nullptr, hImgRightLabel = nullptr;
    HWND hImgLeftCanvas = nullptr, hImgRightCanvas = nullptr;

    // Layout ratios
    double txtSplitRatio = 0.48;
    double imgSplitRatio = 0.38;
    bool draggingSplitter = false;
    int splitTopY = 0;
    int splitTotalH = 1;

    // Image shared zoom / pan / checkerboard state
    double imgZoom = 0.0;
    double imgPanX = 0.0;
    double imgPanY = 0.0;
    bool lightChecker = false;

    // Data state (100% release-direct — zero repoRoot!)
    std::vector<fs::path> releaseRoots;
    fs::path activeReleaseRoot;
    ReleaseWorkspace ws;

    LoadedDocument doc;
    std::vector<size_t> filteredTextIdx;
    int selectedTextRow = -1;
    int curTxtModeIdx = 0;
    int curTxtFileIdx = 0;
    int curTxtLeftLangIdx = 0;
    int curTxtRightLangIdx = 1;
    int rightBannerState = 0; // 0=ok, 1=warn, 2=err
    bool updatingUi = false;
    bool firstSized = false;
    std::wstring lvDispBuf;

    ImageCatalog imgCat;
    std::vector<size_t> filteredImgIdx;
    int selectedImgRow = -1;
    CanvasView leftCanvas;
    CanvasView rightCanvas;
    HWND hGuideWnd = nullptr;

    int S(int px) const { return MulDiv(px, dpi, 96); }
    const UiStrings& T() const { return getUiStrings(uiLang); }

    void createGdiResources() {
        HFONT oldUi = uiFont;
        HFONT oldBold = boldFont;
        HFONT oldEdit = editFont;

        uiFont = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        boldFont = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        editFont = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        if (!brReadOnly) brReadOnly = CreateSolidBrush(RGB(245, 247, 250));
        if (!brOkBg) brOkBg = CreateSolidBrush(RGB(232, 246, 236));
        if (!brWarnBg) brWarnBg = CreateSolidBrush(RGB(255, 245, 214));
        if (!brErrBg) brErrBg = CreateSolidBrush(RGB(255, 230, 233));
        if (!brSplitterGrip) brSplitterGrip = CreateSolidBrush(RGB(165, 170, 178));
        if (!brCanvasLight) brCanvasLight = CreateSolidBrush(RGB(236, 238, 242));
        if (!brCanvasDark) brCanvasDark = CreateSolidBrush(RGB(32, 34, 38));
        if (!brBadgeBg) brBadgeBg = CreateSolidBrush(RGB(22, 24, 28));

        if (hwnd && (oldUi || oldBold || oldEdit)) {
            EnumChildWindows(hwnd, [](HWND child, LPARAM lp) -> BOOL {
                auto* self = reinterpret_cast<MainApp*>(lp);
                if (GetParent(child) != self->hwnd) return TRUE;
                HFONT f = self->uiFont;
                if (child == self->hTxtLeftEdit || child == self->hTxtRightEdit) {
                    f = self->editFont;
                } else if (child == self->hBtnGuide || child == self->hTxtBtnSave ||
                           child == self->hTxtLeftLabel || child == self->hTxtRightLabel ||
                           child == self->hImgBtnImpOne || child == self->hImgLeftLabel ||
                           child == self->hImgRightLabel) {
                    f = self->boldFont;
                }
                SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(f), FALSE);
                return TRUE;
            }, reinterpret_cast<LPARAM>(this));
        }
        if (hGuideWnd && IsWindow(hGuideWnd)) {
            HWND ed = GetDlgItem(hGuideWnd, 1);
            if (ed) SendMessageW(ed, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
        }

        if (oldUi) DeleteObject(oldUi);
        if (oldBold) DeleteObject(oldBold);
        if (oldEdit) DeleteObject(oldEdit);
    }

    HWND makeCtrl(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle = 0, HFONT font = nullptr) {
        HWND h = CreateWindowExW(exStyle, cls, text, style | WS_CHILD | WS_VISIBLE,
                                 0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : uiFont), TRUE);
        return h;
    }

    void setStatus(const std::string& left, const std::string& right = "") {
        std::wstring wl = toWide(left);
        std::wstring wr = toWide(right);
        SendMessageW(hStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(wl.c_str()));
        SendMessageW(hStatus, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(wr.c_str()));
    }

    void updateTitleWithModCount(size_t mods) {
        std::wstring title = toWide(T().appTitle);
        if (!activeReleaseRoot.empty()) {
            title += L" — " + activeReleaseRoot.wstring();
            if (!ws.rev.empty()) title += L" [rev:" + toWide(ws.rev.substr(0, 8)) + L"]";
        }
        if (mods > 0) {
            title += L" [" + toWide(T().unsavedTag) + L": " + std::to_wstring(mods) + L"]";
        }
        SetWindowTextW(hwnd, title.c_str());
    }

    void updateTitle() {
        updateTitleWithModCount(doc.modifiedCount());
    }

    void copyUtf8ToListView(std::string_view utf8, wchar_t* dst, int dstCap) {
        if (dstCap <= 0) return;
        if (utf8.empty() || utf8.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) {
            dst[0] = L'\0';
            return;
        }
        int need = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (need <= 0) {
            dst[0] = L'\0';
            return;
        }
        if (need < dstCap) {
            int written = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), dst, dstCap - 1);
            dst[(written > 0) ? written : 0] = L'\0';
            return;
        }
        lvDispBuf.resize(static_cast<size_t>(need));
        int written = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), lvDispBuf.data(), need);
        if (written <= 0) {
            dst[0] = L'\0';
            return;
        }
        wcsncpy_s(dst, static_cast<size_t>(dstCap), lvDispBuf.c_str(), _TRUNCATE);
    }

    bool pickFolderDialog(const std::wstring& title, fs::path& outDir) {
        IFileOpenDialog* dlg = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg));
        if (FAILED(hr) || !dlg) return false;
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        dlg->SetTitle(title.c_str());
        bool ok = false;
        if (SUCCEEDED(dlg->Show(hwnd))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                PWSTR pathStr = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pathStr)) && pathStr) {
                    outDir = fs::path(pathStr);
                    CoTaskMemFree(pathStr);
                    ok = true;
                }
                item->Release();
            }
        }
        dlg->Release();
        return ok;
    }

    bool pickSaveFile(const wchar_t* filter, const wchar_t* defaultExt, const std::wstring& defaultName, fs::path& outPath) {
        wchar_t buf[32768]{};
        wcsncpy_s(buf, defaultName.c_str(), _TRUNCATE);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = filter;
        ofn.lpstrFile = buf;
        ofn.nMaxFile = static_cast<DWORD>(std::size(buf));
        ofn.lpstrDefExt = defaultExt;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&ofn)) return false;
        outPath = fs::path(buf);
        return true;
    }

    bool pickOpenFile(const wchar_t* filter, fs::path& outPath) {
        wchar_t buf[32768]{};
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = filter;
        ofn.lpstrFile = buf;
        ofn.nMaxFile = static_cast<DWORD>(std::size(buf));
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&ofn)) return false;
        outPath = fs::path(buf);
        return true;
    }

    void populateLangCombo(HWND hCombo, int keepSel) {
        SendMessageW(hCombo, CB_RESETCONTENT, 0, 0);
        for (int i = 0; i < 7; ++i) {
            std::wstring w = toWide(T().langNames[i]);
            SendMessageW(hCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
        }
        SendMessageW(hCombo, CB_SETCURSEL, std::clamp(keepSel, 0, 6), 0);
    }

    std::string getComboLang(HWND hCombo) const {
        int sel = static_cast<int>(SendMessageW(hCombo, CB_GETCURSEL, 0, 0));
        const auto& langs = allLanguages();
        if (sel >= 0 && static_cast<size_t>(sel) < langs.size()) return langs[sel].code;
        return "zh";
    }

    std::string getEditTextUtf8(HWND hEdit) const {
        int len = GetWindowTextLengthW(hEdit);
        if (len <= 0) return {};
        std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
        GetWindowTextW(hEdit, buf.data(), len + 1);
        buf.resize(static_cast<size_t>(len));
        return normalizeLf(toUtf8(buf));
    }

    void setListColTitle(HWND lv, int idx, const char* titleUtf8) {
        std::wstring w = toWide(titleUtf8);
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT;
        col.pszText = const_cast<LPWSTR>(w.c_str());
        ListView_SetColumn(lv, idx, &col);
    }

    void populateModeCombo(int keepModeSel = 0, int keepFileSel = 0) {
        SendMessageW(hTxtMode, CB_RESETCONTENT, 0, 0);
        for (const auto& m : ws.modes) {
            std::wstring w = toWide(localizedModeName(m.id, uiLang));
            SendMessageW(hTxtMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
        }
        if (!ws.modes.empty()) {
            int clampedM = std::clamp(keepModeSel, 0, static_cast<int>(ws.modes.size()) - 1);
            SendMessageW(hTxtMode, CB_SETCURSEL, clampedM, 0);
            curTxtModeIdx = clampedM;
            populateFilesForSelectedMode(keepFileSel);
        } else {
            SendMessageW(hTxtFile, CB_RESETCONTENT, 0, 0);
        }
    }

    void applyUiLanguage() {
        const auto& t = T();
        auto setW = [](HWND h, const char* s) { SetWindowTextW(h, toWide(s).c_str()); };

        auto setTab = [&](int idx, const char* s) {
            std::wstring w = toWide(s);
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<LPWSTR>(w.c_str());
            TabCtrl_SetItem(hTab, idx, &ti);
        };
        setTab(0, t.tabText);
        setTab(1, t.tabImage);

        setW(hLblUiLang, t.lblUiLang);
        setW(hBtnGuide, t.btnGuide);
        setW(hTopLblGame, t.lblGameDir);
        setW(hTopBtnPickGame, t.btnPickGame);
        setW(hTopBtnReload, t.btnReload);

        // Text tab
        setW(hTxtLblMode, t.lblMode);
        setW(hTxtLblFile, t.lblFile);
        setW(hTxtLblLeft, t.lblLeftLang);
        setW(hTxtLblRight, t.lblRightLang);
        setW(hTxtLblSearch, t.lblSearch);
        setW(hTxtChkMod, t.chkModified);
        setW(hTxtChkWarn, t.chkWarnings);
        setW(hTxtBtnSave, t.btnSave);
        setW(hTxtBtnDiscard, t.btnDiscardAll);
        setW(hTxtBtnRestoreFile, t.btnRestoreFile);
        setW(hTxtBtnExpCsv, t.btnExportCsv);
        setW(hTxtBtnExpModeCsv, t.btnExportModeCsv);
        setW(hTxtBtnImpCsv, t.btnImportCsv);
        setW(hTxtBtnPrev, t.btnPrev);
        setW(hTxtBtnNext, t.btnNext);
        setW(hTxtBtnNextWarn, (std::string(t.chkWarnings) + " (F3)").c_str());
        setW(hTxtBtnNewline, t.btnNewline);
        setW(hTxtBtnCopyLeft, t.btnCopyLeft);
        setW(hTxtBtnRevertEntry, t.btnRevertEntry);

        setListColTitle(hTxtList, 1, t.colStatus);
        setListColTitle(hTxtList, 2, t.colKey);
        setListColTitle(hTxtList, 3, t.colRefText);
        setListColTitle(hTxtList, 4, t.colTargetText);

        int mSel = static_cast<int>(SendMessageW(hTxtMode, CB_GETCURSEL, 0, 0));
        int fSel = static_cast<int>(SendMessageW(hTxtFile, CB_GETCURSEL, 0, 0));
        populateModeCombo(std::max(0, mSel), std::max(0, fSel));

        populateLangCombo(hTxtLeftLang, static_cast<int>(SendMessageW(hTxtLeftLang, CB_GETCURSEL, 0, 0)));
        populateLangCombo(hTxtRightLang, static_cast<int>(SendMessageW(hTxtRightLang, CB_GETCURSEL, 0, 0)));
        populateLangCombo(hImgLeftLang, static_cast<int>(SendMessageW(hImgLeftLang, CB_GETCURSEL, 0, 0)));
        populateLangCombo(hImgRightLang, static_cast<int>(SendMessageW(hImgRightLang, CB_GETCURSEL, 0, 0)));

        // Image tab
        setW(hImgLblMode, t.lblImgMode);
        setW(hImgLblLeft, t.lblImgLeft);
        setW(hImgLblRight, t.lblImgRight);
        setW(hImgLblSearch, t.lblFilter);
        setW(hImgChkOverride, t.chkOverridden);
        setW(hImgBtnExpOne, t.btnExpOne);
        setW(hImgBtnExpBatch, t.btnExpBatch);
        setW(hImgBtnImpOne, t.btnImpOne);
        setW(hImgBtnImpBatch, t.btnImpBatch);
        setW(hImgBtnRevOne, t.btnRevOne);
        setW(hImgBtnZoomFit, "Fit");
        setW(hImgBtnZoom100, "100%");
        setW(hImgBtnZoom200, "200%");
        updateBgButtonLabel();

        setListColTitle(hImgList, 0, t.colImgStatus);
        setListColTitle(hImgList, 1, t.colImgMode);
        setListColTitle(hImgList, 2, t.colImgPath);
        setListColTitle(hImgList, 3, t.colImgExt);
        setListColTitle(hImgList, 4, t.colImgSize);

        int imSel = static_cast<int>(SendMessageW(hImgMode, CB_GETCURSEL, 0, 0));
        if (SendMessageW(hImgMode, CB_GETCOUNT, 0, 0) > 0) {
            SendMessageW(hImgMode, CB_DELETESTRING, 0, 0);
            std::wstring allW = toWide(t.allModesItem);
            SendMessageW(hImgMode, CB_INSERTSTRING, 0, reinterpret_cast<LPARAM>(allW.c_str()));
            SendMessageW(hImgMode, CB_SETCURSEL, std::max(0, imSel), 0);
        }

        revalidateDocument(doc, uiLang);
        InvalidateRect(hTxtList, nullptr, FALSE);
        InvalidateRect(hImgList, nullptr, FALSE);
        loadSelectedTextToEditors();
        refreshImagePreviews(false);
        if (TabCtrl_GetCurSel(hTab) == 0) updateTextStatus();
        else updateImageStatus();
        updateTitle();

        if (hGuideWnd && IsWindow(hGuideWnd)) {
            SetWindowTextW(hGuideWnd, toWide(t.dlgGuideTitle).c_str());
            HWND ed = GetDlgItem(hGuideWnd, 1);
            if (ed) SetWindowTextW(ed, toWide(t.fullGuide).c_str());
        }
        layout();
    }

    void updateBgButtonLabel() {
        const wchar_t* lbl = lightChecker ? L"BG: Light" : L"BG: Dark";
        if (uiLang == UiLang::Zh) lbl = lightChecker ? L"背景: 浅格" : L"背景: 深格";
        else if (uiLang == UiLang::Jpn) lbl = lightChecker ? L"背景: 明" : L"背景: 暗";
        SetWindowTextW(hImgBtnBgToggle, lbl);
    }

    void createControls() {
        uiLang = loadSavedUiLang();
        createGdiResources();
        leftCanvas.app = this;
        rightCanvas.app = this;

        hTab = makeCtrl(WC_TABCONTROLW, L"", TCS_TABS | WS_CLIPSIBLINGS, ID_TAB_MAIN);
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = const_cast<LPWSTR>(L"Text");
        TabCtrl_InsertItem(hTab, 0, &ti);
        ti.pszText = const_cast<LPWSTR>(L"Images");
        TabCtrl_InsertItem(hTab, 1, &ti);

        hLblUiLang = makeCtrl(L"STATIC", L"UI:", SS_CENTERIMAGE | SS_RIGHT, 0);
        hUiLangCombo = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_UI_LANG);
        for (int i = 0; i < static_cast<int>(UiLang::Count); ++i) {
            std::wstring w = toWide(uiLangDisplayName(static_cast<UiLang>(i)));
            SendMessageW(hUiLangCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
        }
        SendMessageW(hUiLangCombo, CB_SETCURSEL, static_cast<int>(uiLang), 0);
        hBtnGuide = makeCtrl(L"BUTTON", L"Guide (F1)", BS_PUSHBUTTON, ID_BTN_GUIDE, 0, boldFont);

        // Shared Game / Mod Folder selector bar
        hTopLblGame = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE, 0, 0, boldFont);
        hTopGameCombo = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_TOP_GAME_COMBO);
        hTopBtnPickGame = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TOP_BTN_PICK_GAME);
        hTopBtnReload = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TOP_BTN_RELOAD);

        // --- Text tab ---
        hTxtLblMode = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE, 0);
        hTxtMode = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_TXT_MODE);
        hTxtLblFile = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE, 0);
        hTxtFile = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_TXT_FILE);
        hTxtLblLeft = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, 0);
        hTxtLeftLang = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_TXT_LEFT_LANG);
        hTxtLblRight = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, 0);
        hTxtRightLang = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_TXT_RIGHT_LANG);

        hTxtLblSearch = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE, 0);
        hTxtSearch = makeCtrl(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, ID_TXT_SEARCH, WS_EX_CLIENTEDGE);
        hTxtChkMod = makeCtrl(L"BUTTON", L"", BS_AUTOCHECKBOX, ID_TXT_CHK_MODIFIED);
        hTxtChkWarn = makeCtrl(L"BUTTON", L"", BS_AUTOCHECKBOX, ID_TXT_CHK_WARNINGS);

        hTxtBtnSave = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_SAVE, 0, boldFont);
        hTxtBtnDiscard = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_DISCARD);
        hTxtBtnRestoreFile = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_RESTORE_FILE);
        hTxtBtnExpCsv = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_EXPORT_CSV);
        hTxtBtnExpModeCsv = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_EXPORT_MODE_CSV);
        hTxtBtnImpCsv = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_IMPORT_CSV);

        hTxtList = makeCtrl(WC_LISTVIEWW, L"",
                            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_OWNERDATA | WS_BORDER | WS_TABSTOP,
                            ID_TXT_LIST);
        ListView_SetExtendedListViewStyle(hTxtList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        auto addCol = [&](HWND lv, int idx, const wchar_t* title, int w) {
            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            col.pszText = const_cast<LPWSTR>(title);
            col.cx = S(w);
            col.iSubItem = idx;
            ListView_InsertColumn(lv, idx, &col);
        };
        addCol(hTxtList, 0, L"#", 46);
        addCol(hTxtList, 1, L"Status", 60);
        addCol(hTxtList, 2, L"Key", 180);
        addCol(hTxtList, 3, L"Left", 400);
        addCol(hTxtList, 4, L"Right", 420);

        hTxtSplitter = makeCtrl(L"MBAACC_SPLITTER", L"", 0, ID_TXT_SPLITTER);
        SetWindowLongPtrW(hTxtSplitter, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

        hTxtLeftLabel = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, ID_TXT_LEFT_LABEL, 0, boldFont);
        hTxtRightLabel = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, ID_TXT_RIGHT_LABEL, 0, boldFont);
        hTxtLeftEdit = makeCtrl(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                ID_TXT_LEFT_EDIT, WS_EX_CLIENTEDGE, editFont);
        hTxtRightEdit = makeCtrl(L"EDIT", L"", ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                                 ID_TXT_RIGHT_EDIT, WS_EX_CLIENTEDGE, editFont);

        hTxtBtnPrev = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_PREV);
        hTxtBtnNext = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_NEXT);
        hTxtBtnNextWarn = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_NEXT_WARN);
        hTxtBtnNewline = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_NEWLINE);
        hTxtBtnCopyLeft = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_COPY_LEFT);
        hTxtBtnRevertEntry = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_TXT_BTN_REVERT_ENTRY);

        // --- Image tab ---
        hImgLblMode = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE, 0);
        hImgMode = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_IMG_MODE);
        hImgLblLeft = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, 0);
        hImgLeftLang = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_IMG_LEFT_LANG);
        hImgLblRight = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, 0);
        hImgRightLang = makeCtrl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_IMG_RIGHT_LANG);

        hImgLblSearch = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_RIGHT, 0);
        hImgSearch = makeCtrl(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, ID_IMG_SEARCH, WS_EX_CLIENTEDGE);
        hImgChkOverride = makeCtrl(L"BUTTON", L"", BS_AUTOCHECKBOX, ID_IMG_CHK_OVERRIDDEN);

        hImgBtnExpOne = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_IMG_BTN_EXPORT_ONE);
        hImgBtnExpBatch = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_IMG_BTN_EXPORT_BATCH);
        hImgBtnImpOne = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_IMG_BTN_IMPORT_ONE, 0, boldFont);
        hImgBtnImpBatch = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_IMG_BTN_IMPORT_BATCH);
        hImgBtnRevOne = makeCtrl(L"BUTTON", L"", BS_PUSHBUTTON, ID_IMG_BTN_REVERT_ONE);
        hImgBtnZoomFit = makeCtrl(L"BUTTON", L"Fit", BS_PUSHBUTTON, ID_IMG_BTN_ZOOM_FIT);
        hImgBtnZoom100 = makeCtrl(L"BUTTON", L"100%", BS_PUSHBUTTON, ID_IMG_BTN_ZOOM_100);
        hImgBtnZoom200 = makeCtrl(L"BUTTON", L"200%", BS_PUSHBUTTON, ID_IMG_BTN_ZOOM_200);
        hImgBtnBgToggle = makeCtrl(L"BUTTON", L"BG", BS_PUSHBUTTON, ID_IMG_BTN_BG_TOGGLE);

        hImgList = makeCtrl(WC_LISTVIEWW, L"",
                            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_OWNERDATA | WS_BORDER | WS_TABSTOP,
                            ID_IMG_LIST);
        ListView_SetExtendedListViewStyle(hImgList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        addCol(hImgList, 0, L"Status", 68);
        addCol(hImgList, 1, L"Mode", 82);
        addCol(hImgList, 2, L"Path", 560);
        addCol(hImgList, 3, L"Ext", 58);
        addCol(hImgList, 4, L"Size", 80);

        hImgSplitter = makeCtrl(L"MBAACC_SPLITTER", L"", 0, ID_IMG_SPLITTER);
        SetWindowLongPtrW(hImgSplitter, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

        hImgLeftLabel = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, ID_IMG_LEFT_LABEL, 0, boldFont);
        hImgRightLabel = makeCtrl(L"STATIC", L"", SS_CENTERIMAGE | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, ID_IMG_RIGHT_LABEL, 0, boldFont);
        hImgLeftCanvas = makeCtrl(L"MBAACC_IMG_CANVAS", L"", WS_BORDER, ID_IMG_LEFT_CANVAS);
        hImgRightCanvas = makeCtrl(L"MBAACC_IMG_CANVAS", L"", WS_BORDER, ID_IMG_RIGHT_CANVAS);
        SetWindowLongPtrW(hImgLeftCanvas, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&leftCanvas));
        SetWindowLongPtrW(hImgRightCanvas, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&rightCanvas));

        hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                  0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_STATUS_BAR)), hInst, nullptr);
        SendMessageW(hStatus, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont), TRUE);

        populateLangCombo(hTxtLeftLang, 0);  // jpn
        populateLangCombo(hTxtRightLang, 1); // zh
        populateLangCombo(hImgLeftLang, 0);  // jpn
        populateLangCombo(hImgRightLang, 1); // zh

        initDirectories();
        applyUiLanguage();
        switchTab(0);
        if (!filteredTextIdx.empty()) ListView_EnsureVisible(hTxtList, 0, FALSE);
    }

    void initDirectories() {
        fs::path exeDir = getExeDirectory();
        releaseRoots = detectReleaseRoots(exeDir);

        SendMessageW(hTopGameCombo, CB_RESETCONTENT, 0, 0);
        for (const auto& r : releaseRoots) {
            SendMessageW(hTopGameCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(r.c_str()));
        }
        if (!releaseRoots.empty()) {
            SendMessageW(hTopGameCombo, CB_SETCURSEL, 0, 0);
            activeReleaseRoot = releaseRoots[0];
            reloadActiveRelease(true);
        } else {
            setStatus(T().gameNotFound);
            updateTitle();
        }
    }

    void reloadActiveRelease(bool resetSelection) {
        if (activeReleaseRoot.empty() || !isReleaseRoot(activeReleaseRoot)) {
            ws = ReleaseWorkspace{};
            doc = LoadedDocument{};
            imgCat = ImageCatalog{};
            filteredTextIdx.clear();
            filteredImgIdx.clear();
            selectedTextRow = -1;
            selectedImgRow = -1;
            ListView_SetItemCountEx(hTxtList, 0, 0);
            ListView_SetItemCountEx(hImgList, 0, 0);
            SendMessageW(hTxtMode, CB_RESETCONTENT, 0, 0);
            SendMessageW(hTxtFile, CB_RESETCONTENT, 0, 0);
            loadSelectedTextToEditors();
            refreshImagePreviews(true);
            setStatus(T().gameNotFound);
            updateTitle();
            return;
        }
        std::string err;
        if (!loadReleaseWorkspace(activeReleaseRoot, ws, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        int keepM = resetSelection ? 0 : curTxtModeIdx;
        int keepF = resetSelection ? 0 : curTxtFileIdx;
        populateModeCombo(keepM, keepF);
        reloadTextDocument();
        reloadImageCatalog();
        updateTitle();
    }

    void switchTab(int tab) {
        const int swTxt = (tab == 0) ? SW_SHOW : SW_HIDE;
        const int swImg = (tab == 1) ? SW_SHOW : SW_HIDE;

        HWND txtCtrls[] = {
            hTxtLblMode, hTxtMode, hTxtLblFile, hTxtFile, hTxtLblLeft, hTxtLeftLang,
            hTxtLblRight, hTxtRightLang, hTxtLblSearch, hTxtSearch, hTxtChkMod, hTxtChkWarn,
            hTxtBtnSave, hTxtBtnDiscard, hTxtBtnRestoreFile, hTxtBtnExpCsv, hTxtBtnExpModeCsv, hTxtBtnImpCsv,
            hTxtList, hTxtSplitter, hTxtLeftLabel, hTxtRightLabel, hTxtLeftEdit, hTxtRightEdit,
            hTxtBtnPrev, hTxtBtnNext, hTxtBtnNextWarn, hTxtBtnNewline, hTxtBtnCopyLeft, hTxtBtnRevertEntry
        };
        HWND imgCtrls[] = {
            hImgLblMode, hImgMode, hImgLblLeft, hImgLeftLang, hImgLblRight, hImgRightLang,
            hImgLblSearch, hImgSearch, hImgChkOverride,
            hImgBtnExpOne, hImgBtnExpBatch, hImgBtnImpOne, hImgBtnImpBatch, hImgBtnRevOne,
            hImgBtnZoomFit, hImgBtnZoom100, hImgBtnZoom200, hImgBtnBgToggle,
            hImgList, hImgSplitter, hImgLeftLabel, hImgRightLabel, hImgLeftCanvas, hImgRightCanvas
        };
        for (HWND h : txtCtrls) ShowWindow(h, swTxt);
        for (HWND h : imgCtrls) ShowWindow(h, swImg);

        layout();
        if (tab == 0) updateTextStatus();
        else {
            updateImageStatus();
            redrawImageCanvases();
        }
    }

    // --- Responsive layout ---

    void autoSizeListColumns(int listW, bool isImageTab) {
        int usable = std::max(S(300), listW - GetSystemMetrics(SM_CXVSCROLL) - S(6));
        if (!isImageTab) {
            int c0 = S(44), c1 = S(58), c2 = S(175);
            int rem = std::max(S(160), usable - c0 - c1 - c2);
            ListView_SetColumnWidth(hTxtList, 0, c0);
            ListView_SetColumnWidth(hTxtList, 1, c1);
            ListView_SetColumnWidth(hTxtList, 2, c2);
            ListView_SetColumnWidth(hTxtList, 3, rem * 48 / 100);
            ListView_SetColumnWidth(hTxtList, 4, rem - (rem * 48 / 100));
        } else {
            int c0 = S(68), c1 = S(82), c3 = S(58), c4 = S(80);
            int rem = std::max(S(160), usable - c0 - c1 - c3 - c4);
            ListView_SetColumnWidth(hImgList, 0, c0);
            ListView_SetColumnWidth(hImgList, 1, c1);
            ListView_SetColumnWidth(hImgList, 2, rem);
            ListView_SetColumnWidth(hImgList, 3, c3);
            ListView_SetColumnWidth(hImgList, 4, c4);
        }
    }

    void layout() {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int W = rc.right - rc.left;
        int H = rc.bottom - rc.top;
        if (W < 240 || H < 240) return;

        SendMessageW(hStatus, WM_SIZE, 0, 0);
        RECT sr{};
        GetWindowRect(hStatus, &sr);
        int statusH = sr.bottom - sr.top;
        int parts[2] = {W * 48 / 100, -1};
        SendMessageW(hStatus, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));

        int pad = S(8);
        int gap = S(6);
        int rowH = S(26);
        int tabH = S(30);
        int splitH = S(7);

        // --- Row 0: Tabs + right-anchored UI Lang + Guide ---
        int wGuide = S(132);
        int wUiCmb = S(96);
        int wUiLbl = S(64);
        int rx = W - pad;
        rx -= wGuide; MoveWindow(hBtnGuide, rx, pad + S(1), wGuide, rowH, TRUE); rx -= gap;
        rx -= wUiCmb; MoveWindow(hUiLangCombo, rx, pad + S(2), wUiCmb, S(240), TRUE); rx -= S(4);
        rx -= wUiLbl; MoveWindow(hLblUiLang, rx, pad + S(1), wUiLbl, rowH, TRUE); rx -= gap;
        MoveWindow(hTab, pad, pad, std::max(S(160), rx - pad), tabH, TRUE);

        // --- Row 1 (Shared): Modded Game / MBAACC_CN Folder Bar ---
        int yGame = pad + tabH + gap;
        int wGameLbl = S(84), wPick = S(86), wReload = S(66);
        int gameW = std::max(S(180), W - pad * 2 - wGameLbl - S(2) - wPick - wReload - gap * 2);
        int gx = pad;
        MoveWindow(hTopLblGame, gx, yGame, wGameLbl, rowH, TRUE); gx += wGameLbl + S(2);
        MoveWindow(hTopGameCombo, gx, yGame, gameW, S(240), TRUE); gx += gameW + gap;
        MoveWindow(hTopBtnPickGame, gx, yGame, wPick, rowH, TRUE); gx += wPick + gap;
        MoveWindow(hTopBtnReload, gx, yGame, std::max(S(48), W - pad - gx), rowH, TRUE);

        int y0 = yGame + rowH + gap;
        int activeTab = TabCtrl_GetCurSel(hTab);

        if (activeTab == 0) {
            // --- Text Tab Row 1: Mode + File + Left/Right Lang ---
            int y = y0;
            int avail = W - pad * 2;
            double k = std::min(1.0, static_cast<double>(avail) / std::max(1, S(860)));
            auto K = [&](int px) { return std::max(S(32), static_cast<int>(std::lround(S(px) * k))); };
            int wMLbl = K(46), wMCmb = K(196), wFLbl = K(42);
            int wLLbl = K(64), wLCmb = K(116), wRLbl = K(64), wRCmb = K(116);
            int leftFixed = wMLbl + S(2) + wMCmb + gap + wFLbl + S(2);
            int rightCluster = wLLbl + S(2) + wLCmb + gap + wRLbl + S(2) + wRCmb;
            int fileW = std::max(S(90), avail - leftFixed - gap - rightCluster);

            int x = pad;
            MoveWindow(hTxtLblMode, x, y, wMLbl, rowH, TRUE); x += wMLbl + S(2);
            MoveWindow(hTxtMode, x, y, wMCmb, S(320), TRUE); x += wMCmb + gap;
            MoveWindow(hTxtLblFile, x, y, wFLbl, rowH, TRUE); x += wFLbl + S(2);
            MoveWindow(hTxtFile, x, y, fileW, S(360), TRUE); x += fileW + gap;
            MoveWindow(hTxtLblLeft, x, y, wLLbl, rowH, TRUE); x += wLLbl + S(2);
            MoveWindow(hTxtLeftLang, x, y, wLCmb, S(240), TRUE); x += wLCmb + gap;
            MoveWindow(hTxtLblRight, x, y, wRLbl, rowH, TRUE); x += wRLbl + S(2);
            MoveWindow(hTxtRightLang, x, y, std::max(S(60), W - pad - x), S(240), TRUE);

            // --- Text Tab Row 2: Search + Filters + Action buttons ---
            y += rowH + gap;
            int bSave = S(114), bDisc = S(72), bRest = S(84), bExp1 = S(76), bExpM = S(82), bImp = S(76);
            int cMod = S(66), cWarn = S(62), sLbl = S(42);
            int actionsW = bSave + bDisc + bRest + bExp1 + bExpM + bImp + gap * 5;
            int filtersW = cMod + cWarn + gap * 2;
            int searchAvail = W - pad * 2 - sLbl - S(2) - filtersW - actionsW - gap * 2;

            int actX = 0;
            if (searchAvail >= S(100)) {
                x = pad;
                MoveWindow(hTxtLblSearch, x, y, sLbl, rowH, TRUE); x += sLbl + S(2);
                MoveWindow(hTxtSearch, x, y + S(1), searchAvail, rowH - S(2), TRUE); x += searchAvail + gap;
                MoveWindow(hTxtChkMod, x, y, cMod, rowH, TRUE); x += cMod + gap;
                MoveWindow(hTxtChkWarn, x, y, cWarn, rowH, TRUE);
                actX = W - pad - actionsW;
            } else {
                x = pad;
                MoveWindow(hTxtLblSearch, x, y, sLbl, rowH, TRUE); x += sLbl + S(2);
                int sw = std::max(S(100), W - pad - x - filtersW - gap);
                MoveWindow(hTxtSearch, x, y + S(1), sw, rowH - S(2), TRUE); x += sw + gap;
                MoveWindow(hTxtChkMod, x, y, cMod, rowH, TRUE); x += cMod + gap;
                MoveWindow(hTxtChkWarn, x, y, cWarn, rowH, TRUE);
                y += rowH + gap;
                actX = pad;
            }
            MoveWindow(hTxtBtnSave, actX, y, bSave, rowH, TRUE); actX += bSave + gap;
            MoveWindow(hTxtBtnDiscard, actX, y, bDisc, rowH, TRUE); actX += bDisc + gap;
            MoveWindow(hTxtBtnRestoreFile, actX, y, bRest, rowH, TRUE); actX += bRest + gap;
            MoveWindow(hTxtBtnExpCsv, actX, y, bExp1, rowH, TRUE); actX += bExp1 + gap;
            MoveWindow(hTxtBtnExpModeCsv, actX, y, bExpM, rowH, TRUE); actX += bExpM + gap;
            MoveWindow(hTxtBtnImpCsv, actX, y, bImp, rowH, TRUE);

            // --- ListView + Splitter + Side-by-Side Editors ---
            y += rowH + gap;
            int totalH = H - statusH - y - pad;
            splitTopY = y;
            splitTotalH = std::max(S(180), totalH);
            int listH = std::clamp(static_cast<int>(totalH * txtSplitRatio), S(90), std::max(S(90), totalH - S(150)));
            int listW = W - pad * 2;
            MoveWindow(hTxtList, pad, y, listW, listH, TRUE);
            autoSizeListColumns(listW, false);

            int ySplit = y + listH;
            MoveWindow(hTxtSplitter, pad, ySplit, listW, splitH, TRUE);

            int yLbl = ySplit + splitH + S(2);
            int lblH = S(22);
            int halfW = (W - pad * 3) / 2;
            int rightW = W - pad * 3 - halfW;
            MoveWindow(hTxtLeftLabel, pad, yLbl, halfW, lblH, TRUE);
            MoveWindow(hTxtRightLabel, pad * 2 + halfW, yLbl, rightW, lblH, TRUE);

            int yEd = yLbl + lblH + S(3);
            int miniH = S(26);
            int edH = std::max(S(60), H - statusH - yEd - miniH - pad - S(4));
            MoveWindow(hTxtLeftEdit, pad, yEd, halfW, edH + miniH + S(4), TRUE);
            MoveWindow(hTxtRightEdit, pad * 2 + halfW, yEd, rightW, edH, TRUE);

            int yMini = yEd + edH + S(4);
            int bx = pad * 2 + halfW;
            int btnGap = S(4);
            int btnW = std::max(S(56), (rightW - btnGap * 5) / 6);
            HWND minis[6] = {hTxtBtnPrev, hTxtBtnNext, hTxtBtnNextWarn, hTxtBtnNewline, hTxtBtnCopyLeft, hTxtBtnRevertEntry};
            for (int i = 0; i < 6; ++i) {
                int w = (i == 5) ? (pad * 2 + halfW + rightW - bx) : btnW;
                MoveWindow(minis[i], bx, yMini, std::max(S(40), w), miniH, TRUE);
                bx += btnW + btnGap;
            }
        } else {
            // --- Image Tab Row 1: Mode + Left/Right Lang + Filter + Replaced ---
            int y = y0;
            int avail2 = W - pad * 2;
            double k2 = std::min(1.0, static_cast<double>(avail2) / std::max(1, S(820)));
            auto K2 = [&](int px) { return std::max(S(32), static_cast<int>(std::lround(S(px) * k2))); };
            int wMLbl = K2(42), wMCmb = K2(114);
            int wLLbl = K2(56), wLCmb = K2(114), wRLbl = K2(56), wRCmb = K2(114);
            int wSLbl = K2(42), wChk = K2(104);
            int fixedR2 = wMLbl + wMCmb + wLLbl + wLCmb + wRLbl + wRCmb + wSLbl + wChk + gap * 4 + S(8);
            int fW = std::max(S(70), avail2 - fixedR2);

            int x = pad;
            MoveWindow(hImgLblMode, x, y, wMLbl, rowH, TRUE); x += wMLbl + S(2);
            MoveWindow(hImgMode, x, y, wMCmb, S(240), TRUE); x += wMCmb + gap;
            MoveWindow(hImgLblLeft, x, y, wLLbl, rowH, TRUE); x += wLLbl + S(2);
            MoveWindow(hImgLeftLang, x, y, wLCmb, S(240), TRUE); x += wLCmb + gap;
            MoveWindow(hImgLblRight, x, y, wRLbl, rowH, TRUE); x += wRLbl + S(2);
            MoveWindow(hImgRightLang, x, y, wRCmb, S(240), TRUE); x += wRCmb + gap;
            MoveWindow(hImgLblSearch, x, y, wSLbl, rowH, TRUE); x += wSLbl + S(2);
            MoveWindow(hImgSearch, x, y + S(1), fW, rowH - S(2), TRUE); x += fW + gap;
            MoveWindow(hImgChkOverride, x, y, std::max(S(56), W - pad - x), rowH, TRUE);

            // --- Image Tab Row 2: Actions + Zoom/BG ---
            y += rowH + gap;
            double k3 = std::min(1.0, static_cast<double>(avail2) / std::max(1, S(860)));
            auto K3 = [&](int px) { return std::max(S(42), static_cast<int>(std::lround(S(px) * k3))); };
            int b1 = K3(104), b2 = K3(114), b3 = K3(110), b4 = K3(114), b5 = K3(96);
            x = pad;
            MoveWindow(hImgBtnExpOne, x, y, b1, rowH, TRUE); x += b1 + gap;
            MoveWindow(hImgBtnExpBatch, x, y, b2, rowH, TRUE); x += b2 + gap;
            MoveWindow(hImgBtnImpOne, x, y, b3, rowH, TRUE); x += b3 + gap;
            MoveWindow(hImgBtnImpBatch, x, y, b4, rowH, TRUE); x += b4 + gap;
            MoveWindow(hImgBtnRevOne, x, y, b5, rowH, TRUE);

            int zFit = K3(44), z100 = K3(48), z200 = K3(48), zBg = K3(74);
            int zx = W - pad;
            zx -= zBg;  MoveWindow(hImgBtnBgToggle, zx, y, zBg, rowH, TRUE); zx -= S(4);
            zx -= z200; MoveWindow(hImgBtnZoom200, zx, y, z200, rowH, TRUE); zx -= S(4);
            zx -= z100; MoveWindow(hImgBtnZoom100, zx, y, z100, rowH, TRUE); zx -= S(4);
            zx -= zFit; MoveWindow(hImgBtnZoomFit, zx, y, zFit, rowH, TRUE);

            // --- Image ListView + Splitter + Canvases ---
            y += rowH + gap;
            int totalH = H - statusH - y - pad;
            splitTopY = y;
            splitTotalH = std::max(S(200), totalH);
            int listH = std::clamp(static_cast<int>(totalH * imgSplitRatio), S(85), std::max(S(85), totalH - S(160)));
            int listW = W - pad * 2;
            MoveWindow(hImgList, pad, y, listW, listH, TRUE);
            autoSizeListColumns(listW, true);

            int ySplit = y + listH;
            MoveWindow(hImgSplitter, pad, ySplit, listW, splitH, TRUE);

            int yLbl = ySplit + splitH + S(2);
            int lblH = S(22);
            int halfW = (W - pad * 3) / 2;
            int rightW = W - pad * 3 - halfW;
            MoveWindow(hImgLeftLabel, pad, yLbl, halfW, lblH, TRUE);
            MoveWindow(hImgRightLabel, pad * 2 + halfW, yLbl, rightW, lblH, TRUE);

            int yCan = yLbl + lblH + S(2);
            int canH = std::max(S(110), H - statusH - yCan - pad);
            MoveWindow(hImgLeftCanvas, pad, yCan, halfW, canH, TRUE);
            MoveWindow(hImgRightCanvas, pad * 2 + halfW, yCan, rightW, canH, TRUE);
            redrawImageCanvases();
        }
    }

    // ================= TEXT TAB LOGIC =================

    bool confirmDiscardUnsaved() {
        size_t mods = doc.modifiedCount();
        if (mods == 0) return true;
        std::wstring msg = toWide(T().msgUnsavedPrompt) + L" (" + std::to_wstring(mods) + L")";
        int r = MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNOCANCEL | MB_ICONQUESTION);
        if (r == IDCANCEL) return false;
        if (r == IDYES) {
            size_t newGlyphs = 0;
            std::string err;
            if (!saveDocument(ws, doc, newGlyphs, err)) {
                MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
                return false;
            }
            reloadImageCatalog(); // keep image tab rev synced
            updateTitle();
        }
        return true;
    }

    void populateFilesForSelectedMode(int selectIndex = 0) {
        int mIdx = static_cast<int>(SendMessageW(hTxtMode, CB_GETCURSEL, 0, 0));
        if (mIdx < 0 || static_cast<size_t>(mIdx) >= ws.modes.size()) return;
        SendMessageW(hTxtFile, CB_RESETCONTENT, 0, 0);
        for (const auto& f : ws.modes[mIdx].files) {
            std::wstring w = toWide(localizedFileName(f.modeId, f.fileId, f.displayName, uiLang));
            SendMessageW(hTxtFile, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
        }
        int cnt = static_cast<int>(ws.modes[mIdx].files.size());
        int clamped = std::clamp(selectIndex, 0, std::max(0, cnt - 1));
        SendMessageW(hTxtFile, CB_SETCURSEL, clamped, 0);
        curTxtFileIdx = clamped;
    }

    void reloadTextDocument() {
        if (activeReleaseRoot.empty() || ws.modes.empty()) return;
        int mIdx = static_cast<int>(SendMessageW(hTxtMode, CB_GETCURSEL, 0, 0));
        int fIdx = static_cast<int>(SendMessageW(hTxtFile, CB_GETCURSEL, 0, 0));
        if (mIdx < 0 || static_cast<size_t>(mIdx) >= ws.modes.size()) return;
        const auto& m = ws.modes[mIdx];
        if (fIdx < 0 || static_cast<size_t>(fIdx) >= m.files.size()) return;

        curTxtModeIdx = mIdx;
        curTxtFileIdx = fIdx;
        curTxtLeftLangIdx = static_cast<int>(SendMessageW(hTxtLeftLang, CB_GETCURSEL, 0, 0));
        curTxtRightLangIdx = static_cast<int>(SendMessageW(hTxtRightLang, CB_GETCURSEL, 0, 0));

        std::string leftLang = getComboLang(hTxtLeftLang);
        std::string rightLang = getComboLang(hTxtRightLang);
        std::string err;
        if (!loadDocument(ws, m.files[fIdx], leftLang, rightLang, doc, err, uiLang)) {
            doc = LoadedDocument{};
            doc.spec = m.files[fIdx];
            filteredTextIdx.clear();
            selectedTextRow = -1;
            ListView_SetItemCountEx(hTxtList, 0, 0);
            SendMessageW(hTxtRightEdit, EM_SETREADONLY, TRUE, 0);
            loadSelectedTextToEditors();
            setStatus(err, ruleHintOneLine(m.files[fIdx].rule, uiLang));
            updateTitle();
            return;
        }
        SendMessageW(hTxtRightEdit, EM_SETREADONLY, doc.targetWritable ? FALSE : TRUE, 0);
        rebuildTextFilter();
        updateTitle();
    }

    void rebuildTextFilter() {
        std::string q = getEditTextUtf8(hTxtSearch);
        bool onlyMod = (SendMessageW(hTxtChkMod, BM_GETCHECK, 0, 0) == BST_CHECKED);
        bool onlyWarn = (SendMessageW(hTxtChkWarn, BM_GETCHECK, 0, 0) == BST_CHECKED);

        filteredTextIdx.clear();
        filteredTextIdx.reserve(doc.entries.size());
        for (size_t i = 0; i < doc.entries.size(); ++i) {
            const auto& e = doc.entries[i];
            if (onlyMod && !e.modified) continue;
            if (onlyWarn && !e.validation.hasError && !e.validation.hasWarning) continue;
            if (!q.empty()) {
                if (!containsInsensitive(e.key, q) &&
                    !containsInsensitive(e.refText, q) &&
                    !containsInsensitive(e.targetText, q)) {
                    continue;
                }
            }
            filteredTextIdx.push_back(i);
        }

        ListView_SetItemCountEx(hTxtList, static_cast<int>(filteredTextIdx.size()), LVSICF_NOINVALIDATEALL);
        InvalidateRect(hTxtList, nullptr, FALSE);
        selectedTextRow = filteredTextIdx.empty() ? -1 : 0;
        if (selectedTextRow >= 0) {
            ListView_SetItemState(hTxtList, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(hTxtList, 0, FALSE);
        }
        loadSelectedTextToEditors();
        updateTextStatus();
    }

    void loadSelectedTextToEditors() {
        updatingUi = true;
        const auto& t = T();
        if (selectedTextRow < 0 || static_cast<size_t>(selectedTextRow) >= filteredTextIdx.size()) {
            SetWindowTextW(hTxtLeftLabel, toWide(t.lblLeftDefault).c_str());
            SetWindowTextW(hTxtRightLabel, toWide(t.lblRightDefault).c_str());
            SetWindowTextW(hTxtLeftEdit, L"");
            SetWindowTextW(hTxtRightEdit, L"");
            rightBannerState = 0;
            InvalidateRect(hTxtRightLabel, nullptr, TRUE);
            updatingUi = false;
            return;
        }
        const auto& e = doc.entries[filteredTextIdx[selectedTextRow]];
        std::string metaStr = formatEntryMetaSummary(e.meta);
        std::string leftHdr = std::string(" ") + t.lblLeftPrefix + " [" + doc.leftLang + "]  " + e.key;
        if (!metaStr.empty()) leftHdr += "  |  " + metaStr;
        leftHdr += "  |  " + std::to_string(countChar(e.refText, '\n') + 1) + " " + t.lblLines;
        if (e.effectiveRule == WrapRuleKind::VnStory) {
            leftHdr += "  |  " + std::string(t.lblPipes) + std::to_string(countChar(e.refText, '|'));
        }
        SetWindowTextW(hTxtLeftLabel, toWide(leftHdr).c_str());

        SetWindowTextW(hTxtLeftEdit, toWide(toCrLf(e.refText)).c_str());
        SetWindowTextW(hTxtRightEdit, toWide(toCrLf(e.targetText)).c_str());
        updateRightHeaderLabel(e);
        updatingUi = false;
    }

    void updateRightHeaderLabel(const TextEntry& e) {
        const auto& t = T();
        std::string hdr = std::string(" ") + t.lblRightPrefix + " [" + doc.rightLang + "]";
        if (!doc.targetWritable) hdr += std::string(" ") + t.lblReadOnly;
        else if (e.modified) hdr += std::string(" ") + t.stMod;
        hdr += "  |  " + std::to_string(e.validation.lineCount) + " " + t.lblLines + " / " +
               std::to_string(e.validation.codepoints) + " " + t.lblChars + " / " +
               t.lblWidth + std::to_string(e.validation.maxLineUnits) + "  |  " + e.validation.summary;
        rightBannerState = e.validation.hasError ? 2 : (e.validation.hasWarning ? 1 : 0);
        SetWindowTextW(hTxtRightLabel, toWide(hdr).c_str());
        InvalidateRect(hTxtRightLabel, nullptr, TRUE);
    }

    void onRightEditChanged() {
        if (updatingUi || !doc.targetWritable) return;
        if (selectedTextRow < 0 || static_cast<size_t>(selectedTextRow) >= filteredTextIdx.size()) return;
        auto& e = doc.entries[filteredTextIdx[selectedTextRow]];
        std::string now = getEditTextUtf8(hTxtRightEdit);
        if (now == e.targetText) return;
        e.targetText = std::move(now);
        e.modified = (e.targetText != e.origTarget);
        e.validation = validateEntry(e.effectiveRule, doc.rightLang, e.refText, e.targetText, e.meta, uiLang);
        updateRightHeaderLabel(e);
        ListView_RedrawItems(hTxtList, selectedTextRow, selectedTextRow);
        const size_t modCount = updateTextStatus();
        updateTitleWithModCount(modCount);
    }

    void selectTextRow(int row) {
        if (filteredTextIdx.empty()) return;
        row = std::clamp(row, 0, static_cast<int>(filteredTextIdx.size()) - 1);
        selectedTextRow = row;
        ListView_SetItemState(hTxtList, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(hTxtList, row, FALSE);
        loadSelectedTextToEditors();
    }

    void jumpNextWarning(bool reverse) {
        if (filteredTextIdx.empty()) return;
        int n = static_cast<int>(filteredTextIdx.size());
        int start = (selectedTextRow < 0) ? 0 : selectedTextRow;
        for (int step = 1; step <= n; ++step) {
            int idx = reverse ? ((start - step + n) % n) : ((start + step) % n);
            const auto& e = doc.entries[filteredTextIdx[idx]];
            if (e.validation.hasError || e.validation.hasWarning) {
                selectTextRow(idx);
                return;
            }
        }
    }

    size_t updateTextStatus() {
        const auto& t = T();
        size_t modCount = 0, warnCount = 0;
        doc.countStats(modCount, warnCount);
        std::string left;
        if (!doc.targetNotice.empty()) left = doc.targetNotice + "  |  ";
        left += "rev=" + ws.rev.substr(0, 8) + " | " +
                std::string(t.lblTotal) + " " + std::to_string(doc.entries.size()) + " | " +
                t.lblShown + " " + std::to_string(filteredTextIdx.size()) + " | " +
                t.lblModified + " " + std::to_string(modCount) + " | " +
                t.lblAlerts + " " + std::to_string(warnCount);
        setStatus(left, ruleHintOneLine(doc.spec.rule, uiLang));
        return modCount;
    }

    void doSaveText() {
        const auto& t = T();
        if (!doc.targetWritable) {
            MessageBoxW(hwnd, toWide(t.msgReadOnly).c_str(), toWide(t.dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
            return;
        }
        size_t mods = doc.modifiedCount();
        if (mods == 0) {
            setStatus(t.msgNoChangesToSave, ruleHintOneLine(doc.spec.rule, uiLang));
            return;
        }
        size_t newGlyphs = 0;
        std::string err;
        if (!saveDocument(ws, doc, newGlyphs, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(t.dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        reloadImageCatalog(); // keep image tab rev synchronized!
        InvalidateRect(hTxtList, nullptr, FALSE);
        loadSelectedTextToEditors();
        updateTitle();
        std::string msg = std::string(t.msgSavedNotice) + doc.rightRelPath +
                          " (" + std::to_string(mods) + ", rev=" + ws.rev.substr(0, 8) + ")";
        if (newGlyphs > 0) msg += " [+" + std::to_string(newGlyphs) + " FNT glyphs]";
        setStatus(msg, ruleHintOneLine(doc.spec.rule, uiLang));
    }

    void doRestoreTextFile() {
        const auto& t = T();
        if (doc.rightRelPath.empty()) return;
        const bool canDemoteStock = (doc.rightLang == "jpn" || doc.rightLang == "eng") &&
                                    !doc.spec.stockContainer.empty() && ws.hasRelPath(doc.rightRelPath);
        if (!doc.hasBackup && !canDemoteStock) {
            MessageBoxW(hwnd, toWide(t.msgNoBackup).c_str(), toWide(t.dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (MessageBoxW(hwnd, toWide(t.msgRestoreFileConfirm).c_str(), toWide(t.dlgConfirm).c_str(), MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        std::string err;
        if (!revertDocumentToOriginal(ws, doc, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(t.dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        reloadTextDocument();
        reloadImageCatalog();
        MessageBoxW(hwnd, (toWide(t.msgRestoreFileDone) + L" (rev=" + toWide(ws.rev) + L")").c_str(),
                    toWide(t.dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doExportSingleCsv() {
        if (doc.entries.empty()) return;
        std::wstring defName = toWide(doc.spec.modeId + "_" + doc.spec.fileId + "_" + doc.rightLang + ".csv");
        fs::path outPath;
        if (!pickSaveFile(L"CSV (*.csv)\0*.csv\0All (*.*)\0*.*\0", L"csv", defName, outPath)) return;
        auto rows = buildCsvRowsForDocument(doc);
        std::string err;
        if (!writeFileAtomic(outPath, writeCsvUtf8Bom(rows), err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        std::wstring msg = toWide(T().msgExportCsvDone) + outPath.wstring() + L" (" + std::to_wstring(rows.size()) + L")";
        MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doExportModeCsv() {
        int mIdx = static_cast<int>(SendMessageW(hTxtMode, CB_GETCURSEL, 0, 0));
        if (mIdx < 0 || static_cast<size_t>(mIdx) >= ws.modes.size()) return;
        const auto& m = ws.modes[mIdx];
        std::string leftLang = getComboLang(hTxtLeftLang);
        std::string rightLang = getComboLang(hTxtRightLang);
        std::wstring defName = toWide(m.id + "_ALL_" + rightLang + ".csv");
        fs::path outPath;
        if (!pickSaveFile(L"CSV (*.csv)\0*.csv\0All (*.*)\0*.*\0", L"csv", defName, outPath)) return;

        std::vector<CsvRow> allRows;
        for (const auto& f : m.files) {
            LoadedDocument tmp;
            std::string err;
            if (f.fileId == doc.spec.fileId && m.id == doc.spec.modeId &&
                doc.leftLang == leftLang && doc.rightLang == rightLang && !doc.entries.empty()) {
                auto r = buildCsvRowsForDocument(doc);
                allRows.insert(allRows.end(), std::make_move_iterator(r.begin()), std::make_move_iterator(r.end()));
            } else if (loadDocument(ws, f, leftLang, rightLang, tmp, err, uiLang)) {
                auto r = buildCsvRowsForDocument(tmp);
                allRows.insert(allRows.end(), std::make_move_iterator(r.begin()), std::make_move_iterator(r.end()));
            }
        }
        std::string err;
        if (!writeFileAtomic(outPath, writeCsvUtf8Bom(allRows), err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        std::wstring msg = toWide(T().msgExportModeCsvDone) + outPath.wstring() + L" (" + std::to_wstring(allRows.size()) + L")";
        MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doImportCsv() {
        fs::path inPath;
        if (!pickOpenFile(L"CSV (*.csv)\0*.csv\0All (*.*)\0*.*\0", inPath)) return;
        std::vector<CsvRow> rows;
        std::string err;
        if (!readCsvRows(inPath, rows, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }

        std::map<std::pair<std::string_view, std::string_view>, std::vector<size_t>> rowsByTarget;
        for (size_t i = 0; i < rows.size(); ++i) {
            if (!rows[i].mode.empty() && !rows[i].file.empty()) {
                rowsByTarget[{rows[i].mode, rows[i].file}].push_back(i);
            }
        }
        if (rowsByTarget.size() > 1) {
            std::string rightLang = getComboLang(hTxtRightLang);
            std::string leftLang = getComboLang(hTxtLeftLang);
            size_t totalChanged = 0, totalErrs = 0;
            std::vector<LoadedDocument> docsToSave;
            for (const auto& [targetKey, rowIndices] : rowsByTarget) {
                const auto& [mid, fid] = targetKey;
                for (const auto& m : ws.modes) {
                    if (m.id != mid) continue;
                    for (const auto& f : m.files) {
                        if (f.fileId != fid) continue;
                        LoadedDocument tmp;
                        std::string lerr;
                        if (loadDocument(ws, f, leftLang, rightLang, tmp, lerr, uiLang) && tmp.targetWritable) {
                            std::vector<CsvRow> targetRows;
                            targetRows.reserve(rowIndices.size());
                            for (size_t idx : rowIndices) targetRows.push_back(rows[idx]);
                            auto s = applyCsvToDocument(tmp, targetRows, false, uiLang);
                            if (s.matchedChanged > 0) {
                                totalChanged += s.matchedChanged;
                                totalErrs += s.newErrors;
                                docsToSave.push_back(std::move(tmp));
                            }
                        }
                        break;
                    }
                    break;
                }
            }
            if (totalChanged == 0) {
                MessageBoxW(hwnd, toWide(T().msgCsvNoChanges).c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
                return;
            }
            std::wstring ask = toWide(T().msgBatchCsvPrompt) + L"\n\nFiles: " + std::to_wstring(docsToSave.size()) +
                               L" | Changed: " + std::to_wstring(totalChanged) + L" | Errors: " + std::to_wstring(totalErrs);
            if (MessageBoxW(hwnd, ask.c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            if (!confirmDiscardUnsaved()) return;

            std::vector<LoadedDocument*> ptrs;
            ptrs.reserve(docsToSave.size());
            for (auto& d : docsToSave) ptrs.push_back(&d);
            size_t newGlyphs = 0;
            std::string serr;
            if (!saveDocumentsBatch(ws, ptrs, newGlyphs, serr)) {
                MessageBoxW(hwnd, toWide(serr).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
                return;
            }
            reloadTextDocument();
            reloadImageCatalog();
            std::wstring doneMsg = toWide(T().msgBatchCsvDone) + L" (" + std::to_wstring(totalChanged) +
                                   L", rev=" + toWide(ws.rev.substr(0, 8)) + L")";
            if (newGlyphs > 0) doneMsg += L" [+" + std::to_wstring(newGlyphs) + L" FNT glyphs]";
            MessageBoxW(hwnd, doneMsg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
            return;
        }

        if (!doc.targetWritable) {
            MessageBoxW(hwnd, toWide(T().msgReadOnly).c_str(), toWide(T().dlgWarn).c_str(), MB_OK | MB_ICONWARNING);
            return;
        }
        auto dry = applyCsvToDocument(doc, rows, true, uiLang);
        if (dry.matchedChanged == 0) {
            MessageBoxW(hwnd, toWide(T().msgCsvNoChanges).c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
            return;
        }
        std::wstring summary = L"Changed: " + std::to_wstring(dry.matchedChanged) +
                               L" | Unchanged: " + std::to_wstring(dry.matchedUnchanged) +
                               L" | Unmatched: " + std::to_wstring(dry.unmatchedKeys) +
                               L"\nErrors: " + std::to_wstring(dry.newErrors) +
                               L" | Warnings: " + std::to_wstring(dry.newWarnings) + L"\n\n" +
                               toWide(T().msgSingleCsvPrompt);
        if (MessageBoxW(hwnd, summary.c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNO | MB_ICONQUESTION) != IDYES) return;

        applyCsvToDocument(doc, rows, false, uiLang);
        rebuildTextFilter();
        updateTitle();
    }

    // ================= IMAGE TAB LOGIC =================

    void reloadImageCatalog() {
        if (activeReleaseRoot.empty() || !isReleaseRoot(activeReleaseRoot)) {
            imgCat = ImageCatalog{};
            filteredImgIdx.clear();
            selectedImgRow = -1;
            ListView_SetItemCountEx(hImgList, 0, 0);
            refreshImagePreviews(true);
            return;
        }
        std::string leftLang = getComboLang(hImgLeftLang);
        std::string rightLang = getComboLang(hImgRightLang);
        std::string err;
        if (!loadImageCatalog(activeReleaseRoot, leftLang, rightLang, imgCat, err)) {
            imgCat = ImageCatalog{};
            filteredImgIdx.clear();
            selectedImgRow = -1;
            ListView_SetItemCountEx(hImgList, 0, 0);
            refreshImagePreviews(true);
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        std::string prevMode = getSelectedImageMode();
        SendMessageW(hImgMode, CB_RESETCONTENT, 0, 0);
        SendMessageW(hImgMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(toWide(T().allModesItem).c_str()));
        int selIdx = 0;
        for (size_t i = 0; i < imgCat.availableModes.size(); ++i) {
            std::wstring w = toWide(imgCat.availableModes[i]);
            SendMessageW(hImgMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(w.c_str()));
            if (imgCat.availableModes[i] == prevMode) selIdx = static_cast<int>(i) + 1;
        }
        SendMessageW(hImgMode, CB_SETCURSEL, selIdx, 0);
        rebuildImageFilter();
    }

    std::string getSelectedImageMode() const {
        int sel = static_cast<int>(SendMessageW(hImgMode, CB_GETCURSEL, 0, 0));
        if (sel <= 0 || static_cast<size_t>(sel - 1) >= imgCat.availableModes.size()) return "all";
        return imgCat.availableModes[sel - 1];
    }

    void rebuildImageFilter() {
        std::string modeF = getSelectedImageMode();
        std::string q = getEditTextUtf8(hImgSearch);
        bool onlyOv = (SendMessageW(hImgChkOverride, BM_GETCHECK, 0, 0) == BST_CHECKED);

        filteredImgIdx.clear();
        filteredImgIdx.reserve(imgCat.assets.size());
        for (size_t i = 0; i < imgCat.assets.size(); ++i) {
            const auto& a = imgCat.assets[i];
            if (modeF != "all" && a.mode != modeF) continue;
            if (onlyOv && !a.hasBackup) continue;
            if (!q.empty() && !containsInsensitive(a.subPath, q) && !containsInsensitive(a.mode, q)) continue;
            filteredImgIdx.push_back(i);
        }
        ListView_SetItemCountEx(hImgList, static_cast<int>(filteredImgIdx.size()), LVSICF_NOINVALIDATEALL);
        InvalidateRect(hImgList, nullptr, FALSE);
        selectedImgRow = filteredImgIdx.empty() ? -1 : 0;
        if (selectedImgRow >= 0) {
            ListView_SetItemState(hImgList, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        }
        refreshImagePreviews(true);
        if (TabCtrl_GetCurSel(hTab) == 1) updateImageStatus();
    }

    void updateImageStatus() {
        const auto& t = T();
        size_t ovCount = 0;
        for (const auto& a : imgCat.assets) if (a.hasBackup) ++ovCount;
        std::string left = "rev=" + imgCat.rev.substr(0, 8) + " | " + t.lblTotal + " " + std::to_string(imgCat.assets.size()) +
                           " | " + t.lblShown + " " + std::to_string(filteredImgIdx.size()) +
                           " | " + t.stReplaced + " " + std::to_string(ovCount);
        setStatus(left, t.imgHintRight);
    }

    void redrawImageCanvases() {
        auto rerender = [&](HWND hCan, CanvasView& cv) {
            cv.clearBmp();
            if (cv.source.empty()) {
                InvalidateRect(hCan, nullptr, TRUE);
                return;
            }
            RECT rc{};
            GetClientRect(hCan, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 4 && h > 4) {
                cv.cachedBmp = renderViewportBitmap(cv.source, w, h, imgZoom, imgPanX, imgPanY, lightChecker, cv.effectiveZoom);
                cv.cachedW = w;
                cv.cachedH = h;
            }
            InvalidateRect(hCan, nullptr, FALSE);
        };
        rerender(hImgLeftCanvas, leftCanvas);
        rerender(hImgRightCanvas, rightCanvas);
    }

    void setImageZoom(double newZoom, bool resetPan = true) {
        imgZoom = newZoom;
        if (resetPan) { imgPanX = 0.0; imgPanY = 0.0; }
        redrawImageCanvases();
    }

    void refreshImagePreviews(bool resetView = true) {
        if (resetView) {
            imgZoom = 0.0;
            imgPanX = 0.0;
            imgPanY = 0.0;
        }
        leftCanvas.clearAll();
        rightCanvas.clearAll();

        const auto& t = T();
        if (selectedImgRow < 0 || static_cast<size_t>(selectedImgRow) >= filteredImgIdx.size()) {
            SetWindowTextW(hImgLeftLabel, toWide(t.lblImgLeftDefault).c_str());
            SetWindowTextW(hImgRightLabel, toWide(t.lblImgRightDefault).c_str());
            leftCanvas.placeholder = toWide(t.noSelection);
            rightCanvas.placeholder = toWide(t.noSelection);
            redrawImageCanvases();
            return;
        }

        const auto& a = imgCat.assets[filteredImgIdx[selectedImgRow]];

        {
            ImageMeta meta;
            std::string srcTag, err;
            if (loadLeftReferenceImage(imgCat, a, leftCanvas.source, meta, srcTag, err)) {
                std::string lbl = std::string(t.lblLeftPrefix) + " [" + imgCat.leftLang + "]  " +
                                  std::to_string(meta.width) + "x" + std::to_string(meta.height) +
                                  "  " + meta.format + "  |  " + srcTag;
                SetWindowTextW(hImgLeftLabel, toWide(lbl).c_str());
            } else {
                leftCanvas.placeholder = toWide(t.noLeftImg);
                SetWindowTextW(hImgLeftLabel, toWide(std::string(t.lblLeftPrefix) + " [" + imgCat.leftLang + "]").c_str());
            }
        }

        if (a.hasRight) {
            ImageMeta meta;
            std::string err;
            if (loadAnyImage(a.rightPhysical, rightCanvas.source, meta, err)) {
                std::string lbl = std::string(t.lblRightPrefix) + " [" + imgCat.rightLang + "]";
                if (a.hasBackup) lbl += std::string(" [") + t.stReplaced + "]";
                lbl += "  " + std::to_string(meta.width) + "x" + std::to_string(meta.height) +
                       "  " + meta.format + "  |  " + a.rightRelPath;
                SetWindowTextW(hImgRightLabel, toWide(lbl).c_str());
            } else {
                rightCanvas.placeholder = toWide(std::string(t.decodeFailed) + ": " + err);
                SetWindowTextW(hImgRightLabel, toWide(std::string(t.lblRightPrefix) + " [" + imgCat.rightLang + "]").c_str());
            }
        }
        redrawImageCanvases();
    }

    void syncWorkspaceRevAfterImageChange() {
        ws.rev = imgCat.rev;
        updateTitle();
    }

    void doExportOneImage() {
        if (selectedImgRow < 0 || static_cast<size_t>(selectedImgRow) >= filteredImgIdx.size()) return;
        const auto& a = imgCat.assets[filteredImgIdx[selectedImgRow]];
        fs::path fname = fs::path(toWide(a.subPath)).filename();
        std::wstring defName = fname.wstring();
        const wchar_t* filter = L"PNG (*.png)\0*.png\0Original (*.*)\0*.*\0";
        const wchar_t* defExt = L"png";
        if (a.ext == ".dds") {
            fs::path pngName = fname;
            pngName.replace_extension(L".png");
            defName = pngName.wstring();
            filter = L"PNG (decoded from DDS) (*.png)\0*.png\0Original DDS (*.dds)\0*.dds\0";
        } else if (a.ext == ".bmp") {
            filter = L"Original BMP (*.bmp)\0*.bmp\0PNG (*.png)\0*.png\0";
            defExt = L"bmp";
        } else if (a.ext == ".jpg" || a.ext == ".jpeg") {
            filter = L"Original JPG (*.jpg)\0*.jpg\0PNG (*.png)\0*.png\0";
            defExt = L"jpg";
        }
        fs::path outPath;
        if (!pickSaveFile(filter, defExt, defName, outPath)) return;
        std::string dstExt = toLowerAscii(toUtf8(outPath.extension().wstring()));
        std::string err;
        if (!exportSingleImage(a, outPath, dstExt == ".png" && a.ext == ".dds", err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        MessageBoxW(hwnd, (toWide(T().msgExportImgDone) + outPath.wstring()).c_str(),
                    toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doBatchExportImages() {
        if (imgCat.assets.empty()) return;
        fs::path outDir;
        if (!pickFolderDialog(toWide(T().msgPickExpDir), outDir)) return;
        int convDds = MessageBoxW(hwnd, toWide(T().msgDdsPngPrompt).c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNOCANCEL | MB_ICONQUESTION);
        if (convDds == IDCANCEL) return;
        int incRef = MessageBoxW(hwnd, toWide(T().msgRefImgPrompt).c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNOCANCEL | MB_ICONQUESTION);
        if (incRef == IDCANCEL) return;

        auto sum = batchExportImages(imgCat, getSelectedImageMode(), outDir, convDds == IDYES, incRef == IDYES);
        std::wstring msg = toWide(T().msgBatchExpDone) + L"\n\nExported: " + std::to_wstring(sum.exportedOrImported) +
                           L" | Failed: " + std::to_wstring(sum.failed) + L"\n" + outDir.wstring();
        if (!sum.firstError.empty()) msg += L"\n" + toWide(sum.firstError);
        MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void reselectImageBySubPath(const std::string& keepSub) {
        for (size_t i = 0; i < filteredImgIdx.size(); ++i) {
            if (imgCat.assets[filteredImgIdx[i]].subPath == keepSub) {
                selectedImgRow = static_cast<int>(i);
                ListView_SetItemState(hImgList, selectedImgRow, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                ListView_EnsureVisible(hImgList, selectedImgRow, FALSE);
                refreshImagePreviews(false);
                break;
            }
        }
    }

    void doImportOneImage() {
        if (selectedImgRow < 0 || static_cast<size_t>(selectedImgRow) >= filteredImgIdx.size()) return;
        const auto& a = imgCat.assets[filteredImgIdx[selectedImgRow]];
        fs::path inPath;
        if (!pickOpenFile(L"Images (*.png;*.dds;*.bmp;*.jpg;*.jpeg)\0*.png;*.dds;*.bmp;*.jpg;*.jpeg\0All (*.*)\0*.*\0", inPath))
            return;

        std::string dimWarn, err;
        std::string keepSub = a.subPath;
        if (!replaceSingleImage(imgCat, a, inPath, dimWarn, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        syncWorkspaceRevAfterImageChange();
        reloadImageCatalog();
        reselectImageBySubPath(keepSub);
        std::wstring msg = toWide(T().msgReplaceDone) + L"\nrev=" + toWide(imgCat.rev);
        if (!dimWarn.empty()) msg += L"\n\n" + toWide(T().msgDimWarnPrefix) + toWide(dimWarn);
        MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doBatchImportImages() {
        if (imgCat.assets.empty()) return;
        fs::path inDir;
        if (!pickFolderDialog(toWide(T().msgPickImpDir), inDir)) return;
        std::string err;
        auto sum = batchImportImages(imgCat, getSelectedImageMode(), inDir, err);
        syncWorkspaceRevAfterImageChange();
        reloadImageCatalog();
        std::wstring msg = toWide(T().msgBatchImpDone) + L"\n\nReplaced: " + std::to_wstring(sum.exportedOrImported) +
                           L" | Skipped: " + std::to_wstring(sum.skipped) +
                           L" | SizeDiff: " + std::to_wstring(sum.dimWarnings) +
                           L" | Failed: " + std::to_wstring(sum.failed) + L"\nrev=" + toWide(imgCat.rev);
        if (!sum.firstError.empty()) msg += L"\n" + toWide(sum.firstError);
        MessageBoxW(hwnd, msg.c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void doRevertOneImage() {
        if (selectedImgRow < 0 || static_cast<size_t>(selectedImgRow) >= filteredImgIdx.size()) return;
        const auto& a = imgCat.assets[filteredImgIdx[selectedImgRow]];
        if (!a.hasBackup) {
            MessageBoxW(hwnd, toWide(T().msgNoBackup).c_str(), toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (MessageBoxW(hwnd, toWide(T().msgRevertConfirm).c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        std::string keepSub = a.subPath;
        std::string err;
        if (!revertSingleImage(imgCat, a, err)) {
            MessageBoxW(hwnd, toWide(err).c_str(), toWide(T().dlgErr).c_str(), MB_OK | MB_ICONERROR);
            return;
        }
        syncWorkspaceRevAfterImageChange();
        reloadImageCatalog();
        reselectImageBySubPath(keepSub);
        MessageBoxW(hwnd, (toWide(T().msgRevertDone) + L" (rev=" + toWide(imgCat.rev) + L")").c_str(),
                    toWide(T().dlgInfo).c_str(), MB_OK | MB_ICONINFORMATION);
    }

    void showGuideWindow() {
        if (hGuideWnd && IsWindow(hGuideWnd)) {
            SetForegroundWindow(hGuideWnd);
            return;
        }
        hGuideWnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"MBAACC_GUIDE_WND",
                                    toWide(T().dlgGuideTitle).c_str(),
                                    WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                    CW_USEDEFAULT, CW_USEDEFAULT, S(840), S(600),
                                    hwnd, nullptr, hInst, this);
    }

    // ================= WINDOW MESSAGES =================

    LRESULT handleNotify(NMHDR* nm) {
        if (nm->idFrom == ID_TAB_MAIN && nm->code == TCN_SELCHANGE) {
            switchTab(TabCtrl_GetCurSel(hTab));
            return 0;
        }

        const auto& t = T();
        if (nm->idFrom == ID_TXT_LIST) {
            if (nm->code == LVN_GETDISPINFOW) {
                auto* di = reinterpret_cast<NMLVDISPINFOW*>(nm);
                int row = di->item.iItem;
                if (row < 0 || static_cast<size_t>(row) >= filteredTextIdx.size()) return 0;
                const auto& e = doc.entries[filteredTextIdx[row]];
                if ((di->item.mask & LVIF_TEXT) && di->item.pszText && di->item.cchTextMax > 0) {
                    switch (di->item.iSubItem) {
                    case 0:
                        swprintf_s(di->item.pszText, static_cast<size_t>(di->item.cchTextMax), L"%zu", filteredTextIdx[row] + 1);
                        break;
                    case 1: {
                        const char* st = e.validation.hasError
                            ? (e.modified ? t.stModErr : t.stErr)
                            : (e.validation.hasWarning ? (e.modified ? t.stModWarn : t.stWarn)
                                                       : (e.modified ? t.stMod : t.stOk));
                        copyUtf8ToListView(st, di->item.pszText, di->item.cchTextMax);
                        break;
                    }
                    case 2:
                        copyUtf8ToListView(e.key, di->item.pszText, di->item.cchTextMax);
                        break;
                    case 3:
                        if (e.refText.find('\n') == std::string::npos) {
                            copyUtf8ToListView(e.refText, di->item.pszText, di->item.cchTextMax);
                        } else {
                            copyUtf8ToListView(replaceAll(e.refText, "\n", " ↵ "), di->item.pszText, di->item.cchTextMax);
                        }
                        break;
                    case 4:
                        if (e.targetText.find('\n') == std::string::npos) {
                            copyUtf8ToListView(e.targetText, di->item.pszText, di->item.cchTextMax);
                        } else {
                            copyUtf8ToListView(replaceAll(e.targetText, "\n", " ↵ "), di->item.pszText, di->item.cchTextMax);
                        }
                        break;
                    }
                }
                return 0;
            }
            if (nm->code == LVN_ITEMCHANGED) {
                auto* lv = reinterpret_cast<NMLISTVIEW*>(nm);
                if ((lv->uNewState & LVIS_SELECTED) && lv->iItem != selectedTextRow) {
                    selectedTextRow = lv->iItem;
                    loadSelectedTextToEditors();
                }
                return 0;
            }
            if (nm->code == NM_DBLCLK) {
                if (doc.targetWritable) SetFocus(hTxtRightEdit);
                return 0;
            }
            if (nm->code == NM_CUSTOMDRAW) {
                auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(nm);
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    size_t row = static_cast<size_t>(cd->nmcd.dwItemSpec);
                    if (row < filteredTextIdx.size()) {
                        const auto& e = doc.entries[filteredTextIdx[row]];
                        if (e.validation.hasError) cd->clrTextBk = RGB(255, 232, 234);
                        else if (e.modified) cd->clrTextBk = RGB(230, 243, 255);
                        else if (e.validation.hasWarning) cd->clrTextBk = RGB(255, 248, 224);
                    }
                    return CDRF_NEWFONT;
                }
            }
        }

        if (nm->idFrom == ID_IMG_LIST) {
            if (nm->code == LVN_GETDISPINFOW) {
                auto* di = reinterpret_cast<NMLVDISPINFOW*>(nm);
                int row = di->item.iItem;
                if (row < 0 || static_cast<size_t>(row) >= filteredImgIdx.size()) return 0;
                const auto& a = imgCat.assets[filteredImgIdx[row]];
                if ((di->item.mask & LVIF_TEXT) && di->item.pszText && di->item.cchTextMax > 0) {
                    switch (di->item.iSubItem) {
                    case 0:
                        copyUtf8ToListView(a.hasBackup ? t.stReplaced : t.stStock, di->item.pszText, di->item.cchTextMax);
                        break;
                    case 1:
                        copyUtf8ToListView(a.mode, di->item.pszText, di->item.cchTextMax);
                        break;
                    case 2:
                        copyUtf8ToListView(a.subPath, di->item.pszText, di->item.cchTextMax);
                        break;
                    case 3:
                        copyUtf8ToListView(a.ext, di->item.pszText, di->item.cchTextMax);
                        break;
                    case 4:
                        if (a.rightBytes >= 1024)
                            swprintf_s(di->item.pszText, static_cast<size_t>(di->item.cchTextMax), L"%.1f KB", a.rightBytes / 1024.0);
                        else
                            swprintf_s(di->item.pszText, static_cast<size_t>(di->item.cchTextMax), L"%llu B", static_cast<unsigned long long>(a.rightBytes));
                        break;
                    }
                }
                return 0;
            }
            if (nm->code == LVN_ITEMCHANGED) {
                auto* lv = reinterpret_cast<NMLISTVIEW*>(nm);
                if ((lv->uNewState & LVIS_SELECTED) && lv->iItem != selectedImgRow) {
                    selectedImgRow = lv->iItem;
                    refreshImagePreviews(true);
                }
                return 0;
            }
            if (nm->code == NM_CUSTOMDRAW) {
                auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(nm);
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    size_t row = static_cast<size_t>(cd->nmcd.dwItemSpec);
                    if (row < filteredImgIdx.size()) {
                        const auto& a = imgCat.assets[filteredImgIdx[row]];
                        if (a.hasBackup) cd->clrTextBk = RGB(228, 248, 233);
                    }
                    return CDRF_NEWFONT;
                }
            }
        }
        return 0;
    }

    bool confirmComboSwitch(HWND hCombo, int& curIdx) {
        int newSel = static_cast<int>(SendMessageW(hCombo, CB_GETCURSEL, 0, 0));
        if (newSel == curIdx) return false;
        if (!confirmDiscardUnsaved()) {
            SendMessageW(hCombo, CB_SETCURSEL, curIdx, 0);
            return false;
        }
        curIdx = newSel;
        return true;
    }

    void handleCommand(int id, int code) {
        switch (id) {
        case ID_UI_LANG:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(hUiLangCombo, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(UiLang::Count)) {
                    uiLang = static_cast<UiLang>(sel);
                    saveUiLang(uiLang);
                    applyUiLanguage();
                }
            }
            break;
        case ID_BTN_GUIDE:
            showGuideWindow();
            break;
        case ID_TOP_GAME_COMBO:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(hTopGameCombo, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && static_cast<size_t>(sel) < releaseRoots.size()) {
                    if (_wcsicmp(releaseRoots[sel].c_str(), activeReleaseRoot.c_str()) == 0) return;
                    if (!confirmDiscardUnsaved()) {
                        for (size_t i = 0; i < releaseRoots.size(); ++i) {
                            if (_wcsicmp(releaseRoots[i].c_str(), activeReleaseRoot.c_str()) == 0) {
                                SendMessageW(hTopGameCombo, CB_SETCURSEL, static_cast<WPARAM>(i), 0);
                                break;
                            }
                        }
                        return;
                    }
                    activeReleaseRoot = releaseRoots[sel];
                    reloadActiveRelease(true);
                }
            }
            break;
        case ID_TOP_BTN_PICK_GAME: {
            fs::path picked;
            if (pickFolderDialog(toWide(T().msgPickGameTitle), picked)) {
                fs::path norm = normalizeReleaseRoot(picked);
                if (norm.empty()) {
                    MessageBoxW(hwnd, toWide(T().msgInvalidGame).c_str(), toWide(T().dlgWarn).c_str(), MB_OK | MB_ICONWARNING);
                    return;
                }
                if (!confirmDiscardUnsaved()) return;
                activeReleaseRoot = norm;
                int existingIdx = -1;
                for (size_t i = 0; i < releaseRoots.size(); ++i) {
                    if (_wcsicmp(releaseRoots[i].c_str(), norm.c_str()) == 0) {
                        existingIdx = static_cast<int>(i);
                        break;
                    }
                }
                if (existingIdx >= 0) {
                    SendMessageW(hTopGameCombo, CB_SETCURSEL, existingIdx, 0);
                } else {
                    releaseRoots.insert(releaseRoots.begin(), norm);
                    SendMessageW(hTopGameCombo, CB_INSERTSTRING, 0, reinterpret_cast<LPARAM>(norm.c_str()));
                    SendMessageW(hTopGameCombo, CB_SETCURSEL, 0, 0);
                }
                reloadActiveRelease(true);
            }
            break;
        }
        case ID_TOP_BTN_RELOAD:
            if (!confirmDiscardUnsaved()) return;
            reloadActiveRelease(false);
            break;

        // Text tab
        case ID_TXT_MODE:
            if (code == CBN_SELCHANGE && confirmComboSwitch(hTxtMode, curTxtModeIdx)) {
                populateFilesForSelectedMode(0);
                reloadTextDocument();
            }
            break;
        case ID_TXT_FILE:
            if (code == CBN_SELCHANGE && confirmComboSwitch(hTxtFile, curTxtFileIdx)) {
                reloadTextDocument();
            }
            break;
        case ID_TXT_LEFT_LANG:
            if (code == CBN_SELCHANGE && confirmComboSwitch(hTxtLeftLang, curTxtLeftLangIdx)) {
                reloadTextDocument();
            }
            break;
        case ID_TXT_RIGHT_LANG:
            if (code == CBN_SELCHANGE && confirmComboSwitch(hTxtRightLang, curTxtRightLangIdx)) {
                reloadTextDocument();
            }
            break;
        case ID_TXT_SEARCH:
            if (code == EN_CHANGE) rebuildTextFilter();
            break;
        case ID_TXT_CHK_MODIFIED:
        case ID_TXT_CHK_WARNINGS:
            rebuildTextFilter();
            break;
        case ID_TXT_RIGHT_EDIT:
            if (code == EN_CHANGE) onRightEditChanged();
            break;
        case ID_TXT_BTN_SAVE:
            doSaveText();
            break;
        case ID_TXT_BTN_DISCARD:
            if (doc.modifiedCount() > 0 &&
                MessageBoxW(hwnd, toWide(T().msgDiscardAllPrompt).c_str(), toWide(T().dlgConfirm).c_str(), MB_YESNO | MB_ICONQUESTION) == IDYES) {
                reloadTextDocument();
            }
            break;
        case ID_TXT_BTN_RESTORE_FILE:
            doRestoreTextFile();
            break;
        case ID_TXT_BTN_EXPORT_CSV: doExportSingleCsv(); break;
        case ID_TXT_BTN_EXPORT_MODE_CSV: doExportModeCsv(); break;
        case ID_TXT_BTN_IMPORT_CSV: doImportCsv(); break;
        case ID_TXT_BTN_PREV: selectTextRow(selectedTextRow - 1); break;
        case ID_TXT_BTN_NEXT: selectTextRow(selectedTextRow + 1); break;
        case ID_TXT_BTN_NEXT_WARN: jumpNextWarning(false); break;
        case ID_TXT_BTN_NEWLINE:
            if (doc.targetWritable) {
                SendMessageW(hTxtRightEdit, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"\r\n"));
                SetFocus(hTxtRightEdit);
            }
            break;
        case ID_TXT_BTN_COPY_LEFT:
            if (doc.targetWritable && selectedTextRow >= 0 && static_cast<size_t>(selectedTextRow) < filteredTextIdx.size()) {
                SetWindowTextW(hTxtRightEdit, toWide(toCrLf(doc.entries[filteredTextIdx[selectedTextRow]].refText)).c_str());
                SetFocus(hTxtRightEdit);
            }
            break;
        case ID_TXT_BTN_REVERT_ENTRY:
            if (doc.targetWritable && selectedTextRow >= 0 && static_cast<size_t>(selectedTextRow) < filteredTextIdx.size()) {
                SetWindowTextW(hTxtRightEdit, toWide(toCrLf(doc.entries[filteredTextIdx[selectedTextRow]].origTarget)).c_str());
            }
            break;

        // Image tab
        case ID_IMG_LEFT_LANG:
        case ID_IMG_RIGHT_LANG:
            if (code == CBN_SELCHANGE) reloadImageCatalog();
            break;
        case ID_IMG_MODE:
            if (code == CBN_SELCHANGE) rebuildImageFilter();
            break;
        case ID_IMG_SEARCH:
            if (code == EN_CHANGE) rebuildImageFilter();
            break;
        case ID_IMG_CHK_OVERRIDDEN:
            rebuildImageFilter();
            break;
        case ID_IMG_BTN_EXPORT_ONE: doExportOneImage(); break;
        case ID_IMG_BTN_EXPORT_BATCH: doBatchExportImages(); break;
        case ID_IMG_BTN_IMPORT_ONE: doImportOneImage(); break;
        case ID_IMG_BTN_IMPORT_BATCH: doBatchImportImages(); break;
        case ID_IMG_BTN_REVERT_ONE: doRevertOneImage(); break;
        case ID_IMG_BTN_ZOOM_FIT: setImageZoom(0.0, true); break;
        case ID_IMG_BTN_ZOOM_100: setImageZoom(1.0, true); break;
        case ID_IMG_BTN_ZOOM_200: setImageZoom(2.0, true); break;
        case ID_IMG_BTN_BG_TOGGLE:
            lightChecker = !lightChecker;
            updateBgButtonLabel();
            redrawImageCanvases();
            break;
        }
    }

    // --- Window procedures ---

    static LRESULT CALLBACK SplitterProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        auto* app = reinterpret_cast<MainApp*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
            return TRUE;
        case WM_LBUTTONDOWN:
            if (app) {
                app->draggingSplitter = true;
                SetCapture(h);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (app && app->draggingSplitter && app->splitTotalH > 50) {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ClientToScreen(h, &pt);
                ScreenToClient(app->hwnd, &pt);
                double ratio = static_cast<double>(pt.y - app->splitTopY) / static_cast<double>(app->splitTotalH);
                ratio = std::clamp(ratio, 0.18, 0.78);
                if (TabCtrl_GetCurSel(app->hTab) == 0) app->txtSplitRatio = ratio;
                else app->imgSplitRatio = ratio;
                app->layout();
            }
            return 0;
        case WM_LBUTTONUP:
            if (app && app->draggingSplitter) {
                app->draggingSplitter = false;
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (app) app->draggingSplitter = false;
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(h, &ps);
            RECT rc{};
            GetClientRect(h, &rc);
            FillRect(hdc, &rc, reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1));
            int cx = (rc.left + rc.right) / 2;
            int cy = (rc.top + rc.bottom) / 2;
            RECT grip{cx - 28, cy - 1, cx + 28, cy + 2};
            if (app && app->brSplitterGrip) {
                FillRect(hdc, &grip, app->brSplitterGrip);
            }
            EndPaint(h, &ps);
            return 0;
        }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    static LRESULT CALLBACK CanvasProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        auto* cv = reinterpret_cast<CanvasView*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDBLCLK:
            if (cv && cv->app) {
                cv->app->setImageZoom(cv->app->imgZoom <= 0.0 ? 1.0 : 0.0, true);
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (cv && cv->app && !cv->source.empty()) {
                SetFocus(h);
                cv->dragging = true;
                cv->dragLastX = GET_X_LPARAM(lp);
                cv->dragLastY = GET_Y_LPARAM(lp);
                SetCapture(h);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (cv && cv->app && cv->dragging) {
                int x = GET_X_LPARAM(lp);
                int y = GET_Y_LPARAM(lp);
                cv->app->imgPanX += (x - cv->dragLastX);
                cv->app->imgPanY += (y - cv->dragLastY);
                cv->dragLastX = x;
                cv->dragLastY = y;
                cv->app->redrawImageCanvases();
            }
            return 0;
        case WM_LBUTTONUP:
            if (cv && cv->dragging) {
                cv->dragging = false;
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (cv) cv->dragging = false;
            return 0;
        case WM_MOUSEWHEEL:
            if (cv && cv->app && !cv->source.empty()) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                double cur = (cv->app->imgZoom <= 0.0) ? cv->effectiveZoom : cv->app->imgZoom;
                double next = (delta > 0) ? (cur * 1.25) : (cur / 1.25);
                next = std::clamp(next, 0.20, 8.0);
                cv->app->setImageZoom(next, false);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(h, &ps);
            RECT rc{};
            GetClientRect(h, &rc);
            int w = rc.right - rc.left;
            int hgt = rc.bottom - rc.top;
            if (w <= 0 || hgt <= 0) {
                EndPaint(h, &ps);
                return 0;
            }

            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP buf = mem ? CreateCompatibleBitmap(hdc, w, hgt) : nullptr;
            if (mem && buf) {
                HGDIOBJ oldBuf = SelectObject(mem, buf);
                bool light = (cv && cv->app && cv->app->lightChecker);
                HBRUSH bg = (cv && cv->app)
                    ? (light ? cv->app->brCanvasLight : cv->app->brCanvasDark)
                    : GetSysColorBrush(COLOR_BTNFACE);
                FillRect(mem, &rc, bg);

                if (cv && cv->cachedBmp && cv->cachedW > 0 && cv->cachedH > 0) {
                    HDC bmpDc = CreateCompatibleDC(hdc);
                    if (bmpDc) {
                        HGDIOBJ oldBmp = SelectObject(bmpDc, cv->cachedBmp);
                        BitBlt(mem, 0, 0, std::min(w, cv->cachedW), std::min(hgt, cv->cachedH), bmpDc, 0, 0, SRCCOPY);
                        SelectObject(bmpDc, oldBmp);
                        DeleteDC(bmpDc);
                    }
                    if (cv->app) {
                        int pct = static_cast<int>(std::lround(cv->effectiveZoom * 100.0));
                        wchar_t badge[64];
                        if (cv->app->imgZoom <= 0.0) swprintf_s(badge, L"Fit %d%%  (Wheel/Drag/DblClk)", pct);
                        else swprintf_s(badge, L"%d%%  (Wheel/Drag/DblClk)", pct);
                        HGDIOBJ oldF = SelectObject(mem, cv->app->uiFont);
                        SIZE sz{};
                        GetTextExtentPoint32W(mem, badge, static_cast<int>(wcslen(badge)), &sz);
                        RECT brc{w - sz.cx - 18, 6, w - 6, 6 + sz.cy + 6};
                        FillRect(mem, &brc, cv->app->brBadgeBg);
                        SetBkMode(mem, TRANSPARENT);
                        SetTextColor(mem, RGB(225, 230, 238));
                        DrawTextW(mem, badge, -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                        SelectObject(mem, oldF);
                    }
                } else if (cv && !cv->placeholder.empty()) {
                    HGDIOBJ oldF = cv->app ? SelectObject(mem, cv->app->uiFont) : nullptr;
                    SetBkMode(mem, TRANSPARENT);
                    SetTextColor(mem, light ? RGB(80, 86, 94) : RGB(180, 185, 195));
                    RECT tr = rc;
                    InflateRect(&tr, -14, -14);
                    DrawTextW(mem, cv->placeholder.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                    if (oldF) SelectObject(mem, oldF);
                }

                BitBlt(hdc, 0, 0, w, hgt, mem, 0, 0, SRCCOPY);
                SelectObject(mem, oldBuf);
            }
            if (buf) DeleteObject(buf);
            if (mem) DeleteDC(mem);
            EndPaint(h, &ps);
            return 0;
        }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    static LRESULT CALLBACK GuideProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_CREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            auto* app = static_cast<MainApp*>(cs->lpCreateParams);
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", toWide(app->T().fullGuide).c_str(),
                                      WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                                      0, 0, 100, 100, h, reinterpret_cast<HMENU>(static_cast<INT_PTR>(1)), app->hInst, nullptr);
            SendMessageW(ed, WM_SETFONT, reinterpret_cast<WPARAM>(app->editFont), TRUE);
            return 0;
        }
        if (msg == WM_SIZE) {
            RECT rc{};
            GetClientRect(h, &rc);
            HWND ed = GetDlgItem(h, 1);
            if (ed) {
                MoveWindow(ed, 8, 8,
                           std::max(0, static_cast<int>(rc.right - 16)),
                           std::max(0, static_cast<int>(rc.bottom - 16)), TRUE);
            }
            return 0;
        }
        if (msg == WM_DESTROY) {
            auto* app = reinterpret_cast<MainApp*>(GetWindowLongPtrW(h, GWLP_USERDATA));
            if (app) app->hGuideWnd = nullptr;
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    static LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        MainApp* app = reinterpret_cast<MainApp*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            app = static_cast<MainApp*>(cs->lpCreateParams);
            app->hwnd = h;
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            return TRUE;
        }
        if (!app) return DefWindowProcW(h, msg, wp, lp);

        switch (msg) {
        case WM_CREATE: {
            HDC hdc = GetDC(h);
            if (hdc) {
                app->dpi = GetDeviceCaps(hdc, LOGPIXELSX);
                ReleaseDC(h, hdc);
            }
            app->createControls();
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = app->S(940);
            mmi->ptMinTrackSize.y = app->S(640);
            return 0;
        }
        case WM_SIZE:
            app->layout();
            if (!app->firstSized && LOWORD(lp) > 200) {
                app->firstSized = true;
                if (app->selectedTextRow >= 0) ListView_EnsureVisible(app->hTxtList, app->selectedTextRow, FALSE);
            }
            return 0;
        case WM_DPICHANGED: {
            app->dpi = HIWORD(wp);
            app->createGdiResources();
            const auto* prc = reinterpret_cast<const RECT*>(lp);
            if (prc) {
                SetWindowPos(h, nullptr, prc->left, prc->top,
                             prc->right - prc->left, prc->bottom - prc->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            app->layout();
            InvalidateRect(h, nullptr, TRUE);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            HWND ctrl = reinterpret_cast<HWND>(lp);
            if (ctrl == app->hTxtLeftEdit) {
                SetBkColor(hdc, RGB(245, 247, 250));
                SetTextColor(hdc, RGB(30, 34, 40));
                return reinterpret_cast<LRESULT>(app->brReadOnly);
            }
            if (ctrl == app->hTxtRightLabel) {
                if (app->rightBannerState == 2) {
                    SetBkColor(hdc, RGB(255, 230, 233));
                    SetTextColor(hdc, RGB(165, 20, 30));
                    return reinterpret_cast<LRESULT>(app->brErrBg);
                }
                if (app->rightBannerState == 1) {
                    SetBkColor(hdc, RGB(255, 245, 214));
                    SetTextColor(hdc, RGB(145, 86, 0));
                    return reinterpret_cast<LRESULT>(app->brWarnBg);
                }
                SetBkColor(hdc, RGB(232, 246, 236));
                SetTextColor(hdc, RGB(22, 110, 48));
                return reinterpret_cast<LRESULT>(app->brOkBg);
            }
            break;
        }
        case WM_COMMAND:
            app->handleCommand(LOWORD(wp), HIWORD(wp));
            return 0;
        case WM_NOTIFY:
            return app->handleNotify(reinterpret_cast<NMHDR*>(lp));
        case WM_CLOSE:
            if (!app->confirmDiscardUnsaved()) return 0;
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            app->leftCanvas.clearBmp();
            app->rightCanvas.clearBmp();
            if (app->uiFont) { DeleteObject(app->uiFont); app->uiFont = nullptr; }
            if (app->editFont) { DeleteObject(app->editFont); app->editFont = nullptr; }
            if (app->boldFont) { DeleteObject(app->boldFont); app->boldFont = nullptr; }
            if (app->brReadOnly) { DeleteObject(app->brReadOnly); app->brReadOnly = nullptr; }
            if (app->brOkBg) { DeleteObject(app->brOkBg); app->brOkBg = nullptr; }
            if (app->brWarnBg) { DeleteObject(app->brWarnBg); app->brWarnBg = nullptr; }
            if (app->brErrBg) { DeleteObject(app->brErrBg); app->brErrBg = nullptr; }
            if (app->brSplitterGrip) { DeleteObject(app->brSplitterGrip); app->brSplitterGrip = nullptr; }
            if (app->brCanvasLight) { DeleteObject(app->brCanvasLight); app->brCanvasLight = nullptr; }
            if (app->brCanvasDark) { DeleteObject(app->brCanvasDark); app->brCanvasDark = nullptr; }
            if (app->brBadgeBg) { DeleteObject(app->brBadgeBg); app->brBadgeBg = nullptr; }
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

} // namespace loctool

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2 && wcscmp(argv[1], L"--selftest") == 0) {
        FILE* fOut = nullptr;
        FILE* fErr = nullptr;
        if (argc >= 4) {
            _wfreopen_s(&fOut, argv[3], L"w", stdout);
            std::cerr.rdbuf(std::cout.rdbuf());
        } else {
            AttachConsole(ATTACH_PARENT_PROCESS);
            freopen_s(&fOut, "CONOUT$", "w", stdout);
            freopen_s(&fErr, "CONOUT$", "w", stderr);
        }
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        loctool::fs::path exeDir = loctool::getExeDirectory();
        loctool::fs::path rel;
        if (argc >= 3) {
            rel = loctool::fs::path(argv[2]);
        } else {
            auto cands = loctool::detectReleaseRoots(exeDir);
            if (!cands.empty()) rel = cands[0];
        }
        int rc = loctool::runSelfTests(rel);
        fflush(stdout);
        fflush(stderr);
        loctool::shutdownWicFactory();
        CoUninitialize();
        LocalFree(argv);
        return rc;
    }
    if (argv) LocalFree(argv);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = loctool::MainApp::MainProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"MBAACC_LOCTOOL_MAIN";
    RegisterClassExW(&wc);

    WNDCLASSEXW cc{};
    cc.cbSize = sizeof(cc);
    cc.style = CS_DBLCLKS;
    cc.lpfnWndProc = loctool::MainApp::CanvasProc;
    cc.hInstance = hInst;
    cc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    cc.lpszClassName = L"MBAACC_IMG_CANVAS";
    RegisterClassExW(&cc);

    WNDCLASSEXW sc{};
    sc.cbSize = sizeof(sc);
    sc.lpfnWndProc = loctool::MainApp::SplitterProc;
    sc.hInstance = hInst;
    sc.hCursor = LoadCursorW(nullptr, IDC_SIZENS);
    sc.lpszClassName = L"MBAACC_SPLITTER";
    RegisterClassExW(&sc);

    WNDCLASSEXW gc{};
    gc.cbSize = sizeof(gc);
    gc.lpfnWndProc = loctool::MainApp::GuideProc;
    gc.hInstance = hInst;
    gc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    gc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    gc.lpszClassName = L"MBAACC_GUIDE_WND";
    RegisterClassExW(&gc);

    loctool::MainApp app;
    app.hInst = hInst;
    HDC scrDc = GetDC(nullptr);
    int initDpi = scrDc ? GetDeviceCaps(scrDc, LOGPIXELSX) : 96;
    if (scrDc) ReleaseDC(nullptr, scrDc);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int initW = std::min(static_cast<int>(work.right - work.left) - 40, MulDiv(1300, initDpi, 96));
    int initH = std::min(static_cast<int>(work.bottom - work.top) - 40, MulDiv(840, initDpi, 96));
    initW = std::max(initW, 960);
    initH = std::max(initH, 640);
    HWND hwnd = CreateWindowExW(0, L"MBAACC_LOCTOOL_MAIN", L"MBAACC Localization Tool",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, initW, initH,
                                nullptr, nullptr, hInst, &app);
    if (!hwnd) {
        loctool::shutdownWicFactory();
        CoUninitialize();
        return 1;
    }
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            bool ctrlOnly = ctrl && !alt;
            bool altOnly = alt && !ctrl;
            HWND rootWnd = GetAncestor(msg.hwnd, GA_ROOT);

            if (app.hGuideWnd && rootWnd == app.hGuideWnd) {
                if (msg.wParam == VK_ESCAPE) {
                    DestroyWindow(app.hGuideWnd);
                    continue;
                }
                if (ctrlOnly && msg.wParam == 'A') {
                    HWND ed = GetDlgItem(app.hGuideWnd, 1);
                    if (ed) SendMessageW(ed, EM_SETSEL, 0, -1);
                    continue;
                }
            } else if (rootWnd == app.hwnd) {
                if (msg.wParam == VK_F1) {
                    app.showGuideWindow();
                    continue;
                }
                if (msg.wParam == VK_F3 && TabCtrl_GetCurSel(app.hTab) == 0) {
                    app.jumpNextWarning(shift);
                    continue;
                }
                if (ctrlOnly && msg.wParam == 'S' && TabCtrl_GetCurSel(app.hTab) == 0) {
                    app.doSaveText();
                    continue;
                }
                if (ctrlOnly && msg.wParam == 'A' && (msg.hwnd == app.hTxtLeftEdit || msg.hwnd == app.hTxtRightEdit ||
                                                      msg.hwnd == app.hTxtSearch || msg.hwnd == app.hImgSearch)) {
                    SendMessageW(msg.hwnd, EM_SETSEL, 0, -1);
                    continue;
                }
                if (ctrlOnly && msg.wParam == VK_RETURN && TabCtrl_GetCurSel(app.hTab) == 0) {
                    app.selectTextRow(app.selectedTextRow + 1);
                    SetFocus(app.hTxtRightEdit);
                    continue;
                }
                if (altOnly && (msg.wParam == VK_UP || msg.wParam == VK_DOWN) && TabCtrl_GetCurSel(app.hTab) == 0) {
                    app.selectTextRow(app.selectedTextRow + (msg.wParam == VK_UP ? -1 : 1));
                    continue;
                }
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    loctool::shutdownWicFactory();
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
