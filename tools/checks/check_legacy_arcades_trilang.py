"""Read back staged scripts and compare against stock controls and the authoritative translation sources."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import unicodedata
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "source/patch"))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/builders"))
import ex_cutscene_texture
import story
import story_lore
from asset_io import DATA, MOD, load_translations, read_json
from filepac import FilePac
from latin_text import verify_carriers
from font_cn import BITMAPS, CARRIER_SLOTS, MISSING, BitmapFont, index
from textures import CHINESE_FACE, opening
from trilang_legacy_arcades import (EXTRA, FONTS, GAME, LANGS, LOCAL_REVIEW, LOCAL_REVIEW_SHA256,
                                    MANIFEST, OUTPUT, PACK, adapt, cp932_tokens, digest, dump,
                                    repair, require, strip_raw_win_tail, translations, MD_WIDTH, WinFont)

BASE = PACK / "loose/story/battle"
# Optional round-two ZH wrap evidence lives outside all release layers.
WRAP_REVIEW = "review_r3way_wrapping_arcades_boss.png"
WRAP_REVIEW_SHA256 = "b2a44ae25e4cad39ce1d97869db2d31bc63042afaf9b5a4b799db3d24a485c98"
CJK = re.compile(r"[\u3040-\u30ff\u3400-\u9fff\uf900-\ufaff\uff65-\uff9f]")
SPEAKERS = "①②③④⑤"
QUOTES = str.maketrans("“”’", "＂＂＇")
TARGETS = {3: (3, 29), 6: (6, 35), 20: (20, 34)}
# Reviewed outputs of the independent JP/EN generators and the ZH release.
# Pin sorted (relative DDS path, SHA-256) pairs independently of the manifest.
ART_BANKS = {
    "jpn": "75a871d15ae7d9518143881bd5931a34534366ea2d6433edcdfa372ea217b449",
    "eng": "744e3ce525c297f44c9ae97c49e2171327224e1cb4efa4a3da9e530746b37e5a",
    "zh": "a6c180d929ee61870b13268f6eadc43fb7b7bb614277931949ec16f42cc7ac7b",
}
G_CHAOS_PATS = {
    "jpn": "60e04d05da1ad65083975b7632563f33cc22881327e538701ac5e71e4517f795",
    "eng": "5f6b288f25876d02a0a5ce85653983c60869a8986d117d48f44484b11aaa5023",
    "zh": "073d52a392281af19ac1fcc49613a76bd7c373712d7a95f8633fed53cb2fe77b",
}


def inventory(root):
    files = {}
    for path in root.rglob("*"):
        require(not path.is_symlink() and path.resolve().is_relative_to(root), path)
        if path.is_file():
            files[path.relative_to(root).as_posix()] = path.read_bytes()
    manifest = json.loads(files.pop(MANIFEST))
    if LOCAL_REVIEW in files:
        require(digest(files.pop(LOCAL_REVIEW)) == LOCAL_REVIEW_SHA256, LOCAL_REVIEW)
    if WRAP_REVIEW in files:
        require(digest(files.pop(WRAP_REVIEW)) == WRAP_REVIEW_SHA256, WRAP_REVIEW)
    require(files.keys() == manifest["files"].keys(), "manifest inventory")
    for key, data in files.items():
        require(manifest["files"][key] == dict(size=len(data), sha256=digest(data)), key)
    counts = Counter(key.rsplit("/", 1)[0] for key in files if key.endswith(".txt"))
    expected = {"common/mbac/routes": 26, "common/react/routes": 19}
    for lang in LANGS:
        expected.update({lang + "/mbac/scripts": 128, lang + "/react/scripts": 131, lang + "/vs": 42})
    require(counts == manifest["counts"] == expected, counts)
    return files, manifest


def check_art(files, manifest):
    audit = json.loads(files["art_audit.json"])
    require(len(audit["ui"]) == 75 and len(audit["previews"]) == 24 and
            len(audit["donors"]) == 64 and not audit["needs_jpn_relettering"], "art coverage")
    sources = {}
    for group in ("donors", "ui", "previews"):
        for row in audit[group]:
            raw = (EXTRA / row["source"]).read_bytes()
            require(digest(raw) == row["sha256"], row["source"])
            if group == "donors":
                lang = "zh" if "/jpn/" in row["source"] or "/stsel_jp/" in row["source"] else "eng"
                key = row["output"]
                require(row["locale"] == lang and key.startswith(lang + "/mbac/art/") and
                        key not in sources, row["source"])
                sources[key] = row["source"]
                if lang == "zh" or "/bgselect/" in key:
                    require(raw == files[key], key)
                else:
                    require(raw != files[key], "stale English EX plate: " + key)
    labels = {row["output"]: row for row in audit["labels"]}
    require(len(labels) == len(audit["labels"]) == 144 and
            labels.keys() == {k for k in files if "/art/" in k or k.endswith(".dds")}, "DDS inventory")
    counts = Counter()
    for lang in LANGS:
        prefix = lang + "/mbac/art/"
        bank = []
        builder = f"tools/builders/build_{lang}_extra_art.py"
        if lang != "zh":
            require(manifest["inputs"][builder] == digest((MOD / builder).read_bytes()), builder)
            require(opening(files[f"review_{lang}_extra_art.png"]).getbbox(), lang)
        for key, row in labels.items():
            if not key.startswith(prefix):
                continue
            raw = files[key]
            if lang == "eng" and "/bg_name/" in key:
                source = "tools/builders/build_jpn_extra_art.py"
                require(raw == files["jpn/mbac/art/" + key[len(prefix):]], key)
            else:
                generated = lang == "jpn" or (lang == "eng" and "/bgselect/" not in key)
                source = builder if generated else sources[key]
            image = opening(raw)
            width = 128 if "/st_name/" in key else 512 if "/bg_name/" in key else 256
            require(raw[:4] == b"DDS " and image.size == (width, 32) and image.getbbox() and
                    row == dict(locale=lang, output=key, sha256=digest(raw),
                                source=source, region=list(image.getbbox())), key)
            bank.append((key[len(prefix):], row["sha256"]))
        require(digest(dump(sorted(bank))) == ART_BANKS[lang], "DDS bank changed: " + lang)
        counts[lang] = len(bank)
    require(counts == {"jpn": 56, "eng": 56, "zh": 32}, counts)
    return counts


def check_g_chaos(files, manifest):
    pat_keys = {k for k in files if k.endswith(".pat")}
    expected_keys = {f"{lang}/mbac/data/g_chaos.pat" for lang in LANGS}
    require(pat_keys == expected_keys, ("g_chaos.pat inventory", pat_keys ^ expected_keys))
    script = MOD / "tools/builders/ex_cutscene_texture.py"
    jp_page = MOD / "source/content/jpn/mbac/chaos_m00_jp.png"
    en_mask = MOD / "source/content/eng/mbac/chaos_m00_en_mask.png"
    zh_pat = EXTRA / "data/g_chaos.pat"
    for path in (script, jp_page, en_mask, zh_pat):
        rel = path.relative_to(MOD).as_posix()
        require(manifest["inputs"].get(rel) == digest(path.read_bytes()), rel)
    rebuilt = ex_cutscene_texture.build_trilang_g_chaos(zh_pat.read_bytes(), jp_page, en_mask)
    pages = {}
    base_prefix = base_suffix = base_sig = None
    for lang in LANGS:
        raw = files[f"{lang}/mbac/data/g_chaos.pat"]
        require(raw == rebuilt[lang] and digest(raw) == G_CHAOS_PATS[lang], ("g_chaos.pat", lang))
        start = ex_cutscene_texture.lettering_page(raw)
        stop = start + ex_cutscene_texture.PAGE_BYTES
        page = ex_cutscene_texture.extract_page(raw)
        sig = page.crop(ex_cutscene_texture.SIGNATURE).tobytes()
        if base_prefix is None:
            base_prefix, base_suffix, base_sig = raw[:start], raw[stop:], sig
        else:
            require(raw[:start] == base_prefix and raw[stop:] == base_suffix, ("g_chaos container drift", lang))
            require(sig == base_sig, ("g_chaos Kohaku seal drift", lang))
        pages[lang] = raw[start:stop]
    require(len(set(pages.values())) == 3, "g_chaos lettering pages must be distinct per locale")


def wins(name, raw):
    lines = [line for line in raw.splitlines() if line.strip() and not line.lstrip().startswith(b"//")]
    require(lines and lines[-1].strip() == b"END", name)
    result = []
    for line in lines[:-1]:
        m = re.fullmatch(rb" *(\d+) +(\d+) +(\d+)\t([^ \t]+\.adx) (.+)", line, re.I)
        require(m, (name, line[:50]))
        result.append((*map(int, m.groups()[:3]), m[4].decode("ascii"), m[5]))
    require(len(result) <= 99, name)
    return result


def aacc_zh_wins(stock):
    """Resolve reviewed Unicode pages before any wrapping, encoding or Latin packing."""
    units = list(story.extract(stock))
    rows = load_translations([DATA / "story_generated.jsonl", DATA / "story_reviewed.jsonl"])
    rows.update({k: {"zh": v} for k, v in read_json(DATA / "story_corrections.json").items()})
    story_lore.apply_review(units, rows, DATA / "story_lore_review.json")
    result = {}
    for page in units:
        if page.kind != "WIN":
            continue
        row = rows[page.key]
        require(row.get("source_hash", page.source_hash) == page.source_hash, page.key)
        actor = page.key.split(":")[0].removesuffix("_win.txt")
        result.setdefault(("aacc", actor), []).append((page.key, row["zh"]))
    require(sum(map(len, result.values())) == 864, "AACC ZH win sources")
    return result


NARROW = {code: code - 0xFEE0 for code in range(0xFF01, 0xFF5F)}
NARROW[0x3000] = 0x20


def zh_content(text):
    # Compare punctuation and speaker markers literally after folding fullwidth
    # ASCII. NFKC would also turn ① into the digit 1. Keep Latin word spaces.
    text = text.translate(NARROW).replace("\n", "")
    return re.sub(r"(?<![a-zA-Z0-9]) | (?![a-zA-Z0-9])", "", text)


def check_quotes(text, key):
    # Each English page is self-contained. A pair may span a wrap, never a page.
    marks = "".join(re.findall('[“”＂"]', text))
    require(re.fullmatch("(?:“”)*", marks), ("EN quote orientation/pairing", key, marks))


def en_content(text):
    """Fold only typography and wrap boundaries, preserving words and speaker IDs."""
    text = text.translate(QUOTES).translate(NARROW).rstrip(" \\■")
    text = " ".join(text.replace("■", " ").split())
    return re.sub(r" +(?=[①-⑤])", "", text)


def english_sources(group):
    path = MOD / "source/content/eng" / group.split("_")[0] / f"{group}_en.json"
    rows = read_json(path)
    if group in ("react_wins", "react_ending"):
        return {f"{actor}:{i}": row[-1] for actor, seq in rows.items()
                for i, row in enumerate(seq, 1)}
    return rows


class ZhReadback:
    """Recover the source keys and texts before decoding the staged bytes."""

    def __init__(self, game, stock, font):
        archive = FilePac(game / "0007.p")
        self.inputs, sources = {}, {}
        self.texts = translations(self.inputs, sources)
        for group, table in self.texts.items():
            table["eng"] = english_sources(group)
        _, self.scripts = adapt(archive, read_json(DATA / "legacy_templates.json"), sources)
        self.wins = aacc_zh_wins(archive)
        for (mode, name), script in self.scripts.items():
            if name.endswith("_win.txt"):
                group = self.texts[script.group]["zh"]
                self.wins[mode, name.removesuffix("_win.txt")] = [(k, group[k]) for k in script.keys]
        alphabet = set("".join(v for group in self.texts.values() for v in group["zh"].values()))
        alphabet.update(c for rows in self.wins.values() for _, text in rows for c in text)
        self.decoder = ZhDecoder(stock, font, alphabet)


class ZhDecoder:
    """Decode installed bitmap glyphs and complete Latin runs without a production codec."""

    def __init__(self, stock, font, alphabet):
        coverage = read_json(MOD / "coverage.json")
        verify_carriers(coverage["compact_latin_codes"], coverage["latin_runs"])
        require(MOD / coverage["pack_directory"] == PACK and font.group == 2, "ZH font set")
        self.tokens = {}
        self.single = {}
        reserved = set()
        for field in ("compact_latin_codes", "latin_runs"):
            for text, value in coverage[field].items():
                raw = bytes.fromhex(value)
                require(text and text.isascii() and raw and len(raw) % 2 == 0, (field, text))
                for pos in range(0, len(raw), 2):
                    cell = raw[pos:pos + 2]
                    slot = index(cell)
                    require(cell not in reserved and slot < len(stock.table) and stock.table[slot] == MISSING
                            and stock.count <= font.table[slot] < font.count, (field, text, cell))
                    reserved.add(cell)
                self.tokens[raw[:2]] = raw, text

        face, y = font.render_face(CHINESE_FACE)
        custom = {}
        for code, slot in CARRIER_SLOTS:
            glyph = font.table[slot]
            if glyph >= font.count or code in reserved:
                continue
            start = BITMAPS + glyph * font.stride
            tile = font.raw[start:start + font.stride]
            if stock.table[slot] == MISSING:
                if glyph >= stock.count:
                    custom.setdefault(tile, []).append(code)
                continue
            char = code.decode("cp932", errors="ignore")
            if len(char) != 1 or char.encode("cp932") != code:
                continue
            require(glyph == stock.table[slot], ("stock slot changed", code))
            if char in alphabet and "\u4e00" <= char <= "\u9fff":
                require(tile == font.render(char, face, y), ("stock bitmap mismatch", char))
            self.tokens[code] = code, char
            self.single[char] = code

        for char in sorted(alphabet - self.single.keys()):
            if char.isascii() or char.isspace():
                continue
            matches = custom.get(font.render(char, face, y), ())
            require(len(matches) == 1 and matches[0] not in self.tokens, ("custom bitmap", char, matches))
            code, = matches
            self.tokens[code] = code, char
            self.single[char] = code

    def check(self, raw, expected, key, *, win):
        result = []
        separator = "■".encode("cp932") if win else b"\r\n"
        for line in raw.split(separator):
            if result:
                result.append("\n")
            pos = 0
            while pos < len(line):
                cell = line[pos:pos + 2]
                require(cell in self.tokens, ("unknown ZH glyph", key, cell.hex()))
                token, text = self.tokens[cell]
                require(line.startswith(token, pos), ("broken Latin run", key, token.hex()))
                result.append(text)
                pos += len(token)
        actual = "".join(result)
        # A physical break may consume a Latin word space (Actress / Again).
        require(zh_content(expected) in (zh_content(actual), zh_content(actual.replace("\n", " "))),
                ("ZH source mismatch", key, expected, actual))


class Glyphs:
    def __init__(self, game):
        stock, zh = (FilePac(p / "0004.p") for p in (game, PACK))
        self.fonts = {lang: [BitmapFont(pack.read(n)) for n in FONTS]
                      for lang, pack in (("zh", zh), ("jpn", stock))}
        self.zh = ZhReadback(game, self.fonts["jpn"][0], self.fonts["zh"][0])
        english = stock.read("fontl_eng.fnt")
        self.win_font = WinFont(game, english)
        self.english = self.win_font.table
        self.count = self.win_font.count
        self.advance = self.win_font.advance
        self.orphans = Counter(mbac=0, react=0)
        self.maxima = Counter()
        self.pages = Counter()
        self.codes = {lang: set() for lang in LANGS}
        self.voices = {p.lower() for p in FilePac(game / "0005.p").entries}
        self.voices.update(p.relative_to(EXTRA).as_posix().lower() for p in (EXTRA / "se").rglob("*.ogg"))
        self.checked_cues = set()

    def cue(self, name, win=True):
        token = name.lower().removesuffix(".adx")
        if win and token in {"silent", "dammy", "null"}:
            return
        key = ("se/windemo_se/" if win else "se/story_se/") + token + ".ogg"
        require(key in self.voices, key)
        self.checked_cues.add(key)

    def check(self, lang, name, data, stock_rows=()):
        pages = list(story.scan(name, data))
        for i, page in enumerate(pages):
            context = (lang, page.key)
            self.pages[lang, page.kind] += 1
            text = page.source
            raw_body = data[page.begin:page.end]
            if lang == "eng" and i in stock_rows:
                # Official Steam AACC EN rows preserve raw FA56/FA57 bytes without CP932 re-encoding.
                require(raw_body.decode("cp932") == text and not CJK.search(text), context)
                self.cue(page.voice.split()[-1])
                draw_px = self.win_font.check_stock_bytes(page.key, raw_body, allow_trailing_space=False)
                for seg in raw_body.split(b"\x81\xa1"):
                    for tok in cp932_tokens(seg):
                        if len(tok) == 2:
                            self.codes[lang].add(tok)
                self.maxima["eng/stock_vs"] = max(self.maxima["eng/stock_vs"], draw_px)
                continue
            require(raw_body.replace(b"\r\n", b"\n") == text.encode("cp932"), context)
            if lang == "eng":
                require(not CJK.search(text), context)
            if page.kind == "WIN":
                self.cue(page.voice.split()[-1])
                if lang == "eng":
                    self.win_font.check(page.key, text)
                else:
                    require(" " not in text, context)
            lines = text.split("■" if page.kind == "WIN" else "\n")
            require(1 <= len(lines) <= (3 if page.kind == "XM" or
                    (lang == "zh" and page.kind != "WIN") or
                    (lang == "eng" and i not in stock_rows) else 4), context)
            for line in lines:
                require(line.strip(), context)
                if page.kind == "WIN" and line[0] in SPEAKERS:
                    line = line[1:]
                require(not any(c in SPEAKERS for c in line), context)
                visible = story.RUBY.sub("", line)
                require(visible and not re.search(r"[<>\\]", visible), context)
                px = 0
                for char in line:
                    if char in "<>":
                        require(lang == "jpn", context)
                        continue
                    b = char.encode("cp932")
                    require(len(b) == 2 and (lang == "zh" or not 0xf0 <= b[0] <= 0xf9), (context, b.hex()))
                    slot = index(b)
                    if b not in self.codes[lang]:
                        fonts = self.fonts["zh" if lang == "zh" else "jpn"]
                        require(all(slot < len(f.table) and f.table[slot] < f.count for f in fonts), (context, b))
                        if lang == "eng":
                            require(self.english[slot] < self.count and self.advance[slot], (context, b))
                        self.codes[lang].add(b)
                    px += self.advance[slot] if lang == "eng" else 24
                if lang == "jpn":
                    px = 24 * len(visible)
                if lang == "eng" and page.kind == "MD" and name != "test.txt":
                    plain = unicodedata.normalize("NFKC", line)
                    px = sum(self.advance[0x6f40 + ord(c) - 32] * .85 if c.isascii()
                             else 24 for c in plain)
                    require(px <= MD_WIDTH, (context, px))
                group = lang + ("/stock_vs" if i in stock_rows else "/legacy")
                self.maxima[group] = max(self.maxima[group], px)
                require(px <= ({"eng": 600, "jpn": 672, "zh": 600}[lang] if i in stock_rows else 600),
                        (context, px))
        return pages


def skeleton(name, data, pages):
    if name.endswith("_win.txt"):
        rows = wins(name, data)
        require(len(pages) == len(rows), name)
        return [r[:4] for r in rows]
    masked = story.replace_spans(data, [(p.begin, p.end, b"@") for p in pages])
    require(masked.isascii() and masked.endswith(b"ED\r\n") and
            len(re.findall(rb"(?m)^(?:MD|XM) ", masked)) == len(pages), name)
    return masked


def check_arcade(files, manifest, glyphs):
    # Recover source keys from the templates independently of the staged manifest.
    zh = glyphs.zh
    texts, scripts = zh.texts, zh.scripts
    updated = Counter(mbac=0, react=0)
    require(zh.inputs.items() <= manifest["inputs"].items(), "translation hashes")
    require(manifest["after_ed_test_only"] == [f"XNECHAOS04.TXT:MD:{i}" for i in range(26, 30)],
            "post ED test pages")
    for group in texts.values():
        for key, text in group["eng"].items():
            lines = text.split("\n")
            require(1 <= len(lines) <= 3 and all(line.strip() and len(line) <= 46 for line in lines)
                    and not re.search(r"[^ -~\n]|[\\<>#|]", text), ("English layout", key))
    # The four unreachable test pages aren't staged. Check their actual CP932
    # glyphs and line widths as well as the compiler's digest.
    test_lines = (story.to_fullwidth_dialogue(texts["mbac"]["eng"][key]).replace("＇", "’")
                  for key in manifest["after_ed_test_only"])
    test_pages = b"".join(b"MD 0 1\r\n" + line.replace("\n", "\r\n").encode("cp932") + b"\\\r\n"
                          for line in test_lines)
    require(digest(test_pages) == manifest["test_text_sha256"]["eng"] and
            len(glyphs.check("eng", "test.txt", test_pages)) == 4, "English test pages")
    for group, table in texts.items():
        for key, text in table["zh"].items():
            require(not re.search(r"[\ue000-\uf8ff]", text), ("private code in ZH source", group, key))
    tests = manifest["after_ed_test_only"]
    # Only a digest exists for these four unstaged single-line test pages.
    test_codes = {c.translate(NARROW): code for c, code in zh.decoder.single.items()}
    zh_tests = b"".join(b"MD 0 1\r\n" + b"".join(test_codes[c] for c in zh_content(texts["mbac"]["zh"][k]))
                        + b"\\\r\n" for k in tests)
    require(digest(zh_tests) == manifest["test_text_sha256"]["zh"] and
            len(glyphs.check("zh", "test.txt", zh_tests)) == len(tests), "Chinese test pages")
    checked = Counter()
    timed = Counter()
    coverage = {group: Counter() for group in texts}
    for mode in ("mbac", "react"):
        for path in sorted((BASE / mode).glob("*.txt")):
            name = path.name
            baseline = path.read_bytes()
            if name.endswith("_table.txt"):
                raw = files[f"common/{mode}/routes/{name}"]
                require(raw == baseline and raw.isascii(), name)
                if mode == "mbac":
                    require(raw == (EXTRA / "arcade_stages/mbac/story/battle/mbac" / name).read_bytes(), name)
                checked["routes"] += 1
                continue
            meta = manifest["scripts"][f"{mode}/{name}"]
            group, keys = meta["group"], meta["keys"]
            original = "arc_win.txt" if name == "common_win.txt" else name.replace("nechaosex", "xnechaos")
            require(meta["alias_of"] == (original if original != name else None), ("ZH alias", mode, name))
            script = scripts[mode, original]
            require((group, keys) == (script.group, script.keys), ("ZH source mapping", mode, name))
            if not meta["alias_of"]:
                coverage[group].update(keys)
            reference = skeleton(name, baseline, list(story.scan(name, baseline)))
            for lang in LANGS:
                data = files[f"{lang}/{mode}/scripts/{name}"]
                pages = glyphs.check(lang, name, data)
                require(len(pages) == len(keys) and skeleton(name, data, pages) == reference, (lang, name))
                for cue in re.findall(rb"(?m)^SE ([^\s]+)", data):
                    glyphs.cue(cue.decode("ascii"), False)
                if lang == "zh":
                    for key, page in zip(keys, pages, strict=True):
                        zh.decoder.check(data[page.begin:page.end], texts[group]["zh"][key], (mode, name, key),
                                         win=page.kind == "WIN")
                    if data != baseline:
                        updated[mode] += 1
                else:
                    for key, page in zip(keys, pages):
                        source = texts[group][lang][key]
                        if lang == "eng":
                            check_quotes(page.source, key)
                            actual = page.source.translate(QUOTES)
                            require(en_content(actual) == en_content(source), ("EN source mismatch", key))
                            if page.kind == "MD":
                                require(actual.translate(NARROW).replace("\n", " ") == source.replace("\n", " "), key)
                                lines = actual.splitlines()
                                if len(lines) > 1 and len(lines[-1].split()) == 1:
                                    glyphs.orphans[mode] += 1
                                if key in ("V_SION03.EX3:MD:2", "V_SION04.TXT:MD:2"):
                                    require("\n" not in actual, key)
                            else:
                                require(actual.replace("■", "\n").translate(NARROW) == source, key)
                        else:
                            expected = re.sub(r"<([^,<>]+),([^<>]+)>", r"\1<\2>", source)
                            joined = "".join(s for s in expected.replace("■", "\n").splitlines() if s.strip())
                            require(page.source.replace("■", "").replace("\n", "") == joined, key)
                if group == "react_ending":
                    if lang == "jpn":
                        timed[name] += len(pages)
                    require(all(p.kind == "XM" for p in pages) and
                            len(re.findall(rb"(?m)^XM 4 -1\d{4}\r", data)) == len(keys), name)
            checked["wins" if name.endswith("_win.txt") else "scenes"] += 1
    coverage["mbac"].update(manifest["after_ed_test_only"])
    for group, counter in coverage.items():
        require(counter == Counter(texts[group]["jpn"].keys()), group)
    require(checked == {"wins": 50, "routes": 45, "scenes": 209}, checked)
    require(len(timed) == 18 and sum(timed.values()) == 164, timed)
    return checked, timed, updated


def stock_rows(game):
    stock = FilePac(game / "0007.p")
    require(digest((DATA / "boss_rush_fixes.json").read_bytes()) ==
            "de67ff4853e9e04e14a2a65f66e43fe225a317dbc54f71c06da7a5f4bd315851", "Unapproved WIN repairs")
    rules = read_json(DATA / "boss_rush_fixes.json")["wins"]
    raw_banks = {}
    for lang in ("jpn", "eng"):
        prefix = "story/battle/" + ("eng/" if lang == "eng" else "jpn/")
        raw_banks[lang] = {key[len(prefix):]: stock.read(key)
                           for key in stock.entries
                           if key.startswith(prefix) and key.endswith("_win.txt")}
    repair(raw_banks["jpn"], raw_banks["eng"], rules)
    result = {}
    for lang in ("jpn", "eng"):
        tables = result[lang] = {}
        for name, raw in raw_banks[lang].items():
            actor = name.removesuffix("_win.txt")
            rows = tables[actor] = []
            for page in story.scan(name, raw):
                fields = page.voice.split()
                cue = fields[3] if len(fields) == 4 else "silent.adx"
                if lang == "eng":
                    text = strip_raw_win_tail(raw[page.begin:page.end])
                else:
                    text = "■".join(s.rstrip(" ") for s in page.source.split("■")).rstrip(" \\■")
                rows.append((*map(int, fields[:3]), cue, text))
        require(len(tables) == 38 and sum(map(len, tables.values())) == 864, lang)
        require(len(tables["f_ciel"]) == 18 and not tables["gakiha"] and not tables["g_chaos"], lang)
        for actor, seq in tables.items():
            require([r[:4] for r in seq] == [r[:4] for r in result["jpn"][actor]], actor)
    return result


def expected_vs(stock):
    # Independently recover pre-expression fields from donor templates and
    # Re-ACT source records, using the release only for MBAC's voice choices.
    sources = {"aacc": stock["jpn"], "mbac": {}, "react": {}}
    for key, raw in read_json(DATA / "legacy_templates.json")["mbac"].items():
        if key.endswith("_WIN.TXT"):
            rows = wins(key, (BASE / "mbac" / key.lower()).read_bytes())
            fields = re.findall(r"(?m)^ *(\d+) +(\d+) +(\d+) *\t", raw)
            actor = key.lower().removesuffix("_win.txt")
            sources["mbac"][actor] = [(28 if int(o) == 24 else int(o), int(c), int(f), r[3])
                                      for (o, c, f), r in zip(fields, rows, strict=True)]
    sources["mbac"]["nechaosex"] = sources["mbac"]["xnechaos"]
    for actor, records in read_json(DATA / "react_wins.json").items():
        sources["react"][actor] = [(o, c, f, cue + ".adx") for o, c, f, cue, _ in records]
    sources["react"]["f_ciel"] = sources["react"]["p_ciel"]
    tables = {}
    for actor in set().union(*(b.keys() for b in sources.values())):
        seq = []
        for mode, bank in sources.items():
            origin = {("mbac", "nechaosex"): "xnechaos", ("react", "f_ciel"): "p_ciel"}.get((mode, actor), actor)
            seen = Counter()
            targets = TARGETS if mode != "aacc" else {}
            for ordinal, row in enumerate(bank.get(actor, []), 1):
                opp, cond, flag, cue = row[:4]
                if opp != 255 and cond % 4:
                    continue
                for target in targets.get(opp, (opp,)):
                    tup = target, cond, flag, cue
                    seen[tup] += 1
                    seq.append(dict(source=mode, actor=origin, ordinal=ordinal, opponent=target,
                                    condition=cond, flag=flag, cue=cue, occurrence=seen[tup]))
        seq.sort(key=lambda e: (e["opponent"] == 255, e["opponent"] == 255 and
                                e["cue"].lower() in {"dammy.adx", "silent.adx", "null.adx"}))
        require(len(seq) <= 99, f"new cap review required: {actor}")
        tables[actor] = seq
    tables["common"] = tables["arc"]
    return tables


def check_vs(files, manifest, glyphs, game):
    stock = stock_rows(game)
    expected = expected_vs(stock)
    require(len(expected) == 42 and not expected["gakiha"] and not manifest["vs"]["trimmed_generic"], "VS")
    totals = Counter()
    for actor, events in expected.items():
        require(manifest["vs"]["tables"][actor] == events, actor)
        totals.update(e["source"] for e in events)
        name = actor + "_win.txt"
        controls = [(e["opponent"], e["condition"], e["flag"], e["cue"]) for e in events]
        stock_indices = {i for i, e in enumerate(events) if e["source"] == "aacc"}
        for lang in LANGS:
            data = files[f"{lang}/vs/{name}"]
            rows = wins(name, data)
            require([r[:4] for r in rows] == controls, (lang, actor))
            pages = glyphs.check(lang, name, data, stock_indices)
            require(len(pages) == len(events), name)
            cache = {}
            for row, event in zip(rows, events):
                mode, origin, index0 = event["source"], event["actor"], event["ordinal"] - 1
                if lang == "zh":
                    key, text = glyphs.zh.wins[mode, origin][index0]
                    glyphs.zh.decoder.check(row[4], text, ("vs", name, mode, key), win=True)
                    continue
                if mode == "aacc" and lang == "eng":
                    require(row[4] == stock["eng"][origin][index0][4], (lang, actor, event))
                    continue
                if mode == "aacc":
                    source = stock[lang][origin][index0][4]
                elif lang == "eng":
                    script = glyphs.zh.scripts[mode, origin + "_win.txt"]
                    source = glyphs.zh.texts[script.group]["eng"][script.keys[index0]]
                else:
                    script = origin + "_win.txt"
                    if mode not in cache:
                        cache[mode] = wins(script, files[f"{lang}/{mode}/scripts/{script}"])
                    source = cache[mode][index0][4].decode("cp932")
                actual = row[4].decode("cp932")
                if lang == "eng":
                    check_quotes(actual, (actor, index0))
                    actual, source = en_content(actual), en_content(source)
                require(actual == source, (lang, actor, event))
    previous = {p.name.removesuffix("_win.txt"): len(wins(p.name, p.read_bytes()))
                for p in (BASE / "vs").glob("*_win.txt")}
    require(previous == manifest["vs"]["previous_zh_rows"], "previous VS baseline")
    require(sum(totals.values()) == manifest["vs"]["rows"], totals)
    return totals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    files, manifest = inventory(args.output.resolve())
    art = check_art(files, manifest)
    check_g_chaos(files, manifest)
    glyphs = Glyphs(args.game)
    checked, timed, updated = check_arcade(files, manifest, glyphs)
    totals = check_vs(files, manifest, glyphs, args.game)
    require(sum(totals.values()) == 1474, "canonical VS row count")
    print("PASS", json.dumps(dict(
        md_single_word_tails=glyphs.orphans, hashed_files=len(files), counts=manifest["counts"], zh_byte_identical=sum(checked.values()) - sum(updated.values()),
        zh_scripts_decoded=checked["wins"] + checked["scenes"], zh_vs_rows_decoded=sum(totals.values()),
        zh_scripts_identical_vs_v1=checked["wins"] + checked["scenes"] - sum(updated.values()),
        zh_scripts_updated_vs_v1=sum(updated.values()), zh_updated_by_mode=updated,
        arcade_control_matches=checked, react_timed_endings=len(timed), react_slices=sum(timed.values()),
        vs_tables=len(manifest["vs"]["tables"]), vs_rows=sum(totals.values()), sources=dict(sorted(totals.items())),
        previous_vs_rows=sum(manifest["vs"]["previous_zh_rows"].values()),
        max_vs_rows=max(map(len, manifest["vs"]["tables"].values())), trimmed=0,
        distinct_audio_cues=len(glyphs.checked_cues), max_advance_px=glyphs.maxima,
        glyph_codes={lang: len(codes) for lang, codes in glyphs.codes.items()},
        native_private_codes=0, english_cjk=0, decode_errors=0, missing_glyphs=0,
        art_labels_by_locale=art, pending_jpn_labels=0, errors=0), indent=2))


if __name__ == "__main__":
    main()
