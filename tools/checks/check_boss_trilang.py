"""Read-only acceptance checks for the four staged AA Boss Rush layers."""

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import sys

MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "tools/builders"))
sys.path.insert(0, str(MOD / "tools/checks"))
import prepare_boss_rush as boss
from check_legacy_arcades_trilang import ZhDecoder, aacc_zh_wins, stock_rows
from prepare_boss_rush import FilePac, LANGS, digest, require, story
from trilang_legacy_arcades import STOCK_ENG_REMAP, cp932_tokens, strip_raw_win_tail
from font_cn import BitmapFont, index

from build_v2_release import GAME as DEFAULT_GAME

DEFAULT_DONOR = MOD.parent / "AA_PS2_SLPM-55184/mepRofs"
COMMON = "common/boss_rush/"
ALIASES = {"b_akiha": ("akiha", 20), "b_aoko": ("aoko", 41), "b_hermes": ("hermes", 5),
           "b_mech_and_kohaku": ("mech_and_kohaku", 19), "b_miyako": ("miyako", 25),
           "b_warakia": ("warakia", 19), "b_wlen": ("wlen", 26), "g_akiha": ("gakiha", 0)}


def verify_inventory(root):
    files = {}
    for path in root.rglob("*"):
        require(not path.is_symlink() and path.resolve().is_relative_to(root), path)
        if path.is_file():
            files[path.relative_to(root).as_posix()] = path.read_bytes()
    manifest = json.loads(files["boss_rush_manifest.json"])
    entries = manifest["files"]
    require(set(files) == set(entries) | {"boss_rush_manifest.json"}, "manifest inventory mismatch")
    for key, row in entries.items():
        require(len(files[key]) == row["size"] and digest(files[key]) == row["sha256"], key)
    require(manifest["research"]["BOSSTEST.TXT"]["status"] == "unused", "research status")
    require(not any("bosstest" in k.lower() or k.endswith(".ini") for k in files), "route/menu leak")
    return files, entries


def check_glyphs(pages, fonts):
    used = set()
    for p in pages:
        # WIN:11 of the stock Japanese p_arc table includes a trailing terminator.
        text = story.RUBY.sub("", p.source).removesuffix("\\")
        used.update(c for c in text if not c.isspace() and c != "■")
    for char in used:
        code = char.encode("cp932")
        require(len(code) == 2 and all(font.table[index(code)] < font.count for font in fonts),
                f"unmapped glyph {char!r} ({code.hex()})")
    return len(used)


def verify_zh(files, game, localized, spec, scans):
    """Read back all ZH story and WIN cells independently of the builder."""
    corrections = json.loads((MOD / "source/data/story_corrections.json").read_bytes())
    wins = aacc_zh_wins(FilePac(game / "0007.p"))
    expected = {}
    for (lang, name), pages in scans.items():
        if lang != "zh":
            continue
        if name in spec["story_units"]:
            expected[name] = [corrections[p.key] for p in pages]
        elif pages:
            actor = name.removesuffix("_win.txt")
            origin = ALIASES[actor][0] if actor in ALIASES else actor
            expected[name] = [text for _, text in wins["aacc", origin]]
    alphabet = set("".join(text for group in expected.values() for text in group))
    stock, font = (BitmapFont(FilePac(root / "0004.p").read("font.fnt")) for root in (game, localized))
    decoder = ZhDecoder(stock, font, alphabet)
    for name, texts in expected.items():
        raw = files["zh/boss_rush/scripts/" + name]
        for page, text in zip(scans["zh", name], texts, strict=True):
            decoder.check(raw[page.begin:page.end], text, page.key, win=page.kind == "WIN")
    print(f"ZH bitmap and Latin readback: {sum(map(len, expected.values()))} pages and WIN rows")


def check_eng_glyphs(scripts, scans, win_font):
    """Verify verbatim stock Steam EN raw bytes via MBAA.exe's 0x572EA0 remap table."""
    used = set()
    for name, raw in scripts.items():
        require(b"\xee\xfb" not in raw and b"\xee\xfc" not in raw, f"CP932 quote corruption in {name}")
        for page in scans["eng", name]:
            body = raw[page.begin:page.end]
            if page.kind == "WIN":
                win_font.check_stock_bytes(page.key, body)
                for seg in body.split(b"\x81\xa1"):
                    for tok in cp932_tokens(seg):
                        if len(tok) == 2:
                            used.add(tok)
            else:
                for line in body.splitlines():
                    for tok in cp932_tokens(line):
                        require(len(tok) == 2, (page.key, tok.hex()))
                        word = (tok[0] << 8) | tok[1]
                        if word == 0xFA57:
                            continue
                        mapped = STOCK_ENG_REMAP.get(word, word)
                        slot = index(mapped.to_bytes(2, "big"))
                        require(win_font.table[slot] < win_font.count and win_font.advance[slot],
                                (page.key, tok.hex(), hex(mapped)))
                        used.add(tok)
    return len(used)


