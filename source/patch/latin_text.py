"""Display translated Latin and digits at half width in both text renderers."""

import re
import struct
import json
from collections.abc import Mapping
from functools import cache, lru_cache
from hashlib import sha256
from math import ceil
from types import MappingProxyType

from PIL import Image, ImageDraw, ImageFont

from catalog import canonical, require
from font_cn import (BITMAPS, CARRIER_SLOTS, DIALOGUE_WEIGHT, MISSING, TABLE_WORDS,
                     BitmapFont, available_carriers, index, pack_pixels)
from story import (CLAUSE_END, KINSOKU_END, KINSOKU_START, UNBREAKABLE,
                   replace_spans, scan, wrap_glyphs)


LETTERS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'
WIDTH_MAP = {ord(char) + 0xFEE0: char for char in LETTERS}
LATIN_PUNCT = ".+-/%_&@#:'"
INNER_PUNCT = re.compile(r'(?<=[A-Za-z0-9])[．＋－／％＿＆＠＃](?=[A-Za-z0-9])')
SPEAKER_MARKERS = tuple(c.encode("cp932") for c in "①②③④⑤")
MOVE = re.compile(rb"^[ \t]*Name[ \t]*=[ \t]*(.+)$", re.I)


def narrow_latin(text):
    text = text.translate(WIDTH_MAP)
    return INNER_PUNCT.sub(lambda match: chr(ord(match[0]) - 0xFEE0), text)


def encoded_units(raw):
    offset = 0
    while offset < len(raw):
        lead = raw[offset]
        length = 2 if 0x81 <= lead <= 0x9f or 0xe0 <= lead <= 0xfc else 1
        yield raw[offset:offset + length]
        offset += length


WORD_FILES = ("mbac_zh", "react_zh", "react_wins", "react_ending_zh", "story_corrections", "story_lore_review")


@lru_cache(maxsize=2)
def _word_spaces(paths, versions):
    """Share the immutable dictionary only while all source versions match."""
    phrases = {}
    phrase_pattern = re.compile(r'[A-Za-z0-9]+(?:[ \u3000]+[A-Za-z0-9]+)+')

    def collect(value):
        if isinstance(value, str):
            for phrase in phrase_pattern.findall(narrow_latin(value)):
                words = ' '.join(phrase.split())
                if any(c.isalpha() for c in words):
                    phrases.setdefault(words.replace(' ', ''), set()).add(words)
        elif isinstance(value, dict):
            for item in value.values():
                collect(item)
        elif isinstance(value, list):
            for item in value:
                collect(item)
    for path in paths[:-1]:
        collect(json.loads(path.read_bytes()))
    for line in paths[-1].read_text(encoding='utf8').splitlines():
        if line.strip():
            collect(json.loads(line)['zh'])
    return MappingProxyType({key: next(iter(values)) for key, values in phrases.items() if len(values) == 1})


# A font hash fixes glyph pixels but cannot identify the string assigned to each tile.
LATIN_CARRIERS_SHA256 = "661c14845f7a014afa2019d358dc2fe5f61f872857920588395ded2cf4f73cb9"


def verify_carriers(cells, runs):
    require(isinstance(cells, Mapping) and isinstance(runs, Mapping), "Invalid Latin carrier dictionaries")
    mappings = {"compact_latin_codes": dict(cells), "latin_runs": dict(runs)}
    require(sha256(canonical(mappings)).hexdigest() == LATIN_CARRIERS_SHA256,
            "Unapproved Latin carrier mapping")


