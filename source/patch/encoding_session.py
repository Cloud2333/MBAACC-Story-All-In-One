"""Build-scoped archive, script and frozen Chinese bitmap encoding snapshots."""

from contextlib import contextmanager
from contextvars import ContextVar
from functools import cache
from pathlib import Path
from types import MappingProxyType

from asset_io import MOD, read_json, sha256_bytes
from catalog import canonical
from filepac import PackPool
from font_cn import BITMAPS, CARRIER_SLOTS, BitmapFont, MISSING, index
from latin_text import verify_carriers
from release_inputs import FONTS, FONT_SET, GAME
from textures import CHINESE_FACE

_sessions = ContextVar("installed_encodings", default=None)


@contextmanager
def encoding_session(packs=None):
    """Share font and script snapshots across consumers of one build only."""
    token = _sessions.set({PackPool: PackPool.coerce(packs)})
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


def session_packs(packs=None) -> PackPool:
    """Explicit pools take precedence over the current encoding session."""
    if packs is None:
        return session_value(PackPool, PackPool)
    if isinstance(packs, PackPool):
        return packs
    # Keep a single wrapper for a legacy dictionary passed to multiple consumers.
    return session_value((PackPool, id(packs)), lambda: PackPool(packs))


def installed_encoding(game=GAME, *, exclude_scripts=(), sources=None, packs=None):
    game = Path(game).resolve()
    # Script exclusions and sources remain accepted for backward compatibility;
    # the frozen bitmap font set alone determines character codes.
    del exclude_scripts, sources
    pool = session_packs(packs)
    key = (_encoding_factory, game, pool)
    return session_value(key, lambda: _encoding_factory(game, pool))


def _encoding_factory(game, packs):
    stock = packs.open(game / "0004.p")
    coverage = read_json(MOD / "coverage.json")
    verify_carriers(coverage["compact_latin_codes"], coverage["latin_runs"])
    localized = packs.open(MOD / coverage["pack_directory"] / "0004.p")
    with stock.batch_reader() as read:
        fonts = [BitmapFont(read(n)) for n in FONTS]
    with localized.batch_reader() as read:
        font_files = {n: read(n) for n in FONTS}
    installed = [BitmapFont(font_files[n]) for n in FONTS]
    pairs = tuple(zip(fonts, installed, strict=True))
    for name, (old, new) in zip(FONTS, pairs):
        if (old.raw[2:8] != new.raw[2:8] or new.count < old.count
                or any(g != MISSING and (g >= old.count or g != new.table[i])
                       for i, g in enumerate(old.table))):
            raise ValueError(f"{name}: stock glyph identity mismatch")
    # Bind every tile, including unused small glyphs and packed Latin slices.
    hashes = {n: sha256_bytes(raw) for n, raw in font_files.items()}
    if sha256_bytes(canonical(hashes))[:20] != FONT_SET:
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