def verify_speech(files, game, spec, scans):
    """Allow JP reflows/voice fixes and ONLY the 2 spoken-voice restorations in EN Boss Rush."""
    subtitles = json.loads(boss.SUBTITLES.read_bytes())
    eng_keys = {k for k, row in subtitles.items() if "eng" in row}
    require(eng_keys == {"shiki_boss_rash03.txt:MD:11", "shiki_boss_rash05.txt:MD:1"},
            f"Unexpected eng keys in boss_rush_subtitles.json: {sorted(eng_keys)}")
    stock = FilePac(game / "0007.p")
    pack = FilePac(game / "0004.p")
    ruby_font = BitmapFont(pack.read("fonts.fnt"))
    win_font = boss.WinFont(game, pack.read("fontl_eng.fnt"))
    changed = Counter()
    for lang in ("jpn", "eng"):
        for name in spec["story_units"]:
            source = stock.read(f"story/battle/{lang}/{name}")
            # The collapse SE is mixed into E2AA08. Verify that single change
            # independently before using the adapted page as the voice reference.
            adapted = boss.adapt_boss_script(name, source)
            staged = files[f"{lang}/boss_rush/scripts/{name}"]
            if lang == "eng" and not any(k.startswith(name + ":") for k in eng_keys):
                require(staged == adapted, f"EN Boss Rush story deviates from stock Steam: {name}")
            for donor, old, new in zip(story.scan(name, source), story.scan(name, adapted),
                                       scans[lang, name], strict=True):
                require(donor.key == old.key == new.key and donor.source == old.source, new.key)
                if old.key == "shiki_boss_end.txt:MD:9":
                    require(donor.voice == "Boss_E2AA50 1" and old.voice == "Boss_E2AA08", old.key)
                else:
                    require(old.voice == donor.voice, old.key)
                require(new.voice == old.voice, new.key)
                row = subtitles.get(new.key, {})
                if lang not in row:
                    require(new.source == old.source, f"Unlisted change: {lang}/{new.key}")
                    continue
                text = story.to_fullwidth_dialogue(row[lang]) if lang == "eng" else row[lang]
                require(new.key == old.key and old.voice == new.voice == row["voice"]
                        and new.source == text != old.source, new.key)
                if lang == "eng" and new.key == "shiki_boss_rash05.txt:MD:1":
                    require(new.source.startswith(old.source), "shiki_boss_rash05:MD:1 altered stock EN prefix")
                lines = text.splitlines()
                require(1 <= len(lines) <= 3, new.key)
                if lang == "eng":
                    body = staged[new.begin:new.end]
                    require(b"\xee\xfb" not in body and b"\xee\xfc" not in body, new.key)
                    for raw_line in body.splitlines():
                        pixels = 0
                        for tok in cp932_tokens(raw_line):
                            require(len(tok) == 2, (new.key, tok.hex()))
                            word = (tok[0] << 8) | tok[1]
                            mapped = STOCK_ENG_REMAP.get(word, word)
                            slot = index(mapped.to_bytes(2, "big"))
                            require(win_font.table[slot] < win_font.count and win_font.advance[slot],
                                    (new.key, tok.hex()))
                            pixels += win_font.advance[slot]
                        require(pixels <= 600, f"{new.key} eng: {pixels}px")
                else:
                    for line in lines:
                        if "<" in line or ">" in line:
                            require(text.replace("\n", "") == old.source.replace("\n", "")
                                    and re.fullmatch(r"(?:[^<>\s](?:<[^<>]+>)?|\s)+", line), new.key)
                            for reading in story.RUBY.findall(line):
                                for ch in reading[1:-1]:
                                    code = ch.encode("cp932")
                                    require(len(code) == 2 and ruby_font.table[index(code)] < ruby_font.count, new.key)
                            line = story.RUBY.sub("", line)
                        codes = [c.encode("cp932") for c in line]
                        require(line.strip() and all(len(c) == 2 for c in codes), new.key)
                        pixels = 24 * len(codes)
                        require(pixels <= 600, f"{new.key} {lang}: {pixels}px")
                changed[lang] += 1
    require(changed == Counter(lang for row in subtitles.values() for lang in row if lang != "voice"),
            "Subtitle coverage")
    print(f"Voiced pages restored: {dict(changed)}, remaining 135/137 EN Boss Rush pages byte-identical to stock Steam")


