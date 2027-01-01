"""Extract and replace visible text in the original Japanese story scripts."""

import argparse
from collections import Counter
from dataclasses import dataclass
from functools import cached_property
import json
from pathlib import Path
import re
import unicodedata

from asset_io import SOURCE, sha256_bytes
from filepac import FilePac


PAGE = re.compile(rb"^[ \t]*(MD|XM)[ \t]+[0-9]", re.I)
WIN = re.compile(rb"^[ \t]*\d+[ \t]+\d+[ \t]+\d+[ \t]+(?:[\x21-\x7e]+\.(?:adx|wav|ogg)[ \t]+)?", re.I)
EOL = re.compile(rb"[^\r\n]*(?:\r\r\n|\r\n|\r|\n|$)")
RUBY = re.compile(r"<[^<>]*>")
UNBREAKABLE = re.compile(
    r"[A-Za-zＡ-Ｚａ-ｚ0-9０-９]+(?:[.+/%％．－:/：-][A-Za-zＡ-Ｚａ-ｚ0-9０-９]+)*|"
    + "|".join(re.escape(word) for word in re.findall(
        r'L"([^"]+)"', (SOURCE / "runtime/linebreak_words.inc").read_text(encoding="utf-8")))
)
KINSOKU_START = set("，。！？”’：；、）》】…」』％〕〉,.!?;:%")
KINSOKU_END = set("“‘（《【「『〔〈")
CLAUSE_END = set("，。！？：；、,.!?;:…")

_WHITESPACE = re.compile(r"\s+")
_ELLIPSIS_ONLY = re.compile(r"…+。?")
_SPEAKER_START = re.compile(r"^\s*[①-⑤]")
_SPEAKER_SPLIT = re.compile(r"\s*[/／]?\s*(?=[①-⑤])")
_FORBIDDEN_TEXT = re.compile(r"[\\<>\0■]")
_WIN_BREAK = "■".encode("cp932")


@dataclass(frozen=True)
class Text:
    entry: str
    kind: str
    ordinal: int
    begin: int
    end: int
    source: str
    line_limit: int
    voice: str = ""

    @cached_property
    def key(self):
        return f"{self.entry.rsplit('/', 1)[-1]}:{self.kind}:{self.ordinal}"

    @cached_property
    def source_hash(self):
        return sha256_bytes(self.source.encode("utf-8"))


def scan(entry, data):
    rows = [(m.start(), g) for m in EOL.finditer(data) if (g := m.group())]
    counts = Counter()
    voice = ""
    is_win = entry.endswith("_win.txt")
    row = 0
    while row < len(rows):
        offset, raw = rows[row]
        content = raw.rstrip(b"\r\n")
        if content.lstrip().startswith(b"SE "):
            parts = content.strip().split(maxsplit=1)
            if len(parts) == 2:
                voice = parts[1].decode("ascii", "replace")
        if is_win and (win := WIN.match(content)):
            kind = "WIN"
            counts[kind] += 1
            source = content[win.end():].decode("cp932")
            if source:
                yield Text(entry, kind, counts[kind], offset + win.end(), offset + len(content),
                           source, source.count("■") + 1, win[0].decode("ascii").strip())
        elif page := PAGE.match(content):
            kind = page[1].decode("ascii").upper()
            part = []
            begin = offset + len(raw)
            row += 1
            while row < len(rows):
                offset, raw = rows[row]
                line = raw.rstrip(b"\r\n").decode("cp932", "surrogateescape")
                if not line.strip() or line.startswith("//") or PAGE.match(raw):
                    row -= 1
                    break
                if "\\" in line:
                    value, _ = line.split("\\", 1)
                    part.append(value)
                    end = offset + len(value.encode("cp932", "surrogateescape"))
                    if any(piece.strip() for piece in part):
                        counts[kind] += 1
                        yield Text(entry, kind, counts[kind], begin, end, "\n".join(part),
                                   max(1, len(part)), voice)
                    break
                part.append(line)
                row += 1
        row += 1


def read_scripts(pack):
    with pack.batch_reader() as read:
        return {name: read(name) for name in pack.entries
                if name.startswith("story/battle/jpn/") and name.endswith(".txt")}


def extract(pack):
    for name, data in read_scripts(pack).items():
        yield from scan(name, data)


