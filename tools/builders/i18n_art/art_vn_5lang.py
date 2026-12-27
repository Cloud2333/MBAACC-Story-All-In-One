"""Render and verify Korean/Russian Re-ACT VN cards and the original 80-slot roll.

Run with python -B. The only target is .build/work/i18n_5lang_art/vn.
Optional source/content/{kor,rus}/vn/vn_{ko,ru}.json supplies ui and credits.
Use bg_cards there or in vn_{ko,ru}_bg_cards.json, keyed by BG number.
Values are strings or arrays of lines. BG90 uses ○○ as a drawing instruction.
The last layer wins. Missing translations come from the Japanese-based copy below.
"""

import argparse
from functools import lru_cache
from hashlib import sha256
from io import BytesIO
import json
import os
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[3]
PACKAGE = ROOT / "vn_ingame/packages/react-story-opening"
V2 = ROOT / ".build/work/vn_v2"
OUT = ROOT / ".build/work/i18n_5lang_art/vn"
FONTS = Path(os.environ["WINDIR"]) / "Fonts"
sys.path.insert(0, str(ROOT / "vn_ingame"))
import background_text as bg

LANGS = {"kor": "ko", "rus": "ru"}
HEADINGS = {0, 17, 28, 44, 50}
IDS = sorted(i for i in range(124) if bg.regions(i))
TITLES = {i: "chapter.mb" + key for i, key in zip(bg.CHAPTER, bg.TITLE_KEYS, strict=True)}
LOGO_SHA = "d67d562d3888701080fbc098a5064e3ba2fabffee8d7cc7fdcfb12a54880b217"
BLACK, WHITE, RED = bg.BLACK_SHADOW, bg.WHITE, bg.RED

# Japanese UI titles follow TITLE_KEYS, not the insertion order of the UI table.
# Sion's calculations alternate panels. 61 and 62 show the same words.
KO = {
    120: "월희", 121: "이것이 광기의 꿈이라면", 122: "환영의 여름, 피로 물든 거짓의 밤",
    123: "제6 프로그램 이상",
    77: "해후와 재림", 78: "아틀라스의 딸", 79: "아틀라스의 연금술사",
    80: "무더위, 곳에 따라 거짓말.", 81: "노래하라, 그대들 파리처럼",
    82: "출진하는 아가씨들", 83: "이거 난감한데", 84: "머나먼 이별",
    85: "그리워하는 것조차 죄", 86: "밤에 그 이름을 부르면",
    87: "자칭 카오스", 88: "자칭 나나야", 89: "그림자극의 거리에서",
    90: "싸워라, 우리들의 ○○히스이", 91: "환영의 여름, 거짓의 왕",
    92: "거짓의 왕", 93: "동이 트면", 94: "환영의 여름", 95: "타타리의 밤",
    96: "월희 여담", 97: "최강의 적", 98: "진정한 최강의 적",
    33: "공원", 34: "고층 빌딩 ‘슈라인’ 앞", 39: "고층 빌딩 ‘슈라인’ 옥상",
    54: "토오노 가문의 지하 왕국", 55: "뒷골목", 56: "토오노 저택 대홀",
    57: "그림자극의 거리", 58: "토오노 저택 본관 앞",
    61: ("경도로는 잴 수 없고 시간에도 규칙성이 없다.\n"
         "그래도 예측한 구간 안에 나타난다.\n"
         "무에서 생겨나는 게 아니다. 우연에 기대지 마라.\n"
         "우연처럼 보이는 게 필연이다. 말은 다 모였다.\n"
         "수가 정해지면 미래를 계산하기는 쉽다."),
    63: ("나는 왜 자원했을까?\n사건은 서유럽의 한 산골 마을에서 일어났다.\n"
         "연금술사가 필요하다면 프라하에서 고르면 된다.\n"
         "그런데도 교회는 우리 아틀라스원에 도움을 청했다."),
    64: ("먼저 조건을 한정한다. 지형, 문화, 인구에\n"
         "세계 정세의 시뮬레이션을 더한다.\n"
         "우연히 두각을 나타낼 인재도 고려한다.\n"
         "모형은 이천 개면 충분하다. 수치가 모이면 시작.\n"
         "모든 가능성을 따질 필요는 없다."),
    65: ("내가 먼저 손을 들었다. 계산이 필요하다고\n"
         "하기에 내가 계산하면 되겠다고 생각했다.\n"
         "그래, 우리는 계산해야 한다.\n그것이 아틀라스 연금술사의 근본이자 전부다."),
    66: ("후보를 추린다. 지구상에서 조건에 맞는 구간은\n"
         "모두 102,500곳. 그만큼 많은 곳에 나타날 수 있다.\n"
         "기압을 재면 태풍이 언제 어디서 발생할지\n"
         "알 수 있듯이, 그것이 나타날 순서도\n어느 정도 예측할 수 있다."),
    67: ("마술회로가 부족한 우리는 마력으로 신비를\n"
         "행사할 수 없다. 그래서 유일하게 자유로이\n"
         "다룰 수 있는 두뇌로 신비를 실현한다.\n"
         "별을 읽고, 바람을 읽고, 사람의 마음을 읽고,\n세계를 읽는다."),
    68: ("문제는, 문제는, 문제는…… 그래.\n"
         "무엇을 첫째 조건으로 삼았는지 추론해야 한다.\n"
         "무엇이 이 현상을 낳았지? 그것은 무엇을 원했지?\n"
         "영원? 설마. 왜 그런 발상을 할 필요가 있지?"),
    69: ("정보를 모아 현상의 계통수를 만든다.\n"
         "라플라스의 악마는 늘 우리 뇌에 깃들어 있다.\n"
         "무한에 가까운 확률에 간섭해 유한한 전개식을\n"
         "세우고, 거기서 ‘미래’를 ‘읽는다’."),
    70: ("영원히 사는 데 의미가 있을까? 정말로?\n불가능을 가능하게 만들고 싶어서?\n"
         "아아, 우리는 왜 그토록 인간이기를 고집할까."),
    71: "멈춰. 멈춰. 멈춰. 멈춰.", 72: "그만둬. 그만둬. 그만둬. 그만둬.",
    73: "3번 정지.", 74: "7번 정지.", 75: "2번 정지.", 76: "6번 정지.",
}