def verify_english_wins(game, wins):
    """Verify every Boss Rush EN WIN row matches verbatim stock Steam bytes (with only the 2 technical repairs)."""
    original = stock_rows(game)["eng"]
    require(set(wins) == {actor + "_win.txt" for actor in original.keys() | ALIASES.keys()},
            "Boss English WIN roster")
    win_font = boss.WinFont(game)
    counts = Counter()
    for name, raw in wins.items():
        require(b"\xee\xfb" not in raw and b"\xee\xfc" not in raw, f"CP932 quote corruption in {name}")
        actor = name.removesuffix("_win.txt")
        source = ALIASES[actor][0] if actor in ALIASES else actor
        expected = original[source]
        pages = list(story.scan(name, raw))
        require(len(pages) == len(expected), ("English WIN count", name))
        for page, (opp, condition, flag, cue, expected_bytes) in zip(pages, expected, strict=True):
            fields = page.voice.split()
            sound = [] if cue == "silent.adx" else [cue]
            require(tuple(map(int, fields[:3])) == (opp, condition, flag) and fields[3:] == sound,
                    ("English WIN controls", page.key))
            actual_bytes = raw[page.begin:page.end]
            win_font.check_stock_bytes(page.key, actual_bytes)
            require(strip_raw_win_tail(actual_bytes) == expected_bytes, ("English WIN raw bytes", page.key))
        counts["alias" if actor in ALIASES else "original"] += len(pages)
    require(counts == {"original": 864, "alias": 155}, counts)


