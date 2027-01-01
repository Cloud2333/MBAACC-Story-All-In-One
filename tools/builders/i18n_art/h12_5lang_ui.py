"""Heroine12 localized UI, emblem master and shared optical text fitting."""
from functools import lru_cache
import math
import re

import cv2
from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image


# --- Text utilities & constants ---

_FIELDS_RE = re.compile(r"\s*/\s*|\n")
_FR_ES_SPACE_RE = re.compile(r"(?<![«¡¿]) (?![!?:;»])")
_TITLE_SPLIT_RE = re.compile(r"\s*(?:[:：\[［【「]| — | - )\s*")
_TITLE_KEYWORD_RE = re.compile(
    r"(?:히로인\s*십이궁|двенадцать|12\s+(?:чертог|дворц|palais|palacios)|"
    r"(?:les\s+)?douze\s+palais|(?:los\s+)?doce\s+palacios)",
    re.I,
)
_BIO_SPLIT_RE = re.compile(r"\s+[—–/-]\s+|[\n　]|[:：]\s*|\s{2,}")
_FIGHTER_ORDINAL_RE = re.compile(
    r"(?:№\s*|제\s*|#\s*|[Nn]\.?[°º]\s*)?\d+"
    r"(?:\s*번\s*주자|\s*번째|\s*번|\s*명째|-(?:й|я|ый|ой|ая)|(?:er|re|ère|ème|e)\b|\.?[ºª°])?",
    re.I,
)
_WHISPER_MULT_RE = re.compile(r"\s*[×xх]\s*[23]$")
_GAME_OVER_PREFIX_RE = re.compile(r"^GAME\s*OVER\s*[/:\-]?\s*", re.I)

_KO_FACE_MAP = {
    "malgun": "malgun",
    "segoeui": "malgun",
    "seguisb": "malgunbd",
    "segoeuib": "malgunbd",
    "malgunbd": "malgunbd",
    "georgiab": "GowunBatang-Bold",
    "constanb": "GowunBatang-Bold",
    "sylfaen": "GowunBatang-Bold",
    "palabi": "SongMyung-Regular",
    "GowunBatang-Bold": "GowunBatang-Bold",
    "SongMyung-Regular": "SongMyung-Regular",
    "timesbi": "NanumBrushScript-Regular",
    "Inkfree": "NanumBrushScript-Regular",
    "segoescb": "NanumBrushScript-Regular",
    "NanumBrushScript-Regular": "NanumBrushScript-Regular",
    "comicbd": "Jua-Regular",
    "comicz": "Jua-Regular",
    "Jua-Regular": "Jua-Regular",
    "ariblk": "BlackHanSans-Regular",
    "impact": "BlackHanSans-Regular",
    "seguibl": "BlackHanSans-Regular",
    "BlackHanSans-Regular": "BlackHanSans-Regular",
    "arialbd": "DoHyeon-Regular",
    "seguibli": "DoHyeon-Regular",
    "DoHyeon-Regular": "DoHyeon-Regular",
}
_LATIN_FACE_MAP = {
    "Inkfree": "timesbi",
    "segoescb": "timesbi",
    "segoeprb": "segoeuib",
    "constanb": "georgiab",
    "palabi": "timesbi",
    "sylfaen": "georgiab",
    "ariblk": "arialbd",
    "impact": "arialbd",
}
_SPLIT_LINKS = frozenset({
    "в", "на", "с", "и", "к", "от", "за", "но", "не", "из", "у", "во", "о", "—", "«",
    "de", "du", "des", "la", "le", "les", "un", "une", "au", "aux", "à", "en", "et", "ou",
    "el", "lo", "los", "las", "y", "o", "a", "por", "con", "sin", "del", "al", "que",
})
_NO_START_PUNCT = frozenset(("!", "?", ",", ":", ";", "…", "»", "?!", "!?"))


def flat(s):
    return " ".join(s.split())


def fields(s):
    return [a.strip() for a in _FIELDS_RE.split(s) if a.strip()]


@lru_cache(None)
def charset(path):
    with TTFont(path, lazy=True, recalcBBoxes=False) as f:
        return frozenset(f.getBestCmap())


@lru_cache(maxsize=64)
def _font_cmap(repo_fonts, sys_fonts, face_name):
    for base in (repo_fonts, sys_fonts):
        path = base / (face_name + ".ttf")
        if path.is_file():
            return charset(path)
    return None


