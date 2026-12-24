"""Compile the timed Re-ACT dialogue into the AACC ending script format."""

import argparse
from contextlib import contextmanager
from contextvars import ContextVar
from functools import cache
from hashlib import sha256
from pathlib import Path
from types import MappingProxyType

from asset_io import DATA, MOD, read_json
from build_v2_release import FONTS, FONT_SET, GAME
from catalog import canonical
from latin_text import verify_carriers
from filepac import FilePac
from font_cn import BITMAPS, CARRIER_SLOTS, BitmapFont, MISSING, index
import legacy_stories as legacy
from react_endings import base_ending, timed_ending
from textures import CHINESE_FACE

_sessions = ContextVar("installed_encodings", default=None)


@contextmanager
def encoding_session():
    """Share font and script snapshots across consumers of one build only."""
    token = _sessions.set({})
    try:
        yield
    finally:
        _sessions.reset(token)


def session_value(key, create):
    session = _sessions.get()
    if session is None:
        return create()
    if key not in session:
        session[key] = create()
    return session[key]


def installed_encoding(game=GAME, *, exclude_scripts=(), sources=None):
    game = Path(game).resolve()
    # Script exclusions and sources remain accepted for backward compatibility;
    # the frozen bitmap font set alone determines character codes.
    del exclude_scripts, sources
    key = (_encoding_factory, game)
    return session_value(key, lambda: _encoding_factory(game))


def _encoding_factory(game):
    stock_path = (game / "0004.p").resolve()
    stock = session_value(("filepac", stock_path), lambda: FilePac(stock_path))
    coverage = read_json(MOD / "coverage.json")
    verify_carriers(coverage["compact_latin_codes"], coverage["latin_runs"])
    loc_path = (MOD / coverage["pack_directory"] / "0004.p").resolve()
    localized = session_value(("filepac", loc_path), lambda: FilePac(loc_path))
    fonts = [BitmapFont(stock.read(n)) for n in FONTS]
    font_files = {n: localized.read(n) for n in FONTS}
    installed = [BitmapFont(font_files[n]) for n in FONTS]
    pairs = tuple(zip(fonts, installed, strict=True))
    for name, (old, new) in zip(FONTS, pairs):
        if (old.raw[2:8] != new.raw[2:8] or new.count < old.count
                or any(g != MISSING and (g >= old.count or g != new.table[i])
                       for i, g in enumerate(old.table))):
            raise ValueError(f"{name}: stock glyph identity mismatch")
    # Bind every tile, including unused small glyphs and packed Latin slices.
    hashes = {n: sha256(raw).hexdigest() for n, raw in font_files.items()}
    if sha256(canonical(hashes)).hexdigest()[:20] != FONT_SET:
        raise ValueError("Bitmap raster mismatch in font.fnt / fontl.fnt / fonts.fnt")
    primary = installed[0]
    if primary.group != 2:
        raise ValueError("Expected 4-bit font.fnt")
    face, baseline = primary.render_face(CHINESE_FACE)
    small = installed[2]
    small_face, small_baseline = small.render_face(CHINESE_FACE)

    def tile(font, slot):
        start = BITMAPS + font.table[slot] * font.stride
        return font.raw[start:start + font.stride]

    # Only new, previously vacant slots can carry Chinese characters. Exclude
    # slices of packed Latin runs even if one happens to resemble a glyph.
    reserved = set()
    for field in ("compact_latin_codes", "latin_runs"):
        coverage[field] = MappingProxyType(coverage[field])
        for value in coverage[field].values():
            raw = bytes.fromhex(value)
            reserved.update(raw[i:i + 2] for i in range(0, len(raw), 2))
    custom = {}
    for code, slot in CARRIER_SLOTS:
        if code in reserved or not all(old.table[slot] == MISSING and old.count <= new.table[slot] < new.count
                                       for old, new in pairs):
            continue
        custom.setdefault(tile(primary, slot), []).append(code)

    @cache
    def encode_char(char):
        code = char.encode("cp932", errors="ignore")
        if len(code) == 2 and code[1] not in (0x3C, 0x3E, 0x5C):
            slot = index(code)
            if all(old.table[slot] == new.table[slot] < min(old.count, new.count) for old, new in pairs):
                return code

        # The frozen 4-bit tiles match the original rasterizer exactly (MAE 0).
        # Never substitute a similar-looking glyph or a frequent script byte.
        bitmap = primary.render(char, face, ref_y=baseline)
        matches = custom.get(bitmap, ())
        if len(matches) != 1:
            raise ValueError(f"Expected one exact custom bitmap for {char!r}, found {len(matches)}")
        code, = matches
        if tile(installed[1], index(code)) != bitmap:
            raise ValueError(f"fontl.fnt bitmap mismatch for {char!r} at {code.hex()}")
        if tile(small, index(code)) != small.render(char, small_face, ref_y=small_baseline):
            raise ValueError(f"fonts.fnt bitmap mismatch for {char!r} at {code.hex()}")
        return code

    class Encoding:
        def __init__(self):
            self.font_files = MappingProxyType(font_files)
            self.coverage = MappingProxyType(coverage)

        def encode(self, line):
            return b"".join(map(encode_char, line))

    return Encoding()


def main(output, game=GAME):
    encoding = installed_encoding(game)
    cues = read_json(DATA / "react_ending_zh.json")
    portraits = FilePac(game / "0007.p").entries
    staged = {}
    for stem, actor in legacy.REACT_CHARS.values():
        authored = cues[str(100 + actor)]
        for start, _, speaker, expression, _ in authored:
            if speaker is None:
                if expression is not None:
                    raise ValueError(f"{stem} at tick {start}: an unnamed narrator cannot have an expression")
            elif (type(expression) is not int or
                  f"story/st_face/st_face{speaker:02}_{expression:02}.dds" not in portraits):
                raise ValueError(f"{stem} at tick {start}: missing AACC portrait for {speaker}/{expression}")
        staged[stem] = timed_ending(actor, authored, encoding, base_ending(actor))
    output.mkdir(parents=True, exist_ok=True)
    for stem, data in staged.items():
        path = output / f"{stem}_ending.txt"
        path.write_bytes(data)
    print(f"{len(staged)} scripts, {sum(map(len, cues.values()))} dialogue cues")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--game", type=Path, default=GAME)
    args = parser.parse_args()
    main(args.output, args.game)