def replace_spans(data, spans):
    """Spans come from scan() in increasing source-offset order."""
    if not spans:
        return data
    result = bytearray()
    cursor = 0
    for begin, end, value in spans:
        if begin < cursor or end < begin or end > len(data):
            raise ValueError(f"invalid or overlapping span ({begin}, {end}) after {cursor}")
        result.extend(data[cursor:begin])
        result.extend(value)
        cursor = end
    result.extend(data[cursor:])
    return bytes(result)


def clean_japanese(value):
    return RUBY.sub("", value).replace("■", "\n").strip()


FULLWIDTH = {code: code + 0xFEE0 for code in range(0x21, 0x7F)}
FULLWIDTH[0x20] = 0x3000


def to_fullwidth_dialogue(text):
    return text.translate(FULLWIDTH)


_eaw = unicodedata.east_asian_width


def widths(text):
    if len(text) == 1:
        return 2 if _eaw(text) in "FAW" else 1
    return sum(2 if _eaw(c) in "FAW" else 1 for c in text)


def win_widths(text):
    # MBAA.exe 0x58B018 maps every ASCII 0x20..0x7E to fullwidth JIS (24px) on the 640px box.
    if len(text) == 1:
        return 2 if (text.isascii() or _eaw(text) in "FAW") else 1
    return sum(2 if (c.isascii() or _eaw(c) in "FAW") else 1 for c in text)


CJK_GAP = re.compile(r"(?<=[\u3000-\u9fff\uff01-\uff0f\uff1a-\uff20\uff3b-\uff40\uff5b-\uff65“”‘’—…♪])\s+(?=[\u3000-\u9fff\uff01-\uff0f\uff1a-\uff20\uff3b-\uff40\uff5b-\uff65“”‘’—…])")


def wrap(value, width, measure=widths):
    value = CJK_GAP.sub("", value.strip())
    # MD/XM consume two bytes per cell. Keep full-width word spaces in that representation.
    value = _WHITESPACE.sub(lambda m: "　" if "　" in m[0] else " ", value)
    return ["".join(line).strip() for line in wrap_glyphs(list(value), width, measure)]


def wrap_glyphs(glyphs, width, measure=widths):
    """Break visible text with the same rules before and after native glyph encoding."""
    glyph_widths = [measure(glyph) for glyph in glyphs]
    if sum(glyph_widths) <= width:
        return [glyphs]

    value = "".join(glyphs)
    offsets = [0]
    advance = {0: 0}
    for glyph, size in zip(glyphs, glyph_widths):
        start = offsets[-1]
        offsets.append(start + len(glyph))
        advance[offsets[-1]] = advance[start] + size
    protected = set()
    for word in UNBREAKABLE.finditer(value):
        begin, end = word.span()
        # A whole word longer than the box must wrap on glyph boundaries.
        # Protecting it can strand a space on a line of its own (scrtest99).
        if begin in advance and end in advance and advance[end] - advance[begin] > width:
            continue
        protected.update(range(begin + 1, end))

    def legal(split):
        position = offsets[split]
        before, after = value[position - 1:position + 1]
        reopening = before in "。！？”" and value.startswith("……", position)
        return (position not in protected and (after not in KINSOKU_START or reopening) and before not in KINSOKU_END
                and not (before == after and before in "—―…")
                and not (after in "—―" and before not in "。！？”"))

    def layout(prefer_clauses):
        lines, start = [], 0
        while start < len(glyphs):
            end, used = start, 0
            while end < len(glyphs):
                used += glyph_widths[end]
                if used > width and end > start:
                    break
                end += 1
            split = end
            if end < len(glyphs):
                look_back = 11 if len(glyphs) - end <= 5 else 6
                split = next((i for i in range(end, start, -1) if legal(i)), end)
                if prefer_clauses:
                    nearby = range(split, max(start, end - look_back), -1)
                    split = next((i for i in nearby if value[offsets[i] - 1] in CLAUSE_END and legal(i)), split)
            lines.append(glyphs[start:split])
            start = split
        return lines or [[]]

    compact = layout(False)
    phrased = layout(True)
    wrapped = phrased if len(phrased) <= len(compact) else compact
    if len(wrapped) >= 2:
        boundary = len(glyphs) - len(wrapped[-1])
        start = boundary - len(wrapped[-2])
        tail_width = sum(glyph_widths[boundary:])
        # Move a few glyphs off the penultimate row when the final row is
        # only a word ending. Keep protected terms and punctuation intact.
        while tail_width < 8 and boundary > start + 1:
            boundary -= 1
            tail_width += glyph_widths[boundary]
            if tail_width >= 8:
                while boundary > start + 1 and not legal(boundary):
                    boundary -= 1
                    tail_width += glyph_widths[boundary]
                if tail_width <= width and legal(boundary) and sum(glyph_widths[start:boundary]) >= 8:
                    wrapped[-2:] = [glyphs[start:boundary], glyphs[boundary:]]
                break
    return wrapped


