#include "../../source/runtime/i18n/api.h"
#include "../../source/runtime/i18n/catalog.h"
#include "../../source/runtime/i18n/language.h"
#include "../../source/runtime/i18n/options.h"
#include "../../source/runtime/i18n/resources.h"
#include "../../source/runtime/i18n/info.h"
#include "../../source/runtime/i18n/gametext.h"
#include "../../source/runtime/i18n/d3dx.h"
#include "../../source/runtime/i18n/menu.h"
#include "../../source/runtime/i18n/windows_text.h"
#include "../../source/runtime/i18n/overlay.h"
#include "../../source/runtime/i18n/gdi.h"
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace i18n;
namespace {
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr " failed at line " + std::to_string(__LINE__)); } while (false)

void testBoundaries() {
    auto lengths = [](AppLang lang, const char* text, const char* expected) {
        auto p = reinterpret_cast<const BYTE*>(text);
        while (*expected) {
            auto n = charBytes(lang, p);
            CHECK(n == static_cast<unsigned>(*expected++ - '0'));
            p += n;
        }
        CHECK(*p == 0 && charBytes(lang, p) == 0);
    };
    for (auto lang : {AppLang::Jpn, AppLang::Eng}) {
        lengths(lang, "\xB1\xB2\xB3 \xB6\xDE \xA1\xA2\xA3", "1111111111");
        lengths(lang, "\x82\xA0\x82\xA2\x82\xA4\x93\xFA\x96\x7B\x8C\xEA", "222222");
        lengths(lang, "\x95\x5C\x94\x5C\\n", "2211");
        lengths(lang, "\xB0\xA1\xD6\xD0", "1111");
        for (int kana = 0xA1; kana <= 0xDF; ++kana) {
            BYTE sample[] = {static_cast<BYTE>(kana), 0xA1, 0};
            CHECK(charBytes(lang, sample) == 1 && charBytes(AppLang::Zh, sample) == 2);
        }
    }
    lengths(AppLang::Zh, "\xB0\xA1\xD6\xD0\xFE\xFE", "222");
    for (auto lang : {AppLang::Jpn, AppLang::Eng, AppLang::Zh}) {
        lengths(lang, "\x81", "1");
        lengths(lang, "\x81\x7F\x81\x20", "1111");
        lengths(lang, "\x81\0\x82", "1");
    }
    puts("PASS CP932/CP936 boundaries, kana, trail 5C, malformed and orphan sequences");
}