class DialogueLatin:
    """Lay out a run at the face's natural advances, then slice it for the native bitmap reader."""

    def __init__(self, font_files, previous, runs, face_path, *, rebuild=False):
        verify_carriers(previous, runs)
        # The archival builder rasterizes new fonts from scratch. Do not decode
        # already-packed runs from the old atlas in this one mode.
        if rebuild:
            previous, runs = {}, {}
        self.fonts = {key: BitmapFont(data) for key, data in font_files.items()}
        self.previous = {cell: bytes.fromhex(code) for cell, code in (previous or {}).items()}
        self.unpack = {code: cell.encode('ascii') for cell, code in self.previous.items()}
        self.free = available_carriers(self.fonts.values())
        self.alnum = {chr(ord(char) + 0xFEE0).encode('cp932'): char for char in LETTERS}
        self.alnum.update({char.encode('ascii'): char for char in LETTERS})
        self.punctuation = {chr(ord(char) + 0xFEE0).encode('cp932'): char for char in LATIN_PUNCT}
        self.punctuation.update({char.encode('ascii'): char for char in LATIN_PUNCT})
        self.punctuation.update({b' ': ' ', b'\x81\x40': ' '})
        self.face = ImageFont.truetype(str(face_path), 100)
        self.face.set_variation_by_axes([DIALOGUE_WEIGHT])
        self.runs = {text: bytes.fromhex(raw) for text, raw in runs.items()}
        self.new_runs = {}
        self.word_spaces = {}
        self.face_path = face_path
        self.wrap_chars = None
        for text, raw in self.runs.items():
            self.register_run(text, raw)

    def encode(self, raw):
        # Old reflows can leave an odd letter between two packed pairs. Expand before
        # pairing again or its unused half cell will remain in the middle of the word.
        units = list(encoded_units(b''.join(self.unpack.get(unit, unit) for unit in encoded_units(raw))))
        result = bytearray()
        current = 0
        while current < len(units):
            if units[current] not in self.alnum:
                result.extend(units[current])
                current += 1
                continue
            end = current + 1
            while end < len(units):
                if units[end] in self.alnum:
                    end += 1
                elif (units[end] in self.punctuation and end + 1 < len(units) and units[end + 1] in self.alnum):
                    end += 2
                else:
                    break
            text = ''.join(self.alnum.get(code) or self.punctuation[code] for code in units[current:end])
            result.extend(self.pack_text(text))
            current = end
        return bytes(result)

    def cell_codes(self):
        return {cell: code.hex() for cell, code in self.previous.items()}

    def register_run(self, text, raw):
        # Input to the next build may already be packed. Decode the complete run
        # once, including when a glyph's ink straddles the boundary of two tiles.
        for i, code in enumerate(encoded_units(raw)):
            self.unpack[code] = text.encode('ascii') if i == 0 else b''

    def pack_text(self, text):
        text = self.word_spaces.get(text, text)
        if text not in self.runs:
            left, _, right, _ = self.face.getbbox(text, anchor='ls')
            advance = max(self.face.getlength(text), right) - min(0, left)
            count = max(1, ceil((advance + 2) / 96))
            codes = b''.join(next(self.free) for _ in range(count))
            self.runs[text] = self.new_runs[text] = codes
            self.register_run(text, codes)
        return self.runs[text]

    def load_word_spaces(self, source):
        """Recover authored word spaces from older packs whose CJK reflow removed them."""
        paths = (*(source / (name + ".json") for name in WORD_FILES), source / "story_reviewed.jsonl")
        versions = tuple((st.st_mtime_ns, st.st_size) for st in (path.stat() for path in paths))
        self.word_spaces = _word_spaces(paths, versions)

    def wrap_characters(self):
        # Chinese carriers have no useful CP932 spelling. Recover the characters
        # used by the line-break dictionary from the installed dialogue font.
        font = self.fonts['font.fnt']
        face = ImageFont.truetype(str(self.face_path), 90)
        face.set_variation_by_axes([DIALOGUE_WEIGHT])
        box = face.getbbox('国')
        y = (font.height * 4 - box[1] - box[3]) // 2
        chars = set(re.findall(r'[\u4e00-\u9fff]', UNBREAKABLE.pattern))
        chars.update(c for c in CLAUSE_END | KINSOKU_END | KINSOKU_START if not c.isascii())
        chars.update('—―…')
        bitmaps = {font.render(c, face, ref_y=y): c for c in sorted(chars)}
        mapping = {}
        for code, slot in CARRIER_SLOTS:
            glyph = font.table[slot]
            if glyph != MISSING:
                offset = BITMAPS + glyph * font.stride
                c = bitmaps.get(font.raw[offset:offset + font.stride])
                if c is not None:
                    mapping[code] = c
        return mapping

    def move_script(self, raw):
        return b"".join(
            (line[:match.start(1)] + self.encode(match[1]) + line[match.end(1):])
            if (match := MOVE.match(line.rstrip(b"\r\n"))) else line
            for line in raw.splitlines(keepends=True)
        )

    def script(self, name, raw):
        changes = []
        for item in scan(name, raw):
            sep = '■'.encode('cp932') if item.kind == 'WIN' else b'\r\n'
            body = raw[item.begin:item.end]
            original = body.split(sep)
            rows = [self.encode(row) for row in original]
            if rows == original:
                continue
            limit = {'MD': 23, 'XM': 24, 'WIN': 18}[item.kind]
            joined = b''.join(rows)
            if any(len(row) > 2 * limit for row in rows):
                # A split tile has no independent meaning. Wrap whole English runs
                # and keep native speaker changes on their authored lines.
                groups = rows if any(marker in joined for marker in SPEAKER_MARKERS) else [joined]
                if self.wrap_chars is None:
                    self.wrap_chars = self.wrap_characters()
                rows = []
                for group in groups:
                    units = list(encoded_units(self.encode(group)))
                    tokens, sizes, values = [], {}, []
                    i = 0
                    while i < len(units):
                        cell = units[i]
                        spelled = self.unpack.get(cell)
                        if spelled and self.runs.get(spelled.decode('ascii'), b'').startswith(cell):
                            token = spelled.decode('ascii')
                            data = self.runs[token]
                            assert b''.join(units[i:i+len(data)//2]) == data
                            i += len(data)//2
                            if len(data) > 2 * limit:
                                # A single serial number can be longer than the box.
                                # Start the next line on a character boundary.
                                start = 0
                                while start < len(token):
                                    end = start + 1
                                    while end < len(token) and self.face.getlength(token[start:end+1]) + 3 <= limit * 96:
                                        end += 1
                                    part = token[start:end]
                                    encoded = self.pack_text(part)
                                    values.append(encoded)
                                    sizes[part] = len(encoded)
                                    tokens.append(part)
                                    start = end
                                continue
                        else:
                            token = self.wrap_chars.get(cell) or cell.decode('cp932', errors='surrogateescape')
                            data = cell
                            i += 1
                        # Use original bytes for glyphs with multiple CP932 encodings.
                        tokens.append(token)
                        sizes[token] = len(data)
                        values.append(data)
                    lines = wrap_glyphs(tokens, limit * 2, sizes.__getitem__)
                    start = 0
                    for line in lines:
                        rows.append(b''.join(values[start:start + len(line)]))
                        start += len(line)
            updated = sep.join(rows)
            if updated != body:
                changes.append((item.begin, item.end, updated))
        return replace_spans(raw, changes)

    def fonts_with_latin(self):
        result = {}
        runs = [(text, list(encoded_units(raw))) for text, raw in self.new_runs.items()]
        for name, font in self.fonts.items():
            table = font.table.copy()
            bitmaps = bytearray(font.raw[BITMAPS:])
            for text, codes in runs:
                width = font.width * len(codes)
                if font.group == 8:
                    strip = small_run(text, width)
                else:
                    strip = Image.new('L', (4 * width, 120))
                    left, _, right, _ = self.face.getbbox(text, anchor='ls')
                    x = (strip.width - (right - left)) // 2 - left
                    baseline = 83
                    ImageDraw.Draw(strip).text((x, baseline), text, font=self.face, anchor='ls', fill=255)
                    # Keep the common baseline, fitting the descenders into the
                    # space below it without narrowing the glyph outlines.
                    canvas = strip.crop((0, 0, strip.width, 4 * font.height))
                    tail = strip.crop((0, baseline, strip.width, baseline + 26))
                    canvas.paste(tail.resize((strip.width, canvas.height-baseline),
                                             Image.Resampling.LANCZOS), (0, baseline))
                    strip = canvas.resize((width, font.height), Image.Resampling.LANCZOS)
                for i, code in enumerate(codes):
                    table[index(code)] = len(bitmaps) // font.stride
                    tile = strip.crop((i * font.width, 0, (i+1) * font.width, font.height))
                    if font.group == 8:
                        bitmaps.extend(tile.convert('1', dither=Image.Dither.NONE).tobytes())
                    else:
                        pixels = list(tile.getdata())
                        bitmaps.extend(((a + 8) // 17) << 4 | ((b + 8) // 17)
                                       for a, b in zip(pixels[::2], pixels[1::2]))
            result[name] = (struct.pack('<3H2B', len(bitmaps) // font.stride, font.width, font.height,
                                        font.group, font.shades) + struct.pack(f'<{TABLE_WORDS}H', *table) + bitmaps)
        return result


# Three columns of ink and a one-pixel gutter per character in the 8x8 monochrome font.
# A fourth row bit would occupy the gutter and join consecutive letters.
_SMALL_ROWS = {
    'A':'25755','B':'65656','C':'34443','D':'65556','E':'74647','F':'74644',
    'G':'34553','H':'55755','I':'72227','J':'11152','K':'55655','L':'44447',
    'M':'57755','N':'57775','O':'25552','P':'65644','Q':'25573','R':'65655',
    'S':'34216','T':'72222','U':'55553','V':'55552','W':'55775','X':'55255',
    'Y':'55222','Z':'71247',
    'a':'03535','b':'44656','c':'00343','d':'11353','e':'02563','f':'32622',
    'g':'03531','h':'44655','i':'20223','j':'10115','k':'44565','l':'62223',
    'm':'00575','n':'00655','o':'00252','p':'00656','q':'00353','r':'00644',
    's':'00327','t':'27223','u':'00553','v':'00552','w':'00577','x':'00525',
    'y':'00553','z':'00727',
    '0':'25752','1':'26227','2':'61247','3':'61216','4':'55711','5':'74616',
    '6':'34652','7':'71122','8':'25252','9':'25316',
    '.':'00002', '+':'00272', '-':'00070', '/':'11244', '%':'51245', '_':'00007',
    '&':'24653','@':'25743','#':'57575', ':':'02020', "'":'22000',' ':'00000',
}


@cache
def _small_glyph(char):
    glyph = Image.new('L', (3, 8))
    for y, row in enumerate(_SMALL_ROWS[char], 1):
        for x in range(3):
            if int(row) & (4 >> x):
                glyph.putpixel((x, y), 255)
    if char in 'gpqy':
        for x in ([0] if char == 'p' else [2] if char == 'q' else [0, 1]):
            glyph.putpixel((x, 6), 255)
    left, _, right, _ = glyph.getbbox()
    return glyph.crop((left, 0, right, 8))


def small_run(text, width):
    strip = Image.new('L', (4 * len(text), 8))
    cursor = 0
    for char in text:
        if char == ' ':
            cursor += 2
            continue
        glyph = _small_glyph(char)
        strip.paste(glyph, (cursor, 0))
        cursor += glyph.width + 1
    strip = strip.crop((0, 0, max(1, cursor - 1), 8))
    if strip.width > width:
        strip = strip.resize((width, 8), Image.Resampling.NEAREST)
    centered = Image.new('L', (width, 8))
    centered.paste(strip, ((width - strip.width) // 2, 0))
    return centered


def render_cell(letters, font, face, cap_top, cap_height):
    scale = 4
    half = font.width * scale // 2
    height = font.height * scale
    cell = Image.new('L', (2 * half, height))
    latin_bottom = face.getbbox('H')[3]
    for pos, char in enumerate(letters):
        if char == ' ':
            continue
        left, top, right, bottom = face.getbbox(char)
        if right <= left or bottom <= top:
            continue
        mask = Image.new('L', (right - left, bottom - top))
        ImageDraw.Draw(mask).text((-left, -top), char, font=face, fill=255)
        if char in LETTERS and (char.isupper() or char.isdigit()):
            top = cap_top
            glyph_height = cap_height
        else:
            top += cap_top + cap_height - latin_bottom
            glyph_height = mask.height
        mask = mask.resize((min(half, mask.width), glyph_height), Image.Resampling.LANCZOS)
        top = max(0, min(height - mask.height, top))
        cell.paste(mask, (pos * half + (half - mask.width) // 2, top))
    pixels = list(cell.resize((font.width, font.height), Image.Resampling.LANCZOS).getdata())
    return pack_pixels(pixels, font.group)
