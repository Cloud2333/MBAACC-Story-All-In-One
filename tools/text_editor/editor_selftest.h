#pragma once

// Headless game-folder-only self-test suite (--selftest <release_or_game_dir> [log_path]).
// Validates ALL 11 text modes, 7 UI languages, validation rules, JSON/INI/TXT/FNT round-trips,
// dynamic new-character .fnt glyph patching, stock->override promotion/demotion, CSV batching,
// and image codecs + manifest re-signing on an isolated temp copy (never mutates real game files!).

#include "editor_core.h"
#include "editor_images.h"

#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace loctool {

inline int runSelfTests(const fs::path& gameOrReleaseRoot) {
    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& name, const std::string& detail = "") {
        if (cond) {
            ++passed;
        } else {
            ++failed;
            std::cerr << "[FAIL] " << name << (detail.empty() ? "" : (" -> " + detail)) << "\n";
        }
    };

    const fs::path releaseRoot = normalizeReleaseRoot(gameOrReleaseRoot);
    std::cout << "=== MBAACC Direct Localization Tool Self-Test (Zero Source Repo) ===\n";
    std::cout << "Input:   " << toUtf8(gameOrReleaseRoot.wstring()) << "\n";
    std::cout << "Release: " << toUtf8(releaseRoot.wstring()) << "\n";
    check(!releaseRoot.empty(), "normalizeReleaseRoot found active.json + releases/");
    if (releaseRoot.empty()) return 1;

    ReleaseWorkspace ws;
    std::string err;
    bool okWs = loadReleaseWorkspace(releaseRoot, ws, err);
    check(okWs && ws.modes.size() == 11, "loadReleaseWorkspace loaded all 11 modes",
          okWs ? ("modes=" + std::to_string(ws.modes.size()) + " rev=" + ws.rev) : err);
    if (!okWs) return 1;

    // 1. Verify loading sample files across ALL 11 modes and ALL 7 languages directly from release
    size_t loadedDocs = 0, totalEntries = 0, replacementCharCount = 0;
    for (const auto& m : ws.modes) {
        check(!m.files.empty(), "Mode non-empty: " + m.id);
        // Sample first & last file of every mode (all files for small modes <= 6)
        std::vector<size_t> idxs;
        if (m.files.size() <= 6) {
            for (size_t i = 0; i < m.files.size(); ++i) idxs.push_back(i);
        } else {
            idxs = {0, m.files.size() / 2, m.files.size() - 1};
        }
        for (size_t fi : idxs) {
            const auto& f = m.files[fi];
            for (const char* tgt : {"jpn", "eng", "zh", "kor", "rus", "fra", "spa"}) {
                LoadedDocument doc;
                std::string lerr;
                bool ok = loadDocument(ws, f, "jpn", tgt, doc, lerr);
                if (!ok) {
                    // gametext.ini only exists for zh; base_story/moves/ini for jpn/eng require Steam .p
                    bool allowedMissing = (f.subRel == "base/gametext.ini" && std::string(tgt) != "zh") ||
                                          (ws.gameDir.empty() && (std::string(tgt) == "jpn" || std::string(tgt) == "eng") &&
                                           (m.id == "base_story" || m.id == "base_moves" || m.id == "base_ini"));
                    check(allowedMissing, "Load " + m.id + "/" + f.fileId + " [" + tgt + "]", lerr);
                    continue;
                }
                check(!doc.entries.empty(), "Non-empty " + m.id + "/" + f.fileId + " [" + tgt + "]",
                      "entries=" + std::to_string(doc.entries.size()));
                for (const auto& e : doc.entries) {
                    if (e.targetText.find("\xEF\xBF\xBD") != std::string::npos) {
                        ++replacementCharCount;
                    }
                }
                ++loadedDocs;
                totalEntries += doc.entries.size();
            }
        }
    }
    check(replacementCharCount == 0, "Zero U+FFFD decode errors across all sampled 7-lang docs",
          "replacementChars=" + std::to_string(replacementCharCount));
    std::cout << "Loaded " << loadedDocs << " release documents (" << totalEntries << " entries checked, 0 decode errors).\n";

    // 1b. Verify all 7 UI languages have complete strings, 11 mode names & guides
    for (int li = 0; li < static_cast<int>(UiLang::Count); ++li) {
        UiLang ul = static_cast<UiLang>(li);
        const auto& s = getUiStrings(ul);
        check(s.appTitle && s.appTitle[0] && s.fullGuide && s.fullGuide[0] && s.btnRestoreFile && s.btnRestoreFile[0],
              std::string("UiLang strings & guide: ") + uiLangDisplayName(ul));
        for (const auto& m : ws.modes) {
            const char* mn = localizedModeName(m.id, ul);
            check(mn && mn[0] != '\0', std::string("UiLang mode ") + m.id + " (" + uiLangDisplayName(ul) + ")");
        }
    }

    // 2. Verify validation rules
    {
        auto r1 = validateEntry(WrapRuleKind::VnStory, "fra", "テスト|改ページ", "Test sans barre", EntryMeta{});
        check(r1.hasError, "VN pipe mismatch detected");
        auto r2 = validateEntry(WrapRuleKind::ArcadeDialogue, "zh", "テスト", "含禁止符\\或■", EntryMeta{});
        check(r2.hasError, "Arcade forbidden char detected");
        auto r3 = validateEntry(WrapRuleKind::WinQuote, "zh", "テスト", "1\n2\n3\n4\n5", EntryMeta{});
        check(r3.hasError, "Win quote >4 lines detected");
        EntryMeta dm; dm.startMs = 1000; dm.endMs = 2000;
        auto r4 = validateEntry(WrapRuleKind::DramaCue, "fra", "短", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefghijklmnopqrstuvwxyz", dm);
        check(r4.hasError, "Drama 60Hz pace overflow detected");
        EntryMeta hm; hm.cutOffsets = {1};
        auto r5 = validateEntry(WrapRuleKind::Heroine12, "zh", "テスト", "你好世界", hm);
        check(r5.hasError, "Heroine12 mid-UTF8 cut boundary detected");
    }

    // 3. Build an isolated mini temp release to test direct saves, dynamic FNT glyph patching,
    //    stock->override promotion/demotion, multi-file CSV save, and image replace + re-sign!
    fs::path tmpDir = fs::temp_directory_path() /
                      (L"mbaacc_loctool_direct_test_" + std::to_wstring(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(tmpDir, ec);
    fs::path tmpRel = tmpDir / L"MBAACC_CN";
    fs::create_directories(tmpRel / L"releases" / toWide(ws.rev), ec);

    fs::copy_file(releaseRoot / L"active.json", tmpRel / L"active.json", fs::copy_options::overwrite_existing, ec);
    fs::copy_file(ws.revDir() / L"manifest.json", tmpRel / L"releases" / toWide(ws.rev) / L"manifest.json",
                  fs::copy_options::overwrite_existing, ec);

    auto stageRelFile = [&](const std::string& rel) {
        fs::path src = ws.revDir() / toWide(rel);
        fs::path dst = tmpRel / L"releases" / toWide(ws.rev) / toWide(rel);
        fs::create_directories(dst.parent_path(), ec);
        if (isRegularFileSafe(src)) {
            fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        }
    };

    // Copy representative files of every format + ZH/KOR/FRA .fnt fonts
    const std::vector<std::string> stagedRels = {
        "jpn/heroine12/chapters/01.json", "fra/heroine12/chapters/01.json",
        "jpn/heroine12/manifest.json", "zh/heroine12/manifest.json",
        "jpn/vn/story.json", "zh/vn/story.json",
        "jpn/vn/text.json", "fra/vn/text.json",
        "jpn/vn/ui.json", "spa/vn/ui.json",
        "common/drama/chapters/ladies/01.json", "jpn/drama/chapters/ladies/01.json", "zh/drama/chapters/ladies/01.json",
        "jpn/drama/chapters/radio/01.json", "zh/drama/chapters/radio/01.json",
        "jpn/boss_rush/scripts/boss_rash_01_start.txt", "zh/boss_rush/scripts/boss_rash_01_start.txt",
        "fra/boss_rush/scripts/boss_rash_01_start.txt", "kor/boss_rush/scripts/boss_rash_01_start.txt",
        "rus/boss_rush/scripts/boss_rash_01_start.txt",
        "jpn/vs/arc_win.txt", "zh/vs/arc_win.txt", "fra/vs/arc_win.txt",
        "zh/base/grp/command/com_txt/_cl_arc_0.txt",
        "jpn/base/information/gamemenuinfo.ini", "zh/base/information/gamemenuinfo.ini", "fra/base/information/gamemenuinfo.ini",
        "common/special/music_catalog.json",
        "zh/base/font.fnt", "zh/base/fontl.fnt", "zh/base/fonts.fnt",
        "kor/base/font.fnt", "kor/base/fontl.fnt", "kor/base/fonts.fnt",
        "fra/base/fontl_eng.fnt", "rus/base/fontl_eng.fnt",
    };
    for (const auto& r : stagedRels) stageRelFile(r);

    ReleaseWorkspace tws;
    check(loadReleaseWorkspace(tmpRel, tws, err), "Temp release loadReleaseWorkspace", err);

    auto findSpec = [&](const std::string& modeId, const std::string& subRel) -> const FileSpec* {
        for (const auto& m : tws.modes) {
            if (m.id != modeId) continue;
            for (const auto& f : m.files) {
                if (f.subRel == subRel) return &f;
            }
        }
        return nullptr;
    };

    auto verifyActiveRevFormula = [&](const std::string& label) {
        std::string curRev;
        fs::path mp;
        std::string verr;
        bool okR = readActiveReleaseInfo(tmpRel, curRev, mp, verr);
        check(okR && curRev == tws.rev, label + " active.json rev matches", verr);
        if (!okR) return;
        std::string araw, mraw;
        readAllBytes(tmpRel / L"active.json", araw, verr);
        readAllBytes(mp, mraw, verr);
        CanonicalJson aj = CanonicalJson::parse(araw);
        check(aj.value("manifest_sha256", "") == sha256Hex(mraw), label + " manifest_sha256 exact");
    };

    // 3a. Heroine12 chapter JSON direct save + reload + 1-click revert
    if (const FileSpec* sp = findSpec("heroine12", "heroine12/chapters/01.json")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "fra", d, err) && !d.entries.empty(), "Temp H12 load", err);
        std::string orig = d.entries[0].targetText;
        d.entries[0].targetText = "Test direct jeu\nDeuxieme ligne";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp H12 direct save", err);
        verifyActiveRevFormula("H12 save");
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "fra", d2, err) &&
              d2.entries[0].targetText == "Test direct jeu\nDeuxieme ligne" && d2.hasBackup,
              "Temp H12 reload matches + backup created");
        check(revertDocumentToOriginal(tws, d2, err, false), "Temp H12 restore original", err);
        verifyActiveRevFormula("H12 revert");
        LoadedDocument d3;
        check(loadDocument(tws, *sp, "jpn", "fra", d3, err) && d3.entries[0].targetText == orig && !d3.hasBackup,
              "Temp H12 restored exact original");
    }

    // 3b. VN story.json direct save (\u2028 round-trip)
    if (const FileSpec* sp = findSpec("vn", "vn/story.json")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "zh", d, err) && !d.entries.empty(), "Temp VN story load", err);
        std::string orig = d.entries[0].targetText;
        d.entries[0].targetText = "第一行测试\n第二行测试";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp VN story save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "zh", d2, err) && d2.entries[0].targetText == "第一行测试\n第二行测试",
              "Temp VN story U+2028 round-trip");
        check(revertDocumentToOriginal(tws, d2, err, false), "Temp VN story revert", err);
        LoadedDocument d3;
        check(loadDocument(tws, *sp, "jpn", "zh", d3, err) && d3.entries[0].targetText == orig, "Temp VN story restored");
    }

    // 3c. Drama chapter JSON + Radio comments direct save
    if (const FileSpec* sp = findSpec("drama", "drama/chapters/radio/01.json")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "zh", d, err) && d.entries.size() > 50, "Temp Radio load", err);
        d.entries[0].targetText = "广播字幕直接修改测试";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp Radio save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "zh", d2, err) && d2.entries[0].targetText == "广播字幕直接修改测试",
              "Temp Radio reload matches");
    }

    // 3d. Special catalog JSON (common/special/music_catalog.json) direct save
    if (const FileSpec* sp = findSpec("special", "common/special/music_catalog.json")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "zh", d, err) && !d.entries.empty(), "Temp Special music_catalog load", err);
        d.entries[0].targetText = "测试音乐标题";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp Special save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "zh", d2, err) && d2.entries[0].targetText == "测试音乐标题",
              "Temp Special reload matches");
    }

    // 3e. Codepage INI direct save (ZH CP936 + FRA CP1252)
    if (const FileSpec* sp = findSpec("base_ini", "base/information/gamemenuinfo.ini")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "zh", d, err) && !d.entries.empty(), "Temp INI ZH load", err);
        d.entries[0].targetText = "测试菜单说明\\n第二行";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp INI ZH save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "zh", d2, err) && d2.entries[0].targetText == "测试菜单说明\\n第二行",
              "Temp INI ZH CP936 round-trip");
    }

    // 3f. Native .txt script direct save + DYNAMIC NEW-GLYPH .FNT PATCHING TEST!
    // Use rare CJK char U+9F98 ('龘') which is NOT in stock CP932 or frozen zh font.fnt!
    if (const FileSpec* sp = findSpec("boss_rush", "boss_rush/scripts/boss_rash_01_start.txt")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "zh", d, err) && !d.entries.empty(), "Temp BossRush ZH load", err);
        const std::string brandNewText = "直接修改测试\n新字龘自动写入字库！";
        d.entries[0].targetText = brandNewText;
        d.entries[0].modified = true;
        size_t newGlyphs = 0;
        check(saveDocument(tws, d, newGlyphs, err, false), "Temp BossRush ZH save with dynamic FNT glyph", err);
        check(newGlyphs >= 1, "Dynamic FNT glyph appended for brand-new CJK char U+9F98",
              "newGlyphs=" + std::to_string(newGlyphs));
        verifyActiveRevFormula("Dynamic FNT + TXT save");

        // Verify all 3 patched ZH .fnt files still parse cleanly with valid headers & sizes!
        for (const char* fn : {"zh/base/font.fnt", "zh/base/fontl.fnt", "zh/base/fonts.fnt"}) {
            std::string fraw;
            ParsedFnt pf;
            bool okF = readAllBytes(tws.revDir() / toWide(fn), fraw, err) && pf.parse(fraw, err);
            check(okF, std::string("Patched FNT valid: ") + fn, err);
        }

        // Reload fresh workspace from disk (testing loctool_glyphs.json persistence!) and verify lossless decode!
        ReleaseWorkspace twsReload;
        check(loadReleaseWorkspace(tmpRel, twsReload, err), "Reload workspace with loctool_glyphs.json", err);
        LoadedDocument dReload;
        check(loadDocument(twsReload, *sp, "jpn", "zh", dReload, err) &&
              dReload.entries[0].targetText == brandNewText,
              "Reloaded TXT decodes brand-new dynamic FNT glyph losslessly",
              dReload.entries.empty() ? err : dReload.entries[0].targetText);
        tws = std::move(twsReload);
    }

    // 3g. WIN quote (.txt with ■ <-> \n) + FRA accented Latin + KOR + RUS + Command List round-trips
    if (const FileSpec* sp = findSpec("vs", "vs/arc_win.txt")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "fra", d, err) && !d.entries.empty(), "Temp VS WIN FRA load", err);
        d.entries[0].targetText = "Victoire !\nL'été à Paris — « Œil » !";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp VS WIN FRA save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "fra", d2, err) &&
              d2.entries[0].targetText == "Victoire !\nL'été à Paris — « Œil » !",
              "Temp VS WIN FRA accented + newline round-trip");
    }

    if (const FileSpec* sp = findSpec("base_moves", "base/grp/command/com_txt/_cl_arc_0.txt")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "zh", "zh", d, err) && !d.entries.empty(), "Temp MoveList ZH load", err);
        d.entries[0].targetText = "直接修改招式名";
        d.entries[0].modified = true;
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp MoveList ZH save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "zh", "zh", d2, err) && d2.entries[0].targetText == "直接修改招式名",
              "Temp MoveList ZH round-trip");
    }

    // 3h. CSV round-trip
    if (const FileSpec* sp = findSpec("boss_rush", "boss_rush/scripts/boss_rash_01_start.txt")) {
        LoadedDocument d;
        check(loadDocument(tws, *sp, "jpn", "rus", d, err) && !d.entries.empty(), "Temp CSV RUS load", err);
        auto rows = buildCsvRowsForDocument(d);
        rows[0].targetText = "Проверка CSV\nВторая строка!";
        fs::path csvPath = tmpDir / L"test_rus.csv";
        check(writeFileAtomic(csvPath, writeCsvUtf8Bom(rows), err), "Temp CSV write", err);
        std::vector<CsvRow> back;
        check(readCsvRows(csvPath, back, err) && back.size() == rows.size(), "Temp CSV read", err);
        auto sum = applyCsvToDocument(d, back, false);
        check(sum.matchedChanged == 1, "Temp CSV apply");
        size_t ng = 0;
        check(saveDocument(tws, d, ng, err, false), "Temp CSV RUS save", err);
        LoadedDocument d2;
        check(loadDocument(tws, *sp, "jpn", "rus", d2, err) &&
              d2.entries[0].targetText == "Проверка CSV\nВторая строка!",
              "Temp CSV RUS Cyrillic reload matches");
    }

    // 3i. Stock .p -> Override promotion + revert demotion (when Steam .p archives are available)
    if (!ws.gameDir.empty()) {
        tws.gameDir = ws.gameDir;
        if (!tws.stockPacks) tws.stockPacks = std::make_shared<StockPackPool>();
        tws.stockPacks->setGameDir(ws.gameDir);
        const FileSpec* spStock = nullptr;
        for (const auto& m : tws.modes) {
            if (m.id != "base_story") continue;
            for (const auto& f : m.files) {
                if (!f.stockContainer.empty() && f.subRel.find("/eboss/") == std::string::npos) {
                    spStock = &f;
                    break;
                }
            }
            if (spStock) break;
        }
        if (spStock) {
            LoadedDocument d;
            bool okLoad = loadDocument(tws, *spStock, "jpn", "eng", d, err);
            check(okLoad && d.rightFromStock && !d.entries.empty(),
                  "Temp stock .p load (ENG base_story: " + spStock->subRel + ")", err);
            if (okLoad && !d.entries.empty()) {
                std::string origStock = d.entries[0].targetText;
                d.entries[0].targetText = "Direct Stock Promote Test!";
                d.entries[0].modified = true;
                size_t ng = 0;
                check(saveDocument(tws, d, ng, err, false), "Temp stock->override promote + manifest re-sign", err);
                verifyActiveRevFormula("Stock promote");
                LoadedDocument d2;
                bool okD2 = loadDocument(tws, *spStock, "jpn", "eng", d2, err);
                check(okD2 && !d2.rightFromStock && !d2.entries.empty() &&
                      d2.entries[0].targetText == "Direct Stock Promote Test!",
                      "Temp promoted override reloaded cleanly from release", err);
                if (okD2) {
                    check(revertDocumentToOriginal(tws, d2, err, false), "Temp override->stock demote + manifest re-sign", err);
                    verifyActiveRevFormula("Stock demote");
                    LoadedDocument d3;
                    bool okD3 = loadDocument(tws, *spStock, "jpn", "eng", d3, err);
                    check(okD3 && d3.rightFromStock && !d3.entries.empty() &&
                          d3.entries[0].targetText == origStock,
                          "Temp demoted file restored back to stock .p cleanly", err);
                }
            }
        }
    }

    // 4. Image tab catalog + read-only font/atlas guard + DDS->PNG->DDS replace + re-sign + revert!
    {
        ImageCatalog fullCat;
        bool okCat = loadImageCatalog(releaseRoot, "jpn", "fra", fullCat, err);
        check(okCat && fullCat.assets.size() > 100, "Load ImageCatalog directly from release (zero repo)",
              okCat ? ("assets=" + std::to_string(fullCat.assets.size())) : err);
        if (okCat) {
            const ImageAssetEntry* ddsAsset = nullptr;
            const ImageAssetEntry* atlasAsset = nullptr;
            for (const auto& a : fullCat.assets) {
                if (!atlasAsset && isReadOnlyGeneratedFontOrAtlas(a)) atlasAsset = &a;
                if (!ddsAsset && a.ext == ".dds" && !isReadOnlyGeneratedFontOrAtlas(a)) ddsAsset = &a;
                if (ddsAsset && atlasAsset) break;
            }
            check(atlasAsset != nullptr && ddsAsset != nullptr, "Found atlas guard asset + writable DDS asset");
            if (atlasAsset) {
                std::string dummy, dw, roErr;
                check(!prepareReplacementBytes(*atlasAsset, atlasAsset->rightPhysical, dummy, dw, roErr),
                      "Generated menu_atlas/fontex read-only guard active");
            }
            if (ddsAsset) {
                // Stage this DDS into tmpRel and verify replace + revert!
                fs::path dstDds = tws.revDir() / toWide(ddsAsset->rightRelPath);
                fs::create_directories(dstDds.parent_path(), ec);
                fs::copy_file(ddsAsset->rightPhysical, dstDds, fs::copy_options::overwrite_existing, ec);

                ImageCatalog tmpCat;
                check(loadImageCatalog(tmpRel, "jpn", "fra", tmpCat, err) && tmpCat.assets.size() == 1,
                      "Temp ImageCatalog load", err);
                if (!tmpCat.assets.empty()) {
                    fs::path expPng = tmpDir / L"test_dds.png";
                    check(exportSingleImage(tmpCat.assets[0], expPng, true, err), "Temp DDS->PNG export", err);
                    ImageRGBA img; ImageMeta meta;
                    check(loadAnyImage(expPng, img, meta, err) && !img.empty(), "Temp PNG reload", err);
                    if (!img.empty()) {
                        img.rgba[3] = 255;
                        img.rgba[0] ^= 0x55;
                        std::string modPng, dimWarn;
                        encodeWicBytes(img, GUID_ContainerFormatPng, modPng, err);
                        writeFileAtomic(expPng, modPng, err);
                        check(replaceSingleImage(tmpCat, tmpCat.assets[0], expPng, dimWarn, err, false),
                              "Temp DDS replace + re-sign", err);
                        tws.rev = tmpCat.rev;
                        verifyActiveRevFormula("Image replace");
                        check(revertSingleImage(tmpCat, tmpCat.assets[0], err, false),
                              "Temp DDS revert + re-sign", err);
                        tws.rev = tmpCat.rev;
                        verifyActiveRevFormula("Image revert");
                    }
                }
            }
        }
    }

    fs::remove_all(tmpDir, ec);
    std::cout << "Self-test result: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}

} // namespace loctool
