#pragma once

// Headless self-test suite (--selftest) validating loaders, rules, codecs, and release commits.

#include "editor_core.h"
#include "editor_images.h"

#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace loctool {

inline int runSelfTests(const fs::path& repoRoot, const fs::path& releaseRoot) {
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

    std::cout << "=== MBAACC Localization Tool Self-Test ===\n";
    std::cout << "Repo:    " << toUtf8(repoRoot.wstring()) << "\n";
    std::cout << "Release: " << toUtf8(releaseRoot.wstring()) << "\n";

    // 1. Verify loading ALL modes & files across key languages
    const auto modes = buildModeCatalog();
    size_t totalLoadedDocs = 0;
    size_t totalEntries = 0;
    for (const auto& m : modes) {
        for (const auto& f : m.files) {
            for (const char* tgt : {"zh", "eng", "kor", "rus", "fra", "spa"}) {
                bool w = false;
                fs::path p = resolveFilePath(repoRoot, f, tgt, w);
                if (!isRegularFileSafe(p)) continue;
                LoadedDocument doc;
                std::string err;
                bool ok = loadDocument(repoRoot, f, "jpn", tgt, doc, err);
                check(ok && !doc.entries.empty(),
                      "Load " + m.id + "/" + f.fileId + " [jpn->" + tgt + "]",
                      ok ? ("entries=" + std::to_string(doc.entries.size())) : err);
                if (ok) {
                    ++totalLoadedDocs;
                    totalEntries += doc.entries.size();
                }
            }
        }
    }
    std::cout << "Loaded " << totalLoadedDocs << " language documents (" << totalEntries << " total entries checked).\n";

    // 1b. Verify all 7 UI languages have complete localized strings, guides, and validation output
    for (int li = 0; li < static_cast<int>(UiLang::Count); ++li) {
        UiLang ul = static_cast<UiLang>(li);
        const auto& s = getUiStrings(ul);
        check(s.appTitle && s.appTitle[0] != '\0' && s.fullGuide && s.fullGuide[0] != '\0',
              std::string("UiLang strings & guide: ") + uiLangDisplayName(ul));
        auto vr = validateEntry(WrapRuleKind::VnStory, "fra", "A|B", "AB", EntryMeta{}, ul);
        check(vr.hasError && !vr.summary.empty(), std::string("UiLang validation: ") + uiLangDisplayName(ul));
        check(!ruleHintOneLine(WrapRuleKind::ArcadeDialogue, ul).empty(),
              std::string("UiLang ruleHint: ") + uiLangDisplayName(ul));
    }

    // 2. Verify validation rules catch real violations accurately
    {
        EntryMeta m;
        auto r1 = validateEntry(WrapRuleKind::VnStory, "fra", "テスト|改ページ", "Test sans barre", m);
        check(r1.hasError, "VN pipe mismatch detected");
        auto r2 = validateEntry(WrapRuleKind::VnStory, "fra", "テスト|改ページ", "Test|avec barre", m);
        check(!r2.hasError && !r2.hasWarning, "VN pipe match accepted");

        auto r3 = validateEntry(WrapRuleKind::ArcadeDialogue, "zh", "テスト", "含禁止符\\或■测试", m);
        check(r3.hasError, "Arcade forbidden char detected");

        auto r4 = validateEntry(WrapRuleKind::WinQuote, "zh", "テスト", "第一行\n第二行\n第三行\n第四行\n第五行", m);
        check(r4.hasError, "Win quote >4 lines detected");

        EntryMeta dm;
        dm.startMs = 1000;
        dm.endMs = 2000; // 60 ticks -> latin max ~40 chars
        auto r5 = validateEntry(WrapRuleKind::DramaCue, "fra", "短い", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefghijklmnopqrstuvwxyz", dm);
        check(r5.hasError, "Drama reveal pace overflow detected");

        auto r6 = validateEntry(WrapRuleKind::DramaCue, "zh", "テスト", "含全角ＡＢＣ测试", EntryMeta{});
        check(r6.hasError, "Drama fullwidth ASCII detected");

        auto r7 = validateEntry(WrapRuleKind::DramaComment, "zh", "テスト", "第一行\n第二行", EntryMeta{});
        check(r7.hasError, "Radio comment newline rejected");

        EntryMeta hm;
        hm.cutOffsets = {1}; // inside 3-byte UTF-8 Chinese char!
        auto r8 = validateEntry(WrapRuleKind::Heroine12, "zh", "テスト", "你好世界", hm);
        check(r8.hasError, "Heroine12 mid-UTF8 cut boundary detected");
    }

    // 3. Test lossless JSON + CSV round-trip on an isolated temp copy (never mutates real repo!)
    fs::path tmpDir = fs::temp_directory_path() /
                      (L"mbaacc_loctool_selftest_" + std::to_wstring(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(tmpDir, ec);
    fs::create_directories(tmpDir, ec);

    auto copyRel = [&](const fs::path& rel) {
        fs::path src = repoRoot / rel;
        fs::path dst = tmpDir / rel;
        fs::create_directories(dst.parent_path(), ec);
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
    };

    // Copy one file per major schema into temp repo
    copyRel(L"source/content/jpn/heroine12/ch01.json");
    copyRel(L"source/content/fra/heroine12/ch01.json");
    copyRel(L"source/content/jpn/vn/vn_jp.json");
    copyRel(L"source/content/fra/vn/vn_fr.json");
    copyRel(L"source/drama/transcripts/ladies/01.json");
    copyRel(L"source/content/spa/drama/transcripts/ladies/01.json");
    copyRel(L"source/drama/radio/01.json");
    copyRel(L"source/drama/radio/01.comments.json");
    copyRel(L"source/drama/library.json");
    copyRel(L"source/content/rus/drama/library.json");
    copyRel(L"source/content/jpn/react/react_wins_jp.json");
    copyRel(L"source/data/react_wins.json");
    copyRel(L"source/content/jpn/react/react_ending_jp.json");
    copyRel(L"source/content/kor/react/react_ending_ko.json");
    copyRel(L"source/data/story_corrections.json");
    copyRel(L"source/data/menu_zh.json");
    copyRel(L"source/content/fra/boss_rush/boss_rush_fr.json");
    copyRel(L"source/content/rus/base/team_names.json");
    if (isRegularFileSafe(repoRoot / L".build/work/i18n_7lang/ref/boss_rush_ref.json"))
        copyRel(L".build/work/i18n_7lang/ref/boss_rush_ref.json");
    if (isRegularFileSafe(repoRoot / L".build/work/i18n_7lang/ref/team_names_ref.json"))
        copyRel(L".build/work/i18n_7lang/ref/team_names_ref.json");

    auto testRoundTrip = [&](const FileSpec& spec, const std::string& lang, const std::string& newVal, const std::string& label) {
        LoadedDocument doc;
        std::string err;
        bool ok = loadDocument(tmpDir, spec, "jpn", lang, doc, err);
        check(ok && !doc.entries.empty() && doc.targetWritable, "RT Load " + label, err);
        if (!ok || doc.entries.empty()) return;

        // Export CSV -> mutate first entry in CSV -> re-import -> save -> reload -> verify!
        auto rows = buildCsvRowsForDocument(doc);
        const std::string targetKey = rows[0].key;
        rows[0].targetText = newVal;
        fs::path csvPath = tmpDir / toWide("test_" + spec.modeId + "_" + spec.fileId + ".csv");
        check(writeFileAtomic(csvPath, writeCsvUtf8Bom(rows), err), "RT WriteCSV " + label, err);

        std::vector<CsvRow> parsed;
        check(readCsvRows(csvPath, parsed, err) && parsed.size() == rows.size(), "RT ReadCSV " + label, err);

        auto dry = applyCsvToDocument(doc, parsed, true);
        check(dry.matchedChanged == 1 && doc.modifiedCount() == 0, "RT DryRun " + label);
        auto applied = applyCsvToDocument(doc, parsed, false);
        check(applied.matchedChanged == 1 && doc.modifiedCount() == 1, "RT ApplyCSV " + label);
        check(saveDocument(doc, err), "RT SaveJSON " + label, err);

        LoadedDocument reloaded;
        check(loadDocument(tmpDir, spec, "jpn", lang, reloaded, err), "RT Reload " + label, err);
        auto it = reloaded.keyToIndex.find(targetKey);
        check(it != reloaded.keyToIndex.end() && reloaded.entries[it->second].targetText == newVal,
              "RT VerifyText " + label,
              it != reloaded.keyToIndex.end() ? reloaded.entries[it->second].targetText : "missing key");
    };

    testRoundTrip({"heroine12", "ch01", "", FileSchema::Heroine12Chapter, WrapRuleKind::Heroine12, "01"},
                  "fra", "Ligne 1, \"citation\"\nLigne 2 — été!", "Heroine12 fra");
    testRoundTrip({"vn", "story", "", FileSchema::VnSection, WrapRuleKind::VnStory, "story"},
                  "fra", "Ligne A\nLigne B", "VN story U+2028 fra");
    // Verify raw JSON on disk actually stored U+2028, NOT raw \n!
    {
        OrderedJson vj;
        std::string err;
        check(parseOrderedJsonFile(tmpDir / L"source/content/fra/vn/vn_fr.json", vj, err), "VN raw JSON parse");
        std::string firstKey = vj["story"].begin().key();
        std::string rawVal = vj["story"][firstKey].get<std::string>();
        check(rawVal.find("\xE2\x80\xA8") != std::string::npos && rawVal.find('\n') == std::string::npos,
              "VN saved U+2028 instead of raw LF");
    }
    testRoundTrip({"drama", "ladies_01", "", FileSchema::DramaTranscript, WrapRuleKind::DramaCue, "ladies/01"},
                  "spa", "¡Prueba de subtítulo, señor!", "Drama transcript spa");
    testRoundTrip({"drama", "radio_01", "", FileSchema::DramaRadio, WrapRuleKind::DramaCue, "01"},
                  "zh", "测试电台字幕，带“引号”！", "Drama radio zh");
    testRoundTrip({"drama", "radio_01_comments", "", FileSchema::DramaRadioComments, WrapRuleKind::DramaComment, "01"},
                  "zh", "测试弹幕单行！", "Drama radio comments zh");
    testRoundTrip({"drama", "library", "", FileSchema::DramaLibrary, WrapRuleKind::UiAndMenu, "library"},
                  "rus", "Тест библиотеки — пауза", "Drama library rus");
    testRoundTrip({"react", "react_wins", "", FileSchema::ReactWins, WrapRuleKind::WinQuote, ""},
                  "zh", "第一行测试。\n第二行胜利台词！", "ReACT wins zh");
    testRoundTrip({"react", "react_ending", "", FileSchema::ReactEnding, WrapRuleKind::ReactEnding, ""},
                  "kor", "엔딩 자막 테스트", "ReACT ending kor");
    testRoundTrip({"boss_rush", "boss_rush", "", FileSchema::BossRushFlat, WrapRuleKind::ArcadeDialogue, ""},
                  "zh", "测试 Boss Rush 中文矫正。", "BossRush zh in story_corrections");
    testRoundTrip({"base", "team_names", "", FileSchema::BaseTeamNames, WrapRuleKind::UiAndMenu, ""},
                  "rus", "Алхимики Атласа (тест)", "Base team_names rus");
    if (isRegularFileSafe(tmpDir / L"source/data/menu_zh.json")) {
        testRoundTrip({"base", "menu", "", FileSchema::NestedLeaves, WrapRuleKind::UiAndMenu, "base/menu.json"},
                      "zh", "测试带点号键名的菜单保存\\n第二行", "Base menu_zh dotted keys");
    }

    // 4. Test Image codec across ALL game formats (PNG, JPG, 24-bit BMP, 32-bit BMP, DDS A8R8G8B8/DXT2/DXT3/DXT4/DXT5)
    if (!releaseRoot.empty() && isReleaseRoot(releaseRoot)) {
        // 4a. Verify stock .p archive + common/ left reference image resolution for BOTH jpn and eng!
        for (const char* refLang : {"jpn", "eng"}) {
            ImageCatalog refCat;
            std::string rerr;
            check(loadImageCatalog(releaseRoot, repoRoot, refLang, "zh", refCat, rerr) && !refCat.assets.empty(),
                  std::string("LoadImageCatalog ") + refLang + "->zh", rerr);
            // Verify specific formerly-missing stock .p & common images now load 100%!
            const char* mustResolve[] = {
                "base/apm_com/apm_com_00_1p_0.bmp",
                "base/eboss/grp/c_sel_aa/csel_style00.png",
                "base/grp/nextstage_aa/bg_name/map_bg0011.dds",
                "base/grp/bgselect/stsel_jp/chr_stsel_jp17.dds",
            };
            for (const char* sub : mustResolve) {
                bool found = false;
                for (const auto& a : refCat.assets) {
                    if (a.subPath == sub) {
                        found = true;
                        ImageRGBA img;
                        ImageMeta meta;
                        std::string tag, lerr;
                        bool okL = loadLeftReferenceImage(refCat, a, img, meta, tag, lerr);
                        check(okL && !img.empty(),
                              std::string("LeftRef[") + refLang + "] " + sub,
                              okL ? tag : lerr);
                        break;
                    }
                }
                check(found, std::string("AssetExists ") + sub);
            }
        }

        ImageCatalog cat;
        std::string err;
        check(loadImageCatalog(releaseRoot, repoRoot, "jpn", "fra", cat, err) && !cat.assets.empty(),
              "LoadImageCatalog jpn->fra", err);
        std::cout << "ImageCatalog jpn->fra loaded " << cat.assets.size() << " localized images (rev=" << cat.rev << ").\n";

        // Verify batch-style export (convertDdsToPng=true) copies non-DDS assets losslessly.
        for (const auto& a : cat.assets) {
            if (a.ext == ".jpg" || a.ext == ".bmp") {
                fs::path expSame = tmpDir / toWide("lossless_copy" + a.ext);
                std::string origBytes, copiedBytes, lerr;
                bool okExp = exportSingleImage(a, expSame, true, lerr);
                bool okOrig = readAllBytes(a.rightPhysical, origBytes, lerr);
                bool okCopy = okExp && readAllBytes(expSame, copiedBytes, lerr);
                check(okExp && okOrig && okCopy && origBytes == copiedBytes,
                      "Lossless exportSingleImage (" + a.ext + ") with convertDdsToPng=true", lerr);
                break;
            }
        }

        std::map<std::string, fs::path> formatSamples;
        for (const auto& a : cat.assets) {
            ImageMeta meta;
            std::string merr;
            if (inspectImageMeta(a.rightPhysical, meta, merr)) {
                if (formatSamples.find(meta.format) == formatSamples.end()) {
                    formatSamples[meta.format] = a.rightPhysical;
                }
            }
            if (formatSamples.size() >= 9) break;
        }
        std::cout << "Testing round-trip codec on " << formatSamples.size() << " distinct image formats:\n";
        for (const auto& [fmt, path] : formatSamples) {
            ImageRGBA img;
            ImageMeta meta;
            std::string ierr;
            bool okDec = loadAnyImage(path, img, meta, ierr);
            check(okDec && !img.empty(), "Decode " + fmt, ierr);
            if (!okDec) continue;

            // Export to PNG -> reload PNG -> re-encode back to original native format -> decode again!
            std::string pngBytes;
            check(encodeWicBytes(img, GUID_ContainerFormatPng, pngBytes, ierr), "EncodePNG " + fmt, ierr);
            fs::path tmpPng = tmpDir / L"codec_tmp.png";
            check(writeFileAtomic(tmpPng, pngBytes, ierr), "WritePNG " + fmt, ierr);

            ImageRGBA fromPng;
            ImageMeta pngMeta;
            check(loadAnyImage(tmpPng, fromPng, pngMeta, ierr) &&
                  fromPng.width == img.width && fromPng.height == img.height,
                  "ReloadPNG " + fmt, ierr);

            std::string reenc;
            std::string ext = toLowerAscii(toUtf8(path.extension().wstring()));
            bool okRe = encodeImageByExt(fromPng, meta, ext, reenc, ierr);
            check(okRe && !reenc.empty(), "ReEncode " + fmt, ierr);

            fs::path tmpNative = tmpDir / toWide("codec_out" + ext);
            check(writeFileAtomic(tmpNative, reenc, ierr), "WriteNative " + fmt, ierr);
            ImageRGBA finalImg;
            ImageMeta finalMeta;
            check(loadAnyImage(tmpNative, finalImg, finalMeta, ierr) &&
                  finalImg.width == img.width && finalImg.height == img.height &&
                  finalMeta.format == meta.format,
                  "VerifyReEncoded " + fmt,
                  "got=" + finalMeta.format + " vs want=" + meta.format);
        }

        // 5. Test full image replace + manifest/rev/active.json re-signing + revert on a mini temp release!
        fs::path tmpRel = tmpDir / L"mini_release";
        std::string origRev;
        fs::path origManifestPath;
        check(readActiveReleaseInfo(releaseRoot, origRev, origManifestPath, err), "ReadActiveReleaseInfo", err);
        if (!cat.assets.empty()) {
            // Find a writable DDS asset and a generated font/atlas asset to verify both paths!
            const ImageAssetEntry* targetAsset = nullptr;
            const ImageAssetEntry* fontAtlasAsset = nullptr;
            for (const auto& a : cat.assets) {
                if (!fontAtlasAsset && isReadOnlyGeneratedFontOrAtlas(a)) {
                    fontAtlasAsset = &a;
                }
                if (!targetAsset && a.ext == ".dds" && !isReadOnlyGeneratedFontOrAtlas(a)) {
                    targetAsset = &a;
                }
                if (targetAsset && fontAtlasAsset) break;
            }
            check(fontAtlasAsset != nullptr, "MiniRelease found generated font/atlas read-only asset");
            if (fontAtlasAsset) {
                std::string dummyBytes, dummyWarn, roErr;
                bool okRo = prepareReplacementBytes(*fontAtlasAsset, fontAtlasAsset->rightPhysical, dummyBytes, dummyWarn, roErr);
                check(!okRo && roErr.find("generated font/atlas") != std::string::npos,
                      "Generated font/atlas asset rejected by prepareReplacementBytes",
                      okRo ? ("unexpectedly allowed: " + fontAtlasAsset->rightRelPath) : (fontAtlasAsset->rightRelPath + ": " + roErr));
            }
            check(targetAsset != nullptr, "MiniRelease found writable DDS asset");
            if (targetAsset) {
                fs::create_directories((tmpRel / L"releases" / toWide(origRev) / toWide(targetAsset->rightRelPath)).parent_path(), ec);
                fs::copy_file(releaseRoot / L"active.json", tmpRel / L"active.json", fs::copy_options::overwrite_existing, ec);
                fs::copy_file(origManifestPath, tmpRel / L"releases" / toWide(origRev) / L"manifest.json", fs::copy_options::overwrite_existing, ec);
                fs::copy_file(targetAsset->rightPhysical, tmpRel / L"releases" / toWide(origRev) / toWide(targetAsset->rightRelPath), fs::copy_options::overwrite_existing, ec);

                // Export DDS -> PNG, modify 1 pixel, replace back, verify manifest_sha256 & rev formula, then revert!
                ImageCatalog tmpCat;
                check(loadImageCatalog(tmpRel, tmpDir, "jpn", "fra", tmpCat, err) && tmpCat.assets.size() == 1,
                      "MiniRelease loadImageCatalog", err);
                if (!tmpCat.assets.empty()) {
                    fs::path expPng = tmpDir / L"edited_dds.png";
                    check(exportSingleImage(tmpCat.assets[0], expPng, true, err), "MiniRelease export DDS->PNG", err);

                    ImageRGBA editImg;
                    ImageMeta em;
                    bool okLoadPng = loadAnyImage(expPng, editImg, em, err);
                    check(okLoadPng && !editImg.empty(), "MiniRelease load exported PNG", err);
                    if (okLoadPng && !editImg.empty()) {
                        // Ensure pixel (0,0) is opaque before flipping RGB so DXT1/DXT2/DXT4 cannot erase it.
                        editImg.rgba[3] = 255;
                        editImg.rgba[0] ^= 0x55;
                        std::string modPng;
                        check(encodeWicBytes(editImg, GUID_ContainerFormatPng, modPng, err), "MiniRelease save modified PNG", err);
                        check(writeFileAtomic(expPng, modPng, err), "MiniRelease write modified PNG", err);

                        std::string dimWarn;
                        check(replaceSingleImage(tmpCat, tmpCat.assets[0], expPng, dimWarn, err),
                              "MiniRelease replaceSingleImage PNG->DDS", err);
                        check(tmpCat.rev != origRev && tmpCat.rev.size() == 20, "MiniRelease rev updated");
                        check(isRegularFileSafe(tmpDir / L"source/content/art_overrides" / toWide(targetAsset->rightRelPath)),
                              "MiniRelease persistent art_override saved");

                        // Independently verify active.json & manifest.json exact catalog.h invariants!
                        std::string aRaw, mRaw;
                        bool okA = readAllBytes(tmpRel / L"active.json", aRaw, err);
                        check(okA, "Verify active.json readable", err);
                        if (okA) {
                            try {
                                auto aJson = CanonicalJson::parse(aRaw);
                                check(aRaw == aJson.dump() + "\n", "Verify active.json canonical");
                                std::string newRev = aJson["rev"].get<std::string>();
                                bool okM = readAllBytes(tmpRel / L"releases" / toWide(newRev) / L"manifest.json", mRaw, err);
                                check(okM, "Verify new rev manifest.json exists", err);
                                if (okM) {
                                    check(sha256Hex(mRaw) == aJson["manifest_sha256"].get<std::string>(),
                                          "Verify manifest_sha256 matches active.json");

                                    auto mJson = CanonicalJson::parse(mRaw);
                                    check(mRaw == mJson.dump() + "\n", "Verify manifest.json canonical");
                                    // Re-verify catalog.h:248 rev formula!
                                    auto expM = mJson;
                                    for (auto& mi : expM["routes"].items())
                                        for (auto& li : mi.value().items())
                                            for (auto& ri : li.value().items())
                                                if (ri.value().size() == 1 && (ri.value()["action"] == "stock" || ri.value()["action"] == "absent")) {
                                                    ri.value()["file_id"] = "";
                                                    ri.value()["rel_path"] = "";
                                                }
                                    expM.erase("rev");
                                    check(sha256Hex(expM.dump() + "\n").substr(0, 20) == newRev, "Verify catalog.h rev formula matches");
                                }
                            } catch (const std::exception& ex) {
                                check(false, "Verify manifest/active JSON parse", ex.what());
                            }
                        }

                        // Reload & revert back to original rev!
                        ImageCatalog tmpCat2;
                        check(loadImageCatalog(tmpRel, tmpDir, "jpn", "fra", tmpCat2, err) && tmpCat2.assets.size() == 1,
                              "MiniRelease reload after replace", err);
                        if (!tmpCat2.assets.empty()) {
                            check(tmpCat2.assets[0].hasOverride && tmpCat2.assets[0].hasBackup, "MiniRelease override+backup flags");
                            check(revertSingleImage(tmpCat2, tmpCat2.assets[0], err), "MiniRelease revertSingleImage", err);
                            check(tmpCat2.rev == origRev, "MiniRelease revert restored exact original rev!");
                            ImageCatalog tmpCat3;
                            check(loadImageCatalog(tmpRel, tmpDir, "jpn", "fra", tmpCat3, err) && tmpCat3.assets.size() == 1,
                                  "MiniRelease reload after revert", err);
                            if (!tmpCat3.assets.empty()) {
                                check(!tmpCat3.assets[0].hasOverride && !tmpCat3.assets[0].hasBackup,
                                      "MiniRelease revert cleared override+backup flags");
                            }
                        }
                    }
                }
            }
        }
    }

    // 6. Verify generated font/atlas read-only guard & commitReleaseUpdates malformed JSON error handling
    {
        auto makeEntry = [](std::string rel) {
            ImageAssetEntry e;
            e.rightRelPath = rel;
            std::string normRel = rel;
            std::replace(normRel.begin(), normRel.end(), '\\', '/');
            size_t slash = normRel.find('/');
            if (slash != std::string::npos) e.subPath = rel.substr(slash + 1);
            return e;
        };
        // Generated binary font/atlas files must stay read-only
        check(isReadOnlyGeneratedFontOrAtlas(makeEntry("zh/base/grp/fontex00.dds")), "Font/atlas guard: fontex00.dds");
        check(isReadOnlyGeneratedFontOrAtlas(makeEntry("FRA\\Base\\GRP\\FontEx00_Eng.DDS")), "Font/atlas guard: normalized fontex00_eng.dds");
        check(isReadOnlyGeneratedFontOrAtlas(makeEntry("kor/base/menu_atlas_0.dds")), "Font/atlas guard: menu_atlas_0.dds");
        {
            ImageAssetEntry relOnly;
            relOnly.rightRelPath = "zh/base/menu_atlas_0.dds";
            check(isReadOnlyGeneratedFontOrAtlas(relOnly), "Font/atlas guard: rightRelPath fallback when subPath empty");
        }
        // Ordinary localized images must remain writable for translators/modders
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("fra/base/eboss/grp/c_sel_aa/csel_style00.png")), "Font/atlas guard: base/eboss/* writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("rus/boss_rush/grp/nextstage_aa/c_name/map_cn16.dds")), "Font/atlas guard: boss_rush map_cn16.dds writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("eng/heroine12/image/064136ce7044f39324904da11dda1176.jpg")), "Font/atlas guard: eng SAKURA 1 writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("eng/heroine12/image/fc23a9fc71dc85bdf9ccfad0bf755f48.jpg")), "Font/atlas guard: eng SAKURA 2 writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("fra/heroine12/image/064136ce7044f39324904da11dda1176.jpg")), "Font/atlas guard: non-eng SAKURA writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("zh/base/grp/c_sel_aa/csel_name00_1.png")), "Font/atlas guard: zh csel_name00_1.png writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("zh/base/grp/c_sel_aa/csel_style00.png")), "Font/atlas guard: zh csel_style00.png writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("zh/base/grp/command/com_cname/com_cname32.bmp")), "Font/atlas guard: zh com_cname32.bmp writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("common/base/grp/win_aa/survival00.dds")), "Font/atlas guard: survival00.dds writable");
        check(!isReadOnlyGeneratedFontOrAtlas(makeEntry("fra/base/grp/bgselect/stsel_jp/chr_stsel_jp01.dds")), "Font/atlas guard: writable DDS allowed");

        fs::path badRel = tmpDir / L"bad_manifest_release";
        fs::path badRevDir = badRel / L"releases" / L"deadbeef0123456789ab";
        fs::create_directories(badRevDir / L"fra" / L"base", ec);
        std::string origAsset = "ORIG";
        std::string ioErr;
        writeFileAtomic(badRel / L"active.json",
                        "{\"abi\":1,\"manifest\":\"releases/deadbeef0123456789ab/manifest.json\",\"manifest_sha256\":\"\",\"rev\":\"deadbeef0123456789ab\",\"schema\":2}\n",
                        ioErr);
        writeFileAtomic(badRevDir / L"fra" / L"base" / L"test.png", origAsset, ioErr);
        auto checkBadManifest = [&](const std::string& manifestJson, const std::string& label) {
            writeFileAtomic(badRevDir / L"manifest.json", manifestJson, ioErr);
            std::string newRev, commitErr;
            bool threw = false;
            bool okCommit = false;
            try {
                okCommit = commitReleaseUpdates(badRel, {{"fra/base/test.png", "MODIFIED"}}, newRev, commitErr);
            } catch (...) {
                threw = true;
            }
            std::string afterAsset;
            readAllBytes(badRevDir / L"fra" / L"base" / L"test.png", afterAsset, ioErr);
            check(!threw && !okCommit && commitErr.find("manifest.json format error:") != std::string::npos &&
                  afterAsset == origAsset,
                  label,
                  threw ? "threw exception" : commitErr);
        };

        const std::string validFile =
            "{\"allowed_modes\":[\"base\"],\"bytes\":4,\"id\":\"fra/base/test.png\",\"lang\":\"fra\",\"mode\":\"base\",\"rel_path\":\"fra/base/test.png\",\"sha256\":\"\"}";

        checkBadManifest(
            "{\"files\":[{\"allowed_modes\":[\"base\"],\"id\":\"fra/base/bad.png\",\"lang\":\"fra\",\"mode\":\"base\",\"rel_path\":null}," + validFile + "],\"rev\":\"deadbeef0123456789ab\",\"routes\":{}}\n",
            "commitReleaseUpdates rejects null rel_path cleanly without mutating disk");
        checkBadManifest(
            "{\"files\":[" + validFile + "],\"rev\":\"deadbeef0123456789ab\",\"routes\":{\"base\":{\"fra\":{\"grp/x.dds\":{\"action\":null}}}}}\n",
            "commitReleaseUpdates rejects null route action cleanly without mutating disk");
        checkBadManifest(
            "{\"files\":[" + validFile + "],\"rev\":\"deadbeef0123456789ab\",\"routes\":{\"base\":{\"fra\":{\"grp/x.dds\":{\"action\":null,\"file_id\":\"fra/base/test.png\",\"rel_path\":\"fra/base/test.png\"}}}}}\n",
            "commitReleaseUpdates rejects three-field null route action without mutating disk");

        // Verify failed replaceSingleImage cleans up newly-created backup on commit failure.
        {
            ImageRGBA tiny;
            tiny.width = 1;
            tiny.height = 1;
            tiny.rgba = {255, 0, 0, 255};
            std::string bmpBytes, encErr;
            const bool okEnc = encodeBmpBytes(tiny, 32, bmpBytes, encErr);
            check(okEnc, "Encode tiny BMP for rollback check", encErr);
            if (okEnc) {
                fs::path bmpRel = badRevDir / L"fra" / L"base" / L"tiny.bmp";
                fs::path bmpBackup = badRel / L"backups" / L"fra" / L"base" / L"tiny.bmp";
                writeFileAtomic(bmpRel, bmpBytes, ioErr);
                writeFileAtomic(badRevDir / L"manifest.json",
                                "{\"files\":[{\"allowed_modes\":[\"base\"],\"id\":\"fra/base/bad.png\",\"lang\":\"fra\",\"mode\":\"base\",\"rel_path\":null}],\"rev\":\"deadbeef0123456789ab\",\"routes\":{}}\n",
                                ioErr);
                ImageCatalog badCat;
                badCat.releaseRoot = badRel;
                badCat.rev = "deadbeef0123456789ab";
                ImageAssetEntry badAsset;
                badAsset.mode = "base";
                badAsset.subPath = "base/tiny.bmp";
                badAsset.rightRelPath = "fra/base/tiny.bmp";
                badAsset.rightPhysical = bmpRel;
                badAsset.backupPath = bmpBackup;
                badAsset.ext = ".bmp";
                badAsset.hasRight = true;
                std::string dimWarn, repErr;
                const bool okRep = replaceSingleImage(badCat, badAsset, bmpRel, dimWarn, repErr);
                check(!okRep && !isRegularFileSafe(bmpBackup),
                      "Failed replaceSingleImage cleans up newly-created backup", repErr);
            }
        }

        // Verify readActiveReleaseInfo rejects traversal/non-hex rev cleanly.
        {
            writeFileAtomic(badRel / L"active.json",
                            "{\"abi\":1,\"manifest\":\"releases/../manifest.json\",\"manifest_sha256\":\"\",\"rev\":\"../bad\",\"schema\":2}\n",
                            ioErr);
            std::string badRev, revErr;
            fs::path badManifestPath;
            check(!readActiveReleaseInfo(badRel, badRev, badManifestPath, revErr) &&
                  revErr.find("invalid rev") != std::string::npos,
                  "readActiveReleaseInfo rejects traversal/non-hex rev", revErr);
        }
    }

    fs::remove_all(tmpDir, ec);
    std::cout << "Self-test result: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}

} // namespace loctool