# --- Optical layout engine ---


class Layout:
    """Measure real ink at 4x. Composite only after rotation, edges and blur.

    The stage box reserves space for effects. The safe rectangle is the hard
    limit, including antialiasing. No paint is clipped at an image boundary.
    """
    def __init__(self, lang, copy, u, s):
        self.lang, self.copy, self.u, self.s = lang, copy, u, s
        self.ko = lang == "kor"
        self.face = "malgunbd" if self.ko else "segoeuib"
        self.regular = "malgun" if self.ko else "segoeui"
        self.display = "GowunBatang-Bold" if self.ko else "georgiab"
        self.pen = "NanumBrushScript-Regular" if self.ko else "timesbi"
        self.scene_ink = s.letter
        self.ui_ink = u.lettering
        self.runs = []
        self.i = -1

    def begin(self, i):
        self.i = i
        self.runs = []

    def font(self, text, face):
        if not text.strip() or "\n" in text:
            raise ValueError((self.i, "Invalid line", text))
        if self.ko and any("\u3130" <= c <= "\ud7af" for c in text):
            face = _KO_FACE_MAP.get(face, "GowunBatang-Bold")
        if not self.ko:
            face = _LATIN_FACE_MAP.get(face, face)
        fallbacks = (face, "GowunBatang-Bold", self.face, "segoeuib", "malgunbd") if self.ko else (face, self.face, "segoeuib", "malgunbd")
        repo_fonts, sys_fonts = self.u.REPO_FONTS, self.u.FONTS
        for f in dict.fromkeys(fallbacks):
            cmap = _font_cmap(repo_fonts, sys_fonts, f)
            if cmap is not None and all(ord(c) in cmap for c in text):
                return f
        raise ValueError((self.i, "Missing font glyphs", text))

    def measure(self, text, face=None, size=32):
        return self.u.font(self.font(text, face or self.face), 64).getlength(text)*size/64

    def split(self, text, n, ratios=None, face=None, *, flexible=False):
        """Balance word widths over n lines. Keep short prepositions with their nouns."""
        text = flat(text)
        # Treat French spaced punctuation and Spanish openers as part of the word.
        words = _FR_ES_SPACE_RE.split(text) if self.lang in ("fra", "spa") else text.split()
        n = min(n, len(words))
        if flexible and self.lang in ("fra", "spa"):
            # A narrow balloon can request more rows than there are word groups.
            n = min(n, 1 + sum(w.lower() not in _SPLIT_LINKS for w in words[:-1]))
        if n <= 1:
            return [text]
        ratios = (ratios or [1]*n)[:n]
        f = self.u.font(self.font(text, face or self.face), 64)
        widths = [0]
        for w in words:
            widths.append(widths[-1] + f.getlength(w))
        space = f.getlength(" ")
        target = (widths[-1] + space*(len(words)-n))/sum(ratios)
        costs = {0: (0, [])}
        for row, ratio in enumerate(ratios):
            limits = {}
            target_ratio = target * ratio
            for end in range(row+1, len(words)-n+row+2):
                end_link = end < len(words) and words[end-1].lower() in _SPLIT_LINKS
                for start, (price, cuts) in costs.items():
                    if start >= end:
                        continue
                    w = widths[end] - widths[start] + space*(end-start-1)
                    q = w/target_ratio
                    p = price + (q-1)**2*(2.8 if q>1 else 1)
                    if end_link:
                        p += .23
                    if start and words[start] in _NO_START_PUNCT:
                        p += .8
                    if end not in limits or p < limits[end][0]:
                        limits[end] = (p, cuts + [end])
            costs = limits
        ends = costs[len(words)][1]
        return [" ".join(words[a:b]) for a,b in zip([0]+ends, ends)]

    def wrap(self, text, width, size, maximum, face=None):
        n = min(maximum, max(1, math.ceil(self.measure(flat(text), face, size)/width)))
        return self.split(text, n, face=face, flexible=True)

    def paste(self, im, layer, pos, safe, text, face):
        """Fit the whole raster within the declared region and log the actual bounds."""
        x0, y0, x1, y1 = map(round, safe)
        x0, y0 = max(0, x0), max(0, y0)
        x1, y1 = min(im.width, x1), min(im.height, y1)
        bb = layer.getbbox()
        if (bb is None or min(bb[:2]) == 0 or bb[2] == layer.width or bb[3] == layer.height
                or x1 <= x0 or y1 <= y0):
            raise ValueError((self.i, "Empty or clipped source ink", text, bb, layer.size))
        ink = layer.crop(bb)
        x, y = pos[0]+bb[0], pos[1]+bb[1]
        factor = min(1, (x1-x0)/ink.width, (y1-y0)/ink.height)
        if factor < 1:
            size = tuple(max(1, round(z*factor)) for z in ink.size)
            x += (ink.width-size[0])/2
            y += (ink.height-size[1])/2
            ink = ink.resize(size, Image.Resampling.LANCZOS)
        x = max(x0, min(round(x), x1-ink.width))
        y = max(y0, min(round(y), y1-ink.height))
        bounds = (x, y, x+ink.width, y+ink.height)
        if (x < x0 or y < y0 or bounds[2] > x1 or bounds[3] > y1
                or not ink.getbbox() or ink.getchannel("A").getextrema()[1] < 35):
            raise ValueError((self.i, "Out-of-bounds type", text, bounds, safe))
        self.u.apply(im, ink, (x,y))
        self.runs.append(dict(text=text, face=face, box=bounds))
        return bounds

    def line(self, im, box, text, face="seguibl", fill="white", edges=(), shadow=None,
             angle=0, shear=0, align="center", fit=False, texture=0, perspective=0,
             depth=0, depth_color="#351500", debug=False, *, safe=None, resample=Image.Resampling.LANCZOS):
        """Adapter for the source scene painter, with a padded offscreen layer."""
        face = self.font(text, face)
        x, y, X, Y = map(round, box)
        w, h = X-x, Y-y
        if min(w,h) <= 0:
            raise ValueError((self.i, "Empty text area", box))
        m = max([0]+[e[0] for e in edges]) + depth
        if shadow:
            m += max(abs(shadow[0]), abs(shadow[1])) + 4*shadow[2]
        pad = math.ceil(8 + m + abs(math.sin(math.radians(angle)))*max(w,h)
                        + abs(perspective)*w + abs(shear)*h)
        layer = Image.new("RGBA", (w+2*pad, h+2*pad))
        self.scene_ink(layer, (pad,pad,pad+w,pad+h), text, face, fill, edges, shadow, angle,
                       shear, align, fit, texture, perspective, depth, depth_color, resample=resample)
        return self.paste(im, layer, (x-pad,y-pad), safe or (0,0,*im.size), text, face)

    def label(self, im, text, face, center, height, limit, *, safe=None, **style):
        face = self.font(text, face)
        x,y = center
        w,h = max(1, round(limit)), max(1, round(height))
        pad = max([18] + [math.ceil(r*4)+10 for r,_,_ in style.get("glow", ())])
        pad += math.ceil(max(w,h)*abs(math.sin(math.radians(style.get("angle",0)))))
        layer = Image.new("RGBA", (w+2*pad, h+2*pad))
        left = style.get("left")
        cx = pad if left else layer.width/2
        self.ui_ink(layer, text, face, (cx, layer.height/2), height, limit, **style)
        return self.paste(im, layer, (x-cx,y-layer.height/2), safe or (0,0,*im.size), text, face)

    def rows(self, im, box, lines, face, color, *, gap=3, height=None, optical=False, **style):
        x,y,X,Y = box
        step = (Y-y)/len(lines)
        h = min(height or step, step-gap)
        for j,s in enumerate(lines):
            cy = y + step*(j+.5)
            line_h = h
            if optical:
                a,b,c,d = self.u.font(self.font(s,face),96).getbbox(s)
                line_h = min(h,max(h*.62,1.39*(X-x-2)*(d-b)/(c-a)))
            self.line(im, (x+1, cy-line_h/2, X-1, cy+line_h/2), s, face, color,
                      safe=(x, y+j*step, X, y+(j+1)*step), **style)


