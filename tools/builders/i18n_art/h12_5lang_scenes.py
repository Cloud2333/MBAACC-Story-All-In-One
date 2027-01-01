"""Localized Heroine12 challengers, previews, manga and credit layouts."""
from contextlib import contextmanager
import re

import numpy as np
from PIL import Image, ImageDraw

if __package__:
    from ..art_geometry import book_alpha
    from .h12_5lang_ui import fields, flat
else:
    from art_geometry import book_alpha
    from h12_5lang_ui import fields, flat


# --- Constants & compiled patterns ---

# Unpunctuated Korean credits include nested headings (각본 / 각본·전투 파트,
# 차회 예고 / 차회 예고 내레이션). Only split at a complete role boundary.
KOREAN_ROLES = sorted((
    "시리즈 구성·감수", "각본·전투 파트", "각본", "전투 파트 연출·스크립트", "전투 파트 그래픽",
    "전투 파트 이펙트", "전투 파트", "어드벤처 파트 연출·스크립트", "그래픽", "마무리", "컴포짓", "채색", "촬영 합성",
    "모델링", "원화", "캐릭터 디자인", "디자인·작화", "배경", "연출", "프로그래밍", "사운드",
    "음악·효과음", "스크립트 엔진", "프로그램 서포트", "차회 예고 내레이션", "다음 화 예고 내레이션", "다음 화 예고",
    "공식 웹 라디오 「유미즈카 라디오!」", "공식 모바일 사이트", "차회 예고", "홍보", "디자인",
    "스페셜 땡스", "제작 프로듀서", "감독", "기획·제작",
), key=len, reverse=True)

_NAME_LEN = {2: 2, 11: 1, 26: 2, 31: 2, 39: 2, 70: 1, 74: 1, 95: 2, 100: 2}
_NOTES_FALLBACK_RE = re.compile(r"\s*[|;；]\s*")
_CCC48_RE = re.compile(r"CCC\s*48", re.I)
_AYAKA_RE = re.compile(r"AYAKA", re.I)
_PULSES_MULT_RE = re.compile(r"\s*[×xх]\s*3$")
_PULSES_SPLIT_RE = re.compile(r",\s*|\s+(?![!?])")
_HANGUL_SYL_RE = re.compile(r"[가-힣](?:[!?]+)?")
_SE_PREFIX_RE = re.compile(r"^(?:S\.?\s*E\.?\s*:?|Звук\s*:|Bruitage\s*:|Son\s*:|Efecto\s*:|Sonido\s*:)\s*", re.I)
_TAPS_SPLIT_RE = re.compile(r"[,/]|\s+(?![!?])")
_COLON_SPLIT_RE = re.compile(r"\s*[:：]\s*")
_SEMICOLON_ROLE_RE = re.compile(r";\s*(?=[^:]+:)")
_TITLE_QUOTE_SPLIT_RE = re.compile(r"\s+(?=[「«])")
_DASH_SPLIT_RE = re.compile(r"\s+—\s+")
_STUDIO_CAST_RE = re.compile(r",\s+(?=Studio |Estudio |스튜디오 )")
_STORYBOARD_RE = re.compile(r"(.+?[.。])\s*(.+?[!！])\s*(.+)")
_STORYBOARD_CIEL_RE = re.compile(r"(.+?[.。])\s*(.+?)\s+((?:Сиэль|시엘|Ciel)\s*[:：«“\"].+)")
_FR_NBSP_RE = re.compile(r" (?=[!?:;])")
_QUESTION_SPLIT_RE = re.compile(r"(?<=[?？])\s+")


# --- Scene helpers & props ---


