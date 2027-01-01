"""Build isolated localized MBAACC command and legacy artwork.

Run with python -B tools/builders/i18n_art/art_apm_vs_eboss_legacy.py
--moves-dir accepts a content root, a single locale or its base directory.
Incomplete move banks produce unregistered samples, never partial game routes.
The native lookup keys are recorded independently of the release paths.
"""
from __future__ import annotations

import argparse
from collections import Counter
from functools import lru_cache
import json
import math
import os
from pathlib import Path
import re
import sys
from types import SimpleNamespace
import unicodedata

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "source"
CONTENT = SOURCE / "content"
OUTPUT = ROOT / ".build/work/i18n_5lang_art/apm_vs_eboss_legacy"
sys.path[:0] = [str(SOURCE / "patch"), str(ROOT / "tools/builders")]

import cv2
from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from asset_io import default_game_dir, require, sha256_bytes as digest, sha256_file, unique_pairs
from build_jpn_extra_art import STAGES_JP, MBAC_MAP_CN_JP
import command_textures as ct
import ex_cutscene_texture as ex
from filepac import FilePac
import prepare_eboss_assets as bosses
from i18n_art import art_base_fonts_ui as base_ui
from preview_text import ALIASES
from textures import encoded, opening
import ui_textures as ui

HOST = {"kor": "jpn", "rus": "eng", "fra": "eng", "spa": "eng"}
FONTS = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
BOLD = {"kor": "malgunbd", "rus": "arialbd", "fra": "arialbd", "spa": "arialbd"}
PREVIEW = {"kor": "malgunbd", "rus": "calibrib", "fra": "calibrib", "spa": "calibrib"}
VS = "grp/vsdemo_aa/vs_command/"
CSS = "grp/c_sel_aa/"
MAP = "grp/nextstage_aa/c_name/"
STORY = "story/st_name/"
CNAME = "grp/command/com_cname/"

# --- Static localization tables ---

STAGES = {
    11: {"kor": "전파 이상 공간", "rus": "Зона радиопомех", "fra": "Ondes brouillées", "spa": "Interferencias"},
    14: {"kor": "전파 이상 공간 이면 (G 아키하)", "rus": "Изнанка зоны помех (G-Акиха)", "fra": "Signal perdu (G-Akiha)", "spa": "Sin señal (G-Akiha)"},
    15: {"kor": "토오노 저택 로비의 폐허", "rus": "Руины холла особняка Тоно", "fra": "Hall des Tohno en ruines", "spa": "Salón Tohno en ruinas"},
    33: {"kor": "G의 식탁 (MBAC)", "rus": "Стол G (MBAC)", "fra": "À la table de G (MBAC)", "spa": "La mesa de G (MBAC)"},
    55: {"kor": "살인고찰 / 외전", "rus": "Исследование убийства / Вне цикла", "fra": "Étude du meurtre / Hors-série", "spa": "Estudio del asesinato / Extra"},
    57: {"kor": "G의 식탁 (1)", "rus": "Стол G (1)", "fra": "À la table de G (1)", "spa": "La mesa de G (1)"},
    58: {"kor": "G의 식탁 (2)", "rus": "Стол G (2)", "fra": "À la table de G (2)", "spa": "La mesa de G (2)"},
    68: {"kor": "토오노 저택 로비의 폐허 (코하쿠)", "rus": "Руины холла Тоно (Кохаку)", "fra": "Hall des Tohno en ruines (Kohaku)", "spa": "Salón Tohno en ruinas (Kohaku)"},
    69: {"kor": "불야의 활기 (MBAC)", "rus": "Бессонная суета (MBAC)", "fra": "Nuit blanche en ville (MBAC)", "spa": "Ciudad en vela (MBAC)"},
    70: {"kor": "토오노 저택 로비의 밤 (구판)", "rus": "Холл Тоно ночью (классика)", "fra": "Hall des Tohno - Nuit (orig.)", "spa": "Salón Tohno - Noche (original)"},
    71: {"kor": "토오노 저택 로비의 이변 (구판)", "rus": "Аномалия в холле Тоно (классика)", "fra": "Hall des Tohno - Anomalie (orig.)", "spa": "Salón Tohno - Anomalía (original)"},
    72: {"kor": "토오노 저택 정문 (구판)", "rus": "Ворота особняка Тоно (классика)", "fra": "Portail des Tohno (orig.)", "spa": "Portón de los Tohno (original)"},
    73: {"kor": "토오노 가문의 지하 제국 (구판)", "rus": "Подземная империя Тоно (классика)", "fra": "Royaume souterrain des Tohno (orig.)", "spa": "Reino subterráneo Tohno (original)"},
    74: {"kor": "한여름의 눈 (MBAC)", "rus": "Снег в разгар лета (MBAC)", "fra": "Neige en plein été (MBAC)", "spa": "Nieve en pleno verano (MBAC)"},
    75: {"kor": "별밤의 교차로 (구판)", "rus": "Перекрёсток под звёздами (классика)", "fra": "Carrefour sous les étoiles (orig.)", "spa": "Cruce bajo las estrellas (original)"},
    76: {"kor": "광왕의 숲 (MBAC)", "rus": "Лес безумного короля (MBAC)", "fra": "Forêt du roi fou (MBAC)", "spa": "Bosque del rey loco (MBAC)"},
    77: {"kor": "고층 빌딩의 신전 (Re-ACT)", "rus": "Храм на небоскрёбе (Re-ACT)", "fra": "Tour du Sanctuaire (Re-ACT)", "spa": "Torre del Santuario (Re-ACT)"},
    78: {"kor": "신전 최상층의 붉은 달 (Re-ACT)", "rus": "Вершина храма — алая луна (Re-ACT)", "fra": "Sanctuaire - Lune Pourpre (Re-ACT)", "spa": "Santuario - Luna Carmesí (Re-ACT)"},
    79: {"kor": "식후의 한때 (Re-ACT)", "rus": "Отдых после обеда (Re-ACT)", "fra": "Après le repas (Re-ACT)", "spa": "Sobremesa (Re-ACT)"},
    80: {"kor": "한여름의 눈 (Re-ACT)", "rus": "Снег в разгар лета (Re-ACT)", "fra": "Neige en plein été (Re-ACT)", "spa": "Nieve en pleno verano (Re-ACT)"},
    81: {"kor": "마법사의 밤 (Re-ACT)", "rus": "Ночь ведьм (Re-ACT)", "fra": "La nuit de la sorcière (Re-ACT)", "spa": "La noche de la bruja (Re-ACT)"},
    82: {"kor": "전파 이상 공간 (정지)", "rus": "Зона радиопомех (статика)", "fra": "Ondes brouillées (fixe)", "spa": "Interferencias (estático)"},
    83: {"kor": "토오노 저택 로비의 폐허 (정지)", "rus": "Руины холла Тоно (статика)", "fra": "Hall des Tohno en ruines (fixe)", "spa": "Salón Tohno en ruinas (estático)"},
    84: {"kor": "G의 식탁 (정지)", "rus": "Стол G (статика)", "fra": "À la table de G (fixe)", "spa": "La mesa de G (estático)"},
}
# Native command numbers and the arrow/button source rectangles are owned by
# prepare_eboss_assets. The four strings in each row follow its QUICK order.
QUICK = {
    16: {
        "kor": ("근·원거리 빔", "당주 빔", "잡기", "불기둥"),
        "rus": ("Ближний/дальний луч", "Луч главы рода", "Захват", "Столп пламени"),
        "fra": ("Rayon court / long", "Rayon de la chef", "Prise", "Colonne de feu"),
        "spa": ("Rayo corto / largo", "Rayo de la jefa", "Agarre", "Columna de fuego"),
    },
    27: {
        "kor": ("로켓 펀치", "브레스", "드릴", "공중 옆뛰기"),
        "rus": ("Ракетный кулак", "Дыхание", "Бур", "Прыжок вбок в воздухе"),
        "fra": ("Poing-fusée", "Souffle", "Foreuse", "Saut latéral aérien"),
        "spa": ("Puño cohete", "Aliento", "Taladro", "Salto lateral aéreo"),
    },
    32: {
        "kor": ("서머솔트", "헥사에틸 에테라이트", "트라이헤르메스 블랙랜드", "할퀴기 / 내려치기 / 모래"),
        "rus": ("Сальто", "Гексаэтиловый эфирлайт", "Тригермес: Чёрная земля", "Когти / Удар / Песок"),
        "fra": ("Salto", "Etherlite hexaéthyle", "Tri-Hermès : Terre noire", "Griffe / Frappe / Sable"),
        "spa": ("Salto mortal", "Etherlite hexaetilo", "Tri-Hermes: Tierra negra", "Garra / Golpe / Arena"),
    },
}