RU = {
    120: "Цукихимэ", 121: "Если это безумный сон", 122: "Лето иллюзий, ночь кровавой лжи",
    123: "Сбой программы № 6",
    77: "Встреча и возвращение", 78: "Дочь Атласа", 79: "Алхимик Атласа",
    80: "Зной, местами ложь.", 81: "Пойте же, словно мухи",
    82: "Барышни идут в бой", 83: "Вот так беда", 84: "Далёкое прощание",
    85: "Тосковать о прошлом уже грех", 86: "Если ночью позвать по имени",
    87: "Самозваный Хаос", 88: "Самозваный Наная", 89: "В городе теней",
    90: "В бой, наша ○○Хисуи!", 91: "Лето иллюзий, король лжи",
    92: "Король лжи", 93: "Когда рассветёт", 94: "Лето иллюзий", 95: "Ночь ТАТАРИ",
    96: "Интерлюдия «Цукихимэ»", 97: "Сильнейший враг", 98: "Истинно сильнейший враг",
    33: "Парк", 34: "У небоскрёба «Шрайн»", 39: "На крыше небоскрёба «Шрайн»",
    54: "Подземное царство Тоно", 55: "Переулок", 56: "Холл особняка Тоно",
    57: "Город теней", 58: "Перед особняком Тоно",
    61: ("Долгота не даёт ответа. Во времени нет порядка. "
         "Но оно явится в расчётных пределах. Из ничего оно не родится. "
         "Не верь в случай. За ним стоит судьба. Все фигуры на месте. "
         "Зная ходы, легко вычислить будущее."),
    63: ("Зачем я вызвалась? Всё случилось в горной деревне на западе Европы. "
         "Если нужен алхимик, в Праге их немало. И всё же Церковь обратилась за помощью "
         "к нам, в {atlas_institute}."),
    64: ("Задам условия. Местность, культура, население. Смоделирую обстановку в мире. "
         "Учту и тех, чей дар раскроется случайно. Двух тысяч моделей хватит. "
         "Будут данные — начну. Перебирать все варианты незачем."),
    65: ("Я сама подняла руку. Они сказали, что нужны расчёты. Я подумала, что возьму их на себя. "
         "Да, мы должны вычислять. Для алхимиков Атласа в этом основа всего. В этом вся наша суть."),
    66: ("Сузим круг поисков. На Земле подходят 102 500 участков. Оно может явиться на любом из них. "
         "По давлению воздуха можно узнать, где и когда зародится тайфун. Так же можно "
         "прикинуть очерёдность его появлений."),
    67: ("У нас мало магических цепей. Нам не сотворить таинства силой магии. "
         "Но в нашей власти остался разум. Им мы и творим таинства. "
         "Мы читаем по звёздам и ветру, читаем в сердцах людей и в самом мире."),
    68: ("Вопрос, вопрос, вопрос... Да. Что для него важнее всего? Надо это выяснить. "
         "Что породило это явление? К чему оно стремилось? К вечности? "
         "Быть не может. Зачем вообще так думать?"),
    69: ("Соберу сведения и составлю родословное древо явлений. Демон Лапласа вечно живёт в нашем уме. "
         "Мы влияем на почти бесконечное число вероятностей, строим конечный ряд "
         "и «читаем» в нём «будущее»."),
    70: ("Есть ли смысл жить вечно? Правда ли есть? Чтобы сделать невозможное возможным? "
         "Ах, почему мы так упорно цепляемся за право оставаться людьми?"),
    71: "Стой. Стой. Стой. Стой.", 72: "Хватит. Хватит. Хватит. Хватит.",
    73: "№ 3 стоп.", 74: "№ 7 стоп.", 75: "№ 2 стоп.", 76: "№ 6 стоп.",
}

# Right-only credits keep their original slots and professional aliases.
STAFF = {
    0: ("MELTY BLOOD　제작진", "Создатели MELTY BLOOD"),
    3: ("제작　와타나베 제작소 / TYPE-MOON", "Производство　Watanabe Seisakusho / TYPE-MOON"),
    6: ("주범　나리타 노부야", "Главный зачинщик　Нобуя Нарита"),
    9: ("캐릭터 디자인 / 원화　타케우치 타카시", "Дизайн персонажей и рисунки　Такаси Такэути"),
    10: ("시나리오　나스 키노코", "Сценарий　Киноко Насу"),
    13: ("프로그래밍　노하라~", "Программирование　Нохара~"),
    17: ("노벨 파트 제작진", "Визуальная новелла"),
    18: ("시나리오 스크립트　나스 키노코", "Скрипты сценария　Киноко Насу"),
    19: ("스크립트 지원　OKSG", "Помощь со скриптами　OKSG"),
    20: ("음악　KATE", "Музыка　KATE"),
    21: ("James Harris", "James Harris"), 22: ("NUMBER201", "NUMBER201"),
    23: ("효과음　KATE", "Звуковые эффекты　KATE"),
    24: ("배경　GHQ", "Фоны　GHQ"),
    28: ("액션 파트 제작진", "Боевая часть"),
    29: ("캐릭터 도트　가조인", "Спрайты персонажей　Гадзёин"),
    30: ("와가츠마 타케히코", "Такэхико Вагацума"),
    31: ("요시하라 호노카", "Хонока Ёсихара"),
    32: ("man die", "man die"), 33: ("후밋치", "Фумитти"),
    36: ("음악 / 효과음　라이토", "Музыка и звуковые эффекты　Райто"),
    38: ("배경 / 채색　GHQ", "Фоны и работа с цветом　GHQ"),
    42: ("오프닝 영상 구성 / 편집　칸즈키 야시로", "Постановка и монтаж заставки　Ясиро Кандзуки"),
    44: ("오프닝 테마", "Заглавная песня"),
    45: ("작사　호도 쿄", "Слова　Кё Ходо"), 46: ("작곡　라이토", "Музыка　Райто"),
    50: ("특별히 감사드리는 분들 (경칭 생략)", "Особая благодарность (без титулов)"),
    51: ("세이베에", "Сэйбэй"), 52: ("코야마 히로카즈", "Хирокадзу Кояма"),
    53: ("BLACK", "BLACK"), 55: ("F자키 카렌", "F-дзаки Карэн"),
    56: ("와타나베 타이키", "Тайки Ватанабэ"), 58: ("쿠로가네 긴", "Гин Куроганэ"),
    59: ("히이라기 ★ 타쿠미", "Такуми ★ Хиираги"),
    60: ("토미야마 키사라", "Кисара Томияма"), 62: ("에노모토 사토루", "Сатору Эномото"),
    63: ("마츠누마 히로유키", "Хироюки Мацунума"), 64: ("타카미야 히로오미", "Хирооми Такамия"),
    70: ("1999 - 2001　TYPE-MOON", "1999 - 2001　TYPE-MOON"),
    71: ("2002　와타나베 제작소", "2002　Watanabe Seisakusho"),
    78: ("끝", "КОНЕЦ"),
}


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def relative(path):
    return path.relative_to(ROOT).as_posix()