def wrapped_lines(zh, is_ending=False):
    width = 48 if is_ending else 46
    return [to_fullwidth_dialogue(line) for line in wrap(to_fullwidth_dialogue(zh.strip()), width)]


def encode_lines(lines, encoding):
    encoded_bytes = bytearray()
    for i, line in enumerate(lines):
        payload = encoding.encode(line)
        encoded_bytes.extend(payload)
        if i == len(lines) - 1:
            encoded_bytes.extend(b"\\\r\n")
        else:
            encoded_bytes.extend(b"\r\n")
    return bytes(encoded_bytes)


def wrap_win_quote(value):
    stripped = value.strip()
    if _ELLIPSIS_ONLY.fullmatch(stripped):
        if win_widths(stripped) <= 36:
            return [stripped]
        trail = "。" if stripped.endswith("。") else ""
        dots = len(stripped) - len(trail)
        first = (dots // 2) & ~1
        if first <= 0:
            first = dots
        return ["…" * first, "…" * (dots - first) + trail]
    if _SPEAKER_START.match(value):
        # The game reads a team speaker marker at the start of a physical row.
        turns = _SPEAKER_SPLIT.split(stripped)
        lines = []
        for turn in filter(None, turns):
            authored = [line.strip() for line in turn.splitlines() if line.strip()]
            for line in authored:
                lines.extend(wrap(line, 36, win_widths))
        return lines
    lines = wrap(value, 34, win_widths)
    if len(lines) > 4:
        lines = wrap(value, 36, win_widths)
    return lines


def localize(scripts, units, translations, font):
    units = tuple(units)
    # Check the entire source inventory before encoding even the first page.
    for text in units:
        row = translations.get(text.key, {})
        if "source_hash" in row and row["source_hash"] != text.source_hash:
            raise ValueError(f"source text changed for {text.key}")
        content = row.get("zh")
        if not isinstance(content, str) or not content.strip() or _FORBIDDEN_TEXT.search(content):
            raise ValueError(f"missing translation or unexpected script token in {text.key}")

    replacements = {}
    for text in units:
        content = translations[text.key]["zh"].strip()
        if text.kind == "WIN":
            lines = wrap_win_quote(content)
        else:
            lines = wrapped_lines(content, text.kind == "XM")
            line_limit = max(text.line_limit, 3)
            if len(lines) > line_limit:
                raise ValueError(f"translation exceeds {line_limit} lines in {text.key}")
        separator = _WIN_BREAK if text.kind == "WIN" else b"\r\n"
        replacement = separator.join(font.encode(line) for line in lines)
        replacements.setdefault(text.entry, []).append((text.begin, text.end, replacement))

    # Keep 0007.p story/battle/jpn/*_win.txt 100% pure AACC so Arcade mode stays edition-isolated;
    # multi-edition Versus win quotes (AACC + MBAC + Re-ACT) are compiled into extra/story/battle/vs/.
    return {entry: replace_spans(scripts[entry], spans) for entry, spans in replacements.items()}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    units = list(extract(FilePac(args.archive)))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8") as dest:
        for unit in units:
            print(json.dumps({"key": unit.key, "kind": unit.kind, "ja": clean_japanese(unit.source),
                              "source_hash": unit.source_hash, "voice": unit.voice},
                             ensure_ascii=False), file=dest)
    print(f"{len(units)} units in {len({unit.entry for unit in units})} scripts", Counter(u.kind for u in units))


if __name__ == "__main__":
    main()
