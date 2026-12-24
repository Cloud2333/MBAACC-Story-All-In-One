"""Read back the staged base UI and exercise the real x86 header resolvers without running MBAA."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "source/patch"))
import trilang_base_ui as ui
from catalog import require

OUT = ui.OUT
CUSTOM = {"MENU_STORY", "VISUAL_NOVEL", "ARCADE_REACT", "ARCADE_MBAC", "ARCADE_BOSS_RUSH",
          "ARCADE_MODE", "MENU_DRAMA", "HEROINE12"}
for album, count in (("PYRAMID", 10), ("LADIES", 9), ("RADIO", 2)):
    CUSTOM.add("DRAMA_" + album)
    CUSTOM.update(f"DRAMA_{album}_{i:02}" for i in range(1, count+1))


def verify_ini(lang, root, pack, spec):
    raw = (root / ui.INI).read_bytes()
    codec = ui.CODECS[lang]
    text = raw.decode(codec)
    require(text.encode(codec) == raw and "\ufffd" not in text and "\0" not in text, lang)
    require(not re.search(r"(?<!\r)\n|\r(?!\n)", text), "invalid CRLF")
    ini = ui.parse_ini(text)
    require(ini.sections() == ["Font", "Information"], "menu sections")
    info = dict(ini["Information"])
    native = "eng" if lang == "eng" else "jpn"
    stock = pack.read(f"information/{native}/gamemenuinfo.ini")
    reference = ui.parse_ini(stock.decode("cp932"))
    base = dict(reference["Information"])
    if lang == "zh":
        zh = ui.read(ui.DATA / "menu_zh.json")["gamemenuinfo.ini"]
        base = {k: ui.narrow_latin(zh[k]) for k in base}
        require(ini["Font"]["Name"] == "Microsoft YaHei", "Chinese face")
    else:
        require(raw.startswith(stock.rstrip(b"\r\n")) and ini["Font"] == reference["Font"], "stock drift")
        if lang == "eng":
            require(raw.isascii(), "non-ASCII English menu")
        else:
            require(not re.search(r"[\uff61-\uff9f\ue000-\uf8ff简体选择游战话剧边头连视录]", text),
                    "unexpected Japanese text")
    hints = {v["action"]: v["hints"][lang] for v in spec["items"].values() if "hints" in v}
    require(hints.keys() == CUSTOM and len(info) == 47 and info == base | hints, lang + " key/value drift")
    require(all(info[k] == v for k, v in base.items()), "stock override")
    require(len({k.upper() for k in info}) == len(info), "duplicate case-insensitive key")
    zh_hints = {}
    if lang == "jpn":
        for row in spec["items"].values():
            if "hints" in row:
                zh_hints.setdefault(row["action"], row["hints"]["zh"])
    for key, value in info.items():
        require(value.strip() and value.isprintable(), key)
        if lang == "jpn" and key not in base:
            require(re.search("[ぁ-んァ-ヶ]", value) and value != zh_hints.get(key), key)
    return list(info)


def verify_stock_tile(label, mask, letters, offsets):
    # Check every texel of the two labels sharing rows with the native font,
    # independently of the compositor. The suffix matches NETWORK MODE.
    origins = {"STORY MODE": (0, 11, 24, 38, 51, 73, 87, 101, 115),
               "BORDERLESS": (0, 14, 28, 41, 55, 68, 80, 92, 105, 118)}
    chars = label.replace(" ", "")
    if label in origins:
        require(offsets == list(origins[label]), label)
    if offsets:
        require(mask.size == (16*len(offsets), 16), label)
        full = Image.new("L", (offsets[-1]+16, 16))
        for i, (c, x) in enumerate(zip(chars, offsets, strict=True)):
            letter = mask.crop((i*16, 0, i*16+16, 16))
            require(letter.tobytes() == letters[c].tobytes(), "stock glyph mismatch: " + label)
            box = (x, 0, x+16, 16)
            full.paste(ImageChops.lighter(full.crop(box), letter), box)
        mask = full
    # Descenders and commas can reach the last scanline of a native tile.
    # Confirm that the full original alpha histogram survived composition.
    histograms = [letters[c].histogram() for c in chars]
    require(mask.histogram()[1:] == [sum(bins) for bins in zip(*histograms)][1:], "lost ink: " + label)
    return mask


def verify_atlas(lang, root, spec, labels, aliases, faces, letters, review):
    stem = f"menu_atlas_{lang}"
    meta = ui.read(root / (stem + ".json"))
    require(meta["locale"] == lang and meta["aliases"] == json.loads(json.dumps(aliases)), lang)
    expected = ui.routes(lang, spec, labels, aliases)
    rows = meta["rows"]
    require(len(rows) == len(expected) == 325, "menu token count")
    with Image.open(root / (stem + ".png")) as page:
        require(page.mode == "RGBA" and list(page.size) == meta["size"], "atlas format")
        alpha = page.getchannel("A")
        occupied = Image.new("1", page.size)
        seen = {}
        for i, (row, ref) in enumerate(zip(rows, expected)):
            require({k: v for k, v in row.items() if k not in ("placement", "origins")} == ref, row)
            label = row["label"]
            if row["key"] == "L_08838C":
                require(label == ("选择语言" if lang == "zh" else "SELECT LANGUAGE")
                        and row["sprite"] == (lang == "zh"), row)
            if i == 138:
                require(label == "简体中文" and row["sprite"], lang)
            if i == 161:
                require(label == ("无边框全屏" if lang == "zh" else "BORDERLESS") and row["sprite"], lang)
            if i >= 293:
                require(row["sprite"], "extension bypasses atlas: " + label)
            if i == 293:
                require(label == ("故事模式" if lang == "zh" else "STORY MODE"), lang)
            if i < 138 and (lang != "zh" or labels[i][0] in ui.FIXED):
                require(not row["sprite"] and label == labels[i][2], row)
            if not row["sprite"]:
                require(label.isascii() and "placement" not in row, row)
                continue
            p, x, y, w, h, baseline, advance = row["placement"]
            require(p == baseline == 0 and 0 < advance <= 320 and x >= 2 and y >= 2
                    and x+w+2 <= page.width and y+h+2 <= page.height, row)
            stock = lang != "zh" and label.isascii()
            scale = 1 if stock else 2 if lang == "zh" or i == 138 else 3
            offsets = row.get("origins")
            natural = offsets[-1]+16 if offsets else w//scale
            require(h == (16 if stock else 48) and w % scale == 0 and advance == min(320, natural),
                    "sprite metrics: " + label)
            box = (x, y, x+w, y+h)
            if box in seen:
                require(seen[box] == (label, advance), "overlapping labels")
                continue
            seen[box] = (label, advance)
            require(not occupied.crop((x-2, y-2, x+w+2, y+h+2)).getbbox(), "gutter overlap")
            occupied.paste(1, box)
            tile = page.crop(box)
            mask = tile.getchannel("A")
            left, top, right, bottom = mask.getbbox()
            require(left > 0 and top > 0 and right < w and (bottom < h or stock), "edge clipping: " + label)
            original, expected_advance, origins = ui.menu_sprite(lang, row, faces, letters)
            require(offsets == origins and expected_advance == advance and tile.size == original.size
                    and tile.tobytes() == original.tobytes(),
                    "sprite mismatch: " + label)
            if stock:
                mask = verify_stock_tile(label, mask, letters, offsets)
                require(tile.getextrema()[:3] == ((254, 254),)*3, "stock color: " + label)
                tile = Image.new("RGBA", mask.size, (254,)*3)
                tile.putalpha(mask)
            alpha.paste(0, box)
            review.append((lang, i, tile))
        require(alpha.getbbox() is None, "orphan pixels")
    print(f"{lang}  {len(rows)} IDs  {len(seen)} cells  0 clipped")
    return rows


def sheet(review, out_dir):
    width, height, cols = 340, 34, 5
    image = Image.new("RGB", (cols*width, ((len(review)+cols-1)//cols)*height), "#132031")
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype("consola.ttf", 13)
    for n, (lang, i, tile) in enumerate(review):
        x, y = n%cols * width, n//cols * height
        if (n//cols)%2:
            draw.rectangle((x, y, x+width-1, y+height-1), fill="#1c2d42")
        color = {"jpn":"#ffa5bb", "eng":"#ffdb91", "zh":"#86e2dc"}[lang]
        draw.text((x+5, y+9), f"{lang} {i:03}", fill=color, font=font)
        tile.thumbnail((width-69, 29), Image.Resampling.LANCZOS)
        image.paste(tile, (x+65, y+(height-tile.height)//2), tile)
    image.save(out_dir / "review_menu_sprites.png")


SMOKE = r'''
#include "trilang_tables.inc"
#include <cstdio>
#include <io.h>
#include <fcntl.h>
using namespace i18n;
namespace ui = i18n::base_ui;
#define CHECK(test) do { if (!(test)) { std::printf("failed line %d\n", __LINE__); return 1; } } while (0)
int main() {
    static_assert(sizeof(void*) == 4 && std::size(ui::strings)==60 && std::size(ui::gameText)==134);
    CHECK(menuTokenId(chineseOptionToken)==138);
    // Read only a data image over stdin. Inspect host code bytes without running or installing hooks.
    _setmode(_fileno(stdin),_O_BINARY);
    std::vector<BYTE> data(0x200000);
    CHECK(fread(data.data(),1,data.size(),stdin)==data.size());
    image = data.data();
    unsigned counted = 0;
    for (const auto& s : textSites) {
        CHECK(global<DWORD>(s.operand)==0x400000+s.literal);
        global<BYTE*>(s.operand) = image+s.literal;
        if (s.use==TextUse::Counted) ++counted;
    }
    DWORD failed = 0;
    std::vector<Hook> plans;
    const bool runtimeReady = buildTextHooks(plans,failed);
    std::printf("runtime_buildTextHooks=%s first_failed=%06lX\n",
        runtimeReady ? "ready" : "blocked",runtimeReady ? 0ul : failed);
    CHECK(counted==std::size(ui::countedSites));
    // Check the generated call map independently of the runtime's instruction scanner.
    TextBindings bindings{};
    for (auto& c : ui::countedSites) {
        CHECK(textSites[c.index].operand==c.operand && textSites[c.index].use==TextUse::Counted);
        CHECK(image[c.callRva]==0xe8 && c.callRva+5+global<DWORD>(c.callRva+1)==c.targetRva);
        CHECK(!bindings.returns[c.index]);
        bindings.returns[c.index] = c.callRva+5;
        bindings.counted.push_back({c.callRva+5, &textSites[c.index]});
        if (runtimeReady) CHECK(textBindings.returns[c.index]==bindings.returns[c.index]);
        else if (findAssignment(c.operand+4)!=c.callRva)
            std::printf("scanner_gap=%06lX call=%06lX target=%06lX\n",c.operand,c.callRva,c.targetRva);
    }
    std::stable_sort(bindings.counted.begin(), bindings.counted.end(),
        [](const auto& a, const auto& b) { return a.ret < b.ret; });
    if (runtimeReady) {
        CHECK(textBindings.counted.size()==bindings.counted.size());
        for (size_t i=0; i<bindings.counted.size(); ++i) {
            CHECK(textBindings.counted[i].ret==bindings.counted[i].ret);
            CHECK(textBindings.counted[i].site==bindings.counted[i].site);
        }
    } else {
        textBindings = bindings;
    }
    auto menu = std::make_shared<MenuCatalog>();
    int pages[3]{};
    for (int l=0; l<3; ++l) {
        const auto lang = AppLang(l);
        ui::bind(*menu, lang, &pages[l]);
        LocaleSnapshot snap(lang, 1, 0, {}, menu);
        for (unsigned id=0; id<ui::count; ++id) {
            CHECK(menuTokenId(menuTokens[id].data())==int(id));
            auto input = ui::display(lang,id);
            auto r = resolveLabel(snap,MenuContext::None,input);
            const auto& placement = ui::sprites[l][id];
            if (placement.width) {
                CHECK(r.kind==LabelKind::SpritePlacement && r.texture==&pages[l] && r.sprite);
                CHECK(scaledAdvance(*r.sprite,16)==placement.advance);
                CHECK(scaledAdvance(*r.sprite,14)==(placement.advance*14+8)/16);
                const int scale = l==2 || id==138 ? 2 : placement.height==16 ? 1 : 3;
                if (!r.run.count) CHECK(placement.advance==std::min(placement.width/scale,320));
                if (id>=293 || id==161) CHECK(menuTokenId(input)==int(id));
                if (l!=2 && (id==293 || id==161)) CHECK(r.run.count && !placement.baseline);
                for (int size : {14,16}) {
                    size_t n = 0;
                    int right = 0;
                    bool valid = true;
                    emitMenuQuads(r, 30, 20, size, size, 0x12345678, 157, [&](void* tex, const int* box) {
                        valid &= tex==&pages[l] && box[1]==20 && box[3]==size && box[5]==placement.y
                               && box[7]==placement.height && box[8]==0x12345678 && box[9]==0 && box[10]==157;
                        if (r.run.count) {
                            valid &= box[0]==30+(r.run.origins[n]*size+8)/16 && box[2]==size &&
                                     box[4]==placement.x+int(n)*16 && box[6]==16;
                        } else {
                            valid &= box[0]==30 && box[4]==placement.x && box[6]==placement.width;
                        }
                        right = box[0]+box[2];
                        ++n;
                    });
                    CHECK(valid && n==(r.run.count ? r.run.count : 1) && right==30+scaledAdvance(placement,size));
                }
            } else {
                CHECK(r.kind==LabelKind::NativeBytes && r.text && *r.text!='\x1f');
                if (id<138) CHECK(!strcmp(r.text,kLabels[id].stock));
            }
        }
        auto languageLabel = resolveLabel(snap,MenuContext::Settings,menuTokens[ui::SELECT_LANGUAGEId].data());
        CHECK(languageLabel.kind==(l==2 ? LabelKind::SpritePlacement : LabelKind::NativeBytes));
        CHECK(l==2 || !strcmp(languageLabel.text,"SELECT LANGUAGE"));
        CHECK(resolveLabel(snap,MenuContext::Settings,chineseOptionToken).kind==LabelKind::SpritePlacement);
        for (unsigned c=0; c<3; ++c) {
            auto aliases = ui::aliases[l][c];
            for (size_t i=0; i<aliases.count; ++i) {
                auto& entry = aliases.data[i];
                auto r = resolveLabel(snap,MenuContext(c+1),entry.original);
                CHECK(r.kind == (l==2 || entry.id==161 ? LabelKind::SpritePlacement : LabelKind::NativeBytes));
            }
        }
        auto slot = resolveLabel(snap, MenuContext::Training, "SLOT 01 (12:34)");
        CHECK(slot.text && !strcmp(slot.text,l==2 ? "(12:34)" : "SLOT 01 (12:34)"));
        for (unsigned i=0; i<134; ++i)
            CHECK(gameTextOverride(lang,i)==(l==2 ? &zhGameText[i] : nullptr));
        CHECK(!gameTextOverride(lang,134));
        for (size_t i=0; i<60; ++i) {
            auto& row = ui::strings[i];
            auto& site = ui::windowsText[i];
            CHECK(textSite(site.operand)==&site);
            auto original = host<const char*>(site.literal);
            CHECK(row.value[0]==original && selectText(site,lang,original)==row.value[l]);
            if (site.use == TextUse::Counted) {
                auto ret = textBindings.returns[i];
                CHECK(ret && countedText(ret,original,site.stockLength,lang)==row.value[l]);
                CHECK(countedText(ret+1,original,site.stockLength,lang)==row.value[0]);
                CHECK(countedText(ret,original,site.stockLength-1,lang)==row.value[0].substr(0,site.stockLength-1));
            }
        }
    }
    std::puts("x86 OK: 975 menu resolutions, 462 aliases, 402 GameText and 180 TextSite selections, 26 counted paths x 3");
}
'''


def compile_test(steam):
    env = os.environ.copy()
    if env.get("VSCMD_ARG_TGT_ARCH") != "x86":
        installer = Path(env["PROGRAMFILES(X86)"]) / "Microsoft Visual Studio/Installer"
        where = installer / "vswhere.exe"
        locations = []
        if where.is_file():
            locations = subprocess.check_output([where, "-products", "*", "-requires",
                "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                text=True).splitlines()
        locations.append(r"D:\VS\18\Community")
        bat = next(Path(p)/"VC/Auxiliary/Build/vcvars32.bat" for p in locations
                   if (Path(p)/"VC/Auxiliary/Build/vcvars32.bat").is_file())
        env["PATH"] = os.pathsep.join((env["SYSTEMROOT"] + r"\System32", env["SYSTEMROOT"], str(installer)))
        output = subprocess.check_output(f'cmd.exe /d /c call "{bat}" >nul && set', env=env)
        for line in output.decode("mbcs").splitlines():
            if "=" in line and not line.startswith("="):
                key, value = line.split("=", 1)
                env[key.upper()] = value
    compiler = next(Path(p)/"cl.exe" for p in env["PATH"].split(";") if (Path(p)/"cl.exe").exists())
    with ui.pefile.PE(str(steam / "MBAA.exe"), fast_load=True) as exe:
        data = exe.get_memory_mapped_image()[:0x200000].ljust(0x200000, b"\0")
    with TemporaryDirectory(prefix="mbaacc_base_ui_") as tmp:
        work = Path(tmp)
        source = work / "check_tables.cpp"
        source.write_text(SMOKE, "utf8")
        subprocess.run([compiler, "/nologo", "/std:c++17", "/utf-8", "/EHsc", "/W4", "/WX",
                        "/I" + str(OUT), "/I" + str(ui.HEADERS.parent), source.name, "/Fe:check_tables.exe",
                        "/link", "/MACHINE:X86"], cwd=work, env=env, check=True)
        probe = subprocess.run([work / "check_tables.exe"], cwd=work, input=data, stdout=subprocess.PIPE)
        log = probe.stdout.decode("ascii")
        print(log)
        probe.check_returncode()
        return log


def check(steam, strict_runtime=False, report_dir=None):
    spec, pack, (labels, aliases, texts, counted) = ui.inputs(steam)
    stock = ui.FilePac(steam / "0003.p")
    manifest = ui.read(OUT / "base_ui_manifest.json")
    require(manifest["stock"] == ui.PACKS and manifest["vs_command"] ==
            json.loads(json.dumps(ui.blank_routes(steam, stock))), "blank routing")
    require(len(manifest["vs_command"]["pairs"]) == 16, "pair count")
    faces = {p: ui.font_face(p) for p in (ui.JP_FACE, ui.MENU_FACE)}
    letters = ui.stock_font(steam, pack, stock)
    review, tables, keys = [], {}, []
    for lang in ui.LOCALES:
        root = OUT / lang / "base"
        keys.append(verify_ini(lang, root, pack, spec))
        tables[lang] = verify_atlas(lang, root, spec, labels, aliases, faces, letters, review)
        for name, expected in manifest["locales"][lang]["files"].items():
            require(ui.digest(root / name) == expected, name)
    require(keys[0] == keys[1] == keys[2], "INI key order")
    autonyms = [tile.tobytes() for _, i, tile in review if i == 138]
    require(len(autonyms) == 3 and len(set(autonyms)) == 1, "Chinese autonym pixels")
    for ident in (161, 293):
        tiles = [tile.tobytes() for lang, i, tile in review if i == ident and lang != "zh"]
        require(len(tiles) == 2 and tiles[0] == tiles[1], f"JP/EN stock glyph mismatch: {ident}")
    if report_dir is not None:
        report_dir.mkdir(parents=True, exist_ok=True)
        sheet(review, report_dir)
    inc = OUT / "trilang_tables.inc"
    require(ui.digest(inc) == manifest["header_sha256"] and inc.read_text("ascii") ==
            ui.header(spec, labels, aliases, texts, counted, ui.game_text(pack), tables), "stale C++ table")
    require(manifest["counted_sites"] == counted, "counted sites")
    log = compile_test(steam)
    ready = "runtime_buildTextHooks=ready" in log
    gaps = re.findall(r"scanner_gap=([0-9A-F]+)", log)
    if report_dir is not None:
        ui.write(report_dir / "check_base_ui.json", dict(base_ui_errors=0, keys_per_locale=len(keys[0]),
                 sprite_cells=len(review), x86_msvc_w4_wx=True, runtime_buildTextHooks=ready,
                 runtime_scanner_gaps=gaps, probe=log.splitlines()))
    print("Base UI PASS: 3 x 47 INI keys, 32 story/drama actions, 16 blank pairs, 0 errors")
    if not ready:
        print(f"Runtime integration BLOCKED: windows_text.h, {len(gaps)} scanner gaps.")
        if strict_runtime:
            raise SystemExit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--steam", type=Path, default=ui.STEAM)
    parser.add_argument("--strict-runtime", action="store_true", help="also require the host hook planner to succeed")
    parser.add_argument("--report-dir", type=Path, default=None,
                        help="optional directory to write review_menu_sprites.png and check_base_ui.json")
    args = parser.parse_args()
    check(args.steam, args.strict_runtime, args.report_dir)