def digest(raw):
    return sha256(raw).hexdigest()


def read(path, inputs):
    data = path.read_bytes()
    inputs[relative(path)] = digest(data)
    return json.loads(data.decode("utf-8-sig"))


def card_values(table):
    """Allow a flat mapping, or named groups containing the same mapping."""
    for key, value in table.items():
        if key.lower() in ("meta", "schema", "language", "credits", "ui"):
            continue
        if isinstance(value, dict) and key.lower() in (
                "opening", "openings", "chapter", "chapters", "locations", "calculations",
                "panels", "stops", "cards_71_72", "status", "cards", "bg_cards"):
            yield from card_values(value)
            continue
        match = re.fullmatch(r"(?:.*[\\/])?(?:BG[_-]?)?(\d+)(?:\.png)?", key, re.I)
        if match:
            i = int(match[1])
        else:
            i = next((n for n, k in TITLES.items() if k == key), None)
        require(i in IDS, f"Unknown VN card {key}")
        if isinstance(value, dict):
            value = next((value[k] for k in ("text", "lines", "rows", "title", "label") if k in value), None)
        if isinstance(value, list):
            if i in bg.CALCULATIONS:
                value = "\n".join(value)
            elif 71 <= i <= 76:
                require(len(value) in (1, len(bg.regions(i))), key)
                value = value[-1]
        require(isinstance(value, str) and value.strip(), f"Empty or invalid BG{i}")
        yield i, value.strip()


def translations(lang, inputs):
    short = LANGS[lang]
    stem = ROOT / f"source/content/{lang}/vn/vn_{short}"
    glossary = read(ROOT / "source/data/glossary_5lang.json", inputs)
    texts = dict(KO if lang == "kor" else RU)
    credits = {f"staff_{n:02}": pair[lang == "rus"] for n, pair in STAFF.items()}
    sources = {i: "builtin" for i in IDS}
    credit_sources = dict.fromkeys(credits, "builtin")
    for suffix in (".json", "_ui.json", "_bg_cards.json"):
        path = stem.with_name(stem.name + suffix)
        if not path.is_file():
            continue
        doc = read(path, inputs)
        name = relative(path)
        ui = doc.get("ui", doc if suffix == "_ui.json" else {})
        for i, key in TITLES.items():
            if key in ui:
                title = re.sub(r"^[A-O]\s*[·•:—–.\-/]\s*", "", ui[key].strip())
                require(title, key)
                texts[i], sources[i] = title, name + "#" + key
        for key, line in doc.get("credits", {}).items():
            require(key in credits and isinstance(line, str) and line.strip(), key)
            credits[key], credit_sources[key] = line.strip(), name
        layer = doc.get("bg_cards", doc if suffix == "_bg_cards.json" else {})
        for i, value in card_values(layer):
            texts[i], sources[i] = value, name + f"#BG{i}"
    if lang == "rus":
        # BG63 ends in the nominative institution name. Limit this spelling
        # correction to the caption, without replacing inflected prose.
        atlas = glossary["lore_terms"]["atlas_institute"][lang]
        texts[63] = texts[63].replace("{atlas_institute}", atlas)
        if texts[63].endswith("Институт Атлас."):
            texts[63] = texts[63].removesuffix("Институт Атлас.") + atlas + "."
    if 62 not in texts:
        texts[62], sources[62] = texts[61], sources[61]
    require(sorted(texts) == IDS and texts[61] == texts[62], f"{lang} BG61/62 mismatch")
    require(texts[90].count("○○") == 1, f"{lang} BG90 must contain the ○○ pair")
    require("★" in credits["staff_59"], f"{lang} missing Hiiragi mark")
    for i, value in texts.items():
        require(re.search("[가-힣]" if lang == "kor" else "[А-Яа-яЁё]", value),
                f"{lang} BG{i} lacks localized text")
    return texts, sources, credits, credit_sources


@lru_cache(None)
def cmap(name):
    with TTFont(FONTS / name, fontNumber=0) as tt:
        return frozenset(tt.getBestCmap())


used_fonts = set()


@lru_cache(None)
def font(name, size):
    used_fonts.add(name)
    return ImageFont.truetype(str(FONTS / name), size)


def face(name, size, text):
    missing = {c for c in text if c != "\n" and ord(c) not in cmap(name)}
    require(not missing, (name, "missing glyphs", missing))
    return font(name, size)