# --- UI plates, crest & cards ---


class UI:
    """Reuse registration, grain restoration, original gemstone facets and JP frames."""
    def __init__(self, layout):
        self.l = l = layout
        self.u = u = l.u
        self.copy, self.ko = l.copy, l.ko
        self._button_ids = frozenset(u.BUTTONS)
        self._gem_ids = frozenset(u.GEMS)
        self._clock_ids = frozenset(u.CLOCKS)
        self._sky_ids = frozenset(u.SKY)
        self._card_ids = self._sky_ids | frozenset(u.ILLUSTRATED) | self._clock_ids
        self._fighter_ids = frozenset(u.FIGHTERS)
        u.source = lambda i, root=u.JP: l.s.source(i, "jpn" if root == u.JP else "zh")
        self.original = u.ROWS
        self.place_source = u.place_logo
        u.place_logo = self.place_logo
        # A private template owns the English field used by the undecorated controls.
        u.ROWS = [dict(r, eng=l.copy[i]) for i,r in enumerate(u.ROWS)]
        for i in u.CLOCKS:
            u.ROWS[i] = self.original[i]  # stone_card parses the number from its reference
        u.lettering = self.template_label
        u.crest = lru_cache(1)(self.crest)
        u.subtitle = self.subtitle
        palaces = {
            "kor": ("고수의 문","우유전","동물원","참수장","용희 감옥","여름귤관","전망대","미래 언덕","허신성","꼬치구이집","개귀회","도깨비섬"),
            "rus": ("Врата","Зал молока","Зоопарк","Эшафот","Узница-дракон","Летний цитрус",
                    "Обзорная","Холм грядущего","Звезда пустоты","Якитори","Собачьи уши","Остров они"),
            "fra": ("Porte Proto","Salle du lait","Le Zoo","Échafaud","Geôle de la Princesse Dragon","Mandarine d'été",
                    "Belvédère","Colline du Futur","Étoile du Singe Creux","Yakitori","Club des Oreilles de Chien","Île des ogres"),
            "spa": ("Puerta Proto","Salón de la leche","Zoológico","Cadalso","Prisión de la Princesa Dragón","Naranja de Verano",
                    "Mirador","Colina del Futuro","Estrella del Mono Vacío","Yakitori","Club de las Orejas de Perro","Isla de los ogros"),
        }[l.lang]
        u.PALACES = [(x,y,s) for (x,y,_),s in zip(u.PALACES, palaces, strict=True)]
        # These two templates own their background repairs. We typeset their copy separately.
        u.ROWS[137]["eng"] = self.copy[137].splitlines()[0]
        u.ROWS[54]["eng"] = "logo\nhead tail"
        self.title = None

    def template_label(self, im, text, face, center, height, limit, **style):
        u,l,i = self.u,self.l,self.l.i
        if text in ("HEAD", "TAIL") and i == 54:
            parts = self.copy[i].splitlines()[1:]
            caption = flat(" ".join(parts))
            chunks = l.split(caption, 2, (1.1,.9))
            if len(chunks) < 2:
                if text == "HEAD":
                    l.label(im, caption.upper(), l.face, (400,382), 116, 650,
                            glow=[(18,"#c6d3ff",1.4)])
                return
            text = chunks[int(text == "TAIL")].upper()
            if center[1] < 400:
                if l.lang in ("fra", "spa"):
                    height, limit, style["tracking"], style["stretch"] = (106, 620, 6, False)
                else:
                    height, limit, style["tracking"] = (116,493,4) if self.ko else (102,653,1)
            else:
                if l.lang in ("fra", "spa"):
                    height, limit, style["tracking"], style["stretch"] = (42, 540, 34, False)
                else:
                    height, limit, style["tracking"] = (58,252,21) if self.ko else (45,471,5)
        elif i == 113 and text in ("Love you,", "Sacchin!"):
            lines = l.split(self.copy[i], 2, (1.28,1))
            if not self.ko:
                style["bold"] = .42
                style["shade"] = (.7,.5,.6,"#370a0a",.54)
            if len(lines) == 1 and text == "Sacchin!":
                return
            text = lines[int(text == "Sacchin!")]
            style["safe"] = (143, 150, 254, 193) if center[1]<192 else (144,193,255,237)
            face = l.pen
        elif i == 120 and text.startswith("Palace "):
            n = text.split()[-1]
            text = {"kor": f"제{n}궁", "rus": f"Чертог {n}", "fra": f"Palais {n}", "spa": f"Palacio {n}"}[l.lang]
        if i in self._button_ids:
            j = int(center[0]//423)
            style["safe"] = (j*423+22, 7, j*423+401, 70)
            if j:
                style["edge"] = [(.82 if j==1 else .65,"#b36426" if j==1 else "#b35b1a")]
                style["shade"] = (0,1.35,1.35,"#924308",.78)
        if i in self._gem_ids or i-1 in self._gem_ids:
            height = min(height, limit*height/max(l.measure(text, l.display, height*1.16)*.78,1))
        return l.label(im, text, face, center, height, limit, **style)

    def set_title(self, title):
        if self.title == title:
            return
        self.title = title
        parts = _TITLE_SPLIT_RE.split(title, maxsplit=1)
        if len(parts) == 1:
            m = _TITLE_KEYWORD_RE.search(title)
            parts = [title[:m.start()],title[m.start():]] if m else self.l.split(title, 2)
        self.head = parts[0].strip(" -—.「«»")
        self.sub = parts[1].strip(" []［］【】」«»—-") if len(parts) > 1 else ""
        self.u.crest.cache_clear()
        self.u.logo.cache_clear()

    def crest(self):
        """Project both localized title lines into the two sloping rails of the foil."""
        u = self.u
        a,w,h = u.AA,u.CREST_W,u.CREST_H
        size = (a*w,a*h)
        im = Image.new("RGBA", size)
        yy,xx = np.ogrid[:h*a,:w*a]
        yy,xx = (yy+.5)/a,(xx+.5)/a
        slope = u.TAPER/h
        side = (w/2-abs(xx-w/2)-slope*(h-yy))/math.hypot(1,slope)
        dist = np.minimum(side,np.minimum(yy,h-yy))

        def foil(stops):
            return u.gradient(stops,*size,0,size[1]-1)

        for inset,fill in [(0,"#986111"),(.85,foil(u.RIM)),(5.3,"#fff6b1"),
                           (6.3,"#744006"),(7,foil(u.COUNTER))]:
            u.paint(im, Image.fromarray(u.u8(255*((dist-inset)*a+.5))), fill)
        words = self.head.upper().split()
        if len(words) >= 2:
            top = words[0]
            base = " ".join(words[1:])
        else:
            j = max(1,len(self.head)//2)
            top,base = self.head[:j],self.head[j:]
        mask = np.zeros((h*a,w*a), np.uint8)
        for text,t,b,indent in ((top,15,65,63), (base,77,174,0)):
            if not text:
                continue
            face = self.l.font(text, "BlackHanSans-Regular" if self.ko else "arialbd")
            p = (h-t)*slope + 19 + indent
            q = (h-b)*slope + 19 + indent
            g = np.asarray(u.ink(text,face,b-t,w-2*p,tracking=1.75,
                                 bold=.35 if self.ko else 1.1,stretch=True))
            H,W = g.shape
            M = cv2.getPerspectiveTransform(np.float32([(0,0),(W,0),(W,H),(0,H)]),
                                            np.float32([(p,t),(w-p,t),(w-q,b),(q,b)])*a)
            mask = np.maximum(mask,cv2.warpPerspective(g,M,size))
        if not mask.any() or np.any(mask[dist<12]):
            raise ValueError("Crest exceeds its foil counter")
        ink = Image.fromarray(mask)
        u.paint(im, u.expand(ink,3.2), "#180800",.94,(0,2*a))
        u.paint(im, u.expand(ink,1.3), "#6c3d00")
        u.paint(im,ink,foil(u.FOIL))
        diff = mask.astype("f") - np.roll(mask,(7,4),(0,1))
        u.paint(im,Image.fromarray(u.u8(diff)),"#fffdd6")
        u.paint(im,Image.fromarray(u.u8(-np.roll(diff,(-7,-4),(0,1)))),"#996007",.88)
        # Paired ruby settings free the centre for an unbroken Cyrillic word.
        th = np.arange(10)*math.pi/5
        r = np.tile([23,10],5)
        star_dx, star_dy = r*np.sin(th), 41-r*np.cos(th)
        for cx in (117,w-117):
            pts = np.c_[cx+star_dx,star_dy]
            star = Image.fromarray(u.poly(mask.shape,pts*a-.5))
            u.paint(im,u.expand(star,3),"#fff5bd")
            u.paint(im,u.expand(star,1.75),"#230900")
            u.paint(im,star,foil([(0,"#ffeb6c"),(.16,"#ff592d"),(.26,"#d00409"),(.34,"#62000b")]))
        return im

    def subtitle(self, width, height):
        im = Image.new("RGBA",(width,height))
        if self.sub:
            k = height/46
            h_frac = .72 if self.l.lang in ("fra", "spa") else .65
            w_frac = .95 if self.l.lang in ("fra", "spa") else .94
            self.l.label(im,self.sub,self.l.display,(width/2,height*.48),height*h_frac,width*w_frac,
                         fill=self.u.FOIL,stretch=True,
                         edge=[(max(.9,2*k),"#281203"),(max(.4,.8*k),"#9c640f")],
                         shade=(0,1.6*k,k,"#240d00",.97),bevel=.95*k)
        return im

    def master(self, title, size):
        self.set_title(title)
        start = len(self.l.runs)
        im = self.u.logo(*size).copy()
        # Register the outer points of the two gold rules to the original extent.
        im = im.crop(im.getbbox()).resize(size,Image.Resampling.BILINEAR)
        del self.l.runs[start:]
        if self.l.i in (129,130):
            self.l.runs.append(dict(text=title,face="crest",box=(0,0,*size)))
        return im

    def place_logo(self, im, box, k=1):
        x,y,w,h = box
        start = len(self.l.runs)
        self.place_source(im,box,k)
        del self.l.runs[start:]
        self.l.runs.append(dict(text=self.title,face="crest",box=(x,y,x+w,y+h)))

    def story(self):
        u,l = self.u,self.l
        im = u.story()
        # The ornamental Latin Story lives below the Japanese crest.
        label = self.copy[120].splitlines()[1:]
        if label and label[0].lower() != "story":
            a = np.asarray(im)
            clean = np.array(im)
            clean[146:204,380:534] = a[216:274,380:534]
            m = np.zeros(a.shape[:2],np.float32)
            m[149:201,387:528] = 1
            im = Image.fromarray(u.blend(a,clean,u.blur(m,1.5)))
            l.label(im,label[0],l.display,(458,175),36,204,fill=u.FOIL,edge=[(2,"#856113")],
                    shade=(1,2,1,"#422418",.88),bevel=.9)
        return im

    def prologue(self):
        im = self.u.prologue()
        lines = self.copy[137].splitlines()[1:]
        if not lines:
            raise ValueError("The prologue needs text below the logo")
        l = self.l
        if len(lines)<8:
            lines = l.split(" ".join(lines),14)
        step = min(29,397/len(lines))
        for j,line in enumerate(lines):
            if not line.strip():
                continue
            y = 611+step*(j+.5)
            style = dict(glow=[(2.4,"#6a2d1b",1.35)],edge=[(.95,"#301821")],
                         shade=(0,1.2,1,"#130819",.98))
            if l.lang in ("fra", "spa") and j in (8, 9, 10) and ":" in line:
                lead_raw, _, tail_raw = line.partition(":")
                word = lead_raw.rstrip()
                body = ":" + tail_raw
                w_color = {8: "#ffe47a", 9: "#dce7ff", 10: "#f4bd95"}[j]
                wf = self.u.font(l.font(word, l.face), round(19.5 * 4))
                bf = self.u.font(l.font(body, l.face), round(17.5 * 4))
                wa, wb, wc, wd = wf.getbbox(word, anchor="ls")
                ba, bb, bc, bd = bf.getbbox(body, anchor="ls")
                w_adv = wf.getlength(word) / 4
                gap = (bf.getlength(" ") / 4) if l.lang == "fra" else 1.5
                b_adv = bf.getlength(body) / 4
                total_w = w_adv + gap + b_adv
                sc = min(1.0, 840 / total_w, (step * .82) / max((wd - wb) / 4, (bd - bb) / 4))
                x0 = 450 - total_w * sc / 2
                base_y = y + 6.5 * sc
                l.label(im, word, l.face, (x0, base_y + (wb + wd) * sc / 8),
                        (wd - wb) * sc / 4, (wc - wa) * sc / 4,
                        left=True, stretch=True, fill=w_color, **style)
                l.label(im, body, l.face, (x0 + (w_adv + gap) * sc, base_y + (bb + bd) * sc / 8),
                        (bd - bb) * sc / 4, (bc - ba) * sc / 4,
                        left=True, stretch=True, fill="#fff8ed", **style)
                continue
            color = {8:"#ffe490",9:"#d1e6ff",10:"#ffc5a0"}.get(j,"#fff7e7")
            pt = (21 if j == 0 else (18.5 if j in (6, 14) else 17.5)) if l.lang in ("fra", "spa") else (20 if j == 0 else 17.5)
            font = self.u.font(l.font(line,l.face),round(pt*4))
            a,b,c,d = font.getbbox(line)
            # Preserve the measured aspect of long lines, including the closing sentence.
            w,h = (c-a)/4,(d-b)/4
            scale = min(1,840/w,step*.79/h)
            l.label(im,line,l.face,(450,y),h*scale,w*scale,
                    stretch=True,fill=color,**style)
        return im

    def bio(self, i):
        l,u = self.l,self.u
        im = u.paper_clean(i)
        split = _BIO_SPLIT_RE.split(self.copy[i], maxsplit=1)
        if len(split)==1:
            # Several source catalogs concatenate a short character name and body.
            count = {123:2,124:3,125:2,126:1,127:3,128:2}[i]
            words = split[0].split()
            split = [" ".join(words[:count])," ".join(words[count:])]
        if not all(split):
            raise ValueError((i, "Expected a name and a biography"))
        name,para = map(flat,split)
        start = {123:287,124:287,128:40}.get(i,276)
        name_x = {125:316,128:40}.get(i,263)
        style = dict(left=True,glow=[(2,"#512c28",1.28)],shade=(.5,1.35,1.25,"#402021",.96))
        l.label(im,name,l.display,(name_x,45),31,789-name_x,
                fill="#fffffa",edge=[(1.85,"#411f21")],**style)
        max_rows = 7 if i==128 else 5
        n = min(max_rows, max(2,math.ceil(l.measure(para,size=20)/(790-start))))
        if i == 127 and n>=3:
            n = min(max_rows,n+1)
        widths = [790-(378 if i==127 and j>=2 else start) for j in range(n)]
        lines = l.split(para,n,widths)
        step = min(33, (191 if i==128 else 124)/len(lines))
        pt = min(step*.78, 21 if i==128 else 20)
        for j,line in enumerate(lines):
            f = u.font(l.font(line,l.face),round(pt*4))
            a,b,c,d = f.getbbox(line,anchor="ls")
            x = 790-widths[j]
            y = 70+step*(j+.5)
            l.label(im,line,l.face,(x,y+(b+d)/(2*4)+pt*.34),(d-b)/4,
                    min(widths[j],(c-a)/4),stretch=True,fill="#fffefb",
                    edge=[(1.2,"#412225")],**style)
        return im

    def card(self,i):
        l,u = self.l,self.u
        lines = self.copy[i].splitlines()
        title = lines.pop(0)
        style = dict(edge=[(.95,"#252126")],glow=[(3.2,"#08060a",2.25)],
                     shade=(0,1.5,1.4,"#151215",1.35))
        if i in self._clock_ids:
            im = u.stone_card(i)
        elif i in self._sky_ids:
            im = u.starfield().copy()
            style = dict(shade=(1,2,1.5,"#00000f",1.65))
        elif i == 1:
            im = u.desolate()
            sub = lines.pop() if len(lines)>1 else self.copy[6]
            l.label(im,sub,l.face,(452,495),28,564,edge=[(1,"#242424")],
                    shade=(0,1,1.3,"#151515",1.25))
        elif i == 105:
            im = Image.fromarray(u.plate("image/c0ba70c1f2d2fbb8dfc6ad60feb333f8.jpg"))
        elif i == 118:
            im = Image.new("RGB",(800,600),"white")
        else:
            im = Image.fromarray(u.plate("image/e2ec9ad63b0e2e1004c718b41c97b37b.jpg"))
            rest = l.split(" ".join(lines),3,face=l.display)
            for j,text in enumerate([title]+rest):
                l.label(im,text,l.display,(220,(47,101,145,186)[j]),
                        (42,31,28,28)[j],380,**style)
            return im
        if not lines:
            raise ValueError((i,"Missing episode subtitle"))
        if len(lines) == 1:
            lines = l.wrap(lines[0],760,39,2,l.display)
        if len(lines)>3:
            lines = l.split(" ".join(lines),3,face=l.display)
        cy = 221 if i in self._clock_ids else 241
        l.label(im,title.upper(),l.display,(400,cy),50,443,tracking=2.2,**style)
        for j,line in enumerate(lines):
            width = l.measure(line,l.display,39)
            l.label(im,line,l.display,(400,cy+85+j*50),35 if width<840 else 32,
                    715,**style)
        return im

    def fighter(self,i):
        u,l = self.u,self.l
        frame = u.array(i)
        frame[11:66,11:205] = 0
        frame[9:11,22:196] = frame[9:11,22:23]
        frame[66:68,22:195] = frame[66:68,22:23]
        frame[73:,61:155] = frame[73:,60:61]
        im = Image.fromarray(frame)
        style = dict(glow=[(1.6,tuple(map(int,frame[1,20,:3])),1.3)])
        value = flat(self.copy[i])
        m = _FIGHTER_ORDINAL_RE.search(value)
        if not m:
            raise ValueError((i, "Missing fighter ordinal"))
        label = (value[:m.start()]+value[m.end():]).strip(" /-:")
        ordinal = m[0]
        if l.lang == "rus" and "№" not in ordinal and ordinal.isnumeric():
            ordinal = "№ "+ordinal
        l.label(im,label.upper(),l.face,(107.5,37),36,177,safe=(11,11,205,63),**style)
        l.label(im,ordinal,l.face,(107.5,92),23,104 if self.ko else 76,safe=(52,74,162,106),**style)
        end = im.getbbox()[3]
        if end != im.height:
            lower = im.crop((0,74,im.width,end))
            im.paste(lower.resize((im.width,32),Image.Resampling.BILINEAR),(0,74))
        return im

    def whispers(self,i):
        # These three PNGs contain only type. Re-register the full alpha envelope.
        u,l = self.u,self.l
        src = u.source(i)
        box = src.getchannel("A").getbbox()
        w,h = box[2]-box[0],box[3]-box[1]
        n = {41:1,69:3,112:2}[i]
        s = flat(self.copy[i])
        m = _WHISPER_MULT_RE.search(s)
        parts = [s[:m.start()]]*n if m else fields(self.copy[i])
        if len(parts)==1 and not m:
            parts = l.split(s,n)
        if len(parts) != n:
            parts = [s]*n
        im = Image.new("RGBA",src.size)
        gap = 35 if n>1 else 0
        for j,t in enumerate(parts):
            left = box[0]+round((w+gap)*j/n)
            right = box[0]+round((w+gap)*(j+1)/n)-gap
            stamp = Image.new("RGBA",(right-left+36,h+36))
            face = l.font(t,l.regular)
            l.ui_ink(stamp,t,face,(stamp.width/2,stamp.height/2),h,right-left,
                     edge=[(1,"#070409")],shade=(0,1,.6,"black",.92),stretch=True)
            patch = stamp.crop(stamp.getbbox()).resize((right-left,h),Image.Resampling.LANCZOS)
            patch = patch.crop(patch.getbbox())
            # Preserve nonzero extremities even for the nearly transparent AA fringe.
            patch = patch.resize((right-left,h),Image.Resampling.BILINEAR)
            im.alpha_composite(patch,(left,box[1]))
            l.runs.append(dict(text=t,face=face,box=(left,box[1],right,box[3])))
        return im

    def render(self,i):
        u,l = self.u,self.l
        if i in (98,120,129,130,137,54):
            self.set_title(self.copy[i].splitlines()[0])
        if i in (129,130):
            return self.master(self.title,u.source(i).size)
        if i in self._card_ids:
            return self.card(i)
        if i in self._fighter_ids:
            return self.fighter(i)
        if 123<=i<=128:
            return self.bio(i)
        if i in (41,69,112):
            return self.whispers(i)
        if i == 120:
            return self.story()
        if i == 137:
            return self.prologue()
        if i == 51:
            tail = _GAME_OVER_PREFIX_RE.sub("", self.copy[i]).split("/")[-1]
            u.ROWS[i]["eng"] = "GAME OVER / " + flat(tail)
        if i == 98:
            im = u.cover()
            l.runs = [dict(text=self.head,face="crest",box=(112,27,688,221)),
                      dict(text=self.sub,face=l.display,box=(199,395,601,449)), l.runs[-1]]
            return im
        return u.render(i)