def verify_scripts(files, entries, lang, spec, pack_root, scans, jp_controls):
    folder = f"{lang}/boss_rush/scripts/"
    scripts = {k[len(folder):]: data for k, data in files.items() if k.startswith(folder)}
    wins = {n: data for n, data in scripts.items() if n.endswith("_win.txt")}
    require(len(wins) == 46 and scripts.keys() - wins.keys() == spec["story_units"].keys(), folder)
    if lang == "eng":
        verify_english_wins(pack_root, wins)
    for name, data in scripts.items():
        scans[lang, name] = list(story.scan(name, data))
    all_pages = []
    for name, count in spec["story_units"].items():
        data = scripts[name]
        pages = scans[lang, name]
        require(len(pages) == count and all(p.source.strip() for p in pages), name)
        signature = boss.controls(name, data, pages)
        if lang == "jpn":
            jp_controls[name] = signature
        else:
            require(signature == jp_controls[name], "control mismatch " + name)
        all_pages.extend(pages)
    require(len(all_pages) == 137 and len(spec["story_units"]) == 10, "story coverage")
    rash08_lines = scripts["shiki_boss_rash08.txt"].splitlines()
    require(rash08_lines.count(b"XH 9700 1") == 1 and
            b"CG iv_bossG" not in scripts["shiki_boss_rash08.txt"], "CG adaptation")
    ed_idx = rash08_lines.index(b"ED")
    require(ed_idx >= 3 and rash08_lines[ed_idx - 3:ed_idx + 1] ==
            [b"MC 0", b"MC 1", b"EF 0 3 30", b"ED"],
            "shiki_boss_rash08 black fade-out before ED")
    end = scripts["shiki_boss_end.txt"].lower()
    require(b"boss_e2aa50" not in end and b"se boss_e2aa51 1" in end, "collapse SE")
    for alias, (base, count) in ALIASES.items():
        name, ref = alias + "_win.txt", base + "_win.txt"
        require(wins[name] == wins[ref] and entries[folder + name]["fileId"] == folder + ref and
                len(scans[lang, name]) == count, folder + name)
    for name in ("gakiha_win.txt", "g_akiha_win.txt"):
        require(entries[folder + name]["status"] == "intentional-empty" and
                len(re.findall(rb"(?m)^255 0 \d+\r\n\\\r?$", wins[name])) == 21, name)
    require(wins["g_chaos_win.txt"] == b"END\r\n" and
            entries[folder + "g_chaos_win.txt"]["status"] == "isolated-unused", "G-Chaos")
    require(wins["b_arc_win.txt"] != wins["arc_win.txt"] and
            len(scans[lang, "b_arc_win.txt"]) == 2, "b_arc")
    base_count = 0
    for name, raw in wins.items():
        rows = scans[lang, name]
        if name.removesuffix("_win.txt") not in ALIASES:
            base_count += len(rows)
        if name not in {"gakiha_win.txt", "g_akiha_win.txt"}:
            # Verify the actual non-comment lines too, including lines the parser might have skipped.
            lines = [s for s in raw.splitlines() if s.strip() and s.strip() != b"END"
                     and not s.lstrip().startswith(b"//")]
            require(len(lines) == len(rows), f"{lang}/{name}: {len(lines)} lines vs {len(rows)} rows")
        if name == "f_ciel_win.txt":
            require(len(rows) == 18 and all(len(r.voice.split()) == 3 for r in rows), name)
            if lang == "eng":
                require(rows[-1].source.startswith("Ｉ") and rows[-1].voice.split() == ["17", "0", "1"],
                        "English f_ciel final row")
        if lang == "eng" and name == "riesex_win.txt":
            src = scans[lang, "ries_win.txt"][35]
            require(rows[35].source == src.source and rows[35].voice == src.voice, name)
        all_pages.extend(rows)
    require(base_count == 864 and len(all_pages) == 137 + 1019, "win totals")
    if lang == "eng":
        for p in all_pages:
            require(not boss.JAPANESE.search(p.source), p.key)
    pack = FilePac(pack_root / "0004.p")
    if lang == "eng":
        glyphs = check_eng_glyphs(scripts, scans, boss.WinFont(pack_root, pack.read("fontl_eng.fnt")))
    else:
        for page in all_pages:
            if page.kind == "WIN":
                require(" " not in page.source, page.key)
        glyphs = check_glyphs(all_pages, [BitmapFont(pack.read(n)) for n in ("font.fnt", "fontl.fnt", "fonts.fnt")])
    print(f"{lang}: 10 stories / 137 units, 38+8 wins / 864+155 rows, {glyphs} distinct glyphs mapped")


def verify_routes_audio(files, game):
    stages = [9, 9, 22, 22, 44, 44, 44, 58]
    for table in ("boss_rash_table.txt", "shiki_boss_table.txt"):
        rows = [list(map(int, line.split(b"//")[0].split(b","))) for line in
                files[COMMON + "routes/" + table].splitlines() if re.match(rb"^\d+,", line)]
        flags = [0, -1, 0, -1, 0, -1, 0, 0] if table.startswith("shiki") else [-1] * 8
        require(rows == [[a, b, 0, 0, c, 0] for a, b, c in
                         zip([59, 58, 73, 72, 85, 32, 53, 16], stages, flags)], table)
    scripts = b"\n".join(v for k, v in files.items() if k.startswith("jpn/boss_rush/scripts/")
                         and not k.endswith("_win.txt"))
    voices = {m.decode().lower() for m in re.findall(rb"(?im)^SE[ \t]+(\w+)", scripts)}
    slots = set(stages) | set(map(int, re.findall(rb"(?m)^BP[ \t]+(\d+)", scripts)))
    require(len(voices) == 139 and len(slots) == 8, "audio references")
    expected = {f"se/story_se/{v}.ogg" for v in voices} | {f"bgm/bgmme{n:02}.ogg" for n in slots}
    report = json.loads(files[COMMON + "audio-audit.json"])
    require(set(report["audio"]) == expected and {k.removeprefix(COMMON) for k in files
            if k.endswith(".ogg")} == expected, "audio files")
    sound = FilePac(game / "0005.p")
    missing = {cue for cue in voices | {"boss_e2aa50"} if f"se/story_se/{cue}.ogg" not in sound.entries}
    require(missing == boss.MISSING_VOICES and set(report["voices_from_ps2"]) ==
            missing | {"boss_e2aa08"}, "mixed cue and PS2 supplements")
    for name, row in report["audio"].items():
        require(row["sha256"] == digest(files[COMMON + name]) and 0 < row["peak"] <= 1 and
                abs(row["installed"] - row["measured_lufs"]) < .01 and
                row["target"] in report["targets_lufs"].values(), name)
    print("2 routes / 8 battles, 139 SE + 8 BGM, peak and LUFS checked, mixed E2AA08 only")


