"""Build the native announcer bank overlay from locally supplied PC/PS2 media.

No game files are written. The Steam pack remains the source of all omitted
sounds, including the effect at 093 and non-battle menu sounds at 140+.
"""
from __future__ import annotations

import argparse
from io import BytesIO
import json
import math
from pathlib import Path
from struct import unpack_from
import sys
from tempfile import TemporaryDirectory
import wave

import av
import numpy as np
from scipy.signal import correlate, resample_poly
import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "source/patch"), str(ROOT / "vn_ingame/research")]
from asset_io import default_game_dir, require as check, require_file_set, sha256_bytes, sha256_file
from catalog import atomic_write
from filepac import FilePac
from mb2002_catalog import Pack, iso_files

# --- Constants & Announcer Roster ---

WORK = ROOT / ".build/work/system_voices_v2"
DONORS = ROOT / ".build/donors"
REACT = ROOT / ".build/react_iso/extracted/06.p"
GAME = default_game_dir()
LANGS = ("jpn", "eng", "zh", "kor", "rus", "fra", "spa")
RATE = 22050
# 48..54 and the seven AFS entries are alternate encodes of the SAME cues.
# 59 is shared between all banks. It correlates with Steam 093, not "Draw".
VAG_SLOTS = (75, 77, 78, 79, 80, 81, 86, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99)
VAG = dict(enumerate(VAG_SLOTS, 48))
ADX = VAG_SLOTS[:7]
PC = (75, *range(77, 87), 89, 90, 91)
CUES = {75: "Round", **dict(enumerate("One Two Three Four Five Six Seven Eight Nine".split(), 77)),
        86: "Final Round", 89: "Fight", 90: "K.O.", 91: "Double K.O.", 92: "Perfect",
        94: "Draw", 95: "Time Up", 96: "You Win", 97: "You Lose",
        98: "Arc Drive Finish", 99: "Last Arc Finish"}
# Ordered by MEP, not character number. Verify this against all 84 AFS
# recordings, SLPM's roster and its ten unlock notices on every build.
AFS_IDS = ("18", "01", "02", "03", "05", "06", "08", "00", "17", "22", "20")
BUILTINS = [
    ("default", "オシリスの砂", "Dust of Osiris", "奥西里斯之砂", "오시리스의 모래", "Прах Осириса", "Poussière d'Osiris", "Polvo de Osiris"),
    ("mb2002_warakia", "ワラキアの夜", "Night of Wallachia", "瓦拉齐亚之夜", "왈라키아의 밤", "Ночь Валахии", "Nuit de Valachie", "Noche de Valaquia"),
    ("mbac_wlen", "白レン", "White Len", "白莲", "화이트 렌", "Белая Лен", "Len blanche", "Len blanca"),
    ("mbac_arc", "アルクェイド", "Arcueid", "爱尔奎特", "알퀘이드", "Арквейд", "Arcueid", "Arcueid"),
    ("mbac_ciel", "シエル", "Ciel", "希耶尔", "시엘", "Сиэль", "Ciel", "Ciel"),
    ("mbac_akiha", "遠野秋葉", "Tohno Akiha", "远野秋叶", "토오노 아키하", "Тоно Акиха", "Tohno Akiha", "Tohno Akiha"),
    ("mbac_hisui", "翡翠", "Hisui", "翡翠", "히스이", "Хисуи", "Hisui", "Hisui"),
    ("mbac_kohaku", "琥珀", "Kohaku", "琥珀", "코하쿠", "Кохаку", "Kohaku", "Kohaku"),
    ("mbac_miyako", "有間都古", "Arima Miyako", "有间都古", "아리마 미야코", "Арима Мияко", "Arima Miyako", "Arima Miyako"),
    ("mbac_sion", "シオン", "Sion", "紫苑", "시온", "Сион", "Sion", "Sion"),
    ("mbac_satsuki", "弓塚さつき", "Yumizuka Satsuki", "弓冢五月", "유미즈카 사츠키", "Юмидзука Сацуки", "Yumizuka Satsuki", "Yumizuka Satsuki"),
    ("mbac_aoko", "蒼崎青子", "Aozaki Aoko", "苍崎青子", "아오자키 아오코", "Аодзаки Аоко", "Aozaki Aoko", "Aozaki Aoko"),
    ("mbac_neco", "ネコアルク", "Neco-Arc", "猫姬", "네코알크", "Неко-Арк", "Neco-Arc", "Neco-Arc"),
]