# The fallback has complete, reviewable entries for seven real cards. It is
# intentionally too small to accidentally stand in for a release move bank.
SAMPLES = ((0, 0), (4, 1), (9, 0), (29, 2), (33, 0), (35, 0), (51, 1))
SAMPLE_SET = frozenset(SAMPLES)
_CJK_RE = re.compile(r"[\u3040-\u30ff\u3400-\u9fff]")
_JP_KEY_RE = re.compile(r"[ぁ-ヿ一-鿿]")
_BALANCED_SPLIT_RE = re.compile(r"\s+|(?<=-)(?=\w)|(?<=\w)(?=\()")
SAMPLE_MOVES = {
    "威嚇射撃": {"kor": "위협 사격", "rus": "Предупредительный выстрел", "fra": "Tir de sommation", "spa": "Disparo de advertencia"},
    "エーテライト・エア": {"kor": "에테라이트 에어", "rus": "Эфирлайт: воздух", "fra": "Etherlite aérien", "spa": "Etherlite: Aire"},
    "エーテライト・グランド": {"kor": "에테라이트 그라운드", "rus": "Эфирлайт: земля", "fra": "Etherlite au sol", "spa": "Etherlite: Tierra"},
    "カッティング・シンク": {"kor": "커팅 싱크", "rus": "Режущий синхрон", "fra": "Coupe synchronisée", "spa": "Sincronía cortante"},
    "バレルレプリカ": {"kor": "배럴 레플리카", "rus": "Копия ствола", "fra": "Barrel Replica", "spa": "Barrel Replica"},
    "姉妹の絆・予告編": {"kor": "자매의 유대 - 예고편", "rus": "Узы сестёр: анонс", "fra": "Liens de sœurs : La bande-annonce", "spa": "Lazo de hermanas: Avance"},
    "姉妹の絆・基本編": {"kor": "자매의 유대 - 기본편", "rus": "Узы сестёр: основы", "fra": "Liens de sœurs : Les bases", "spa": "Lazo de hermanas: Fundamentos"},
    "姉妹の絆・風雲編": {"kor": "자매의 유대 - 풍운편", "rus": "Узы сестёр: буря", "fra": "Liens de sœurs : La tourmente", "spa": "Lazo de hermanas: Viento y nubes"},
    "姉妹の絆・誕生編": {"kor": "자매의 유대 - 탄생편", "rus": "Узы сестёр: рождение", "fra": "Liens de sœurs : La naissance", "spa": "Lazo de hermanas: Origen"},
    "暗黒翡翠拳": {"kor": "암흑 히스이권", "rus": "Тёмный кулак Хисуи", "fra": "Poing obscur d'Hisui", "spa": "Puño Oscuro de Hisui"},
    "開打靠靭琥珀脚": {"kor": "개타고인 코하쿠각", "rus": "Сокрушительный удар Кохаку", "fra": "Pied de Kohaku", "spa": "Patada de Kohaku"},
    "バッドニュース（ライ）": {"kor": "배드 뉴스 (거짓)", "rus": "Дурные вести (ложь)", "fra": "Mauvaise nouvelle (Mensonge)", "spa": "Malas noticias (Mentira)"},
    "バッドニュース（マリス）": {"kor": "배드 뉴스 (악의)", "rus": "Дурные вести (злоба)", "fra": "Mauvaise nouvelle (Malveillance)", "spa": "Malas noticias (Malicia)"},
    "レプリカント・コーディネイター（イド）": {"kor": "레플리컨트 코디네이터 (이드)", "rus": "Координатор репликантов (Ид)", "fra": "Réplicants (Id)", "spa": "Coordinador (Id)"},
    "クリーチャーチャンネル（エス）": {"kor": "크리처 채널 (에스)", "rus": "Канал существ (Эс)", "fra": "Chaîne des créatures (Es)", "spa": "Canal de criaturas (Es)"},
    "ナイトオン　ザ　ブラッドライアー（アンザニティ）": {"kor": "피의 거짓말쟁이의 밤 (광기)", "rus": "Ночь кровавого лжеца (безумие)", "fra": "Blood Liar (Unzanity)", "spa": "Mentiroso Sangriento"},
    "鳥を潰撒く": {"kor": "새를 흩뿌린다", "rus": "Развеять птицу", "fra": "Disperser l'oiseau en tourbillon", "spa": "Arremolinar a las aves"},
    "月に画く": {"kor": "달에 그리다", "rus": "Рисунок на луне", "fra": "Peindre sur la lune", "spa": "Trazar sobre la luna"},
    "獣を焦がす": {"kor": "짐승을 태우다", "rus": "Опалить зверя", "fra": "Brûler la bête", "spa": "Calcinar a la bestia"},
    "月を焦がす": {"kor": "달을 태우다", "rus": "Опалить луну", "fra": "Brûler la lune", "spa": "Calcinar la luna"},
    "獣を描く": {"kor": "짐승을 꺾다", "rus": "Сломить зверя", "fra": "Briser la bête", "spa": "Quebrantar a la bestia"},
    "赤主・檻髪": {"kor": "적주 - 함발", "rus": "Алая владычица: оковы волос", "fra": "Prison de Cheveux", "spa": "Prisión de Cabellos"},
    "双ね鐘楼": {"kor": "겹종루", "rus": "Двойная колокольня", "fra": "Clochers jumeaux", "spa": "Campanario doble"},
    "虎落笛": {"kor": "모가리부에", "rus": "Свист ветра", "fra": "Sifflement du vent d'hiver", "spa": "Silbido del viento invernal"},
    "無明の月": {"kor": "무명의 달", "rus": "Луна невежества", "fra": "Lune sans lumière", "spa": "Luna sin luz"},
    "隠しナイフ": {"kor": "숨긴 나이프", "rus": "Скрытый нож", "fra": "Couteau dissimulé", "spa": "Cuchillo oculto"},
    "直死の魔眼　五景崩落": {"kor": "직사의 마안 - 오경붕락", "rus": "Глаза смерти: крах пяти миров", "fra": "Œil de Mort : 5 mondes", "spa": "Ojos Místicos: 5 escenas"},
    "抜刀・秘密の業物": {"kor": "발도 - 비장의 명검", "rus": "Иай: тайный клинок", "fra": "Dégainé : Lame secrète", "spa": "Desenvaine: Hoja secreta"},
    "姉妹の絆・鋼鉄編": {"kor": "자매의 유대 - 강철편", "rus": "Узы сестёр: сталь", "fra": "Liens de sœurs : Acier", "spa": "Lazo de hermanas: Capítulo de acero"},
    "電磁ネットワイヤー・ＴＹＰＥシー": {"kor": "전자 그물 와이어 TYPE C", "rus": "Электромагнитная сеть типа C", "fra": "Filet EM type C", "spa": "Red EM: Tipo C"},
    "マルチウェポンサービス": {"kor": "멀티 웨폰 서비스", "rus": "Оружейный сервис", "fra": "Service multiarmes", "spa": "Servicio multiarmas"},
    "なみ": {"kor": "파도", "rus": "Волна", "fra": "Vague", "spa": "Ola"},
    "とり": {"kor": "새", "rus": "Птица", "fra": "Oiseau", "spa": "Ave"},
    "すいせい": {"kor": "혜성", "rus": "Комета", "fra": "Comète", "spa": "Cometa"},
    "そら": {"kor": "하늘", "rus": "Небо", "fra": "Ciel", "spa": "Cielo"},
    "きおく": {"kor": "기억", "rus": "Память", "fra": "Souvenir", "spa": "Memoria"},
}


# --- Locale & text lookup ---


def clean(value):
    return " ".join(unicodedata.normalize("NFC", value).split())


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_pairs)


def translated(row, lang):
    if isinstance(row, dict):
        row = next((row[k] for k in (lang, "translation", "text", "name", "target", "value")
                    if isinstance(row.get(k), str) and row[k].strip()), "")
    if not isinstance(row, str):
        return ""
    text = clean(row)
    if _CJK_RE.search(text) or text in ("TODO", "TBD", "..."):
        return ""
    return text


def language_file(folder, lang, part):
    # Do not let --moves-dir source/content/kor/base silently feed Russian.
    roots = [folder / lang / "base", folder / lang]
    if folder.name == lang:
        roots.insert(0, folder / "base")
    if folder.name == lang or folder.parent.name == lang:
        roots.insert(0, folder)
    candidates = [root / part for root in roots]
    candidates += [folder / f"{lang}_{part}", folder / (Path(part).stem + "_" + lang + ".json")]
    return next((p for p in candidates if p.is_file()), None)


def apm_sources(cid, moon, rows):
    moves = list(rows[f"vs_com{cid:02}_{moon}.png"])
    if cid == 4:
        moves[3:] = ["暗黒翡翠拳"]
    if cid == 29 and moon == 2:
        moves[2] = "月を焦がす"
    return [*moves, ct.APM_FINISHERS[cid]]


