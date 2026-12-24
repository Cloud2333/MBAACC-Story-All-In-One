"""Read back the released Heroine12 text, including reviewed translations absent from v1."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "builders"))
import import_heroine12_trilang as h

# Scene-specific terminology. These are project renderings, not all official names.
TERMS = {
    "ロジウラ流星拳": "Back Alley Meteor Fist",
    "ロジウラ隆盛拳": "Back Alley Rising Fist",
    "無拍一拍子": "No Beat, One Beat",
    "第七聖典": "Seventh Holy Scripture",
    "スヴィア・ブレイク・スライダー": "Severe Break Slider",
    "シグマライザー": "Sigma Riser",
    "シオンのエーテライト": "Etherlite",
    "バレルレプリカ": "Barrel Replica",
    "トライヘルメスブラックランド": "Tri-Hermes Black Land",
    "ガマリエル最大展開": "Gamaliel",
    "ヒロインＸのエクスカリバー": "Heroine X's Excalibur",
    "プロトカリバー": "Prototype Excalibur",
    "招き蕩う黄金劇場": "Aestus Domus Aurea",
}


def audit(root):
    manifest = h.read(root / "heroine12_v2_manifest.json")
    counts = Counter()
    hits = Counter()
    beats = {}
    for n, chapter in h.b.CHAPTER_HASHES:
        name = f"ch{n:02}"
        jp, reviewed_zh = h.extract(n, chapter)
        books = {lang: h.read(h.path(lang, name)) for lang in h.LANGS}
        h.require(jp == books["jpn"], name)
        for lang, book in books.items():
            h.require(list(jp) == list(book), (lang, name))
            rel = f"{lang}/heroine12/chapters/{n:02}.json"
            raw = (root / rel).read_bytes()
            h.require(sha256(raw).hexdigest() == manifest["files"][rel], rel)
            data = json.loads(raw)
            cues = {str(c["pc"]): c for c in data["text_cues"]}
            for pc, row in book.items():
                key = (lang, n, pc)
                cue = cues.get(pc, {})
                if lang == "eng":
                    # Validate even when catalog, built cue and manifest agree on a bad cut.
                    h.check_english_beats(row, key)
                    h.require([p for p, _ in row["cuts"]] == [p for p, _ in jp[pc]["cuts"]], key)
                h.require(row["id"] == jp[pc]["id"] and row["cuts"] == cue.get("cuts", [])
                          and row["append_r"] == cue.get("append_r", False), key)
                h.require(data["script"][int(pc)]["vars"]["text"]["val"] == row["text"], key)
                h.check_cuts(row, str(key))
                if lang == "zh":
                    h.require(row == reviewed_zh[pc], key)
                counts[lang] += 1
        ref = (h.PKG / f"chapters/{n:02}.json").read_bytes()
        for lang in ("eng", "zh"):
            rebuilt = h.b.compile_locale(lang, n, ref, books[lang], beats)
            h.require(rebuilt == (root / f"{lang}/heroine12/chapters/{n:02}.json").read_bytes(), (name, lang))
        for pc, row in books["eng"].items():
            text = row["text"]
            tags = h.RUBY.findall(text)
            expect = h.EN_RUBY_COUNTS.get(n, {}).get(int(pc), len(h.RUBY.findall(jp[pc]["text"])))
            h.require(len(tags) == expect and not re.search(r"[{}|]", h.RUBY.sub("", text)), (n, pc))
            if (n, int(pc)) in ((1, 193), (8, 136)):
                h.require(tags == ([("18782", "A jerk")] * 2 if n == 1 else [])
                          + [("37564", "Kill 'em all!")], (n, pc))
            for term, translation in TERMS.items():
                if term in "".join(jp[pc]["text"].split()):
                    h.require(translation in text.replace("\n", " "), (n, pc, term, text))
                    hits[term] += 1
    h.require(set(hits) == set(TERMS) and hits["無拍一拍子"] == 7, hits)
    h.require(len(beats) == 2209 and set(counts.values()) == {2209}, counts)
    for uid, beat in beats.items():
        for lang in ("eng", "zh"):
            h.require(beat["reveal_offsets"][lang] == manifest["text_beats"][uid]["reveal_offsets"][lang], (uid, lang))
    print(json.dumps(dict(nodes=counts, terms=hits, occurrences=sum(hits.values())), ensure_ascii=False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=h.b.V2_ROOT)
    audit(parser.parse_args().root)