class Scenes:
    def __init__(self, layout, ui):
        self.l = l = layout
        self.s = s = l.s
        self.ui, self.ko, self.copy = ui, l.ko, l.copy
        self._credits_ids = frozenset(s.CREDITS)
        self._boss_ids = frozenset(s.BOSSES)
        self._preview_ids = frozenset(s.PREVIEWS)
        self._board_ids = frozenset(s.BOARDS)
        self._podium_ids = frozenset(s.PODIUMS)
        self._sign_ids = frozenset(s.SIGNS)
        self.board_plate, self.sign_plate = s.blackboard, s.complaint
        self.original_notes = s.shiki_notes
        self.original_seals = s.sakura_preview
        self.rows = s.ROWS.copy()
        s.blackboard, s.complaint, s.logo = self.board, self.sign, self.logo
        s.letter, s.shiki_notes, s.sakura_preview = l.line, self.clean_notes, self.seals
        self.original_emblem = s.emblem
        s.emblem = self.emblem

    @contextmanager
    def clean(self):
        """Run just the original masks and donor transfers on the private template."""
        painter = self.s.letter
        try:
            self.s.letter = lambda *args, **kw: None
            yield
        finally:
            self.s.letter = painter

    def fitted_rows(self, im, box, lines, face, color, height, *, shared=False):
        """Fit actual ink, without shrinking tiny labels to accommodate filter fringes."""
        l = self.l
        x,y,X,Y = box
        step = (Y-y)/len(lines)
        face = l.font(" ".join(lines),face)
        font = l.u.font(face,128)
        masks = []
        max_h = max_w = 0
        for text in lines:
            glyph = font.getmask(text,mode="L")
            mask = Image.frombytes("L",glyph.size,bytes(glyph))
            cropped = mask.crop(mask.getbbox())
            masks.append(cropped)
            if cropped.height > max_h:
                max_h = cropped.height
            if cropped.width > max_w:
                max_w = cropped.width
        # Storyboard lines share both scale factors, including the lowercase continuation.
        sy = height/max_h
        sx = min(sy,(X-x)/max_w)
        for j,(text,m) in enumerate(zip(lines,masks)):
            if shared:
                w,h = round(m.width*sx),round(m.height*sy)
            else:
                w,h = min(X-x,round(m.width*height/m.height)),height
            left = x if shared else (x+X-w)//2
            top = round(y+step*(j+.5)-h/2)
            layer = Image.new("RGBA",(w+2,h+2),color)
            alpha = Image.new("L",layer.size)
            alpha.paste(m.resize((w,h),Image.Resampling.LANCZOS),(1,1))
            layer.putalpha(alpha)
            l.paste(im,layer,(left-1,top-1),(x,y+j*step,X,y+(j+1)*step),text,face)

    def board(self, im):
        with self.clean():
            self.board_plate(im)
        l = self.l
        text = self.copy[l.i if l.i in self._board_ids else 0]
        parts = fields(text)
        if len(parts) < 3:
            parts = flat(text).split(maxsplit=2)
        if len(parts) != 3:
            raise ValueError(("Blackboard labels",parts))
        for (y,Y),txt in zip(((135,148),(163,176),(202,226)),parts):
            if self.ko:
                l.rows(im,(775,y,796,Y),l.wrap(txt,21,11,2 if y==202 else 1),l.face,
                       "#f5f6ef",height=10,gap=1,texture=.32,fit=True)
            else:
                rows = ["Дежур-","ный"] if txt == "Дежурный" else l.wrap(txt,29,11,2 if y==202 else 1)
                self.fitted_rows(im,(764,y,794,Y),rows,l.face,"#f5f6ef",10)

    def sign(self, im):
        with self.clean():
            self.sign_plate(im)
        l = self.l
        text = self.copy[l.i].splitlines()[-1]
        parts = l.split(flat(text.replace("/", " ")),3)
        box = (594,349,623,408) if self.ko else (591,347,626,410)
        self.l.rows(im,box,parts,l.face,"#fffbef",texture=.21,angle=-2,
                    height=16 if self.ko else 17,gap=2,fit=True)

    def podium(self, i, im):
        orig16 = im.copy() if i == 16 else None
        hair = self.s.podium_hair_mask(orig16) if i == 16 else None
        with self.clean():
            self.s.podium(i,im)
        l = self.l
        parts = l.split(flat(self.copy[i].replace("/", " ")),2,(.78,1))
        if len(parts)==1 and self.ko and len(parts[0])>2:
            mid = len(parts[0])//2
            parts = [parts[0][:mid],parts[0][mid:]]
        # Keep identical box alignment on every podium frame; composite hair lock in front on frame 16.
        rects = [(222,234,301,256),(219,259,302,282)]
        for rect,word in zip(rects[-len(parts):],parts):
            l.line(im,rect,word,l.pen,"#1a0b0a",[(.45,"#1d0e0b")],angle=-1,
                   perspective=.018,texture=.09,safe=rect,fit=True)
        if hair is not None:
            im.paste(orig16, mask=Image.fromarray(hair))

    def clean_notes(self,im):
        with self.clean():
            self.original_notes(im)

    def notes(self,im):
        # Paint after the upper-left dust repair. It crosses the opening letter
        # of the wide Russian caption in the source preview template.
        boxes = [(395,3,567,23),(358,109,440,148),(325,192,350,207),
                 (336,299,390,317),(414,286,461,321),(633,396,686,429),
                 (304,472,369,515),(404,431,462,484),(391,552,446,569)]
        lines = self.copy[111].splitlines()
        captions = fields("\n".join(lines[4:-1]))
        if len(captions) != 9:
            captions = [part.strip() for part in _NOTES_FALLBACK_RE.split(" ".join(lines[4:-1]))]
        if len(captions) != 9:
            raise ValueError(("Expected nine Shiki annotation labels",captions))
        if not self.ko:
            boxes[2] = (308,186,354,214)
        for j,(box,text) in enumerate(zip(boxes,captions)):
            x,y,X,Y = box
            if j == 2 and not self.ko:
                # Keep the pen sketch to the left of x=322 intact.
                self.fitted_rows(im,(322,y,X,Y),self.l.split(text,2),self.l.pen,"#302632",13)
                continue
            parts = self.l.wrap(text,X-x,13,max(1,int((Y-y)/12)))
            self.l.rows(im,box,parts,self.l.display if self.ko else self.l.pen,"#302632",height=14,gap=2,
                        fit=True,angle=1,optical=True)

    def emblem(self, im, x, y, logo_img, **kw):
        self.original_emblem(im,x,y,logo_img,**kw)
        self.l.runs.append(dict(text=self.ui.title,face="crest",box=(x,y,x+185,y+83)))

    def seals(self,im):
        with self.clean():
            self.original_seals(im)
        self.draw_seals(im,True)

    def draw_seals(self,im,mini):
        a,b = self.seal_text
        if mini and not self.ko:
            # Preserve the gold bevel but enlarge both discs together at the seam.
            scale = 8
            size = (74*scale,38*scale)
            seals = self.s.gradient(size,((0,"#fff7d4"),(.24,"#ffdc75"),(.65,"#e7ab37"),(1,"#c67d21")))
            alpha = Image.new("L",size)
            alpha_draw = ImageDraw.Draw(alpha)
            seals_draw = ImageDraw.Draw(seals)
            for cx,fill in ((19,"#e60012"),(55,"white")):
                alpha_draw.ellipse(((cx-19)*scale,0,(cx+19)*scale-1,38*scale-1),fill=255)
                seals_draw.ellipse(((cx-17.75)*scale,1.25*scale,(cx+17.75)*scale,36.75*scale),fill=fill)
            seals.putalpha(alpha)
            seals = seals.resize((74,38),Image.Resampling.LANCZOS)
            im.paste(seals,(113,467),seals)
            boxes = [(116,474,148,498),(152,474,184,498)]
        elif mini:
            boxes = [(120,478,145,495),(151,478,176,495)]
        else:
            boxes = [(260,257,371,337),(412,257,525,337)]
        for j,(box,text) in enumerate(zip(boxes,(a,b))):
            if not text:
                continue
            if "-" in text:
                left,right = text.split("-",1)
                lines = [left+"-",right]
            else:
                lines = self.l.split(text,2) if len(text)>7 else [text]
            color = "#ec0011" if j else "white"
            if mini and not self.ko:
                # Inset the corners of the two-line text from the circular rim.
                x,y,X,Y = box
                inset = 2 if len(lines)>1 else 1
                self.fitted_rows(im,(x+inset,y,X-inset,Y),lines,self.l.face,color,
                                 10 if len(lines)>1 else 11)
            else:
                self.l.rows(im,box,lines,self.l.display,color,
                            gap=1 if mini else 6,height=11 if mini else 43,
                            fit=True,optical=(not mini and self.l.lang in ("fra", "spa")))

    # --- Challenger lockups & previews ---

    def signature(self, hero, value):
        """Separate epithets from stage names without translating any plan a second time."""
        self.seal_text = ("","")
        text = flat(value.replace(" / "," ")).strip()
        if hero == 10:
            return "",_CCC48_RE.sub("",text).strip(" —-:")
        if hero == 44:
            # The raster AYAKA wordmark survives on both source photographs.
            return "",_AYAKA_RE.sub("",text).strip(" ,—-:")
        if hero not in _NAME_LEN:
            return "",text
        # Spanish captions put the name first, except for Sakurako's two seals.
        if self.l.lang == "spa" and ", " in text:
            name, tag = text.split(", ", 1)
            return tag, name
        words = text.split()
        n = min(max(1,len(words)-1),_NAME_LEN[hero])
        if hero == 74 and self.ko and text.endswith("잔 다르크") and len(words) >= 3:
            n = 2
        if len(words)<2:
            return "",text
        tag,name = " ".join(words[:-n]).rstrip(" -")," ".join(words[-n:])
        if hero == 2:
            if self.l.lang == "fra" and " " in tag:
                seal = tag.split(" ", 1)
            else:
                seal = tag.rsplit(" ",1)
            self.seal_text = (seal[0],seal[1] if len(seal)>1 else "")
        return tag,name

    def logo(self,im,i,box,mini=False):
        """Rebuild each display lockup at native or preview scale."""
        s,l = self.s,self.l
        value = self.copy[l.i].splitlines()[1 if l.i==15 else 2] if mini else self.copy[i]
        tag,name = self.signature(i,value)
        x,y,X,Y = box
        w,h = X-x,Y-y
        k = min(w/480,h/135) if mini else 1
        def draw(rect,text,face,fill,edge=(),shade=None,**style):
            if not text:
                return
            a,b,c,d = rect
            edges = [(r*k,color) for r,color in edge]
            if shade:
                dx,dy,rad,color,alpha = shade
                shade = (dx*k,dy*k,rad*k,color,alpha)
            if "depth" in style:
                style["depth"] *= k
            return l.line(im,(x+w*a,y+h*b,x+w*c,y+h*d),text,face,fill,edges,shade,**style)
        all_box = (0,0,1,1)
        if i==2:
            if not mini:
                self.draw_seals(im,False)
            margin = .012 if not mini and not self.ko else 0
            draw((margin,.12,1-margin,.88),name.upper(),"arialbd",s.GILT,[(2,"#43210b")],
                 None if mini else (4,10,4,s.BLACK,.9),depth=9,depth_color="#947304")
        elif i==10:
            draw(all_box,name,"georgiab","#92081a",[(2.5,"#fffafd")],(1,1,5,"white",.98))
        elif i==11:
            for rect,t in [((0,.25,.50,.85),tag),((.53,.04,1,.98),name)]:
                draw(rect,t.upper(),"arialbd",s.RUBY,[(1.6,"#240003")],(1,2,7,"black",.99),
                     shear=.09,depth=3,depth_color="#3a0e0e")
        elif i==26:
            top = l.split(tag,2 if mini or not self.ko else 3)
            bottom = [name] if mini else l.split(name,2)
            if mini:
                for j,t in enumerate(top):
                    draw((.03,j*.30,.97,j*.30+.24),t,l.face,"#ff8f93",[(4,"white")])
                draw((.02,.65,.98,1),name,l.face,"#70b6f9",[(5,"white")])
            else:
                slots = ([(59,170,389,210),(44,240,413,280)] if len(top)==2 else
                         [(79,145,360,181),(59,202,389,238),(44,260,413,296)])
                slots = slots[:len(top)] + [(63,330,397,389),(96,415,420,474)]
                for j,(t,rect) in enumerate(zip(top+bottom,slots)):
                    l.line(im,rect,t,l.face,"#ff818b" if j<len(top) else "#67b3f7",
                           [(5.8,"white")],(2.3,2.3,.8,"#55301d",.87),angle=4,fit=True)
        elif i==31:
            for rect,t in [((.06,.01,.94,.32),tag),((0,.41,1,1),name)]:
                draw(rect,t,l.pen,"black" if mini else "white",[(1.5,"white" if mini else "black")],
                     (2,4,8,"white" if mini else "black",1),angle=2.7)
        elif i==39:
            draw((.15,0,.85,.34),tag,"arialbd","#b68147",[(5,"white")],(1,1,5,"#714c66",.7),angle=-1)
            draw((0,.5,1,1),name,"arialbd","#ffa5bf",[(5,"white")],(1,1,5,"#714c66",.7),angle=-1)
        elif i==44:
            if mini:
                l.line(im,(42,487,204,502),name,"arialbd","#d13659",
                       [(1.2,"#fff8ec")],(0,1,1,"#602136",.87),shear=.042)
            else:
                draw(all_box,name,"arialbd","#ff7484",[(1.4,"#bd4855")],
                     (1,3,3,"#702c39",.81),shear=.042)
        elif i==70:
            # Separate the two outlines symmetrically in non-Korean previews.
            gap = 1/h if l.lang != "kor" and l.i == 61 else 0
            draw((.12,-gap,.88,.23-gap),tag,"comicbd","white",[(4,"#77451d")],angle=1.8)
            letters = name.upper().replace(" ","")
            lengths = [l.measure(c,"comicbd",48)+5 for c in letters]
            total = sum(lengths)
            start = 0
            for j,(c,width) in enumerate(zip(letters,lengths)):
                end = start + width/total
                draw((start,.37-(j%3)*.026+gap,end - (.031 if mini else .023),.97+(j%2)*.03+gap),c,"comicbd",
                     "#ffb42c" if j%2==0 else "#ffdc04",[(4 if mini else 4.5,"#693b07")],
                     (0,2,1,s.DARK,.7),angle=(1.5,-1.5,1,-.5)[j%4],resample=Image.Resampling.BOX)
                start = end
        elif i==74:
            for rect,t in [((0,0,1,.35),tag),((.02,.51,.98,1),name.upper())]:
                draw(rect,t,l.display,"#ff3424",[(1,"#2d0906"),(3.6,"white"),(5.6,"#200307")],
                     (2,3,4,s.BLACK,.85))
        elif i==77:
            if mini:
                # Use final-pixel contour widths on the white dress, outside the mini scale.
                l.line(im,box,name,"seguibli","#e84d78",[(1.8,"white"),(3,"#b02652")],
                       (0,1,2,"#b02652",.95),angle=1.4)
            else:
                draw(all_box,name,"seguibli","#ff98a4",[(2.6,"white"),(1.1,"#d55571")],
                     (0,0,7,"#d7578e",.91),angle=1.4)
        elif i==95:
            for rect,t in [((.13,0,.87,.32),tag),((0,.43,1,1),name)]:
                draw(rect,t,l.display,s.SCARLET,[(1.5,"#690000"),(6,s.BRASS)],
                     (2,4,3.2,"black",1),depth=4,depth_color="#3f0803")
        elif i==100:
            if mini and not self.ko:
                # The cleared black panel extends 18px below the old single-line lockup.
                h += 18
                self.fitted_rows(im,(x+3,y,X-3,y+28),l.split(tag,2),"arialbd","#98d9ff",11)
                name_box = (0,.57,1,1)
            else:
                draw((.038,0,.962,.26),tag,"arialbd","#98d9ff",[(8,"black")],
                     perspective=.038,depth=9,depth_color="black")
                name_box = (0,.36,1,1)
            draw(name_box,name.upper(),"arialbd","#607efd",[(10,"black")],
                 perspective=.067,depth=34,depth_color="black")
        elif i==119:
            draw(all_box,name.upper(),l.display,"black",[(2.4,"white")],
                 (2,2,4,"#3c0a14",.82),shear=.085,angle=1.2)
        else:
            raise ValueError(("Unknown challenger",i))

    def preview_letter(self, im, box, text, *args, **kw):
        if text == "Tail slit":
            text = {
                "kor": "꼬리 구멍",
                "rus": "Для хвоста",
                "fra": "Fente pour la queue",
                "spa": "Abertura para la cola",
            }[self.l.lang]
        return self.l.line(im,box,text,*args,**kw)

    def preview(self,i,im):
        s,l = self.s,self.l
        lines = self.copy[i].splitlines()
        if len(lines)<5:
            raise ValueError((i,"Incomplete preview",lines))
        title = lines[0 if i==15 else 1]
        if i==117:
            self.signature(2,lines[2])
        s.ROWS[i] = dict(self.rows[i],eng=self.copy[i])
        s.letter = self.preview_letter
        try:
            logo = self.ui.master(title,s.source(130).size)
            s.preview(i,im,logo)
            if i==111:
                self.notes(im)
        finally:
            s.letter = l.line
            s.ROWS[i] = self.rows[i]

    # --- Comic pages & credits ---

    @contextmanager
    def balloon(self,im,box):
        # Check the actual JP paper after its text has been lifted. A rectangular
        # screen-space test alone cannot detect contact with the jagged outline.
        before = np.array(im.crop(box))
        yield
        after = np.asarray(im.crop(box))
        ink = np.max(np.abs(before.astype("int16")-after),axis=2)>8
        if not ink.any() or np.any(ink & (before.min(axis=2)<220)):
            raise ValueError((self.l.i,"Lettering hit a balloon border",box))

    def comic(self,i,im):
        l,s = self.l,self.s
        text = self.copy[i]
        parts = fields(text)
        with self.clean():
            s.comic(i,im)
        if i==6:
            l.line(im,(222,481,684,512),flat(text),l.face,"white",[(.9,"#30303c")],
                   (1,1,1.2,s.BLACK,.82),fit=True)
        elif i==43:
            if len(parts)==1:
                pieces = flat(text).split()
                if len(pieces)>=3:
                    parts = [" ".join(pieces[:-2]),*pieces[-2:]]
            if len(parts)==3:
                parts.insert(1,{
                    "kor": "두근 두근 두근",
                    "rus": "Тук Тук Тук",
                    "fra": "Boum Boum Boum",
                    "spa": "Bum Bum Bum",
                }[l.lang])
            if len(parts)!=4:
                raise ValueError(("Comic effects",parts))
            call,beats,upper,lower = parts
            if l.lang == "spa" and call.count(",") == 2:
                beats, call = call, beats
            pulses = _PULSES_SPLIT_RE.split(_PULSES_MULT_RE.sub("",beats))
            if len(pulses)!=3:
                pulses = [pulses[0] if len(pulses)==1 else beats]*3
            for rect,t in zip([(39,43,82,72),(58,82,93,112),(18,117,63,148)],pulses):
                l.line(im,rect,t,l.pen,"#0c090e",angle=-15,safe=rect,fit=True)
            # Remove the last JPEG fringe at x=14 outside the source glyph mask.
            im.paste("white",(10,216,16,257))
            # Stack Hangul syllables and turn the Cyrillic phrase as a whole.
            with self.balloon(im,(4,180,56,322)):
                if self.ko:
                    words = _HANGUL_SYL_RE.findall(call)
                    if "".join(words)!=call.replace(" ",""):
                        words = l.split(call,3)
                    l.rows(im,(9,190,49,319),words,"comicz","#0c090e",angle=5,gap=5,height=33)
                else:
                    l.line(im,(-33,242,91,267),call.upper(),"comicz","#0c090e",
                           angle=-89,safe=(10,187,49,318))
            l.line(im,(438,242,748,279),upper,"comicz","#b9b3b3",angle=3,
                   safe=(432,226,770,288))
            l.line(im,(508,364,748,407),lower,"comicz","#b9b3b3",angle=-7,
                   safe=(497,343,775,425))
        elif i==60:
            if len(parts)!=3:
                flattened = flat(text)
                m = _STORYBOARD_RE.match(flattened)
                if not m:
                    m = _STORYBOARD_CIEL_RE.match(flattened)
                if not m:
                    raise ValueError((i,"Storyboard needs caption, effect and dialogue"))
                parts = list(m.groups())
            caption,effect,voice = parts
            self.fitted_rows(im,(618,130,722,174),l.split(caption,2),l.display,"#242021",15,shared=True)
            effect = _SE_PREFIX_RE.sub("",effect)
            l.rows(im,(734,68,798,119),["S.E.",effect],l.display,"#242021",
                   height=15,fit=True,align="left")
            l.rows(im,(730,217,793,425),l.wrap(voice,57,17,11,l.display),l.display,
                   "#242021",gap=3,height=15,fit=True,align="left")
        elif i==63:
            if len(parts)!=2:
                parts = l.split(text,2,(.95,1))
            for box,part in zip(((104,46,284,244),(568,328,751,531)),parts,strict=True):
                lines = l.wrap(part,166,32,5,"comicbd")
                l.rows(im,box,lines,"comicbd","black",height=30,gap=6,fit=True,
                       optical=True,edges=[(.45,"black"),(2,"white")])
        elif i == 68:
            if len(parts)!=2:
                parts = [p.replace("\xa0", " ") for p in _FR_NBSP_RE.sub("\xa0", flat(text)).rsplit(" ",1)]
            if len(parts)==1:
                parts = [parts[0], {
                    "kor": "ㅋㅋㅋ",
                    "rus": "Ха!",
                    "fra": "Haha !",
                    "spa": "¡Ja!",
                }[l.lang]]
            lines = l.split(parts[0],2)
            def warp_page(row_lines, pref_face, quad):
                face_used = l.font(" ".join(row_lines), pref_face)
                f = l.u.font(face_used, 140)
                alpha = book_alpha(f, row_lines, quad, im.size, pad_x=0.12, pad_y=0.14)
                bb = alpha.getbbox()
                if not bb:
                    raise ValueError((i, "Empty warped book text", row_lines))
                layer = Image.new("RGBA", im.size, "#100d13")
                layer.putalpha(alpha)
                l.u.apply(im, layer.crop(bb), bb[:2])
                l.runs.append(dict(text=" ".join(row_lines), face=face_used, box=bb))
            left_quad = ([(117, 86), (171, 125), (154, 149), (100, 111)] if len(lines) == 1
                         else [(124, 73), (176, 114), (151, 153), (99, 113)])
            warp_page(lines, "comicbd", left_quad)
            warp_page([parts[1]], "comicz", [(193, 126), (255, 136), (241, 166), (180, 156)])
        elif i==79:
            # Hard rectangles are inside the spiked balloon, including the corners.
            if self.ko:
                words = l.split(text,2)
                if len(words)==1:
                    words = [text[:3],text[3:]]
                boxes = [(86,156,224,226),(76,252,242,318)]
            else:
                words = l.split(text,3,(.84,1,1.25))
                boxes = [(88,151,222,213),(80,223,239,277),(86,294,233,349)]
            with self.balloon(im,(60,130,258,369)):
                for j,(box,word) in enumerate(zip(boxes,words)):
                    if not self.ko and j==2:
                        box = (81,302,237,338)
                    l.line(im,box,word.upper(),"comicz","#0b080c",angle=(5,-4,4)[j],safe=box)
        elif i==87:
            units = [(41,18,106,57),(129,111,177,141),(166,49,222,81),
                     (263,82,324,120),(373,38,421,80),(443,135,491,161),
                     (532,50,598,87),(662,20,726,52),(209,461,239,487),
                     (160,492,184,521),(189,509,214,537),(271,516,296,546),
                     (268,555,306,580)]
            words = [w for w in _TAPS_SPLIT_RE.split(text) if w and w.strip(".…")]
            if l.lang == "fra" and len(words)==9:
                # The two French groups abbreviate repeated taps in the 8 + 5 cells.
                words = words[:4] + words[2:4] + words[4:8] + words[6:]
            if len(words)==5:
                words = [words[k] for k in (0,4,1,2,1,2,4,3,2,1,2,1,4)]
            if len(words)!=13:
                raise ValueError(("Expected five distinct or thirteen positioned taps",words))
            for j,(rect,word) in enumerate(zip(units,words)):
                x,y,X,Y = rect
                h = min(20,round((X-x)*.44))
                l.line(im,(x,(y+Y-h)/2,X,(y+Y+h)/2),word,"comicz","#0c090e",
                       [(1.5,"white")] if j>=8 else (),angle=(6,-9,-6)[j%3],safe=rect,fit=self.ko)
        elif i==101:
            l.line(im,(347,397,455,426),flat(text),l.pen,"#191511",angle=1.2,
                   safe=(344,391,459,433))
        elif i==102:
            # Leave local x=[22..140], y=[425..492] pure white for the delayed laugh overlay at (211, 457).
            if self.ko:
                words = flat(text).split()
                if len(words) == 4:
                    top_lines = [words[0], " ".join(words[1:3])]
                    tail_lines = [words[3]]
                else:
                    parts = parts if len(parts) == 2 else l.split(text, 2, (2, 1))
                    top_lines = l.split(parts[0], 2)
                    tail_lines = l.wrap(parts[1], 360, 56, 2, "SongMyung-Regular")
                l.rows(im, (30, 44, 391, 240), top_lines, "SongMyung-Regular", "black", height=64, gap=12, fit=True, optical=True)
                l.rows(im, (30, 290, 391, 396), tail_lines, "SongMyung-Regular", "black", height=68, fit=True, optical=True)
            else:
                # Never strand an em-dash onto its own line (which stretches it into a full-width black bar).
                flattened = flat(text)
                if " — " in flattened:
                    lead, tail = flattened.split(" — ", 1)
                    top_lines = l.split(lead, 3)
                    top_lines[-1] = top_lines[-1] + " —"
                    tail_lines = l.wrap(tail, 360, 53, 2, l.pen)
                else:
                    if len(parts)!=2:
                        parts = _QUESTION_SPLIT_RE.split(flattened,maxsplit=1)
                    if len(parts)!=2:
                        parts = l.split(text,2,(2,1))
                    if len(parts)!=2:
                        raise ValueError("Expected the two parts of the Saber question")
                    top_lines = l.split(parts[0],3)
                    tail_lines = l.wrap(parts[1],360,53,2,l.pen)
                l.rows(im,(27,32,394,274),top_lines,l.pen,"black",height=58,gap=4,fit=True,optical=True)
                l.rows(im,(26,318,395,402),tail_lines,l.pen,"black",height=60,fit=True,optical=True)
        else:
            raise ValueError(i)

    def credits(self,i):
        """Lay out real credit lines by column. Keep the original TYPE-MOON mark."""
        l,s = self.l,self.s
        im,side = s.credit_background(i)
        lines = [v.strip() for v in self.copy[i].splitlines() if v.strip()]
        if i in (13,18,28,85,110):
            self.sign(im)
            lines.pop()
        light = i in (3,47)
        outline = "#8f3f54" if light else "#193459"
        def write(x,y,w,text,heading=False,h=16):
            l.line(im,(x,y,x+w,y+h),text,l.face if heading else l.regular,
                   "#ffe5a8" if heading else "white",[(1.25,outline)],
                   (1,1.5,1.4,"#490e24" if light else "#07162f",.92),fit=True,align="left")

        def pair(line):
            parts = _COLON_SPLIT_RE.split(line,maxsplit=1)
            if len(parts)==1 and l.lang=="spa":
                parts = line.split(" - ",1)
            if len(parts)>1:
                if not self.ko:
                    parts[0] = parts[0][:1].upper() + parts[0][1:]
                return parts
            if self.ko:
                for role in KOREAN_ROLES:
                    if line.startswith(role+" "):
                        return role,line[len(role):].strip()
            return "",line

        if side==1:
            def roles(row):
                # Some plans join two separately credited roles with a semicolon.
                for part in fields(row):
                    yield from _SEMICOLON_ROLE_RE.split(part)

            def block(x,y,title,people):
                if title:
                    write(x,y,347,title,True,15)
                    y += 22
                for person in people:
                    for row in l.wrap(person,355,18,2,l.regular):
                        write(x,y,348,row)
                        y += 22
                return y+9
            idx = 3 if i in (7,30,40,53,96) else 2
            y = 24
            for line in lines[:idx]:
                role,person = pair(line)
                y = block(34,y,role,[person])
            for a in (idx,idx+2):
                y = block(34,y,lines[a],[lines[a+1]])
            split = idx+4
            if i==7:
                for text in roles(lines[split]):
                    role,person = pair(text)
                    if role:
                        write(34,y,107,role,True,14)
                        write(151,y,234,person,h=14)
                    else:
                        write(34,y,351,person,h=14)
                    y += 23
                split += 1
            y = 24
            for row in lines[split:]:
                for line in roles(row):
                    role,name = pair(line)
                    y = block(408,y,role,[name])
            if y>590:
                raise ValueError(("Credits overrun",i))
            return im
        tail = fields(lines.pop())
        if len(tail)==1 and len(lines)>=2 and "TYPE-MOON" in tail[0]:
            tail = [*lines[-2:],tail[0]]
            lines = lines[:-2]
        if len(tail)!=3:
            raise ValueError(("Expected producer, director, studio",i,tail))
        def row(x,y,text,w,px):
            title,value = pair(text)
            if not title:
                write(x,y,148+w,value,h=px)
                return y+28
            # Keep the quoted show title intact, and the three cast names together.
            headings = _TITLE_QUOTE_SPLIT_RE.split(title,maxsplit=1)
            if len(headings)==1:
                headings = l.wrap(title,137,px+1,2,l.face)
            for j,line in enumerate(headings):
                write(x,y+21*j,137,line,True,px)
            parts = []
            for part in _DASH_SPLIT_RE.split(value):
                cast = _STUDIO_CAST_RE.split(part,maxsplit=1)
                if len(cast)==2:
                    parts.extend(cast)
                else:
                    parts += l.wrap(part,w,px+1,3,l.regular)
            for j,line in enumerate(parts):
                write(x+149,y+21*j,w,line,h=px)
            return y+28+21*(max(len(headings),len(parts))-1)

        def studio(x,y,lx,ly):
            heading = tail[-1].replace("TYPE-MOON","").rstrip(" :：-")
            if heading:
                rows = l.wrap(heading,165,15,2,l.face) if i==47 else [heading]
                for j,line in enumerate(rows):
                    write(x,y+21*j,165,line,True,14)
            monogram, alpha, dilated_alpha = s._type_moon_monogram()
            if light:
                im.paste(outline,(lx,ly,lx+74,ly+61),dilated_alpha)
            im.paste(monogram,(lx,ly),alpha)
        if i==47:
            for x,group in ((20,lines[:6]),(410,lines[6:]+tail[:2])):
                y = 15
                for line in group:
                    y = row(x,y,line,222,14)
            studio(410,y+9,595,y-11)
        else:
            y = 22
            for line in lines:
                y = row(26,y,line,233,15)
            if y>501:
                raise ValueError(("Credits overrun",i,y))
            for x,text in zip((258,461),tail[:2]):
                label,names = pair(text)
                if label:
                    write(x,511,142,label,True,14)
                write(x,538,186,names,h=16)
            studio(619,511,663,528)
        return im

    def render(self,i):
        s = self.s
        if i in self._credits_ids:
            return self.credits(i)
        im = s.source(i)
        if i in self._boss_ids:
            s.boss(i,im)
        elif i in self._preview_ids:
            self.preview(i,im)
        elif i in self._board_ids:
            self.board(im)
        elif i in self._podium_ids:
            self.podium(i,im)
        elif i in self._sign_ids:
            self.sign(im)
        else:
            self.comic(i,im)
        return im