def ink(text, f, stroke=0):
    """Tight ink with spare raster margins so bearings and accents cannot be cut."""
    l, t, r, b = f.getbbox(text, stroke_width=stroke)
    mask = Image.new("L", (r-l+10, b-t+10))
    ImageDraw.Draw(mask).text((5-l, 5-t), text, font=f, fill=255, stroke_width=stroke)
    bbox = mask.getbbox()
    require(bbox and min(bbox[:2]) > 0 and bbox[2] < mask.width and bbox[3] < mask.height,
            ("Empty or clipped glyph", text))
    return mask.crop(bbox)


def slant(mask, lean):
    pad = round(lean * mask.height) + 3
    tilted = mask.transform((mask.width+pad+3, mask.height), Image.Transform.AFFINE,
                            (1, lean, -pad, 0, 1, 0), Image.Resampling.BICUBIC)
    return tilted.crop(tilted.getbbox())


def fit(mask, height, width):
    w = min(width, round(mask.width * height / mask.height))
    require(w > 0, "No room for lettering")
    return mask.resize((w, height), Image.Resampling.LANCZOS)


def inside(rect, bounds):
    l, t, r, b = rect
    return bounds[0] <= l < r <= bounds[2] and bounds[1] <= t < b <= bounds[3]


def paint(image, mask, xy, bounds, color=WHITE):
    x, y = xy
    box = (x, y, x+mask.width, y+mask.height)
    require(inside(box, bounds) and inside(bounds, (0, 0, *image.size)), ("Overflow", box, bounds))
    before = image.crop(box)
    image.paste(color, xy, mask)
    require(mask.getextrema()[1] >= 128 and ImageChops.difference(before, image.crop(box)).getbbox(),
            ("Invisible ink", box))
    return box


def shadow(image, mask, xy, bounds, color=WHITE, shade=BLACK):
    x, y = xy
    paint(image, mask, (x+2, y+2), bounds, shade)
    return paint(image, mask, xy, bounds, color)


def location(image, i, lang, text, donor):
    _, rect, _ = bg.LOCATIONS[i]
    l, t, r, b = rect
    # The same softened transition as location_label(), with a separate glyph pass.
    dim = i in (33, 34)
    clean = (donor.filter(ImageFilter.GaussianBlur(3)) if dim else donor).crop(rect)
    band = clean.crop((0, 416-t, r-l, b-t))
    band = (band.point(lambda v: max(1, round(v * .216))) if dim else Image.new("RGB", band.size, BLACK))
    clean.paste(band, (0, 416-t))
    blend = Image.new("L", clean.size)
    ImageDraw.Draw(blend).rectangle((4, 4, r-l-5, b-t-5), fill=255)
    image.paste(clean, rect, blend.filter(ImageFilter.GaussianBlur(1.6)))
    name = "malgunbd.ttf" if lang == "kor" else "timesbd.ttf"
    mask = slant(ink(text, face(name, 124, text)), .24)
    # Keep the right edge and visual centre tied to the black bar on every card.
    w = 624-l-5
    h = min(31, max(22, round(w * mask.height / mask.width * 1.13)))
    mask = fit(mask, h, w)
    x, y = 624-mask.width, 398+(31-h)//2
    blurred = Image.new("L", (mask.width+8, h+8))
    blurred.paste(mask, (4, 4))
    blurred = blurred.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(.85))
    paint(image, blurred, (x-2, y-2), rect, BLACK)
    return {"font": name, "ink": [paint(image, mask, (x, y), rect)]}