class Locale:
    def __init__(self, lang, moves_dir, rows):
        self.lang = lang
        self.slot = HOST[lang]
        self.slot_index = 0 if lang == "kor" else 1
        self.inputs = {}
        self.chars, self.terms, self.moves = {}, {}, {}
        self.finishes = {}

        def read(path, key):
            raw = path.read_bytes()
            self.inputs[key] = digest(raw)
            return json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique_pairs)

        for leaf in ("glossary_5lang_seed.json", "glossary_5lang.json"):
            file = SOURCE / "data" / leaf
            if file.is_file():
                glossary = read(file, leaf)
                characters = glossary.get("characters", {})
                for code, row in characters.get("roster", characters).items():
                    if str(code).isdigit() and (name := translated(row, lang)):
                        self.chars[int(code)] = name
                for key, row in glossary.get("lore_terms", {}).items():
                    if name := translated(row, lang):
                        self.terms[key] = name
                        if row.get("jpn"):
                            self.moves[row["jpn"]] = name
                for src, dst in (("crescent_moon_style", "crescent_moon"),
                                 ("full_moon_style", "full_moon"),
                                 ("half_moon_style", "half_moon"),
                                 ("eclipse_style", "eclipse_moon")):
                    row = glossary.get("lore_terms", {}).get(src, {})
                    if short := translated(row.get("short", {}), lang):
                        self.terms[dst] = short
        require(set(ui.SELECT_IDS).union((16, 26, 27, 70, 71, 72, 73)) <= self.chars.keys(),
                "Incomplete character glossary")
        base_manifest = OUTPUT.parent / "base_fonts_ui/manifest.json"
        self.shared = {}
        if base_manifest.is_file():
            records = read_json(base_manifest).get("files", {})
            if isinstance(records, dict):
                self.shared = {key.removeprefix(f"{lang}/base/"): rec.get("labels", [])
                               for key, rec in records.items() if key.startswith(f"{lang}/base/grp/")}
        art = CONTENT / lang / "mbac/art_names.json"
        self.art = read(art, "mbac/art_names.json") if art.is_file() else {}
        eboss = language_file(CONTENT, lang, "eboss.json")
        self.eboss = read(eboss, "eboss.json") if eboss else {}
        # Boss badges use the compact identifiers checked by prepare_eboss_assets.
        for code, row in self.eboss.get("names", {}).items():
            if str(code).isdigit() and (name := translated(row, lang)):
                self.chars[int(code)] = name
        path = language_file(moves_dir, lang, "moves.json")
        self.bank = read(path, "base/moves.json") if path else {}
        for section in ("com_moves", "moves", "preview_only", "preview_moves", "aliases"):
            data = self.bank.get(section, {})
            if isinstance(data, dict):
                for key, row in data.items():
                    if val := translated(row, lang):
                        self.moves[key] = val
        for key, row in self.bank.items():
            if _JP_KEY_RE.search(key) and (val := translated(row, lang)):
                self.moves[key] = val
        for key, row in self.bank.get("apm_finishers", {}).items():
            if key.isdigit() and int(key) in ct.APM_FINISHERS and (val := translated(row, lang)):
                self.finishes[int(key)] = val
                self.moves.setdefault(ct.APM_FINISHERS[int(key)], val)
        required = {k for row in rows.values() for k in row}
        required.update(i for c in ct.APM_FINISHERS for m in range(3) for i in apm_sources(c, m, rows))
        self.missing = sorted(k for k in required if not self.lookup(k))
        self.ready = bool(path) and not self.missing

    def lookup(self, jp):
        return self.moves.get(jp) or self.moves.get(ALIASES.get(jp, jp))

    def move(self, jp, *, finisher=None, apm=False):
        short = self.bank.get("apm_short_names", {}) if apm else {}
        value = (translated(short.get(jp), self.lang)
                 or translated(short.get(ALIASES.get(jp)), self.lang)
                 or self.finishes.get(finisher) or self.lookup(jp))
        if not value and not self.ready:
            value = SAMPLE_MOVES[jp][self.lang]
        require(value, (self.lang, jp))
        return value

    def field(self, sections, number, default, *, boss=False):
        for section in sections:
            obj = (self.eboss if boss else self.art).get(section, {})
            if isinstance(obj, dict):
                for key in (str(number), f"{number:02}", STAGES_JP.get(number, "")):
                    raw = obj.get(key)
                    if isinstance(raw, list) and raw:
                        raw = raw[0]
                    if val := translated(raw, self.lang):
                        return val
        return default


# --- Glyph rasterization & DDS/BMP I/O ---


@lru_cache(maxsize=32)
def _ellipse_kernel(radius):
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2*radius+1,)*2)


_ZERO_ALPHA_LUT = [255, *([0] * 255)]
_ALPHA_GT32_LUT = [0] * 33 + [255] * 223


@lru_cache(maxsize=16)
def _tint_lut(offset):
    return [round(offset + (255 - offset) * x / 255) for x in range(256)]


@lru_cache(maxsize=32)
def font_info(face, size=96):
    path = face if isinstance(face, Path) else FONTS / (face + ".ttf")
    with TTFont(path) as tt:
        chars = set(tt.getBestCmap())
    return ImageFont.truetype(str(path), size), chars


@lru_cache(None)
def row_metrics(face, expand):
    font, _ = font_info(face)
    reference = "힣한gj" if face == PREVIEW["kor"] else "Йg"
    _, top, _, bottom = font.getbbox(reference, anchor="ls", stroke_width=expand)
    return -top, bottom


@lru_cache(maxsize=1536)
def ink(label, face, expand=0, *, row=False, size=96):
    """Crop horizontal bearings but keep a single baseline for move lists."""
    font, cmap = font_info(face, size)
    missing = [ch for ch in label if ord(ch) not in cmap]
    require(label.strip() and not missing, (face, label, missing))
    left, top, right, bottom = font.getbbox(label, anchor="ls", stroke_width=expand)
    im = Image.new("L", (right-left+8, bottom-top+8))
    ImageDraw.Draw(im).text((4-left, 4-top), label, font=font, anchor="ls", fill=255, stroke_width=expand)
    bb = im.getbbox()
    require(bb and min(bb[:2]) > 0 and bb[2] < im.width and bb[3] < im.height, (label, bb))
    if row:
        ascent, descent = row_metrics(face, expand)
        y0, y1 = 4 - ascent - top, 4 + descent - top
        require(y0 <= bb[1] and bb[3] <= y1, ("Move exceeds font metrics", face, label))
        bb = (bb[0], y0, bb[2], y1)
    return im.crop(bb)