def verify_art(files, entries, game, localized):
    require(files[COMMON + "data/hermes.wmt"] == bytes(4), "Hermes WMT")
    art = FilePac(game / "0003.p")
    stock = FilePac(game / "0007.p")
    for side in (0, 1):
        require(f"story/st_face/st_face16_{side:02}.dds" in stock.entries, "FC 16")
        for name in (f"gauge_aa/face/face16_{side:02}.png", f"vsdemo_aa/vs_name0{side}/vs_name0{side}_16.png",
                     f"vsdemo_aa/vs_prf/vs_prf{side+1}p_16.png"):
            require("grp/" + name in art.entries, name)
    actor_counts = Counter(row.get("actor") for row in entries.values())
    for actor, count in zip((53, 58, 59, 72, 73, 85), (23, 21, 21, 24, 27, 28)):
        require(actor_counts[actor] == count, f"art {actor}")
    require(not any(k.startswith(COMMON) and "/c_name/" in k for k in files), "common nameplate leak")
    for lang in LANGS:
        src = "eng" if lang == "eng" else "jpn"
        graphics = FilePac(localized / "0003.p") if lang == "zh" else art
        stories = FilePac(localized / "0007.p") if lang == "zh" else stock
        prefix = f"{lang}/boss_rush/"
        require(f"grp/vsdemo_aa/vs_command/{src}/vs_com16_0.png" in graphics.entries, "vs_com16")
        require(f"story/st_name/{src}/st_name00_32.dds" in stories.entries and
                f"{boss.MAP_DIR}{src}/map_cn32.dds" in graphics.entries, "native Hermes")
        require(files[prefix + boss.STORY_PLATE] == stories.read(f"story/st_name/{src}/st_name00_03.dds"),
                lang + " st_name")
        donors = {}
        for target, base in ((16, 3), (53, 3), (58, 8), (59, 9), (72, 22), (73, 23), (85, 35)):
            if base not in donors:
                donors[base] = graphics.read(f"{boss.MAP_DIR}{src}/map_cn{base:02}.dds")
            source = donors[base]
            dest = files[f"{prefix}{boss.MAP_DIR}map_cn{target}.dds"]
            if target == 16:
                labels = {"jpn": ["G秋葉", "G AKIHA"], "zh": ["G秋叶", "G AKIHA"], "eng": ["G AKIHA"]}
                require(dest != source and dest[:128] == source[:128], lang + " map_cn16 template")
                source = boss.render_map16(source, lang, labels[lang])
            require(dest == source, f"{lang} map_cn{target}")
    require(boss.review_sheet(files) == files["review_nameplates.png"], "stale review sheet")
    print("144 actor variants, native actor 16/32 dependencies and 24 localized plates checked")


def check(root, game, donor):
    files, entries = verify_inventory(root.resolve())
    spec = json.loads(boss.FIXES.read_bytes())
    localized = MOD / json.loads((MOD / "coverage.json").read_bytes())["pack_directory"]
    require(json.loads(files["boss_rush_menu.json"]) == spec["menu"], "menu fragment")
    scans, jp_controls = {}, {}
    for lang in LANGS:
        verify_scripts(files, entries, lang, spec, localized if lang == "zh" else game, scans, jp_controls)
    verify_zh(files, game, localized, spec, scans)
    verify_speech(files, game, spec, scans)
    verify_routes_audio(files, game)
    verify_art(files, entries, game, localized)
    # Rebuild in memory from the original archives and remeasure pinned audio. This also
    # detects a staged file edited together with its digest in the generated manifest.
    reference = boss.v2_assets(game, donor)
    require(reference.keys() == files.keys(), "unexpected layout")
    for path, raw in reference.items():
        require(files[path] == raw, f"source replay differs: {path}")
    print(f"PASS: {len(files)} files, 0 errors, 0 visible English kana/kanji hits")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--v2-output", "--root", type=Path, default=MOD / ".build/work/boss_rush")
    parser.add_argument("--game", type=Path, default=DEFAULT_GAME)
    parser.add_argument("--donor", type=Path, default=DEFAULT_DONOR)
    args = parser.parse_args()
    check(args.v2_output, args.game, args.donor)