def opening(image, rect, lang, text):
    name = "malgun.ttf" if lang == "kor" else "georgia.ttf"
    f = face(name, 72, text)
    spacing = 28 if lang == "kor" else 16
    width = sum(f.getlength(c) for c in text) + spacing * (len(text)-1)
    mask = Image.new("L", (round(width)+100, 160))
    x = 50
    draw = ImageDraw.Draw(mask)
    for ch in text:
        draw.text((x, 80), ch, fill=255, font=f, anchor="lm")
        x += f.getlength(ch)+spacing
    mask = mask.crop(mask.getbbox())
    mask = mask.resize((min(600, round(mask.width/4)), min(19, round(mask.height/4))),
                       Image.Resampling.LANCZOS)
    box = paint(image, mask, (320-mask.width//2, 281-mask.height//2), rect)
    return {"font": name, "ink": [box]}


def wrap(text, f, preserve_lines=False):
    """Choose whole-word breaks by pixel width. Keep short Russian prepositions attached."""
    rows = text.splitlines()

    def fits(line):
        l, _, r, _ = f.getbbox(line)
        return max(f.getlength(line), r-l) <= 404

    if 1 < len(rows) <= 5 and all(s.strip() and fits(s) for s in rows):
        return rows
    if preserve_lines:
        return []
    # Do not split a figure such as 102 500 or leave the sign № on its own.
    text = re.sub(r"(?<=\d) (?=\d{3}\b)|(?<=№) (?=\d)", "\N{NO-BREAK SPACE}", text)
    words = re.split(r"[ \t\r\n]+", text)
    # Work backwards, minimizing ragged edges and avoiding isolated last words.
    best = {len(words): (0, [])}
    for a in reversed(range(len(words))):
        for end in range(a+1, len(words)+1):
            line = " ".join(words[a:end])
            length = f.getlength(line)
            if length > 404:
                break
            if end not in best or len(best[end][1]) == 5 or not fits(line):
                continue
            tail_cost, tail = best[end]
            gap = 404-length
            cost = tail_cost + gap*gap*(.45 if not tail else 1)
            if tail and words[end-1].lower() in {"и", "а", "но", "в", "с", "к", "на", "от", "из",
                                                "же", "о", "у", "по", "я", "не", "за", "для", "№"}:
                cost += 4500
            if tail and line.endswith((".", "?", "!")):
                cost -= 650
            proposal = [line] + tail
            if a not in best or (len(proposal), cost) < (len(best[a][1]), best[a][0]):
                best[a] = cost, proposal
    return best.get(0, (0, []))[1]


def panel(image, i, lang, text, picture):
    donor, y, _ = bg.CALCULATIONS[i]
    rect, = bg.regions(i)
    image.paste(picture(donor).crop(rect), rect)
    name = "malgunbd.ttf" if lang == "kor" else "georgia.ttf"
    # Prefer the translator's line breaks at a readable size before reflowing.
    for preserve in ((True, False) if "\n" in text else (False,)):
        for size in range(18, 13, -1):
            f = face(name, size, text)
            rows = wrap(text, f, preserve)
            if rows:
                break
        if rows:
            break
    require(rows, ("More than five lines", i, lang))
    require("".join(text.split()) == "".join("".join(rows).split()), ("Dropped text", i))
    boxes = []
    # A common baseline avoids jumps between lines with and without descenders.
    for n, line in enumerate(rows):
        mask, top, _ = bg._render_title_mask(line, f)
        x, y0 = 155, y+21+22*n+round(size*.33)+top
        require(max(mask.width, f.getlength(line)) <= 404, ("Panel overflow", i, line))
        require(not boxes or boxes[-1][3]+2 <= y0, ("Panel collision", i, line))
        boxes.append(shadow(image, mask, (x, y0), rect))
    return {"font": name, "font_size": size, "rows": rows, "ink": boxes,
            "widths": [round(f.getlength(s), 2) for s in rows]}


def alerts(image, i, lang, texts, picture):
    stop = i in (71, 72)
    name = "malgunbd.ttf" if lang == "kor" else ("georgiab.ttf" if stop else "segoeuib.ttf")
    boxes, lines = [], []
    for n, rect in enumerate(bg.regions(i)):
        l, t, r, b = rect
        if stop:
            # Leave the lead-in dash in the original panel.
            clean = picture(62+n).crop(rect)
        else:
            clean = image.crop((l, b, r, b+4)).resize((r-l, b-t), Image.Resampling.BILINEAR)
        image.paste(clean, rect)
        text = texts[(71 if stop else 73)+n]
        lines.append(text)
        for size in range(17 if stop else 16, 12, -1):
            mask = ink(text, face(name, size, text))
            if mask.width <= r-l-5 and mask.height <= b-t-4:
                break
        x, y = l+(3 if stop else 1), (t+b-mask.height)//2-1
        boxes.append(shadow(image, mask, (x, y), rect,
                            RED if stop and n else WHITE, RED if stop and not n else BLACK))
    return {"font": name, "rows": lines, "ink": boxes}


def prefix(source, i, paper):
    """Extract the native numeral and slash *before* clearing the Japanese title."""
    cut = bg.CHAPTER[i][0]
    if i in (94, 97):
        cut = 483  # on the stock cards 5/ extends beyond the old localized mask
    if i == 90:
        # Overlapping x-ranges, but a clear diagonal gap between slash and 戦.
        piece = source.crop((306, 210, 357, 250))
        ImageDraw.Draw(piece).polygon(((50, 10), (50, 39), (21, 39)), fill=paper)
    else:
        piece = source.crop((cut-80, 210, cut, 250))
    box = bg._ink_box(piece, (0, 0, *piece.size), paper)
    require(box and 28 <= box[2]-box[0] <= 50, ("Bad prefix", i, box))
    return piece.crop(box), 210+box[1]


def playful_korean(text, f):
    # The stock dead-end title uses irregular, hand-lettered glyphs.
    result = Image.new("L", (160*len(text), 192))
    x = 4
    for n, ch in enumerate(text):
        if ch.isspace():
            x += 46
            continue
        glyph = ink(ch, f, 2).rotate((-7, 6, -5, 8)[n % 4], Image.Resampling.BICUBIC, expand=True)
        glyph = glyph.crop(glyph.getbbox())
        pos = (x, (35, 24, 39, 29)[n % 4])
        require(x+glyph.width <= result.width and pos[1]+glyph.height <= 192, text)
        result.paste(glyph, pos)
        x += glyph.width+7
    return result.crop(result.getbbox())


def fighting(text, lang, width):
    name = "malgunbd.ttf" if lang == "kor" else "segoeuib.ttf"
    lead, tail = (s.strip() for s in text.split("○○"))
    require(lead and tail, "BG90 needs text on both sides of ○○")
    f = face(name, 128, lead+tail)
    masks = [slant(ink(s, f, 3 if lang == "kor" else 2), .21) for s in (lead, tail)]
    # Reserve the untouched pair of tall, slanted rings even for a long translation.
    ring = bg.fighting_chapter_ring((22, 33))
    scale = min(33/max(m.height for m in masks), (width-62)/sum(m.width for m in masks))
    parts = [fit(m, round(33*m.height/max(p.height for p in masks)), round(m.width*scale))
             for m in masks]
    w = sum(p.width for p in parts)+62
    require(w <= width and 2*ring.width+2+16 == 62, "BG90 ring spacing")
    out = Image.new("L", (w, 33))
    out.paste(parts[0], (0, 0))
    for x in (parts[0].width+8, parts[0].width+32):
        out.paste(ring, (x, 0))
        # The hole must be enclosed after rasterization, with no solid disc or gap.
        test = out.crop((x, 0, x+22, 33)).point(lambda v: 255 if v > 70 else 0)
        require(test.getpixel((11, 16)) == 0 and test.getbbox(), "Solid BG90 ring")
        ImageDraw.floodfill(test, (11, 16), 128)
        require(all(test.getpixel(p) != 128 for p in ((0, 0), (21, 32))), "Open BG90 ring")
    out.paste(parts[1], (w-parts[1].width, 0))
    return name, out, 216


def chapter_mask(i, lang, text, width):
    if i == 90:
        return fighting(text, lang, width)
    if lang == "kor":
        name = "malgun.ttf" if i == 83 else "malgunbd.ttf"
        f = face(name, 120, text)
        if i == 83:
            return name, fit(playful_korean(text, f), 34, width), 214
        glyphs = slant(ink(text, f, 2 if i == 98 else 0), .065 if i != 98 else .13)
        return name, fit(glyphs, 33 if i == 98 else 30, width), 215 if i == 98 else 217
    name = {83: "segoesc.ttf", 98: "timesbd.ttf"}.get(i, "georgia.ttf")
    f = face(name, 144, text)
    glyphs, top, _ = bg._render_title_mask(text, f)
    cap = ink("Н", f).height
    h = min(37, round(glyphs.height * (28 if i == 98 else 27) / cap))
    y = max(211, min(249-h, 244+round(top*h/glyphs.height)))
    return name, fit(glyphs, h, width), y


def chapter(image, source, i, lang, text):
    rect, = bg.regions(i)
    paper = source.getpixel(rect[:2])
    frame = bg._chapter_frame(source, rect, paper)
    require(bool(frame) == (i != 93), ("Unexpected subtitle frame", i))
    old_l, old_r, leg = frame or (400, 580, None)
    number, y = prefix(source, i, paper)
    minimum = 36+old_l-leg if leg is not None else 16
    room = (608 if i == 91 else 580-minimum)-number.width-8
    name, title, top = chapter_mask(i, lang, text, room)
    span = number.width+8+title.width
    if i == 91:
        left = min(old_l, (640-span)//2)
        right = 640-left
    else:
        left, right = min(old_l, 580-span), 580
    new_leg = None if leg is None else leg+left-old_l
    require(left >= minimum and span <= right-left, ("Chapter overflow", i))
    # Keep BG77's edge pixels. Only the title band, subtitle and actual rule
    # segments are allowed to change. Outer side rules retain their source AA.
    title_area = (left, 210, max(right, old_r)+2, 250)
    subtitle_area = (left, 250, max(right, old_r)+2, 270)
    edits = [title_area, subtitle_area]
    image.paste(paper, title_area)
    if frame:
        inner = (old_l+4, 253, old_r-3, 267)
        if (left, right) != (old_l, old_r):
            rebuilt = source.copy()
            rebuilt.paste(paper, subtitle_area)
            bg._draw_extended_frame(rebuilt, source, paper, old_l, old_r,
                                    left, right, leg, new_leg)
            if leg is not None and new_leg != leg:
                edits.extend([(leg-2, 259, leg+3, 372), (new_leg-2, 259, new_leg+3, 372),
                              (new_leg+3, 369, leg+3, 372)])
            for box in edits[1:]:
                image.paste(rebuilt.crop(box), box)
    else:
        inner = (old_l, 250, old_r, 270)
        image.paste(paper, subtitle_area)
    # Copy the original subtitle with all its edge pixels and its native y.
    subtitle = source.crop(inner)
    box = bg._ink_box(subtitle, (0, 0, *subtitle.size), paper)
    require(box, ("Empty subtitle", i))
    subtitle = subtitle.crop(box)
    if not frame or (left, right) != (old_l, old_r):
        sub_xy = ((left+right+1-subtitle.width)//2, inner[1]+box[1])
        image.paste(subtitle, sub_xy)
    else:
        sub_xy = (inner[0]+box[0], inner[1]+box[1])
    sub = (*sub_xy, sub_xy[0]+subtitle.width, sub_xy[1]+subtitle.height)
    require(inside(sub, subtitle_area) and image.crop(sub).tobytes() == subtitle.tobytes(),
            ("Subtitle changed", i))
    x = left+(right-left-span)//2
    require(inside((x, y, x+number.width, y+number.height), title_area), ("Clipped prefix", i))
    image.paste(number, (x, y))
    color = (0, 0, 0) if i in (91, 98) else WHITE
    title_box = paint(image, title, (x+number.width+8, top), title_area, color)
    return {"font": name, "ink": [title_box], "regions": edits, "subtitle": sub,
            "frame": [left, right, new_leg] if frame else None}


def staff_spans(text, name, size, draw):
    runs = []
    for part in re.split("(★)", text):
        if part:
            selected = "seguisym.ttf" if part == "★" and ord(part) not in cmap(name) else name
            f = face(selected, size, part)
            runs.append((part, f, draw.textlength(part, f), selected))
    return runs


def occupied(sheet):
    return [n for n in range(80) if sheet.crop((0, n*60, 512, n*60+60)).getbbox()]


def staff(lang, credits, sources, slots):
    image = Image.new("RGB", (512, 4800))
    draw = ImageDraw.Draw(image)
    layout = {}
    for key, line in sorted(credits.items()):
        slot = int(key[-2:])
        name = (("malgunbd.ttf" if slot in HEADINGS else "malgun.ttf") if lang == "kor" else
                ("segoeuib.ttf" if slot in HEADINGS else "segoeui.ttf"))
        left, sep, right = line.partition("　")
        if slot in HEADINGS:
            left, right = line.replace("　", "  "), ""
        elif not sep:
            left, right = "", line
        for size in range(20, 12, -1):
            sides = [staff_spans(s, name, size, draw) for s in (left, right)]
            widths = [sum(run[2] for run in runs) for runs in sides]
            if sum(widths) <= 432:
                break
        require(sum(widths) <= 432, ("Credit overflow", lang, key, widths))
        y = slot*60+20
        region = (0, slot*60, 512, slot*60+40)
        boxes = []
        for runs, x in zip(sides, (32, 480-widths[1]), strict=True):
            for part, f, advance, selected in runs:
                box = draw.textbbox((x, y), part, font=f, anchor="lm")
                require(inside(box, region), ("Credit outside slot", key, box))
                draw.text((x, y), part, font=f, fill=WHITE, anchor="lm")
                require(image.crop(box).getbbox(), ("Empty credit", key, part))
                boxes.append(box)
                x += advance
        bounds = image.crop(region).getbbox()
        require(bounds and bounds[1] <= 20 <= bounds[3], ("Misaligned credit", key))
        layout[key] = {"text": line, "source": sources[key], "size": size, "y": y,
                       "widths": widths, "boxes": boxes,
                       "fonts": sorted({s[3] for side in sides for s in side})}
    require(occupied(image) == slots, f"{lang} staff slot drift")
    return image, layout


def png(image):
    data = BytesIO()
    image.save(data, format="PNG")
    return data.getvalue()


def checked_image(raw, mode="RGB", size=(640, 480)):
    with Image.open(BytesIO(raw)) as im:
        require((im.format, im.mode, im.size) == ("PNG", mode, size), ("Unexpected PNG", im.mode, im.size))
        im.load()
        return im.copy()


def check_card(result, source, layout):
    diff = ImageChops.difference(result, source)
    require(diff.getbbox() and result.getbbox(), "Unchanged or blank card")
    for box in layout["ink"]:
        require(diff.crop(box).getbbox(), ("No new lettering", box))
    for rect in layout["regions"]:
        require(inside(rect, (0, 0, 640, 480)), ("Invalid edit bounds", rect))
        diff.paste((0, 0, 0), rect)
    require(not diff.getbbox(), ("Pixels changed outside lettering", diff.getbbox()))
    frame = layout.get("frame")
    if frame:
        left, right, leg = frame
        rect, = bg.regions(layout["id"])
        paper = source.getpixel(rect[:2])
        current = bg._chapter_frame(result, rect, paper)
        require(current and current[:2] == (left, right), ("Subtitle frame drift", current))
        for y in (251, 268):
            require(all(abs(result.getpixel((x, y))[0]-paper[0]) > 90
                        for x in range(left+5, right-3)), ("Broken frame", frame, y))
        if leg is not None:
            old = bg._chapter_frame(source, rect, paper)[2]
            require(source.crop((old-2, 261, old+3, 369)).tobytes() ==
                    result.crop((leg-2, 261, leg+3, 369)).tobytes(), ("Rule edge changed", frame))
            require(all(any(abs(result.getpixel((x, y))[0]-paper[0]) > 90 for y in (369, 370, 371))
                        for x in range(leg, 640)), ("Broken lower rule", frame))


def render(i, source, lang, texts, picture):
    image = source.copy()
    rects = bg.regions(i)
    if i in bg.OPENING:
        info = opening(image, rects[0], lang, texts[i])
    elif i in bg.CHAPTER:
        info = chapter(image, source, i, lang, texts[i])
    elif i in bg.LOCATIONS:
        info = location(image, i, lang, texts[i], picture(bg.LOCATIONS[i][0]))
    elif i in bg.CALCULATIONS:
        info = panel(image, i, lang, texts[i], picture)
    else:
        info = alerts(image, i, lang, texts, picture)
    info.setdefault("regions", rects)
    info.update(id=i, text=texts[i])
    return image, info


def review_sheet(size, title, label):
    sheet = Image.new("RGB", size, "#101725")
    draw = ImageDraw.Draw(sheet)
    draw.text((20, 15), title, font=font("segoeuib.ttf", 26), fill="#f3f7ff")
    draw.text((size[0]-20, 31), label, anchor="rm", font=font("segoeui.ttf", 19), fill="#a5d8ff")
    draw.line((20, 62, size[0]-20, 62), fill="#495872")
    return sheet


def bg_contact(lang, cards):
    # Keep every full card at native resolution, including both paths of BG34.
    order = sorted(cards, key=lambda p: (0 if p.startswith("prologue/") else 1, int(Path(p).stem[2:])))
    sheet = review_sheet((5*656+24, 10*524+84), "MELTY BLOOD   /   Re-ACT",
                         f"{lang.upper()}    /    06 PROLOGUE    +    44 STORY")
    draw = ImageDraw.Draw(sheet)
    for n, path in enumerate(order):
        x, y = 20+n%5*656, 106+n//5*524
        draw.text((x, y-27), path, font=font("segoeuib.ttf", 16), fill="#a5d8ff")
        sheet.paste(cards[path], (x, y))
    return sheet


def credit_contact(staffs, logo, slots):
    sheet = review_sheet((1120, 210+40*len(slots)), "MELTY BLOOD   /   Re-ACT", "STAFF    /    SOURCE SLOTS")
    draw = ImageDraw.Draw(sheet)
    for n, (lang, image) in enumerate(staffs.items()):
        x = (20, 588)[n]
        draw.text((x+8, 70), lang.upper(), font=font("segoeuib.ttf", 18), fill="#a5d8ff")
        sheet.paste(logo, (x, 100), logo)
        for row, slot in enumerate(slots):
            y = 190+row*40
            sheet.paste(image.crop((0, slot*60, 512, slot*60+40)), (x, y))
            draw.text((560, y+20), f"{slot:02}", anchor="mm", font=font("segoeui.ttf", 14),
                      fill="#a5d8ff")
    return sheet


def extra_58(package, inputs):
    """BG58 has no deployed path. Decode only this review card from the original archive."""
    sys.path.insert(0, str(ROOT / "vn_ingame/research"))
    from mb2002_catalog import Pack
    from unpack_mb2002 import decode_llif

    path = Path(os.environ.get("MB2002_DATA02", ROOT / ".build/mb2002_iso/MeltyBlood/data02.p"))
    inputs["archive:data02.p"] = digest(path.read_bytes())
    require(inputs["archive:data02.p"] == package["source_archives"]["data02.p"]["sha256"],
            "Unexpected data02.p")
    archive = Pack(path)
    data = archive.read(archive.entries["BG58.EX3"])
    with Image.open(BytesIO(decode_llif(data) if data.startswith(b"LLIF") else data)) as im:
        require(im.size == (640, 480), "BG58 dimensions")
        return im.convert("RGB")


def build(verify):
    inputs = {relative(p): digest(p.read_bytes()) for p in (Path(__file__).resolve(), Path(bg.__file__))}
    package = read(PACKAGE / "manifest.json", inputs)
    v2 = read(V2 / "vn_v2_manifest.json", inputs)
    require(v2["checks"]["jpn_backgrounds"] == "stock", "Expected stock Japanese art")
    jp = read(ROOT / "source/content/jpn/vn/vn_jp.json", inputs)
    require(set(jp["ui"]) >= set(TITLES.values()), "Japanese chapter IDs changed")
    paths = {k: int(m[1]) for k in package["files"]
             if (m := re.fullmatch(r"(?:prologue/)?backgrounds/BG(\d+)\.png", k)) and bg.regions(int(m[1]))}
    require(len(paths) == 50 and sum(p.startswith("prologue/") for p in paths) == 6
            and set(IDS)-set(paths.values()) == {58} and list(paths.values()).count(34) == 2,
            "Unexpected runtime background inventory")
    files, summaries, staffs = {}, {}, {}

    def stock(base, name):
        raw = (base / name).read_bytes()
        table = v2 if base == V2 else package
        require(digest(raw) == table["files"][name]["sha256"], ("Stale input", name))
        inputs[relative(base / name)] = digest(raw)
        return raw

    @lru_cache(None)
    def picture(i):
        return checked_image(stock(PACKAGE, f"backgrounds/BG{i:02}.png"))

    def output(name, raw):
        path = OUT / name
        require(path.resolve().is_relative_to(OUT.resolve()), "Invalid output name")
        if not verify:
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_bytes() != raw:
                tmp = path.with_suffix(path.suffix+".tmp")
                tmp.write_bytes(raw)
                tmp.replace(path)
        require(path.is_file() and path.read_bytes() == raw, ("Missing or stale output", name))

    def emit(name, image, raw=None, **details):
        require(name not in files, ("Duplicate output", name))
        require(not details.keys() & {"sha256", "bytes", "mode", "size"}, ("Reserved PNG metadata", name))
        data = raw if raw is not None else png(image)
        output(name, data)
        decoded = checked_image((OUT/name).read_bytes(), image.mode, image.size)
        require(decoded.tobytes() == image.tobytes(), ("Readback mismatch", name))
        files[name] = {"sha256": digest(data), "bytes": len(data), "mode": decoded.mode,
                       "size": decoded.size, **details}
        return decoded

    logo_raw = stock(PACKAGE, "ui/title_logo.png")
    logo = checked_image(logo_raw, "RGBA", (512, 75))
    require(digest(logo_raw) == LOGO_SHA and jp["ui"]["title"] == "MELTY BLOOD", "Logo needs review")
    for src in ("jpn", "eng", "zh"):
        require(stock(V2, src+"/vn/ui/title_logo.png") == logo_raw, ("Unshared logo", src))
    slots = occupied(checked_image(stock(PACKAGE, "credits/staff.png"), "RGB", (512, 4800)))
    require(slots == sorted(STAFF) == sorted(int(k[-2:]) for k in jp["credits"]) and len(slots) == 41,
            "Staff source slot mismatch")
    extra = extra_58(package, inputs)
    for lang in LANGS:
        texts, sources, credits, credit_sources = translations(lang, inputs)
        base = lang+"/vn/"
        cards = {}
        for path, i in sorted(paths.items()):
            original = checked_image(stock(V2, "jpn/vn/"+path))
            result, layout = render(i, original, lang, texts, picture)
            cards[path] = emit(base+path, result, source=sources[i], **layout)
            check_card(cards[path], original, layout)
        require(cards["backgrounds/BG34.png"].tobytes() == cards["prologue/backgrounds/BG34.png"].tobytes(),
                "Divergent BG34 copies")
        result, layout = render(58, extra, lang, texts, picture)
        check_card(emit(f"supplemental/{lang}/BG58.png", result, source=sources[58], **layout), extra, layout)
        sheet, rows = staff(lang, credits, credit_sources, slots)
        staffs[lang] = emit(base+"credits/staff.png", sheet, slots=rows)
        require(occupied(staffs[lang]) == slots, "Staff readback slot drift")
        emit(base+"ui/title_logo.png", logo, logo_raw)
        emit(f"review_vn_bg_{lang}.png", bg_contact(lang, cards))
        summaries[lang] = {
            "backgrounds": 44, "prologue_backgrounds": 6, "supplemental_ids": [58],
            "builtin_ids": [i for i in IDS if sources[i] == "builtin"],
            "builtin_credits": [k for k, src in credit_sources.items() if src == "builtin"],
            "staff_nonempty": slots, "staff_empty": sorted(set(range(80))-set(slots)),
            "max_staff_width": max(sum(row["widths"]) for row in rows.values()),
            "max_panel_width": max(max(files[base+p]["widths"]) for p, i in paths.items() if i in bg.CALCULATIONS),
            "blank_cards": 0, "overflow": 0, "clipped": 0, "outside_region_changes": 0,
        }
        actual = {p.relative_to(OUT).as_posix() for p in (OUT/lang).rglob("*") if p.is_file()}
        require(actual == {k for k in files if k.startswith(base)}, ("Unexpected runtime files", lang))
    emit("review_vn_credits_kor_rus.png", credit_contact(staffs, logo, slots))
    manifest = {"schema": "vn-art-5lang-v1", "languages": list(LANGS), "inputs": inputs,
                "fonts": {name: digest((FONTS/name).read_bytes()) for name in sorted(used_fonts)},
                "title_logo": {"text": "MELTY BLOOD", "shared": True, "sha256": LOGO_SHA},
                "checks": summaries, "files": files}
    output("manifest.json", (json.dumps(manifest, ensure_ascii=False, indent=2)+"\n").encode("utf-8"))
    for lang, result in summaries.items():
        print("Verified" if verify else "Built", lang, "44+6 backgrounds, BG58 supplemental, 41/80 staff,",
              f"staff max {result['max_staff_width']}/432, panels max {result['max_panel_width']}/404,",
              f"{len(result['builtin_ids'])} built-in card texts, {len(result['builtin_credits'])} built-in credits")
    print(f"{len(files)} PNGs checked, no clipping, overflow, missing ink or outside-region changes.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify-only", action="store_true", help="Regenerate in memory and compare to disk")
    build(parser.parse_args().verify_only)