void testGdi(AppLang lang) {
    publish(std::make_shared<LocaleSnapshot>(lang));
    auto dc = CreateCompatibleDC(nullptr);
    LOGFONTA source{};
    source.lfHeight = -32;
    source.lfWeight = 400;
    auto font = hookedCreateFontIndirectA(&source);
    CHECK(font && dc);
    auto old = SelectObject(dc, font);
    CHECK(old);
    struct { TEXTMETRICA tm; DWORD sentinel; } metrics{{}, 0xCAFEBABE};
    CHECK(hookedGetTextMetricsA(dc, &metrics.tm) && metrics.sentinel == 0xCAFEBABE);
    CHECK(metrics.tm.tmHeight > 0 && metrics.tm.tmAscent > 0);
    wchar_t face[LF_FACESIZE]{};
    CHECK(GetTextFaceW(dc, LF_FACESIZE, face));
    printf("%s face=%ls\n", locales[int(lang)], face);
    MAT2 identity{};
    identity.eM11.value = identity.eM22.value = 1;
    auto glyph = [&](UINT u, wchar_t expected) {
        wchar_t decoded{};
        CHECK(decodeGlyph(lang, u, decoded) && decoded == expected);
        CHECK(containsGlyph(dc, decoded));
        GLYPHMETRICS gm{};
        auto size = hookedGetGlyphOutlineA(dc, u, GGO_GRAY8_BITMAP, &gm, 0, nullptr, &identity);
        printf("  %08X -> U+%04X %lux%lu advance=%d bytes=%lu\n", u, unsigned(decoded),
               gm.gmBlackBoxX, gm.gmBlackBoxY, gm.gmCellIncX, size);
        CHECK(size != GDI_ERROR && gm.gmCellIncX > 0);
        GLYPHMETRICS reference{};
        CHECK(GetGlyphOutlineW(dc, expected, GGO_GRAY8_BITMAP, &reference, 0, nullptr, &identity) == size);
        CHECK(!memcmp(&gm, &reference, sizeof(gm)));
        if (u == ' ') {
            CHECK(!gm.gmBlackBoxY || !gm.gmBlackBoxX || !size);
            return;
        }
        CHECK(size && gm.gmBlackBoxY && gm.gmBlackBoxX);
        std::vector<BYTE> bits(size);
        CHECK(hookedGetGlyphOutlineA(dc, u, GGO_GRAY8_BITMAP, &gm, size, bits.data(), &identity) == size);
        CHECK(std::any_of(bits.begin(), bits.end(), [](BYTE b) { return b != 0; }));
        std::vector<BYTE> fromW(size);
        CHECK(GetGlyphOutlineW(dc, expected, GGO_GRAY8_BITMAP, &reference, size,
                               fromW.data(), &identity) == size && bits == fromW);
        WORD index{};
        CHECK(GetGlyphIndicesW(dc, &decoded, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == 1);
        std::vector<BYTE> byIndex(size);
        CHECK(hookedGetGlyphOutlineA(dc, index, GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX, &gm,
                                    size, byIndex.data(), &identity) == size && bits == byIndex);
        CHECK(GetCurrentObject(dc, OBJ_FONT) == font);
    };
    if (lang == AppLang::Zh) {
        glyph(0xD6D0, L'中');
        glyph(0xCEC4, L'文');
    } else {
        glyph(0xFFFFFFB1, L'ｱ');
        glyph(0xFFFFFFB6, L'ｶ');
        glyph(0x82A0, L'あ');
        glyph(0x8AF7, L'机');
        glyph(0x8ABF, L'漢');
        glyph(0x955C, L'表');
    }
    glyph(' ', L' ');
    alignas(4) BYTE obj[0x70]{};
    field<MAT2>(obj, 0x24) = identity;
    field<HDC>(obj, 0xC) = dc;
    GLYPHMETRICS gm{};
    void* out = obj;
    CHECK(!safeGlyphBitmap(obj, nullptr, ' ', &gm, &out) && !out && gm.gmCellIncX > 0);
    for (int gray : {0, 1}) {
        field<int>(obj, 0x14) = gray;
        CHECK(readGlyphBitmap(obj, 'A', &gm, &out, malloc, free) && out);
        free(out);
        CHECK(!readGlyphBitmap(obj, 'A', &gm, &out, [](size_t) -> void* { return nullptr; }, free) && !out);
    }
    field<HDC>(obj, 0xC) = nullptr;
    CHECK(hookedGetGlyphOutlineA(nullptr, 'A', GGO_BITMAP, &gm, 0, nullptr, &identity) == GDI_ERROR);
    CHECK(!safeGlyphBitmap(obj, nullptr, 'A', &gm, &out) && !out);
    {
        const bool toZh = lang != AppLang::Zh;
        auto other = std::make_shared<LocaleSnapshot>(toZh ? AppLang::Zh : AppLang::Jpn);
        ScopedResolveMode scope(other,"base");
        CHECK(hookedGetTextMetricsA(dc,&metrics.tm) && metrics.sentinel == 0xCAFEBABE);
        CHECK(GetCurrentObject(dc, OBJ_FONT) == font);
        CHECK(hookedGetGlyphOutlineA(dc,toZh ? 0xD6D0 : 0x82A0,GGO_BITMAP,&gm,0,nullptr,&identity) != GDI_ERROR);
        CHECK(GetCurrentObject(dc, OBJ_FONT) == font);
    }
    SelectObject(dc, old);
    CHECK(hookedDeleteObject(font) && DeleteDC(dc));
    // Verify setFaceName zero-fills trailing lfFaceName bytes (no FallbackFont memcmp thrash).
    LOGFONTW dirtyA{}, dirtyB{};
    memset(dirtyA.lfFaceName, 0xAB, sizeof(dirtyA.lfFaceName));
    memset(dirtyB.lfFaceName, 0xCD, sizeof(dirtyB.lfFaceName));
    setFaceName(dirtyA, preferredFace(lang));
    setFaceName(dirtyB, preferredFace(lang));
    CHECK(memcmp(&dirtyA, &dirtyB, sizeof(LOGFONTW)) == 0);
    // Verify stale pendingMetrics from another thread's DeleteObject is rejected.
    HFONT staleFont = hookedCreateFontIndirectA(&source);
    CHECK(staleFont && validPendingFont(pendingMetrics));
    const PendingFont savedPending = pendingMetrics;
    CHECK(hookedDeleteObject(staleFont));
    CHECK(!validPendingFont(savedPending));
}

namespace fs = std::filesystem;
std::string fakeFnt() {
    std::string bytes("\1\0\10\0\10\0\10\0",8); // one 8x8 monochrome glyph
    bytes.resize(8+2*0x7EFF+8,0);
    return bytes;
}
std::string payload(const std::string& path) {
    return path.find(".fnt") == std::string::npos ? path : fakeFnt();
}
struct TempRelease {
    fs::path root;
    fs::path release;
    Json manifest, pointerDoc;
    static void write(const fs::path& path, const std::string& data) {
        fs::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        stream.write(data.data(), data.size());
        stream.close();
        CHECK(stream.good());
    }
    TempRelease() {
        static std::atomic<unsigned> serial{0};
        const auto prefix = L"mbaacc-text-あ-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                            std::to_wstring(GetTickCount64()) + L"-";
        for (;;) {
            root = fs::temp_directory_path() / (prefix + std::to_wstring(serial.fetch_add(1, std::memory_order_relaxed)));
            std::error_code ec;
            if (fs::create_directory(root,ec)) break;
            // An existing directory returns false with a clear error_code.
            if (ec && ec!=std::errc::file_exists) throw fs::filesystem_error("temporary release",root,ec);
        }
        Json hashes = Json::object();
        for (const auto* name : {"MBAA.exe","steam_api.dll","0000.p","0001.p","0002.p","0003.p",
                                  "0004.p","0005.p","0006.p","0007.p","0008.p"})
            hashes[name] = sha256(name);
        Json files = Json::array(), routes = Json::object();
        for (const std::string path : {"common/base/shared.bin", "zh/base/font.fnt", "zh/base/fontl.fnt",
                                      "zh/base/fonts.fnt","zh/base/grp/fontex00.dds",
                                      "zh/base/information/jpn-optioninfo.ini","zh/base/test.bin"}) {
            auto lang = path.substr(0,path.find('/'));
            auto key = path.substr(path.find("/base/")+6);
            if (key == "information/jpn-optioninfo.ini") key = "information/jpn/optioninfo.ini";
            const bool font = path.find(".fnt") != std::string::npos;
            const auto allowed = lang == "common" ? Json::array({"base","vn"}) : Json::array({"base"});
            files.push_back({{"id",path},{"rel_path",path},{"mode","base"},{"lang",lang},
                {"bytes",payload(path).size()},{"sha256",sha256(payload(path))},{"encoding",font ? "bitmap-zh" : "binary"},
                {"font_set_id",font ? "test-v1" : ""},{"container",""},{"original_entry",""},
                {"allowed_modes",allowed}});
            routes["base"][lang][key] = {{"action","override"},{"file_id",path},{"rel_path",path}};
        }
        for (auto action : {"stock","absent"})
            routes["base"]["zh"][std::string(action)+".bin"] = {
                {"action", action}, {"file_id",""}, {"rel_path",""}};
        manifest = {{"schema",2},{"abi",1},{"stock_hashes",hashes},{"files",files},
                    {"routes",routes},{"locales",Json(locales)},{"modes",Json(modes)}};
        const auto rev = sha256(canonical(manifest)).substr(0,20);
        manifest["rev"] = rev;
        release = root/L"MBAACC_CN"/L"releases"/rev;
        for (auto& f : files) {
            const auto path = f.at("id").get<std::string>();
            write(release/path, payload(path));
        }
        pointerDoc = {{"schema",2},{"abi",1},{"rev",rev},{"manifest","releases/"+rev+"/manifest.json"}};
        save(manifest);
    }
    void save(const Json& data) {
        write(release/"manifest.json", canonical(data));
        pointerDoc["manifest_sha256"] = sha256(canonical(data));
        write(root/L"MBAACC_CN"/L"active.json",canonical(pointerDoc));
    }
    ~TempRelease() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

std::shared_ptr<const Catalog> testCatalog(TempRelease& temp) {
    CHECK(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::string error;
    const auto root = temp.root.wstring();
    const auto catalog = Catalog::load(root, error);
    if (!catalog) throw std::runtime_error(error);
    auto zh = std::make_shared<LocaleSnapshot>(AppLang::Zh, 5, 0, catalog);
    LocaleSnapshot jp(AppLang::Jpn, 1, 0, catalog);
    for (auto op : {Operation::Open,Operation::Probe,Operation::PackCheck}) {
        const auto r = resolve(*zh, "base", ".\\TEST.BIN", op);
        CHECK(r.action == Action::Override && r.file && r.file->id == "zh/base/test.bin");
        CHECK(resolve(*zh, "base", root+L"\\TEST.bin", op).file == r.file);
        CHECK(resolve(jp, "base", "test.bin", op).action == Action::Stock);
        CHECK(resolve(*zh, "base", "absent.bin", op).action == Action::Absent);
        CHECK(resolve(*zh, "base", "stock.bin", op).action == Action::Stock);
        CHECK(resolve(*zh, "vn", "shared.bin", op).action == Action::Override);
        CHECK(resolve(*zh, "vn", "test.bin", op).action == Action::Stock);
        CHECK(resolve(*zh, "react", "shared.bin", op).action == Action::Stock);
        CHECK(resolve(*zh, "bogus", "test.bin", op).action == Action::Error);
        for (auto path : {"../test.bin", "a/../test.bin", "c:/other/test.bin", "a:test", "//unc",
                          "a/nul.txt", "a/COM1", "a./b", "a /b", "a/./b", "a/*/b"})
            CHECK(resolve(*zh,"base",path,op).action == Action::Error);
        for (auto path : {"./0000.p","0008.P","./System/_App.ini","Saves/slot","MBAACC_CN/active.json"})
            CHECK(resolve(*zh,"base",path,op).action == Action::Stock);
    }
    {
        ScopedResolveMode scope(zh,"base");
        const auto wide = (temp.root / L"test.bin").wstring();
        char ansi[MAX_PATH]{};
        BOOL substituted = FALSE;
        CHECK(WideCharToMultiByte(932,WC_NO_BEST_FIT_CHARS,wide.c_str(),-1,ansi,MAX_PATH,nullptr,&substituted)
              && !substituted);
        const auto checkParity = [&] {
            const auto w = hostRoute(zh,wide.c_str(),Operation::Open);
            const auto a = hostRoute(zh,ansi,Operation::Open);
            CHECK(w.action==Action::Override && w.file && a.action==w.action && a.file==w.file);
        };
        checkParity();
        sceneRoute = [](const Snapshot& s, const std::wstring& path, Operation op) {
            return resolve(*s,resolveContext.mode,path,op);
        };
        checkParity();
        sceneRoute = nullptr;
        CHECK(hookedGetFileAttributesA("test.bin") != INVALID_FILE_ATTRIBUTES);
        CHECK(hookedGetFileAttributesA("absent.bin") == INVALID_FILE_ATTRIBUTES);
        CHECK(GetLastError() == ERROR_FILE_NOT_FOUND);
        FileHandle read{hookedCreateFileA("test.bin",GENERIC_READ,FILE_SHARE_READ,nullptr,
                                          OPEN_EXISTING,0,nullptr)};
        FileHandle readW{hookedCreateFileW(L"test.bin",GENERIC_READ,FILE_SHARE_READ,nullptr,
                                           OPEN_EXISTING,0,nullptr)};
        CHECK(read.value != INVALID_HANDLE_VALUE && readW.value != INVALID_HANDLE_VALUE);
        CHECK(GetFileSize(read.value,nullptr) == strlen("zh/base/test.bin"));
        CHECK(packFindTexHook(image+0x3D5EA4,nullptr,"test.bin") == 1);
        CHECK(packFindTexHook(image+0x3D5EA4,nullptr,"absent.bin") == 0);
        CHECK(!packOpenHook(image+0x3D5EA4,nullptr,"test.bin"));
        // Paths outside the game/pack namespace must short-circuit to Stock in hostRoute.
        CHECK(hostRoute(zh, "\\\\.\\DISPLAY1", Operation::Open).action == Action::Stock);
        CHECK(hostRoute(zh, L"\\\\?\\C:\\Windows\\win.ini", Operation::Open).action == Action::Stock);
        CHECK(hostRoute(zh, "Z:\\outside\\file.bin", Operation::Open).action == Action::Stock);
        CHECK(hostRoute(zh, L"Z:\\outside\\file.bin", Operation::Open).action == Action::Stock);
        ScopedForceStock stock;
        CHECK(resolve(*zh,"base","test.bin",Operation::Open).action == Action::Stock);
    }
    auto reject = [&](const char* reason) {
        CHECK(!Catalog::load(root,error));
        CHECK(error.find(reason) != std::string::npos);
    };
    const auto file = temp.release/"zh/base/test.bin";
    temp.write(file, "zh/base/Test.bin");
    reject("File SHA-256");
    temp.write(file, "zh/base/test.bin");
    temp.write(temp.release/"stray.tmp", "x");
    reject("Unlisted file");
    CHECK(fs::remove(temp.release/"stray.tmp"));
    temp.write(temp.release/"manifest.json", canonical(temp.manifest)+" ");
    reject("Manifest SHA-256");
    auto bad = temp.manifest;
    bad["files"][0]["rel_path"] = "common/base/../escape";
    temp.save(bad);
    reject("output path");
    bad = temp.manifest;
    bad["routes"]["base"]["zh"]["0003.p"] = {{"action","absent"}};
    temp.save(bad);
    reject("virtual path");
    bad = temp.manifest;
    bad["stock_hashes"]["MBAA.exe"] = sha256("changed");
    temp.save(bad);
    reject("revision");
    bad = temp.manifest;
    bad["files"][0]["alien"] = true;
    temp.save(bad);
    reject("JSON fields");
    temp.save(temp.manifest);
    temp.pointerDoc["manifest"] = "../manifest.json";
    temp.write(temp.root/L"MBAACC_CN"/L"active.json", canonical(temp.pointerDoc));
    reject("release pointer");
    puts("PASS catalog schema, SHA-256, revision, tamper, overlay A/W, pack, paths, modes and stock scope");
    return catalog;
}

struct SwitchTest {
    bool safe = true, ready = true, valid = true, throws = false;
    int slot = -1, prepared = 0, applied = 0, finished = 0, rollbackCount = 0;
    bool scopeCorrect = true;
    AppLang selection = AppLang::Jpn;
};
SwitchTest tx;
void testSwitch() {
    const SwitchCallbacks ops{
        []() noexcept { return tx.safe; },
        [](const Snapshot& next) {
            ++tx.prepared;
            if (tx.throws) throw std::runtime_error("injected prepare error");
            tx.scopeCorrect &= current() == next && active() != next;
            return tx.ready;
        },
        [](const Snapshot&) noexcept { return tx.valid; },
        [](const Snapshot& next) noexcept { ++tx.applied; tx.slot = next->nativeSlot; },
        [](bool) noexcept { ++tx.finished; },
        [](AppLang l) noexcept { tx.selection = l; ++tx.rollbackCount; }
    };
    int count = 0;
    for (int i=0; i<3; ++i) for (int j=0; j<3; ++j) {
        if (i == j) continue;
        tx = {};
        const auto from = AppLang(i), to = AppLang(j);
        Options state;
        auto first = std::make_shared<LocaleSnapshot>(from,22,5);
        state.initialize(first,ops);
        CHECK(!state.onSelectionChanged(j));
        state.onEnterOptions();
        CHECK(!state.onSelectionChanged(-1) && !state.onSelectionChanged(3));
        CHECK(state.onSelectionChanged(j) && active() == first);
        tx.safe = false;
        CHECK(!state.commitPendingIfSafe() && active() == first && !tx.prepared);
        tx.safe = true;
        tx.ready = false;
        CHECK(!state.commitPendingIfSafe() && tx.selection == from && tx.rollbackCount == 1);
        tx.ready = true;
        tx.valid = false;
        CHECK(state.onSelectionChanged(j) && !state.commitPendingIfSafe() && active() == first);
        tx.valid = true;
        tx.throws = true;
        CHECK(state.onSelectionChanged(j) && !state.commitPendingIfSafe() && active() == first);
        tx.throws = false;
        CHECK(!tx.applied && tx.finished == 3 && tx.rollbackCount == 3);
        CHECK(state.onSelectionChanged(j) && state.commitPendingIfSafe());
        CHECK(active()->lang == to && active()->epoch == 23 && active()->deviceEpoch == 5);
        CHECK(tx.slot == int(to == AppLang::Eng) && state.committed == from);
        CHECK(state.onExitOptions(false) && active()->lang == from && state.committed == from);
        state.onEnterOptions();
        CHECK(state.onSelectionChanged(j) && state.onExitOptions(true)); // same update, before native save
        CHECK(!state.open() && state.committed == to && active()->lang == to);
        CHECK(active()->epoch == 25 && tx.applied == 3 && tx.finished == 6 && tx.scopeCorrect);
        CHECK(state.onExitOptions(true) && tx.applied == 3);
        ++count;
    }
    AppLang lang{};
    CHECK(parseLanguage(L" 2\t", lang) && lang == AppLang::Zh);
    CHECK(!parseLanguage(L"+1",lang) && !parseLanguage(L"10",lang) && !parseLanguage(L"",lang));
    TempRelease temp;
    auto root = temp.root.wstring();
    const auto ini = temp.root/L"System"/L"_App.ini";
    temp.write(ini,"[System]\r\nBorderless=1\r\n");
    LanguageIni store;
    CHECK(!store.save(AppLang::Eng));
    CHECK(store.read(root.c_str(),AppLang::Jpn) == AppLang::Zh);
    CHECK(store.save(AppLang::Eng) && !store.unsaved);
    LanguageIni reread;
    CHECK(reread.read(root.c_str(),AppLang::Jpn) == AppLang::Eng);
    CHECK(GetPrivateProfileIntW(L"System",L"Borderless",0,ini.c_str()) == 1);
    printf("PASS Options %d transitions, rollback, unsafe/throw/device, discard and same-frame save\n",count);
}


void testLookup() {
    const auto zh = AppLang::Zh;
    auto q = gameTextOverride(zh,0);
    CHECK(q && wideText(q->data(),int(q->size()),936) == L"连击数");
    CHECK(!gameTextOverride(zh,134) && !gameTextOverride(AppLang::Jpn,0) && !gameTextOverride(AppLang::Eng,0));
    for (unsigned i=0; i<134; ++i)
        CHECK(!gameTextOverride(AppLang::Jpn,i) && !gameTextOverride(AppLang::Eng,i));
    for (auto s : zhGameText) CHECK(s.size() < 0x200 && (s.empty() || !wideText(s.data(),int(s.size()),936).empty()));
    alignas(4) BYTE out[24]{};
    CHECK(gameTextHook(out,134) == out && !out[0] && field<DWORD>(out,0x14) == 15);
    auto atlas = std::make_shared<MenuCatalog>();
    atlas->deviceEpoch = 4;
    for (auto& loc : atlas->languages) {
        loc.pages = {nullptr, &loc};
        loc.sprites.resize(294, {1,3,6,20,32,1,11});
    }
    auto patches = labelHooks();
    for (auto l : {AppLang::Jpn,AppLang::Eng,zh}) {
        LocaleSnapshot snap(l, 3, 4, {}, atlas);
        for (size_t i=0; i<patches.size(); ++i) {
            auto token = static_cast<const char*>(patches[i].replacement);
            auto result = resolveLabel(snap,MenuContext::None,token);
            CHECK(menuTokenId(token) == int(i));
            auto rva = patches[i].rva;
            if (l != zh || rva == 0x0883F6 || rva == 0x088433) {
                CHECK(result.kind == LabelKind::NativeBytes && !strcmp(result.text,kLabels[i].stock));
            } else CHECK(result.kind == LabelKind::SpritePlacement && result.texture == &atlas->languages[2]);
        }
        auto cn = resolveLabel(snap,MenuContext::None,chineseOptionToken);
        CHECK(cn.kind == LabelKind::SpritePlacement && cn.texture == &atlas->languages[int(l)]);
        CHECK(scaledAdvance(*cn.sprite,24) == 17);
        CHECK(resolveLabel(snap,MenuContext::None,"\x1f" "12").kind == LabelKind::Missing);
        CHECK(resolveLabel(snap,MenuContext::None,"\x1f" "999").kind == LabelKind::Missing);
        auto slot = resolveLabel(snap,MenuContext::Training,"SLOT 02 (01:23)");
        if (l == zh) CHECK(slot.sprite && !strcmp(slot.text,"(01:23)"));
        else CHECK(slot.kind == LabelKind::NativeBytes && !strcmp(slot.text,"SLOT 02 (01:23)"));
        for (auto c : {MenuContext::Binding, MenuContext::Settings, MenuContext::Training}) {
            auto table = aliasesFor(l,c);
            for (size_t i=0;i<table.count;++i) {
                auto& a = table.data[i];
                CHECK(table.lookup(a.original) == &a);
                const auto r = resolveLabel(snap,c,a.original);
                CHECK(r.kind == ((l == zh || !strcmp(a.original,"BORDERLESS")) ?
                                 LabelKind::SpritePlacement : LabelKind::NativeBytes));
            }
        }
        CHECK(resolveLabel(snap,MenuContext::Settings,"A").kind == LabelKind::NativeBytes);
        CHECK(resolveLabel(snap,MenuContext::None,"OFF").kind == LabelKind::NativeBytes);
        CHECK(!nativeLabel(293) && !nativeLabel(324) && nativeLabel(161) && !strcmp(nativeLabel(161), "BORDERLESS"));
    }
    puts("PASS GameText 134, menu 138 operands x 3, 73/12/69 aliases, fixed language items and SLOT suffix");
}

void testWindowsText() {
    unsigned counted = 0;
    for (const auto& s : textSites) {
        CHECK(textSite(s.operand) == &s);
        auto stock = host<char*>(s.literal);
        memset(stock, 'X', s.stockLength && s.stockLength != 255 ? s.stockLength : 1);
        global<BYTE*>(s.operand) = image+s.literal;
        image[s.operand-1] = 0x68;
        if (s.use == TextUse::Counted || s.use == TextUse::Title) {
            image[s.operand-3] = 0x6A;
            image[s.operand-2] = BYTE(s.stockLength);
        }
        if (s.use == TextUse::Counted) {
            ++counted;
            image[s.operand+4] = 0xE8;
            global<DWORD>(s.operand+5) = 0x003F50-s.operand-9;
        }
        CHECK(selectText(s,AppLang::Jpn,stock) == stock);
        CHECK(selectText(s,AppLang::Eng,stock) == s.eng);
        CHECK(!wideText(selectText(s,AppLang::Zh,stock).data(),-1,936).empty());
    }
    CHECK(counted == 26 && !textSite(0x065572) && !textSite(0x119715));
    // Two paths go to the same assignment. This is a synthetic mapped image,
    // not a claim about bytes observed at runtime.
    image[0x07E9E1] = 0xEB;
    image[0x07E9E2] = BYTE(0x07E9ED-0x07E9E3);
    image[0x097E3D] = 0xB9;
    std::vector<Hook> hooks;
    DWORD failed = 0;
    CHECK(buildTextHooks(hooks,failed) && !failed && hooks.size() == 58);
    publish(std::make_shared<LocaleSnapshot>(AppLang::Zh));
    for (const auto& s : textSites) {
        if (s.use != TextUse::Counted) continue;
        auto pc = textBindings.returns[&s-textSites];
        auto src = host<const char*>(s.literal);
        CHECK(countedText(pc, src, s.stockLength,AppLang::Zh) == s.zh);
        CHECK(countedText(pc+1, src, s.stockLength,AppLang::Zh) == src);
        CHECK(countedText(pc, src, s.stockLength-1,AppLang::Zh).size() == s.stockLength-1);
    }
    auto match = countedText(0x05EF3F,host<const char*>(0x185654),12,AppLang::Zh);
    CHECK(match.size() == 8 && wideText(match.data(),8,936) == L"正在匹配");
    DWORD saved[12]{};
    saved[9] = DWORD(image)+0x097E42;
    replaceOperand(saved);
    CHECK(saved[6] == DWORD(textSite(0x097E3E)->zh));
    saved[9] = DWORD(image)+0x0F0A81;
    saved[11] = 13;
    replaceOperand(saved);
    CHECK(saved[11] == 9 && saved[10] == DWORD(textSite(0x0F0A7D)->zh));
    std::wstring w;
    const auto title = "Game"+std::string(textSite(0x0F0A7D)->zh);
    CHECK(decodeWindowString(0x0F0AA0,title.c_str(),AppLang::Zh,w) && w == L"Game 启动菜单");
    CHECK(!decodeWindowString(0x1195B0,"\x82\xA0",AppLang::Zh,w));
    wchar_t path[MAX_PATH];
    CHECK(mediaPath(0,0,"\x95\x5C.avi",-1,path,MAX_PATH) == 6 && !wcscmp(path,L"表.avi"));
    mediaAlias = [](const char*) noexcept { return L"本地\\映像.mp4"; };
    CHECK(mediaPath(0,0,"media01",-1,path,MAX_PATH) && !wcscmp(path,L"本地\\映像.mp4"));
    CHECK(!mediaPath(0,0,"media01",-1,path,3) && !*path);
    mediaAlias = nullptr;
    image[0x05EF3A] = 0xCC;
    CHECK(!buildTextHooks(hooks,failed) && failed == 0x05EF36 && hooks.size() == 58);
    puts("PASS WindowsText 60 records, 26 counted, shared tails, operand adapters, invalid host rejection, media W");
}


int fontLoads, releases, netFrees, recalcs, wrappers;
void testBanks(const std::shared_ptr<const Catalog>& catalog) {
    auto jp = std::make_shared<LocaleSnapshot>(AppLang::Jpn,1,3,catalog);
    auto cn = std::make_shared<LocaleSnapshot>(AppLang::Zh,2,3,catalog);
    auto en = std::make_shared<LocaleSnapshot>(AppLang::Eng,3,3,catalog);
    void* slots[5]{};
    for (int i=0;i<5;++i) global<void*>(fontSlots+4*i) = slots[i] = image+100+i;
    global<void*>(fontEx) = image+150;
    global<void*>(fontExEng) = image+151;
    global<void*>(0x1BB170) = image+0x500;
    Resources banks({
        [](const char*) -> void* {
            CHECK(current()->lang == AppLang::Zh);
            auto dst = image+0x200000+0x10000*(fontLoads++);
            auto bytes = fakeFnt();
            memcpy(dst,bytes.data(),bytes.size());
            return dst;
        },
        [](const char*,DWORD,DWORD) -> void* { return image+250; },
        [](void*) { ++releases; }, [](void*) { ++wrappers; },
        [](int) { ++recalcs; }, [](void*) { ++netFrees; }
    });
    CHECK(banks.prepare(jp) && banks.bind(*jp));
    CHECK(banks.prepare(cn) && banks.bind(*cn) && global<void*>(fontEx) == image+250);
    CHECK(global<void*>(fontSlots) == image+0x200000 && global<void*>(fontSlots+12) == slots[3]);
    CHECK(banks.prepare(en) && banks.bind(*en) && global<int>(0x67C) == 1);
    CHECK(global<void*>(fontExEng) == image+151 && global<void*>(fontSlots) == slots[0]);
    CHECK(banks.prepare(cn) && banks.bind(*cn) && global<int>(0x67C) == 0);
    CHECK(fontLoads == 3 && !releases && !wrappers && recalcs == 4);
    global<void*>(netWords[0]+4) = image+260;
    global<void*>(netWords[1]+4) = image+261;
    CHECK(!banks.invalidateNetwork(false,image+261) && !banks.invalidateNetwork(true,nullptr) && !netFrees);
    CHECK(banks.invalidateNetwork(true,image+261) && netFrees == 2 && !global<void*>(netWords[1]+4));
    CHECK(!banks.valid(4));
    banks.shutdown();
    banks.shutdown();
    CHECK(releases == 3 && wrappers == 1 && global<void*>(fontEx) == image+150);
    for (unsigned i=0;i<5;++i) CHECK(global<void*>(fontSlots+i*4) == slots[i]);
    puts("PASS host fixture banks, JP/EN/ZH binding, slot 3/4 preservation, lazy network reset, single shutdown");
}

int destroyed, updated;
bool keysValid = true;
void* fakeAssign(void* s, const char* data, size_t len) {
    CHECK(len < 16);
    memcpy(s,data,len+1);
    field<DWORD>(s,0x10) = DWORD(len);
    field<DWORD>(s,0x14) = 15;
    return s;
}
void testInfo(const std::shared_ptr<const Catalog>& catalog) {
    const auto cn = std::make_shared<LocaleSnapshot>(AppLang::Zh,6,3,catalog);
    auto page = image+0x2000;
    global<void*>(optionsPage) = page;
    field<int>(page,0xA4) = 0xAC;
    auto old = new BYTE[0x104]{};
    field<void*>(page,0xD8) = old;
    fakeAssign(old+0x20,"Difficulty",10);
    fakeAssign(old+0x38,"WinCount",8);
    OptionsInfo help({
        [](void*,const LocaleSnapshot& next) { return keysValid && next.lang == AppLang::Zh; },
        []() -> void* { return new BYTE[0x104]{}; },
        [](void* p) { ++destroyed; delete[] static_cast<BYTE*>(p); },
        [](void* p,const char* path) {
            CHECK(current()->lang == AppLang::Zh && strstr(path,"jpn"));
            field<int>(p,0xB0) = 4;
            field<int>(p,0xB4) = 8;
        },
        fakeAssign, [](void*) { ++updated; }
    });
    field<int>(old,0x50) = 1;
    CHECK(!help.prepare(cn));
    field<int>(old,0x50) = 0;
    keysValid = false;
    CHECK(!help.prepare(cn) && destroyed == 1 && field<void*>(page,0xD8) == old);
    keysValid = true;
    CHECK(help.prepare(cn) && help.valid(cn));
    global<void*>(optionsPage) = nullptr;
    CHECK(!help.swap(cn,8));
    global<void*>(optionsPage) = page;
    CHECK(help.swap(cn,8) && updated == 1);
    auto replacement = field<BYTE*>(page,0xD8);
    CHECK(replacement != old && field<int>(replacement,0xEC) == 0xAC);
    CHECK(field<int>(replacement,0xF0)==0x1B8 && field<int>(replacement,0xF4)==0x48);
    CHECK(!strcmp(stringData(replacement+0x20),"Difficulty") && !strcmp(stringData(replacement+0x38),"WinCount"));
    help.retireThrough(7);
    CHECK(destroyed == 1);
    help.retireThrough(8);
    CHECK(destroyed == 2);
    delete[] replacement;
    puts("PASS OptionsInfo host fixture, direct prompt rejection, key copy, CAS, page recheck and fence retirement");
}
class FakeFont final : public d3dx::Font {
public:
    ULONG refs = 1;
    int lost = 0, resets = 0, lastCount = 0;
    DWORD lastColor{}, lastFormat{};
    void* lastSprite{};
    std::wstring text;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void** p) override {
        *p = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE GetDevice(void**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDescA(void*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetDescW(void*) override { return E_NOTIMPL; }
    BOOL STDMETHODCALLTYPE GetTextMetricsA(TEXTMETRICA*) override { return FALSE; }
    BOOL STDMETHODCALLTYPE GetTextMetricsW(TEXTMETRICW*) override { return FALSE; }
    HDC STDMETHODCALLTYPE GetDC() override { return nullptr; }
    HRESULT STDMETHODCALLTYPE GetGlyphData(UINT,void**,RECT*,POINT*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE PreloadCharacters(UINT,UINT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE PreloadGlyphs(UINT,UINT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE PreloadTextA(LPCSTR,INT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE PreloadTextW(LPCWSTR ptr,INT n) override {
        text.assign(ptr,n < 0 ? wcslen(ptr) : size_t(n));
        lastCount = n;
        return S_OK;
    }
    INT STDMETHODCALLTYPE DrawTextA(void*,LPCSTR,INT,RECT*,DWORD,DWORD) override { return 0; }
    INT STDMETHODCALLTYPE DrawTextW(void* sprite,LPCWSTR ptr,INT n,RECT* rect,DWORD flags,DWORD color) override {
        lastSprite = sprite;
        lastColor = color;
        lastFormat = flags;
        if (rect && (flags & DT_CALCRECT)) rect->right = 37;
        PreloadTextW(ptr,n);
        return 19;
    }
    HRESULT STDMETHODCALLTYPE OnLostDevice() override { ++lost; return S_OK; }
    HRESULT STDMETHODCALLTYPE OnResetDevice() override { ++resets; return S_OK; }
};
unsigned observedSlot;
HRESULT WINAPI fakeFactory(void* device, INT h, UINT w, UINT weight, UINT levels, BOOL italic,
                           DWORD charset, DWORD precision, DWORD quality, DWORD pitch,
                           LPCWSTR face, d3dx::Font** out) {
    if (h != 12 || w != 6 || weight != 400 || levels != 1 || italic || precision != 4 ||
        quality || pitch || !face || !*face || charset != faces(current()->lang).charset)
        return E_INVALIDARG;
    *out = static_cast<FakeFont*>(device);
    return S_OK;
}
void testD3dx() {
    d3dx::observe = [](d3dx::Font*,unsigned slot,DWORD,const void*,int,const RECT*,DWORD,DWORD) noexcept {
        observedSlot = slot;
    };
    for (auto lang : {AppLang::Jpn,AppLang::Eng,AppLang::Zh}) {
        publish(std::make_shared<LocaleSnapshot>(lang));
        FakeFont underlying;
        d3dx::Font* font = nullptr;
        CHECK(d3dx::createFont(fakeFactory,&underlying,12,6,400,1,FALSE,4,0,0,"MS Gothic",&font) == S_OK);
        void* identity{};
        CHECK(font->QueryInterface(__uuidof(IUnknown),&identity) == S_OK && identity == font);
        CHECK(font->Release() == 1 && underlying.refs == 1);
        const auto bytes = lang == AppLang::Zh ? "\xD6\xD0!" : "\x95\x5C!";
        const auto first = lang == AppLang::Zh ? L"中" : L"表";
        RECT box{};
        CHECK(font->DrawTextA(&underlying,bytes,2,&box,DT_CALCRECT,0xAABBCCDD) == 19);
        CHECK(observedSlot == 14 && underlying.text == first && underlying.lastCount == 1);
        CHECK(box.right == 37 && underlying.lastFormat == DT_CALCRECT &&
              underlying.lastSprite == &underlying && underlying.lastColor == 0xAABBCCDD);
        CHECK(font->DrawTextA(nullptr,bytes,-1,nullptr,0,0) == 19);
        CHECK(underlying.lastCount == -1 && underlying.text == std::wstring(first)+L"!");
        CHECK(!font->DrawTextA(nullptr,"\x81",1,nullptr,0,0));
        CHECK(font->DrawTextW(nullptr,L"Wide",4,nullptr,0,0) == 19 && observedSlot == 15);
        CHECK(font->PreloadTextA(bytes,2) == S_OK && underlying.lastCount == 1 && underlying.text == first);
        CHECK(font->OnLostDevice() == S_OK && font->OnResetDevice() == S_OK);
        CHECK(underlying.lost == 1 && underlying.resets == 1 && !font->Release() && !underlying.refs);
    }
    d3dx::observe = nullptr;
    puts("PASS D3DX mock factory, COM identity/refcount, slots 14/15, RECT, lengths, preloads and reset");
}
} // namespace

int main(int argc, char** argv) {
    try {
        printf("x86 pointer=%zu ACP=%u\n",sizeof(void*),GetACP());
        testBoundaries();
        for (auto l : {AppLang::Jpn,AppLang::Eng,AppLang::Zh}) testGdi(l);
        puts("PASS GDI A bridge matches W and glyph-index bitmaps, metrics, space, GDI_ERROR and allocation failure");
        std::vector<BYTE> mapped(0x420000);
        image = mapped.data();
        TempRelease temp;
        const auto catalog = testCatalog(temp);
        testSwitch();
        testLookup();
        testWindowsText();
        testBanks(catalog);
        testInfo(catalog);
        testD3dx();
        if (argc > 1) {
            std::string error;
            auto stage = Catalog::load(fs::path(argv[1]).wstring(),error,true);
            if (!stage) throw std::runtime_error(error);
            LocaleSnapshot zh(AppLang::Zh,1,0,stage), jp(AppLang::Jpn,2,0,stage), en(AppLang::Eng,3,0,stage);
            for (const auto& item : stage->records()) {
                auto key = item.second.original_entry;
                if (item.second.rel_path.find("zh/base/fonts/") == 0) {
                    auto font = readDocument(stage->gameDirectory,item.second.relative);
                    CHECK(validBitmap(font.data(),font.size()));
                    CHECK(!validBitmap(font.data(),font.size()-1));
                }
                const auto r = resolve(zh,"base",key,Operation::PackCheck);
                CHECK(r.action == Action::Override && r.file == &item.second);
                CHECK(resolve(jp,"base",key,Operation::Open).action == Action::Stock);
                CHECK(resolve(en,"base",key,Operation::Open).action == Action::Stock);
            }
            printf("PASS Python baseline rev=%s %zu SHA-256 files and 3-way routes verified\n",
                   stage->rev.c_str(),stage->records().size());
        }
        puts("PASS all native text checks");
        return 0;
    } catch (const std::exception& ex) {
        fprintf(stderr,"FAIL %s\n",ex.what());
        return 1;
    }
}