def outlined(fill, scale, edge, border=(0, 0, 0)):
    """Reduce both the ink and its expanded outline by pixel area."""
    target = tuple(n//scale for n in fill.size)
    radius = round(edge * scale)
    outline = cv2.dilate(np.asarray(fill), _ellipse_kernel(radius))
    if border == (126, 0, 255):
        outline = cv2.GaussianBlur(outline, (7, 7), 1.6)
    alpha = Image.fromarray(outline).resize(target, Image.Resampling.BOX)
    gray = fill.resize(target, Image.Resampling.BOX)
    rgb = [gray if offset == 0 else gray.point(_tint_lut(offset)) for offset in border]
    layer = Image.merge("RGBA", (*rgb, alpha))
    layer.paste((0, 0, 0, 0), mask=alpha.point(_ZERO_ALPHA_LUT))
    return layer


def fit(label, face, w, h, *, edge=1.25, slant=0, aspect=1, border=(0, 0, 0), expand=0, row=False):
    """Fit the *outline*, including blur and slant. Leave a transparent pixel around it."""
    mask = ink(label, face, expand, row=row)
    scale = 4
    purple = border == (126, 0, 255)
    pad = math.ceil(edge) + 1 + int(purple)
    skew = math.ceil(h * slant)
    iw = min(w - 2*pad - skew, max(1, round(mask.width * h / mask.height * aspect)))
    require(iw > 0, (label, w, h))
    target_size = (iw*scale, h*scale)
    if row:
        # Snap the baseline to a whole pixel. Accent and descender space belongs
        # to the face, even on rows whose ink does not reach the baseline.
        ascent, descent = row_metrics(face, expand)
        baseline = round(h * ascent / (ascent + descent)) * scale
        fitted = Image.new("L", target_size)
        for top, bottom, y0, y1 in ((0, ascent, 0, baseline), (ascent, mask.height, baseline, h*scale)):
            strip = mask.crop((0, top, mask.width, bottom))
            fitted.paste(strip.resize((iw*scale, y1-y0), Image.Resampling.BICUBIC), (0, y0))
        mask = fitted
    else:
        mask = mask.resize(target_size, Image.Resampling.BICUBIC)
    if skew:
        mask = mask.transform(((iw+skew)*scale, h*scale), Image.Transform.AFFINE,
                              (1, slant, -skew*scale, 0, 1, 0), Image.Resampling.BICUBIC)
    target = (iw+skew+pad*2, h+pad*2)
    fill = Image.new("L", tuple(s*scale for s in target))
    fill.paste(mask, (pad*scale, pad*scale))
    layer = outlined(fill, scale, edge, border)
    box = internal(layer, label)
    # put() centers the returned image. Cropping to vertical ink here would
    # undo the shared baseline when a row has no descenders.
    if row:
        box = (box[0], 1, box[2], layer.height-1)
    return layer.crop(box)


def internal(image, context):
    box = image.getchannel("A").getbbox()
    require(box and min(box[:2]) > 0 and box[2] < image.width and box[3] < image.height,
            ("empty or clipped ink", context, image.size, box))
    return box


def put(image, region, glyph, align="center"):
    x0, y0, x1, y1 = region
    require(0 <= x0 <= x1-glyph.width <= image.width-glyph.width and
            0 <= y0 <= y1-glyph.height <= image.height-glyph.height, (region, glyph.size, image.size))
    x = {"left": x0, "right": x1-glyph.width, "center": (x0+x1-glyph.width)//2}[align]
    y = (y0+y1-glyph.height)//2
    if image.mode == "RGB":
        image.paste(glyph, (x, y), glyph)
    else:
        image.paste(glyph, (x, y))
    return x, y, x+glyph.width, y+glyph.height


def dds(raw, image):
    """Preserve the native header, including premultiplication and A8R8G8B8 flags."""
    if raw[84:88] == bytes(4):
        data = raw[:128] + image.tobytes("raw", "BGRA")
        require(opening(data).tobytes() == image.tobytes(), "BGRA8888 round trip")
    else:
        data = ui.write_sprite(raw, opening(raw), image)
    require(len(data) == len(raw) and data[:128] == raw[:128], "DDS layout mismatch")
    return data


def decode(data):
    if data[:2] == b"BM":
        return ct.open_bmp(data, * ((160, 720, "RGB") if data[28] == 24 else (256, 32, "RGBA")))[0]
    if data[:4] == b"DDS " or data.startswith(b"\x89PNG"):
        image = opening(data)
        if data[:4] == b"DDS " and data[84:88] in (b"DXT2", b"DXT4"):
            return Image.frombytes("RGBa", image.size, image.tobytes()).convert("RGBA")
        return image
    return ex.extract_page(data)


class Output:
    def __init__(self):
        self.files = {}
        self.audit = {}
        self.records = {}
        self.reviews = {}

    def add(self, rel, data, group, *, keys=(), labels=(), size=None, sample=False):
        require(rel not in self.records and rel == rel.lower() and ".." not in rel, rel)
        img = decode(data)
        require(not size or img.size == size, (rel, img.size))
        if rel.endswith(".dds"):
            require(data[:4] == b"DDS ", rel)
            fmt = data[84:88].rstrip(b"\0").decode("ascii") or "BGRA8888"
            if img.height == 32:
                internal(img, rel)
                require(np.max(np.asarray(img)[:, :, 3]) == 255, rel)
        elif rel.endswith(".png"):
            require(data[24:26] == b"\x08\x06", rel)
            fmt = "PNG-RGBA8"
        elif rel.endswith(".bmp"):
            fmt = "BMP-" + img.mode
        else:
            fmt = "PAni2-BGRA8888"
        self.files[rel] = data
        self.records[rel] = dict(rel_path=rel, bytes=len(data), sha256=digest(data), group=group,
                                 format=fmt, size=list(img.size), labels=labels,
                                 route_keys=[] if sample else list(keys), sample=sample)
        return img

    def png(self, rel, image, *args, **kwargs):
        data = encoded(image, "PNG")
        require(opening(data).tobytes() == image.tobytes(), rel)
        return self.add(rel, data, *args, **kwargs)

    def picture(self, rel):
        return decode(self.files[rel]).convert("RGBA")

    def review(self, key, image):
        data = encoded(image.convert("RGB"), "PNG")
        require(opening(data).convert("RGB").tobytes() == image.convert("RGB").tobytes(), key)
        self.reviews[key] = data

    def write(self):
        real, samples = [], []
        lang_counts = {lang: Counter() for lang in HOST}
        for _, r in sorted(self.records.items()):
            if r["sample"]:
                samples.append(r)
            else:
                real.append(r)
                lang = r["rel_path"].partition("/")[0]
                if lang in lang_counts:
                    lang_counts[lang][r["group"]] += 1
        counts = {lang: dict(counter) for lang, counter in lang_counts.items()}
        manifest = dict(schema=2, asset_count=len(real), counts=counts, files=real, samples=samples,
                        verification=self.audit, reviews={k: digest(v) for k, v in self.reviews.items()})
        content = (json.dumps(manifest, indent=2, ensure_ascii=False, sort_keys=True) + "\n").encode()
        out_root = OUTPUT.resolve()
        for rel, data in [*self.files.items(), *self.reviews.items(), ("manifest.json", content)]:
            path = OUTPUT / rel
            require(path.resolve().is_relative_to(out_root), rel)
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_bytes() != data:
                tmp = path.with_suffix(path.suffix + ".tmp")
                try:
                    tmp.write_bytes(data)
                    tmp.replace(path)
                except BaseException:
                    tmp.unlink(missing_ok=True)
                    raise
            require(path.read_bytes() == data, rel)
        print(json.dumps(counts), "samples", len(samples), "reviews", len(self.reviews))
        print("manifest.json", digest(content))


# --- Legacy MBAC & Boss Rush art ---


def ex_page(original, loc):
    """Set the brush lettering at its natural aspect and retain the original Kohaku seal."""
    stock = ex.extract_page(original)
    if loc.lang == "kor":
        face = SOURCE / "fonts/EastSeaDokdo-Regular.ttf"
        lines = ("네코 카오스도", "멜티 블러드를", "믿는다!!")
        boxes = ((76, 45, 490, 157), (30, 176, 477, 291), (88, 309, 486, 464))
    else:
        face = SOURCE / "fonts/ComforterBrush-Regular.ttf"
        defaults = {
            "rus": (("ДАЖЕ", "НЕКО ХАОС", "ВЕРИТ В", "MELTY BLOOD!!"),
                    ((156, 33, 394, 129), (27, 144, 490, 242), (85, 261, 445, 349), (66, 365, 496, 477))),
            "fra": (("Même Neco-Chaos", "croit en", "Melty Blood !!"),
                    ((30, 35, 489, 161), (93, 169, 468, 308), (66, 319, 496, 470))),
            "spa": (("¡Hasta Chaos", "cree en", "Melty Blood!"),
                    ((30, 35, 489, 161), (93, 169, 468, 308), (66, 319, 496, 470))),
        }
        lines, boxes = defaults[loc.lang]
    if "g_chaos_pat" in loc.art:
        lines = [translated(s, loc.lang) for s in loc.art["g_chaos_pat"]]
        require(len(lines) == 3 and all(lines), (loc.lang, "g_chaos_pat"))
        if loc.lang != "kor":
            boxes = ((30, 35, 489, 161), (93, 169, 468, 308), (66, 319, 496, 470))
    scale = ex.SCALE
    fill = Image.new("L", tuple(n*scale for n in ex.PAGE_SIZE))
    for row, (line, (x0, y0, x1, y1)) in enumerate(zip(lines, boxes, strict=True)):
        # The fonts already carry dry edges and fine terminals. Rotate the
        # unmodified ink, fit both axes together, then outline at page scale.
        run = ink(line, face, size=160*scale)
        run = run.rotate((4, 2, 5, 3)[row], Image.Resampling.BICUBIC, expand=True)
        run = run.crop(run.getbbox())
        ratio = min((x1-x0)*scale/run.width, (y1-y0)*scale/run.height)
        run = run.resize(tuple(round(n*ratio) for n in run.size), Image.Resampling.BOX)
        fill.paste(run, (((x0+x1)*scale-run.width)//2, ((y0+y1)*scale-run.height)//2))
    page = outlined(fill, scale, 4)
    require(internal(page, "EX lettering")[2] <= page.width-10, "EX right margin")
    require(not page.crop((0, 303, 55, 455)).getbbox(), "Kohaku seal overlap")
    page.paste(stock.crop(ex.SIGNATURE), ex.SIGNATURE[:2])
    require(stock.crop(ex.SIGNATURE).tobytes() == page.crop(ex.SIGNATURE).tobytes(), "Seal")
    internal(page, "EX page")
    pat = ex.apply_page(original, page)
    require(ex.extract_page(pat).tobytes() == page.tobytes() and ex.apply_page(pat, stock) == original,
            "Unexpected change outside chaos_M00")
    return pat, lines


def original_pat():
    donor = (ROOT / "extra/data/g_chaos.pat").read_bytes()
    require(digest(donor) == ex.ZH_PAT_SHA256, "Unexpected Black G666 donor")
    with Image.open(CONTENT / "jpn/mbac/chaos_m00_jp.png") as im:
        raw = ex.apply_page(donor, im)
    require(digest(raw) == ex.JP_ORIG_PAT_SHA256, "Japanese lettering page mismatch")
    return raw


def build_legacy(out, loc, graphics, stories, pat, fixes=None):
    lang, slot = loc.lang, loc.slot
    ko = lang == "kor"
    mbac = f"{lang}/mbac/art/"
    rush = f"{lang}/boss_rush/"
    face = BOLD[lang]
    require(STAGES.keys() == STAGES_JP.keys(), "Stage slots changed")
    for i, pair in STAGES.items():
        shared = loc.shared.get(f"grp/nextstage_aa/bg_name/map_bg00{i:02}.dds", [])
        default = shared[0][1] if len(shared) == 1 and i in (55, 57, 58) else pair[lang]
        text = loc.field(("stages", "stage_names", "stage_titles"), i, default)
        sel = f"grp/bgselect/stsel_jp/chr_stsel_jp{i:02}.dds"
        bg = f"grp/nextstage_aa/bg_name/map_bg0{loc.slot_index}{i:02}.dds"
        for key in (sel, bg):
            # Stage Select always uses the Japanese title bank. Next Stage
            # still uses the native banner for the locale's font slot.
            raw = (ROOT / "extra" / key).read_bytes()
            if key in graphics.entries and not ko:
                require(graphics.read(key) == raw, key)
            image = Image.new("RGBA", opening(raw).size)
            if key == sel:
                logical = f"grp/bgselect/chr_stsel{i:02}.dds"
                box = (6, 3, 249, 29)
                font, h, slant = face, 18 if ko else 16, .18
            else:
                logical = key
                box = (32, 1, 478, 31) if ko else (7, 3, 247, 31)
                font, h, slant = (face, 23, .12) if ko else ("timesbi", 17, 0)
            label = fit(text, font, box[2]-box[0], h, edge=1.5, slant=slant)
            put(image, box, label, "right")
            out.add(mbac+logical, dds(raw, image), "mbac_stages", keys=[key], labels=[text],
                    size=(512 if key == bg and ko else 256, 32))

    def plate(prefix, actor, base, label, story, group, subtitle=None):
        folder, leaf = (STORY, "st_name00_") if story else (MAP, "map_cn")
        key = f"{folder}{slot}/{leaf}{base:02}.dds"
        raw = (stories if story else graphics).read(key)
        image = Image.new("RGBA", opening(raw).size)
        if story:
            put(image, (2, 2, 126, 30), fit(label, face, 124, 21, edge=1.8, slant=.16))
        elif ko:
            split = ui.NEXT_NAME_SPLIT[base]
            left = 29
            if subtitle:
                left, split, end, height = (12, 132, 250, 9) if actor == 27 else (29, 120, 240, 10)
                secondary = fit(subtitle, "timesbi", end-split, height, edge=1)
                put(image, (split, 15, end, 29), secondary, "left")
            else:
                # Preserve the original, separately typeset Roman subtitle.
                image.paste(opening(raw).crop((split, 0, 256, 32)), (split, 0))
            put(image, (left, 7, split-1, 30),
                fit(label, face, split-left-1, 16, edge=1.5, slant=.15), "left")
        else:
            put(image, (28, 7, 230, 30), fit(label, face, 202, 17, edge=1.5, slant=.2), "left")
        file = f"{leaf}{actor:02}.dds"
        out.add(prefix+folder+file, dds(raw, image), group, keys=[f"{folder}{slot}/{file}"],
                labels=[label, subtitle] if ko and subtitle else [label], size=(128 if story else 256, 32))

    for i in (26, 27, 70, 71, 72, 73):
        default = loc.chars[i]
        if i == 27 and not default.startswith(("Neco-Chaos", "네코", "Неко")):
            prefix = {"kor": "네코 카오스 ", "rus": "Неко Хаос ", "fra": "Neco-Chaos ", "spa": "Neco-Chaos "}[lang]
            default = prefix + default
        # The 128px story gutter uses Black G666's short speaker form.
        st = loc.field(("story", "story_names", "st_names", "st_name"), i, loc.chars[i])
        plate(mbac, i, 25, st, True, "mbac_story")
        if i in MBAC_MAP_CN_JP:
            name = loc.field(("map_cn", "map_names", "c_name"), i, default)
            plate(mbac, i, 3, name, False, "mbac_map", MBAC_MAP_CN_JP[i][1])

    if fixes is None:
        fixes = read_json(SOURCE / "data/boss_rush_fixes.json")["nameplates"]
    for actor, base in fixes["map"].items():
        plate(rush, int(actor), base, loc.chars[base], False, "boss_rush")
    plate(rush, 16, 3, loc.chars[16], False, "boss_rush", fixes["map_cn16.dds"]["jpn"][-1])
    # In AA 16 speaks as Akiha. Only her next-stage plate has the G prefix.
    plate(rush, 16, 3, loc.chars[3], True, "boss_rush")
    data, lines = ex_page(pat, loc)
    out.add(f"{lang}/mbac/data/g_chaos.pat", data, "mbac_pat", keys=["data/g_chaos.pat"],
            labels=lines, size=ex.PAGE_SIZE)


# --- Eclipse boss CSS & command cards ---


def css_source(loc, key, graphics):
    # Prefer the matching main UI sheet if it has already been rendered.
    base = OUTPUT.parent / "base_fonts_ui" / loc.lang / "base" / key
    # Name01 is the Roman companion in the dual-layer draw. The separate
    # Russian Name01 from the base builder is an alternate single-layer UI.
    if base.is_file() and "csel_name01_" not in key:
        data = base.read_bytes()
        loc.inputs["base/" + key] = digest(data)
        return opening(data), True
    return opening(graphics.read(key)), False


def build_css(out, loc, graphics):
    lang = loc.lang
    prefix = f"{lang}/base/eboss/"
    audit = out.audit[lang]
    names = {}
    for kind in (0, 1):
        for side in (0, 1):
            key = CSS + f"csel_name0{kind}_{side}.png"
            image, localized = css_source(loc, key, graphics)
            require(image.size == (512, 512), key)
            align = "right" if side else "left"

            def slot_name(slot, text):
                x, y, x1, y1 = bosses.name_box(kind, slot)
                cell = Image.new("RGBA", (x1-x, y1-y))
                if kind:
                    glyph = fit(text, "arialbd", 160, 12, edge=1, aspect=.78, border=(126, 0, 255))
                else:
                    glyph = fit(text, BOLD[lang], 162, 21, edge=2, slant=.20 if lang == "kor" else .05,
                                aspect=.92 if lang != "kor" else 1, border=(126, 0, 255))
                put(cell, (3, 1, 165, cell.height-1), glyph, align)
                a, b, c, d = internal(cell, (key, slot))
                image.paste(cell, (x, y))
                return (x+a, y+b, x+c, y+d)

            if not localized and not kind:
                for slot, actor in enumerate(ui.SELECT_IDS):
                    slot_name(slot, loc.chars[actor])
            before = image.copy()
            image.paste((0, 0, 0, 0), (336, 0, 340, 512))
            labels = [bosses.NAMES[c][1] if kind else loc.chars[c] for c in (16, 27)]
            names[key] = [slot_name(i, text) for i, text in enumerate(labels, 32)]
            bosses.unchanged_outside(before, image, [(336, 0, 340, 512), bosses.name_box(kind, 32),
                                                     bosses.name_box(kind, 33)])
            require(not image.crop((336, 0, 339, 512)).getbbox(), (key, "border"))
            for slot in range(32):
                box = bosses.name_box(kind, slot)
                require(before.crop(box).tobytes() == image.crop(box).tobytes(), (slot, key))
            out.png(prefix+key, image, "eboss_css", keys=["eboss/"+key], labels=labels)
    audit["new_name_bounds"] = names

    key = CSS + ("csel_style00.png" if lang == "kor" else "csel_style00_eng.png")
    image, localized = css_source(loc, key, graphics)
    require(image.size == (512, 512), key)
    shared = [text for rect, text in loc.shared.get(key, [])
              if rect[0] == 288 and 368 <= rect[1] < 432]
    custom = loc.eboss.get("eclipse_description", loc.eboss.get("boss_description"))
    labels = base_ui.lines_from({"boss": custom}, "boss", lang, [""]*4) if custom else shared
    if not localized or len(shared) != 4 or labels != shared:
        # Use the very same 16px rows, normal weight and stroke as base mode.
        # With a localized sheet only the two Eclipse cells may change.
        path = CONTENT / lang / "base/menu.json"
        if path.is_file():
            raw_menu = path.read_bytes()
            loc.inputs["base/menu.json"] = digest(raw_menu)
            menu = json.loads(raw_menu.decode("utf-8-sig"), object_pairs_hook=unique_pairs)
        else:
            menu = {}
        if labels:
            menu["boss_description"] = labels
        sheet = base_ui.Sprite(graphics, key, lang)
        base_ui.style_atlas(sheet, loc.terms, menu)
        labels = [s for rect, s in sheet.regions if rect[0] == 288 and 368 <= rect[1] < 432]
        if localized:
            image.paste(sheet.image.crop((288, 368, 432, 496)), (288, 368))
        else:
            image = sheet.image
    # The adjacent half-moon cell is also right-aligned. A 1px margin
    # there still puts its last antialias samples in Eclipse's two-pixel
    # guard. Translate that *entire line* left without losing a pixel.
    adjacent = (144, 368, 288, 384)
    line = image.crop(adjacent)
    bbox = line.getbbox()
    require(bbox, "Blank adjacent half-moon row")
    shift = max(0, bbox[2]-142)
    if shift:
        require(bbox[0] > shift, "Adjacent half-moon row cannot move left")
        moved = Image.new("RGBA", line.size)
        moved.paste(line.crop((shift, 0, line.width, line.height)), (0, 0))
        require(line.crop(bbox).tobytes() == moved.crop(moved.getbbox()).tobytes(), "Half-moon trim")
        image.paste(moved, adjacent)
    audit["adjacent_half_moon_row_left_shift"] = shift
    bounds = []
    for y in (368, 432):
        cell = image.crop((288, y, 432, y+64))
        x0, y0, x1, y1 = internal(cell, (key, y))
        require(all(cell.crop((0, n, 144, n+16)).getbbox() for n in range(0, 64, 16)), labels)
        bounds.append([288+x0, y+y0, 288+x1, y+y1])
    gutters = [(286, 368, 288, 496), (432, 368, 512, 496)]
    bleed = sum(int(np.count_nonzero(np.asarray(image.crop(region))[:, :, 3])) for region in gutters)
    require(bleed == 0, "Eclipse UV bleed")
    audit.update(eclipse_bounds=bounds, eclipse_gutter_pixels=bleed)
    out.png(prefix+key, image, "eboss_css", keys=["eboss/"+key], labels=labels)


def boss_commands(game):
    commands = {}
    with FilePac(game / "0002.p").batch() as battle:
        for cid, (stem, moons) in bosses.BOSSES.items():
            if cid == 27:
                raw = (ROOT / "extra/data/g_chaos_0_c.txt").read_bytes()
            else:
                raw = battle.read(f"data/{stem}_{moons[0]}_c.txt")
                raw = bosses.sanitize(raw, bosses.DEMOS[cid])
            commands[cid] = bosses.parse_commands(raw)
    return commands


def build_boss_cards(out, loc, graphics, commands):
    lang = loc.lang
    prefix = f"{lang}/base/eboss/"
    col = 158 if lang == "kor" else 254

    def aliases(folder, leaf):
        return [f"eboss/{folder}{s}/{leaf}" for s in ("jpn", "eng")]

    raw = graphics.read(f"{CNAME}{loc.slot}/com_cname32.bmp")
    _, offset = ct.open_bmp(raw, 256, 32, "RGBA")
    for cid in (16, 27):
        name = loc.chars[cid]
        badge = Image.new("RGBA", (256, 32))
        glyph = fit(name, BOLD[lang], 232, 23, edge=2, slant=.2, aspect=.95)
        put(badge, (10, 1, 246, 31), glyph, "right")
        internal(badge, name)
        data = ct.save_bmp(raw, offset, badge)
        require(len(data) == len(raw) and data[:offset] == raw[:offset] and
                decode(data).tobytes() == badge.tobytes(), (lang, cid))
        key = f"com_cname{cid}.bmp"
        out.add(prefix+CNAME+key, data, "eboss_badge", keys=aliases(CNAME, key), labels=[name])

    quick_ctx = SimpleNamespace(graphics=graphics)
    for cid, moves in bosses.QUICK.items():
        # Reuse exactly the original engine-oriented icon compositor. It
        # handles C/E aliases, half-circles, air variants and grouped buttons.
        tpl = bosses.quick_card(quick_ctx, loc.slot, cid, commands[cid])
        tpl_img = opening(tpl)
        card = tpl_img.copy()
        card.paste((0, 0, 0, 0), (0, 0, col, 80))
        labels = []
        for i, (numbers, jp, *_refs) in enumerate(moves):
            label = loc.lookup(jp) or QUICK[cid][lang][i]
            for section in ("quick", "quick_moves", "moves", "com_moves"):
                bank = loc.eboss.get(section, {})
                if not isinstance(bank, dict):
                    continue
                bank = bank.get(str(cid), bank)
                value = (bank.get(jp) if isinstance(bank, dict) else
                         bank[i] if isinstance(bank, list) and len(bank) == 4 else None)
                if val := translated(value, lang):
                    label = val
                    break
            if "boss_commands" in loc.eboss:
                rows = loc.eboss["boss_commands"][str(cid)]["quick"]
                require(len(rows) == len(moves), (lang, cid, "quick rows"))
                if isinstance(rows[i], dict):
                    require(tuple(rows[i]["numbers"]) == numbers, (lang, cid, i))
                label = translated(rows[i], lang)
                require(label, (lang, cid, i, "quick label"))
            labels.append(label)
            set_preview_name(card, loc, i, label, col)
            require(card.crop((col, i*20, col+126, i*20+20)).getbbox(), (cid, numbers))
        data = dds(tpl, card)
        require(opening(data).tobytes() == card.tobytes() and
                card.crop((col, 0, 512, 80)).tobytes() == tpl_img.crop((col, 0, 512, 80)).tobytes(),
                "Boss command icon mismatch")
        # 16 and 27 need all four guest requests. Hermes keeps the two
        # native C/E routes used in prepare_eboss_assets.commands_ui.
        for style in (range(4) if cid != 32 else (0, 3)):
            key = f"vs_com{cid:02}_{style}.dds"
            out.add(prefix+VS+key, data, "eboss_quick" if cid != 32 else "hermes_quick",
                    keys=aliases(VS, key), labels=labels, size=(512, 80))


# --- APM & VS command cards ---


def set_preview_name(card, loc, index, label, col):
    cell = Image.new("RGBA", (col, 20))
    glyph = fit(label, PREVIEW[loc.lang], col-4, 14, edge=1.75, slant=.20,
                expand=1 if loc.lang == "kor" else 0, row=True)
    put(cell, (2, 1, col-2, 19), glyph, "left")
    internal(cell, (label, index))
    card.paste(cell, (0, index*20))


def inventory(graphics, cards, rows):
    require(len(rows) == 95, "Japanese preview manifest changed")
    audit = {}
    for slot, col in (("jpn", 158), ("eng", 254)):
        prefix = f"apm_com/{slot}/"
        actual = {k[len(prefix):] for k in cards.entries if k.startswith(prefix)}
        expected = {f"apm_com_{cid:02}_{p}p_{m}.bmp" for cid in ct.APM_FINISHERS
                    for p in (1, 2) for m in range(3)}
        require(actual == expected | {"apm_com_default_1p.bmp", "apm_com_default_2p.bmp"}, prefix)
        require(len(expected) == 186, prefix)
        for name in actual:
            ct.open_bmp(cards.read(prefix+name), 160, 720, "RGB")
        prefix = VS+slot+"/"
        keys = {k[len(prefix):] for k in graphics.entries if k.startswith(prefix)}
        require(keys >= rows.keys() and len(keys) == 124, (slot, "VS card inventory"))
        unknown = keys - rows.keys()
        placeholders = {opening(graphics.read(prefix+k)).tobytes() for k in unknown}
        require(len(unknown) == 29 and len(placeholders) == 1, "Expected identical ??? placeholder cards")
        for name, words in rows.items():
            image = opening(graphics.read(prefix+name))
            require(image.size == (512, 80), name)
            alpha = image.getchannel("A").point(_ALPHA_GT32_LUT)
            for i in range(4):
                region = alpha.crop((0, i*20, col, i*20+20))
                require(bool(region.getbbox()) == (i < len(words)), (slot, name, i))
            require(not alpha.crop((col-1, 0, col, 80)).getbbox(), (name, "column seam"))
        audit[slot] = dict(apm_bmp=len(expected), apm_default=2, vs_png=len(rows), vs_unknown=len(unknown),
                           name_column=col, apm_prefix=f"apm_com/{slot}/", vs_prefix=prefix)
    return audit


def build_preview_cards(out, lang, graphics, rows, *, moves_dir=CONTENT):
    """Localize the native name column only. Preserve all input icons, even transparent RGB."""
    loc = lang if isinstance(lang, Locale) else Locale(lang, Path(moves_dir), rows)
    col = 158 if loc.lang == "kor" else 254
    for name, originals in rows.items():
        cid, moon = int(name[6:8]), int(name[9])
        if not loc.ready and (cid, moon) not in SAMPLE_SET:
            continue
        key = f"{VS}{loc.slot}/{name}"
        before = opening(graphics.read(key))
        image = before.copy()
        labels = [loc.move(src) for src in originals]
        for i, label in enumerate(labels):
            set_preview_name(image, loc, i, label, col)
        bosses.unchanged_outside(before, image, [(0, 0, col, 20*len(labels))])
        out.png(card_path(loc, key), image, "vs_command", keys=[key], labels=labels,
                sample=not loc.ready, size=(512, 80))


def card_path(loc, key):
    prefix = "" if loc.ready else "samples/"
    return f"{prefix}{loc.lang}/base/{key}"


def moon_cap(jp, en, cid, moon, reference):
    """Exactly the backing from command_textures.letter_apm_name, before new ink."""
    cap = ct.APM_MOON_TOP
    if cid in ct.APM_MOON_REFERENCES:
        return jp[moon].crop(cap)
    transmission, foreground = reference
    exposed = np.array([group[ct.APM_HALF_MOON].crop(ct.APM_MOON_MATTE) for group in (jp, en)])
    chroma = exposed.max(axis=-1) - exposed.min(axis=-1)
    y, x = np.indices(chroma.shape[1:])
    matte = exposed[chroma.argmax(axis=0), y, x]
    covered = cv2.dilate((chroma.max(axis=0) <= 2).astype(np.uint8), np.ones((3, 3), np.uint8))
    matte = cv2.inpaint(matte, covered, 2, cv2.INPAINT_NS)
    l, t, r, b = cap
    ml, mt = ct.APM_MOON_MATTE[:2]
    region = np.s_[t-mt:b-mt, l-ml:r-ml]
    back = matte[region] * transmission[moon, :, :, None] + foreground[moon]
    restored = np.clip(np.rint(back), 0, 255).astype(np.uint8)
    stock = np.array([group[moon].crop(cap) for group in (jp, en)], dtype=np.int16)
    dist = np.max(abs(stock-restored), axis=-1)
    y, x = np.indices(dist.shape[1:])
    nearest = stock[dist.argmin(axis=0), y, x]
    colored = stock[0].max(axis=-1)-stock[0].min(axis=-1) > 2
    shared = np.all(stock[0] == stock[1], axis=-1) & colored & ~covered[region].astype(bool)
    clean_pixels = (dist.min(axis=0) <= 2) | shared
    restored[clean_pixels] = nearest[clean_pixels]
    return Image.fromarray(restored)


def clear_stock_type(image, box, donors=(), *, red=False, name=False):
    """Inpaint only stock neutral/red typography, borrowing exposed violet art first."""
    pixels = np.array(image.crop(box))
    kernel = np.ones((5, 5), np.uint8)
    core = ct.apm_ink(pixels, red, threshold=90 if name else 58)
    if name:
        # Nanaya's 2P name has no black outline. Its antialiased edge
        # inherits the violet portrait's chroma, unlike the other plates.
        core |= (pixels.min(axis=2) > 74) & (np.ptp(pixels, axis=2) < 22)
    mask = cv2.dilate(core.astype(np.uint8), kernel)
    require(mask.any(), (box, "no donor ink"))
    if donors:
        a, b = [np.asarray(d.crop(box)) for d in donors]
        # English phases have independent vertical layouts. Never borrow
        # a button or arrow from a taller/shorter donor row.
        clean_pixels = (np.all(a == b, axis=2) & (a[:, :, 2] > a[:, :, 1])
                        & (a[:, :, 2] > a[:, :, 0]) & (np.ptp(a, axis=2) > 12))
        clean_pixels &= ~cv2.dilate(ct.apm_ink(a, red, threshold=85).astype(np.uint8), kernel).astype(bool)
        keep = clean_pixels & mask.astype(bool)
        pixels[keep] = a[keep]
        mask[keep] = 0
    cleared = cv2.inpaint(pixels, mask, 2, cv2.INPAINT_NS)
    # Exclude the cap from the residual test. Its full bounds are replaced
    # separately and compared byte-for-byte after packing the card.
    area = cleared[:, :ct.APM_MOON_TOP[0]-box[0]] if name else cleared
    if name or box[2]-box[0] == 146:
        require(not ct.apm_ink(area, False, threshold=115).any(), ("Old APM ink", box))
        if not name:
            r, g, b = area.astype(np.int16).transpose(2, 0, 1)
            require(not ((r > 49) & (r > g+40) & (abs(g-b) < 4)).any(), ("Red APM residue", box))
    image.paste(Image.fromarray(cleared), box[:2])


def apm_rows(original, path):
    """The English bank has variable, occasionally three-line, names. Detect
    the high-red horizontal rules rather than painting Japanese coordinates."""
    data = np.asarray(original).astype(np.int16)[:, 7:153]
    r, g, b = data.transpose(2, 0, 1)
    bars = np.where(((r >= 225) & (g < 24) & (b < 24)).sum(axis=1) > 47)[0]
    previous = None
    for pos in bars[bars >= 395]:
        bottom = int(pos)
        if previous is None:
            top = 395
        else:
            # Find the gap below the previous button circle and its small
            # "or". On Mech-Hisui's English 2P full-moon card the last red
            # outline meets the down arrow, but their x ranges separate.
            band = data[previous+17:bottom]
            r, g, b = band.transpose(2, 0, 1)
            core = ct.apm_ink(band, False, threshold=95) | ((r >= 165) & (g <= 115) & (b <= 115))
            scan = np.where(core.any(axis=1))[0] + 17
            gap = next(((int(a), int(b)) for a, b in zip(scan, scan[1:]) if 20 <= a <= 34 and b-a >= 2), None)
            if gap:
                end, start = gap
                top = previous + min(end+4, (end+start+1)//2)
            else:
                require(path == "apm_com/eng/apm_com_14_2p_1.bmp" and bottom == 664, path)
                top = 632
        require(bottom-top >= 17, (path, top, bottom))
        yield 7, top, 153, bottom
        previous = bottom


def balanced_lines(label, face):
    choices = []
    for m in _BALANCED_SPLIT_RE.finditer(label):
        left, right = label[:m.start()].rstrip(), label[m.end():].lstrip()
        if not left or not right or right.startswith(("-", ":", "/")) or left.endswith("("):
            continue
        w0, w1 = (ink(t, face).width for t in (left, right))
        choices.append((max(w0, w1), left, right))
    if choices:
        return min(choices)[1:]
    return (label,)


def put_apm_label(image, box, loc, label, right, *, red=False, name=False):
    left, top, end, bottom = box
    w, h = end-left, bottom-top
    face = BOLD[loc.lang] if name else PREVIEW[loc.lang]
    outline = (109, 0, 0) if red else (0, 0, 0)
    src = ink(label, face, row=not name)
    # Keep ordinary rows on the original baseline. Split unwieldy names
    # at word boundaries only if the host interval admits two clean rows.
    natural = src.width/src.height
    two = not name and natural > 13.3 and h >= 29
    lines = balanced_lines(label, face) if two else (label,)
    if len(lines) == 2:
        gap = 1
        line_h = min(16, (h-gap)//2)
        y = bottom-(2*line_h+gap)
        regions = [(left, y, end, y+line_h), (left, y+line_h+gap, end, bottom)]
        height = min(14, line_h-2)
        edge = 1.0
    else:
        edge = 1.75 if name or red else 1
        height = min(19 if name else 14, h-2*math.ceil(edge))
        if name:
            height = min(height, max(14, round(w*1.45 / natural)))
        regions = [box if name else (left, max(top, bottom-20), end, bottom)]
    result = []
    for line, region in zip(lines, regions, strict=True):
        glyph = fit(line, face, w, height, edge=edge, border=outline, row=not name)
        result.append(put(image, region, glyph, "right" if right else "left"))
    return result


def duo_conditions(image, loc, moon, bars):
    changes = []
    duo = loc.bank.get("apm_duo_conditions", {})
    for row, who in ct.APM_DUO_CONDITIONS[moon].items():
        name = translated(duo.get(who), loc.lang) or loc.chars[5 if who == "翡翠" else 6]
        y = bars[row][3]
        if loc.lang == "kor":
            lines = (name, translated(duo.get("操作时"), loc.lang) or "조작 시")
            box = (7, y+2, 39, y+32)
        else:
            fallback = {"rus": "За", "fra": "Avec", "spa": "Con"}[loc.lang]
            lines = (translated(duo.get("操作时"), loc.lang) or fallback, name)
            box = (7, y+1, 70 if row >= 3 else 54, y+28)
        clear_stock_type(image, box)
        left, top, end, bottom = box
        for n, label in enumerate(lines):
            y0 = top+1+n*12
            glyph = fit(label, BOLD[loc.lang], end-left-1, 9, edge=.75)
            put(image, (left, y0, end, y0+12), glyph)
        changes.append(box)
    return changes


def build_apm_cards(out, lang, pack, rows, *, moves_dir=CONTENT):
    loc = lang if isinstance(lang, Locale) else Locale(lang, Path(moves_dir), rows)
    out.audit.setdefault(loc.lang, {})

    @lru_cache(maxsize=16)
    def card(path):
        raw = pack.read(path)
        return (raw, *ct.open_bmp(raw, 160, 720, "RGB"))

    reference = ct.apm_moon_reference(card)
    layout = set()
    count = 0
    min_gap = 160
    for cid in ct.APM_FINISHERS:
        for player in (1, 2):
            def key(slot, m):
                return f"apm_com/{slot}/apm_com_{cid:02}_{player}p_{m}.bmp"

            phases = [m for m in range(3) if loc.ready or (cid, m) in SAMPLE_SET]
            if not phases:
                continue
            jp, en = [[card(key(slot, m))[1] for m in range(3)] for slot in ("jpn", "eng")]
            en_bars_cache = {}

            def get_en_bars(m):
                if m not in en_bars_cache:
                    en_bars_cache[m] = list(apm_rows(en[m], key("eng", m)))
                return en_bars_cache[m]

            for moon in phases:
                path = key(loc.slot, moon)
                raw, before, offset = card(path)
                image = before.copy()
                donors = [item for item in (jp if loc.lang == "kor" else en) if item is not before]
                cap = moon_cap(jp, en, cid, moon, reference)
                clear_stock_type(image, ct.APM_NAME_BOX, name=True)
                image.paste(cap, ct.APM_MOON_TOP)
                boxes = put_apm_label(image, (10, 343, 109, 368), loc, loc.chars[cid], False, name=True)
                gap = ct.APM_MOON_TOP[0]-max(b[2] for b in boxes)
                require(gap >= 1 and image.crop(ct.APM_MOON_TOP).tobytes() == cap.tobytes(),
                        (path, "moon cap overlap"))
                min_gap = min(gap, min_gap)
                changes = [ct.APM_NAME_BOX]
                moves = apm_sources(cid, moon, rows)
                bars = get_en_bars(moon) if loc.slot == "eng" else list(apm_rows(before, path))
                if loc.slot == "eng" and any(get_en_bars(m) != bars for m in range(3) if m != moon):
                    donors = []
                layout.add(tuple(b[3] for b in bars))
                require(len(moves) == len(bars), (path, moves, bars))
                labels = [loc.chars[cid]]
                for i, (box, src) in enumerate(zip(bars, moves, strict=True)):
                    last = i == len(moves)-1
                    red = last or (cid == 4 and i == 3)
                    label = loc.move(src, finisher=cid if last else None, apm=True)
                    labels.append(label)
                    if path == "apm_com/eng/apm_com_14_2p_1.bmp" and last:
                        # Black matte. Preserve the arrow tips at x45/57.
                        for overlap in ((7, 628, 45, 629), (46, 628, 57, 629), (7, 629, 64, 632)):
                            image.paste((0, 0, 0), overlap)
                            changes.append(overlap)
                    clear_stock_type(image, box, donors, red=red)
                    x0, y0, x1, y1 = box
                    put_apm_label(image, (x0+3, y0, x1-3, y1-1), loc, label, player == 1, red=red)
                    changes.append(box)
                if cid == 4:
                    changes.extend(duo_conditions(image, loc, moon, bars))
                bosses.unchanged_outside(before, image, changes)
                data = ct.save_bmp(raw, offset, image)
                check, check_offset = ct.open_bmp(data, 160, 720, "RGB")
                require(data[:offset] == raw[:offset] and offset == check_offset and len(data) == len(raw)
                        and image.tobytes() == check.tobytes(), path)
                require(check.crop(ct.APM_MOON_TOP).tobytes() == cap.tobytes(), path)
                out.add(card_path(loc, path), data, "apm_com", keys=[path], labels=labels,
                        sample=not loc.ready, size=(160, 720))
                count += 1
    require(count == (186 if loc.ready else 2*len(SAMPLES)), "APM inventory")
    out.audit[loc.lang].update(apm_layouts=len(layout), caps_verified=count, cap_overlap_pixels=0,
                               min_cap_gap=min_gap, detected_label_residue_pixels=0)


# --- Contact sheets & build ---


class Sheet:
    def __init__(self, width, height, title, detail):
        self.image = Image.new("RGBA", (width, height), "#111a2b")
        self.draw = ImageDraw.Draw(self.image)
        self.draw.rectangle((0, 0, width, 4), fill="#79e2cb")
        self.text(22, 14, title, 22, "#ecf4ff")
        self.text(22, 46, detail, 15, "#aec5dd")

    def text(self, x, y, label, px=14, color="#80e5d2"):
        self.draw.text((x, y), str(label), font=font_info("segoeuib", px)[0], fill=color, anchor="lt")

    def panel(self, x, y, w, h, row=0):
        self.draw.rectangle((x, y, x+w-1, y+h-1), fill=("#283753", "#334560")[row % 2])

    def place(self, image, x, y, scale=1):
        if scale != 1:
            image = image.resize((image.width*scale, image.height*scale), Image.Resampling.NEAREST)
        require(x >= 0 and y >= 0 and x+image.width <= self.image.width and
                y+image.height <= self.image.height, (x, y, image.size))
        self.image.alpha_composite(image, (x, y))


def legacy_review(out, loc):
    lang = loc.lang
    mbac = f"{lang}/mbac/art/"
    rush = f"{lang}/boss_rush/"
    w = 512 if lang == "kor" else 256
    right = 362+w
    s = Sheet(right+616, 1188, "MBAC   /   AA BOSS RUSH       " + lang.upper(),
              "24 extended stages     /     8 extra nameplates     /     8 Boss Rush plates     /     Black G666 lettering")
    s.text(24, 83, "ID")
    s.text(71, 83, "STAGE SELECT")
    s.text(345, 83, f"NEXT STAGE    /    MAP_BG0{loc.slot_index}")
    for row, i in enumerate(STAGES):
        y = 112+row*44
        s.panel(20, y, 318+w, 40, row)
        s.text(31, y+14, f"{i:02}")
        s.place(out.picture(mbac+f"grp/bgselect/chr_stsel{i:02}.dds"), 68, y+4)
        s.place(out.picture(mbac+f"grp/nextstage_aa/bg_name/map_bg0{loc.slot_index}{i:02}.dds"), 338, y+4)
    for col, header in enumerate(("MBAC", "BOSS RUSH")):
        x = right+col*297
        s.text(x, 83, header)
        for row, actor in enumerate(((26, 27, 26, 27, 70, 71, 72, 73) if not col else
                                     (16, 53, 58, 59, 72, 73, 85, 16))):
            story = row >= 2 if not col else row == 7
            leaf = f"{STORY}st_name00_{actor:02}.dds" if story else f"{MAP}map_cn{actor:02}.dds"
            sprite = out.picture((rush if col else mbac)+leaf)
            y = 112+row*54
            s.panel(x, y, 286, 50, row)
            s.text(x+9, y+18, f"{'S' if story else 'M'}{actor}", 12)
            s.place(sprite, x+30+(256-sprite.width)//2, y+9)
    s.text(right, 564, "EX    /    CHAOS_M00     +     ORIGINAL SEAL")
    s.panel(right, 598, 583, 566)
    s.place(out.picture(f"{lang}/mbac/data/g_chaos.pat"), right+35, 622)
    out.review(f"review_mbac_br_{lang}.png", s.image)


def boss_review(out, locales):
    s = Sheet(24 + 638 * len(locales), 1120, "ECLIPSE   /   GIANT BOSSES",
              "Slots 32 and 33     /     primary and romanized names     /     P1 and P2     /     pause and quick commands")
    for idx, loc in enumerate(locales):
        x = 24+idx*638
        lang = loc.lang
        base = f"{lang}/base/eboss/"
        s.text(x, 84, lang.upper()+"     /     "+loc.slot.upper()+"   SLOT", 18, "#f9d28b")
        s.text(x, 120, "SELECT     /     P1")
        s.text(x+321, 120, "P2")
        for side in (0, 1):
            left = x+side*310
            s.panel(left, 145, 302, 155, side)
            for kind in (0, 1):
                atlas = out.picture(base+CSS+f"csel_name0{kind}_{side}.png")
                for j in (0, 1):
                    tile = atlas.crop(bosses.name_box(kind, 32+j))
                    s.place(tile, left+67, 151+j*70+kind*31)
        s.text(x, 322, "ECLIPSE    /    144 x 64    /    2x")
        style = out.picture(base+CSS+("csel_style00.png" if lang == "kor" else "csel_style00_eng.png"))
        for side in (0, 1):
            y = 368+side*64
            left = x+side*310
            s.panel(left, 350, 302, 142, side)
            s.place(style.crop((288, y, 432, y+64)), left+7, 357, 2)
        s.text(x, 515, "COMMAND LIST    /    BGRA32")
        for j, cid in enumerate((16, 27)):
            left = x+j*310
            s.panel(left, 542, 302, 50, j)
            s.text(left+10, 559, cid)
            s.place(out.picture(base+CNAME+f"com_cname{cid}.bmp"), left+38, 550)
        for j, cid in enumerate((16, 27, 32)):
            y = 621+160*j
            slots = "0   1   2   3" if cid != 32 else "0   3"
            s.text(x, y, f"VS   /   {cid}       SLOTS     {slots}")
            s.panel(x, y+26, 612, 108, j)
            s.place(out.picture(base+VS+f"vs_com{cid}_0.dds"), x+20, y+40)
    out.review("review_eboss_4lang.png", s.image)


def command_review(out, locales):
    s = Sheet(1730, 106 + 692 * len(locales), "APM   /   VS COMMANDS",
              "Native-size BMP crops    /    alternating 1P and 2P    /    opposite-side nameplates below    /    native VS input column")
    for idx, loc in enumerate(locales):
        top = 92+692*idx
        state = "FULL MOVE BANK" if loc.ready else "SAMPLES ONLY"
        s.text(23, top, f"{loc.lang.upper()}     /     {loc.slot.upper()}     /     {state}", 18, "#f9d28b")
        s.text(1176, top, "VS    /    512 x 80    /    RGBA", 16)
        for j, (cid, moon) in enumerate(SAMPLES):
            x = 23+163*j
            player = 1+j%2
            s.text(x, top+36, f"ID {cid:02}     /     {player}P     /     {moon}", 13)
            def apm(side):
                return out.picture(card_path(loc, f"apm_com/{loc.slot}/apm_com_{cid:02}_{side}p_{moon}.bmp"))
            s.place(apm(player).crop((0, 324, 160, 720)), x, top+61)
            other = apm(3-player)
            s.text(x, top+480, f"ID {cid:02}     /     {3-player}P     /     {moon}", 13)
            s.place(other.crop((0, 250, 160, 402)), x, top+502)
            s.panel(1174, top+36+j*89, 532, 84, j)
            vs = card_path(loc, f"{VS}{loc.slot}/vs_com{cid:02}_{moon}.png")
            s.place(out.picture(vs), 1184, top+38+j*89)
    out.review("review_apm_vs_sample.png", s.image)


def build(game, moves_dir, strict=False):
    graphics_pac, stories_pac, cards_pac = (FilePac(game/f"000{i}.p") for i in (3, 7, 8))
    rows = read_json(SOURCE / "data/preview_moves.json")
    jp = read_json(CONTENT / "jpn/base/moves_jp.json")
    require({int(k): v for k, v in jp["apm_finishers"].items()} == ct.APM_FINISHERS,
            "Finisher source mapping changed")
    locales = [Locale(lang, moves_dir, rows) for lang in HOST]
    if strict:
        for loc in locales:
            require(loc.ready, (loc.lang, "Missing move entries", loc.missing))
    out = Output()
    fixes = read_json(SOURCE / "data/boss_rush_fixes.json")["nameplates"]
    out.audit["builder_sha256"] = sha256_file(Path(__file__))
    out.audit["preview_manifest_sha256"] = sha256_file(SOURCE / "data/preview_moves.json")
    pat, commands = original_pat(), boss_commands(game)
    with graphics_pac.batch() as graphics, stories_pac.batch() as stories, cards_pac.batch() as cards:
        out.audit["stock"] = inventory(graphics, cards, rows)
        for loc in locales:
            print(loc.lang, "full" if loc.ready else "samples", "missing", len(loc.missing), flush=True)
            out.audit[loc.lang] = dict(native_slot=loc.slot, inputs=loc.inputs, missing_moves=loc.missing,
                                       command_status="complete" if loc.ready else "samples_only",
                                       pat_page=ex.lettering_page(pat), pat_original=digest(pat))
            build_legacy(out, loc, graphics, stories, pat, fixes=fixes)
            build_css(out, loc, graphics)
            build_boss_cards(out, loc, graphics, commands)
            build_apm_cards(out, loc, cards, rows)
            build_preview_cards(out, loc, graphics, rows)
            legacy_review(out, loc)
            vs_prefix = card_path(loc, VS)
            require(sum(1 for row in out.records.values() if row["group"] == "vs_command"
                        and row["rel_path"].startswith(vs_prefix)) == (95 if loc.ready else len(SAMPLES)),
                    "Preview card inventory")
    boss_review(out, locales)
    command_review(out, locales)
    out.write()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=default_game_dir(), help="Read-only Steam installation")
    parser.add_argument("--moves-dir", type=Path, default=CONTENT,
                        help="Root containing <lang>/base/moves.json for kor/rus/fra/spa")
    parser.add_argument("--require-moves", action="store_true", help="Fail before output if a move bank is incomplete")
    options = parser.parse_args()
    build(options.game, options.moves_dir.resolve(), options.require_moves)