_FADE_IN = np.sin(np.linspace(0, np.pi / 2, RATE * 4 // 1000)) ** 2
_FADE_OUT = _FADE_IN[::-1]


# --- PC & PS2 Archive Decoders ---

def read_range(path, offset, length):
    with path.open("rb") as f:
        f.seek(offset)
        data = f.read(length)
    check(len(data) == length, f"Truncated slice in {path.name}")
    return data


def u32(data, pos):
    return unpack_from("<I", data, pos)[0]


def pc_bank(path):
    pack = Pack(path)
    return {i: sf.read(BytesIO(pack.read(pack.entries[f"{i:03}.WAV"]))) for i in PC + (93,)}


def ps2_files(path):
    """Read only the SOU directory and SE.AFS inside the CVM's inner ISO9660."""
    index = iso_files(path)
    elf = read_range(path, *index["SLPM_664.38"])
    check(sha256_bytes(elf) == "cee5e46997b4a424c9505be79d879ab6f99c3478617b48f4200fff28cde84846",
          "Unexpected SLPM_664.38")
    base = index["MEPROFS.CVM"][0] + 0x1800
    sector = 2048
    pvd = read_range(path, base + 16 * sector, sector)
    check(pvd.startswith(b"\1CD001\1"), "Invalid CVM volume")

    def directory(record):
        data = read_range(path, base + u32(record, 2)*sector, u32(record, 10))
        entries = {}
        pos = 0
        while pos < len(data):
            length = data[pos]
            if not length:
                pos = (pos // sector + 1)*sector
                continue
            item = data[pos:pos+length]
            check(len(item) == length and length >= 34 and 33 + item[32] <= length,
                  "Invalid CVM directory entry")
            name = item[33:33+item[32]].split(b";")[0]
            entries[name.decode("ascii")] = item
            pos += length
        return entries

    root = directory(pvd[156:])
    entries = directory(root["SOU"])
    entries["SE.AFS"] = root["SE.AFS"]

    def get(name):
        record = entries[name]
        return read_range(path, base + u32(record, 2)*sector, u32(record, 10))

    return elf, get


def decode_adx(raw):
    """Use libavcodec's CRI decoder. Drop the final padded block by sample count."""
    check(raw[:8] == b"\x80\0\0\x24\x03\x12\x04\x01", "Unexpected ADX format")
    rate, length = unpack_from(">II", raw, 8)
    with av.open(BytesIO(raw), format="adx") as stream:
        frames = [f.to_ndarray()[0] for f in stream.decode(audio=0)]
    pcm = np.concatenate(frames)
    check(rate == 24000 and length <= len(pcm) < length+32, "Unexpected ADX sample count")
    return pcm[:length].astype(np.float64)/32768, rate


def adx_bank(afs):
    check(len(afs) >= 8 and afs[:4] == b"AFS\0", "Not an AFS")
    count = u32(afs, 4)
    check(12 + 8*count <= len(afs), "Truncated AFS table")
    names = u32(afs, 8 + 8*count)
    check(names + 48*count <= len(afs), "Truncated AFS names")
    result = {}
    for i in range(count):
        pos = names + 48*i
        name = afs[pos:pos+32].split(b"\0")[0].decode("ascii")
        if name.startswith("SE_"):
            start, size = unpack_from("<II", afs, 8+8*i)
            check(size > 0 and start + size <= len(afs), f"Invalid AFS entry: {name}")
            result[name] = decode_adx(afs[start:start+size])
    return {code: {s: result[f"SE_{code}_{s:03}.adx"] for s in ADX} for code in AFS_IDS + ("df",)}


def spu2(raw):
    """PS2 16-byte frames, low nibble first, persistent two-sample predictor."""
    coefficients = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
    prev = older = 0
    pcm = []
    for pos in range(0, len(raw), 16):
        header, flags = raw[pos:pos+2]
        if flags == 7:  # silent end marker, never synthesize its filler
            break
        filter_idx = header >> 4
        check(filter_idx < len(coefficients), "Invalid SPU2 filter")
        a, b = coefficients[filter_idx]
        shift = header & 15
        check(shift <= 12, "Invalid SPU2 shift")
        for byte in raw[pos+2:pos+16]:
            for n in (byte & 15, byte >> 4):
                residual = ((n - 16 if n >= 8 else n) << 12) >> shift
                value = residual + ((a*prev + b*older + 32) >> 6)
                prev, older = max(-32768, min(32767, value)), prev
                pcm.append(prev)
        if flags & 1:
            break
    return np.asarray(pcm, dtype=np.float64)/32768


def mep_bank(get, index):
    name = f"MEP{index:02}"
    hd, bd, sq = [get(f"{name}.{ext}") for ext in ("HD", "BD", "SQ")]
    check(hd[:8] == b"IECSsreV" and u32(hd, 0x20) == len(bd), f"{name} header")
    base = u32(hd, 0x30)
    check(hd[base:base+8] == b"IECSigaV" and u32(hd, base+12) == 68, f"{name} Vagi")
    check(sha256_bytes(sq) == "43d4346385d97e965dec53f1f0d54783b56a2192b434fe340ed94ff49fa10e43",
          f"{name} sequence changed")
    records = [unpack_from("<IH", hd, base+u32(hd, base+16+i*4)) for i in range(69)]
    result = {}
    for i, s in VAG.items():
        # Sequence event selects the corresponding key, HD split selects Vagi i.
        event = 0x30 + u32(sq, 0x64 + 4*i) + 16
        check(sq[event:event+4] == bytes([0, 0x90, 0, i]) and
              u32(hd, 0x3c4+50*i) & 0xffff == i, f"{name} key {i}")
        start, rate = records[i]
        stop = records[i+1][0]
        # Neco-Arc's Double KO and both finish calls use half-rate frames.
        expected = 12000 if index == 10 and i in (57, 64, 65) else 24000
        check(rate == expected and 0 <= start < stop <= len(bd) and (stop-start) % 16 == 0, name)
        result[s] = spu2(bd[start:stop]), rate
    return result


# --- Waveform Pairing & Audio Rendering ---

def mono(clip, target=RATE):
    x, rate = clip
    if x.ndim == 2:
        x = x.mean(axis=1)
    if target != rate:
        divisor = math.gcd(rate, target)
        x = resample_poly(x, target//divisor, rate//divisor)
    return x


def similarity(a, b):
    x, y = mono(a, 24000), mono(b, 24000)
    denom = math.sqrt(float(np.sum(x*x)) * float(np.sum(y*y)))
    check(denom > 0, "Silent audio clip in similarity check")
    return float(correlate(x, y, method="fft").max() / denom)


def _prepare_adx(adx):
    prepared = []
    for k, clips in adx.items():
        for n, clip in clips.items():
            y = mono(clip, 24000)
            y_sq = float(np.sum(y * y))
            check(y_sq > 0, f"{k}/{n}: silent ADX clip")
            prepared.append((k, n, y, y_sq))
    return prepared


def prove_pairing(bank, adx, code, *, _adx_prepared=None):
    # Blind search across all characters AND cue numbers, not only same-ID comparisons.
    prepared = _prepare_adx(adx) if _adx_prepared is None else _adx_prepared
    evidence = {}
    for s in ADX:
        x = mono(bank[s], 24000)
        x_sq = float(np.sum(x * x))
        check(x_sq > 0, f"{code}/{s}: silent clip")
        scores = sorted(
            ((float(correlate(x, y, method="fft").max() / math.sqrt(x_sq * y_sq)), k, n)
             for k, n, y, y_sq in prepared),
            reverse=True,
        )
        score, match, cue = scores[0]
        check((match, cue) == (code, s) and score > .94 and score-scores[1][0] > .1,
              f"{code}/{s}: ambiguous waveform {scores[:2]}")
        evidence[s] = [round(score, 5), round(scores[1][0], 5)]
    return evidence


def rms(x):
    return math.sqrt(np.mean(x*x))


def render(clip, target):
    x = mono(clip)
    # Retain an uncompressed center. Round off peaks above -2.7 dBFS smoothly,
    # leaving 0.45 dB headroom. Limit gain on e.g. the quieter 2002 numerals.
    level = rms(x)
    check(len(x) > RATE//10 and level > .005, "Empty or silent source")
    x = x * min(4, target / level)
    peaks = np.abs(x) > .735
    x[peaks] = np.sign(x[peaks])*(.735+.215*np.tanh((np.abs(x[peaks])-.735)/.215))
    x[:len(_FADE_IN)] *= _FADE_IN
    x[-len(_FADE_OUT):] *= _FADE_OUT
    stream = BytesIO()
    with wave.open(stream, "wb") as w:
        w.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        w.writeframes(np.rint(x*32768).astype("<i2").tobytes())
    return stream.getvalue()


def verify(data, target):
    with wave.open(BytesIO(data)) as w:
        check(w.getparams()[:3] == (1, 2, RATE) and w.getcomptype() == "NONE", "Invalid PCM")
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float)/32768
        check(len(x) == w.getnframes() and len(x) > RATE//10 and not x[0] and not x[-1], "Bad edges")
        peak = float(np.max(np.abs(x)))
        level = rms(x)
        check(0 < peak < .951 and .42*target < level <= target*1.01, "Bad levels")
    return {"frames": len(x), "peak": round(peak, 6), "rms": round(level, 6)}


# --- User Guide & Staging Pipeline ---

def guide():
    return """MBAACC_CN\\Voices\\<FolderName>\\
01.wav / 01.ogg    PCM WAV > Ogg Vorbis    ≤ 8 MiB • ≤ 15 s
01–09 = 1–9        Preview / 试听    11 → 01 → 02 … 20

日本語
設定を開き直し、左右キーでフォルダー名を選ぶと試聴できます。
01～09 は「Round 1」などのセリフを丸ごと 1 ファイルに。ない番号は標準音声で再生します。

English
Reopen Options and use Left/Right to select and preview a folder.
For 01–09, record the full call in one file per round. Missing numbers use the original voice.

简体中文
每套语音放在单独的文件夹里。重新打开设置，按左右键选择文件夹并试听。
01–09 每回合一个文件，录入整句（如“第一回合”）。缺少的编号使用原声。

한국어
설정을 다시 열고 좌우 키로 폴더를 선택하면 미리 들을 수 있습니다.
01–09는 라운드마다 전체 대사를 한 파일에 담으세요. 빠진 번호는 기본 음성으로 재생됩니다.

Русский
Снова откройте настройки. Стрелками влево и вправо выберите папку, чтобы прослушать голос.
Для 01–09 запишите каждую фразу целиком в отдельный файл. Пропущенные номера звучат как в оригинале.

Français
Rouvrez le menu des options, puis choisissez un dossier avec les flèches gauche et droite pour écouter un extrait.
Pour les numéros 01 à 09, enregistrez l'annonce complète de chaque manche dans un fichier séparé. Si un fichier manque, le jeu utilise la voix d'origine.

Español
Vuelve a abrir el menú de opciones y usa las flechas izquierda y derecha para elegir una carpeta y escuchar una muestra.
Del 01 al 09, graba el anuncio completo de cada ronda en un archivo aparte. Si falta un archivo, el juego usa la voz original.

01  Round 1
02  Round 2
03  Round 3
04  Round 4
05  Round 5
06  Round 6
07  Round 7
08  Round 8
09  Round 9
10  Final Round
11  Fight
12  K.O.
13  Double K.O.
14  Perfect
15  Draw
16  Time Up
17  You Win
18  You Lose
19  Arc Drive Finish
20  Last Arc Finish
"""


def document(obj):
    return (json.dumps(obj, indent=2, ensure_ascii=False) + "\n").encode()


def pc_banks(scratch):
    mb_path = DONORS / "mb2002_data01.p"
    if not mb_path.is_file():
        image = DONORS / "mb2002_win.iso"
        mb_path = scratch / "mb2002_data01.p"
        mb_path.write_bytes(read_range(image, *iso_files(image)["MELTYB~1/DATA01.P"]))
    for path, pin in ((mb_path, "ff13844ef10cc9e1567c2b418af927b755e721db6522e53866b74de52382973b"),
                      (REACT, "37bdaebb296946d1980714179af257151c6c320b863a15910ba8780c8b300231")):
        check(sha256_file(path) == pin, f"Unaudited {path.name}")

    return pc_bank(mb_path), pc_bank(REACT)


def main(game, *, verify_only=False):
    # ISO-only installations may need to extract DATA01.P for Pack; keep it out of WORK.
    if not verify_only:
        WORK.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as scratch:
        mb, react = pc_banks(Path(scratch))

    sounds = FilePac(game / "0005.p")
    with sounds.batch_reader() as read:
        stock = {i: read(name) for i in range(75, 155)
                 if (name := f"se/normal_se/se{i:03}.wav") in sounds.entries}
    check(sha256_bytes(b"".join(stock.values())) ==
          "fa94497508f5555a5abb00e27f4d81e205f3bfbe93c16078f757479a93c9d0a9", "Unknown Steam sounds")
    target = float(np.median([rms(mono(sf.read(BytesIO(raw)))) for raw in stock.values()]))
    elf, get = ps2_files(DONORS / "mbac_ps2.iso")
    check(sha256_bytes(b"".join(get(f"MEP{i:02}.{ext}") for i in range(11) for ext in ("HD", "BD")))
          == "72ebbd6873429dc11bf55ed46f93c8ffabd85b70b168f971951a25a02d30b73a", "Unaudited PS2 banks")
    adx = adx_bank(get("SE.AFS"))
    adx_prepared = _prepare_adx(adx)

    def jp(va):
        # ELF PT_LOAD maps file 0x80 to virtual 0x100000.
        return elf[va-0xfff80:].split(b"\0", 1)[0].decode("cp932")

    evidence = {"vagi_to_steam": VAG, "pc_identity_slots": PC, "shared_effect": 93,
                "correlation_units": "[best, next best] normalized cross-correlation vs 84 ADX clips",
                "Re-ACT_vs_SE_df": prove_pairing(react, adx, "df", _adx_prepared=adx_prepared), "banks": []}
    # Only the 14 confirmed PC calls have the same meaning across the ports.
    # 076/087/088 ("Zero", "Ready", "Go") have no Steam counterpart.
    # MB2002 094 and 096 are byte-identical, not Steam's Draw and You Win.
    sources = [{}, {s: (f"DATA01.P/{s:03}.WAV", mb[s]) for s in PC}]
    for index, code in enumerate(AFS_IDS):
        bank = mep_bank(get, index)
        name = jp(0x2d1602 + int(code)*34)
        notice = jp(0x2e6b80 + (index-1)*48) if index else ""
        check(name == (BUILTINS[index+2][1] if index else "レン"), f"Roster mismatch: {code}")
        evidence["banks"].append({"mep": index, "afs_id": code, "roster": name, "unlock": notice,
                                  "matches": prove_pairing(bank, adx, code, _adx_prepared=adx_prepared)})
        # The default PS2 bank correlates with SE_18 (roster LEN), not SE_df.
        # White Len is the requested legacy preset, mixing the Re-ACT take of
        # the count-in (SE_df), missing digits 6..9 and the PS2 result calls.
        chosen = "df" if index == 0 else code
        clips = {s: (f"MEP{index:02}/Vagi[{i}]", bank[s]) for i, s in VAG.items() if i >= 55 and s != 93}
        clips.update({s: (f"SE.AFS/SE_{chosen}_{s:03}.adx", adx[chosen][s]) for s in ADX})
        if not index:
            for s in range(82, 86):
                clips[s] = (f"06.p/{s:03}.WAV", react[s])
            scores = [similarity(bank[93], clip) for clip in (mb[93], react[93], sf.read(BytesIO(stock[93])))]
            check(min(scores) > .95, "Expected shared effect at 093")
            evidence["effect_093_correlations"] = [round(t, 5) for t in scores]
        sources.append(clips)

    files = []
    packs = []

    def emit(key, data):
        path = WORK / key
        if not verify_only:
            atomic_write(path, data)
        check(path.read_bytes() == data, f"Stale output: {key}")

    def publish(leaf, data):
        key = "common/base/voices/" + leaf
        emit(key, data)
        row = dict(rel_path=key, bytes=len(data), sha256=sha256_bytes(data), encoding="binary",
                   allowed_modes=["base"], route_keys=["voices/" + leaf.lower()])
        files.append(row)
        return row

    for index, ((pack_id, *labels), clips) in enumerate(zip(BUILTINS, sources)):
        slots = sorted(clips)
        check(set(slots) <= CUES.keys(), pack_id)
        packs.append(dict(index=index, id=pack_id, labels=dict(zip(LANGS, labels, strict=True)), preview_slot=89,
                          slots=slots, stock_slots=sorted(CUES.keys() - set(slots))))
        for slot in slots:
            source, clip = clips[slot]
            data = render(clip, target)
            row = publish(f"{pack_id}/se{slot:03}.wav", data)
            row.update(source=source, slot=slot, **verify(data, target))
        print(f"{pack_id}: {len(clips)}")
    check(len(packs) == 13 and len(files) == 205, "Incorrect inventory")
    publish("voices_manifest.json", document(dict(schema=2, packs=packs, slot_guide=CUES,
                                                  stock_effects=sorted(stock.keys()-CUES.keys()))))
    publish("README_VOICES.txt", guide().encode("utf-8-sig"))
    require_file_set(WORK, {r["rel_path"] for r in files},
                     "Untracked asset in system voice staging area", "common")
    manifest = document(dict(schema=2, asset_count=len(files), target_rms=round(target, 6),
                             audit=evidence, files=files))
    emit("system_voices_v2_manifest.json", manifest)
    print(f"{len(files)} assets, {sum(r['bytes'] for r in files)} bytes; SHA256 {sha256_bytes(manifest)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME)
    parser.add_argument("--verify-only", action="store_true", help="Compare all generated bytes without updating staging")
    args = parser.parse_args()
    main(args.game, verify_only=args.verify_only)
