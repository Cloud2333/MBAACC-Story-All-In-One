"""Draw localized text in the original sprite canvases."""

from io import BytesIO
from pathlib import Path
import re

from PIL import Image, ImageDraw, ImageFont
from latin_text import narrow_latin


FACE = Path(r"C:\Windows\Fonts\msyhbd.ttc")
CHINESE_FACE = FACE.with_name("NotoSansSC-VF.ttf")
MENU_FACE = FACE.with_name("msyhsb.ttc")
MENU_FACE_NAME = "Microsoft YaHei"
NAME = re.compile(r"story/st_name/jpn/st_name00_(\d+)\.(dds|png)$")
CHARACTERS = {
    0: "紫苑", 1: "爱尔奎特", 2: "希耶尔", 3: "远野秋叶", 4: "翡翠与琥珀", 5: "翡翠", 6: "琥珀", 7: "远野志贵",
    8: "有间都古", 9: "瓦拉齐亚之夜", 10: "尼禄·卡奥斯", 11: "吸血鬼紫苑", 12: "暴走爱尔奎特",
    13: "赤主秋叶", 14: "机械翡翠", 15: "七夜志贵", 16: "巨型秋叶", 17: "弓冢五月", 18: "莲",
    19: "完全武装希耶尔", 20: "猫姬", 22: "苍崎青子", 23: "白莲", 25: "混沌猫姬", 26: "达米安军团",
    28: "轧间红摩", 29: "远野秋叶",
    30: "莉兹拜斐", 31: "罗亚", 32: "奥西里斯之砂", 33: "两仪式", 34: "猫姬与机械翡翠",
    35: "琥珀与机械翡翠", 51: "真祖爱尔奎特",
    90: "孩子Ａ", 91: "孩子Ｂ", 92: "孩子Ｃ", 93: "被挖掘之物", 96: "惊逃的猫群",
    97: "巨型翡翠", 98: "濑尾晶", 99: "？？？",
}
STAGES = {
    0: "随机选择", 1: "高层建筑·神殿", 2: "远野邸大厅·夜", 3: "远野邸大厅·异变", 4: "剪影的噩梦",
    5: "远野邸·正门", 6: "神殿顶层·苍月", 7: "神殿顶层·朱月", 8: "无影公园", 9: "远野家地下王国",
    10: "死角路口", 11: "电波失真空间", 12: "饭后片刻", 13: "千年城布伦史塔德",
    14: "电波失真空间·里（Ｇ秋叶）", 15: "远野邸大厅·废墟",
    16: "盛夏的雪", 17: "星空下的路口",
    18: "魔法使之夜", 19: "夏日落雪", 20: "起始之丘", 21: "主啊，请引领并拯救我", 22: "远野家秘密生产工厂",
    23: "离奇诡异的猫之王国", 24: "远野邸·庭院", 25: "远野邸·螺旋书库", 26: "狂王之森", 27: "废弃空间",
    28: "不夜的喧嚣", 29: "迷信的遗迹", 30: "鬼与小祠", 31: "已然灭亡的王国之诗", 32: "乔治电影村的惨剧", 33: "Ｇ的餐桌（MBAC）",
    34: "终末剧场", 35: "妄信之滓", 36: "主在天上", 37: "照亮天空的港口", 38: "午夜零时的邂逅",
    39: "午夜零时的邂逅", 40: "逆螺旋暗黑航洞", 41: "樱花缭乱", 42: "空无一人的街道", 43: "巨人洞窟",
    44: "巨人洞窟", 45: "破晓的寂静", 46: "新的黎明", 47: "月光", 48: "正午的路口", 49: "远野家地下王国",
    50: "开放", 51: "燃烧的猫之森", 52: "照亮天空的港口", 53: "短暂的家", 54: "某个结局",
    55: "杀人考察／外", 56: "奉纳殿六十四层", 57: "Ｇ的餐桌（1）", 58: "Ｇ的餐桌（2）", 59: "星之内海",
    68: "远野邸大厅·废墟（琥珀）", 69: "不夜的喧嚣（MBAC）",
    70: "远野邸大厅·夜（旧版）", 71: "远野邸大厅·异变（旧版）", 72: "远野邸·正门（旧版）",
    73: "远野家地下王国（旧版）", 74: "盛夏的雪（MBAC）", 75: "星空下的路口（旧版）",
    76: "狂王之森（MBAC）", 77: "高层建筑·神殿（Re-ACT）", 78: "神殿顶层·朱月（Re-ACT）",
    79: "饭后片刻（Re-ACT）", 80: "盛夏的雪（Re-ACT）", 81: "魔法使之夜（Re-ACT）",
    82: "电波失真空间（静态）", 83: "远野邸大厅·废墟（静态）", 84: "Ｇ的餐桌（静态）",
    99: "？？？",
}
STAGE_SPRITE = re.compile(r"grp/(?:bgselect/stsel_jp/chr_stsel_jp|nextstage_aa/bg_name/map_bg\d{2})(\d{2})\.(dds|png)$")
CHARACTER_SPRITE = re.compile(
    r"grp/(?:nextstage_aa/c_name/jpn/map_cn|command/com_cname/jpn/com_cname)(\d{2})\.(dds|png|bmp)$"
)


def opening(raw):
    if raw[:4] == b"DDS " and raw[84:88] in (b"DXT2", b"DXT4"):
        # The block layout is the same as DXT3 or DXT5. Only the stored RGB is premultiplied.
        raw = raw[:87] + {b"2": b"3", b"4": b"5"}[raw[87:88]] + raw[88:]
    return Image.open(BytesIO(raw)).convert("RGBA")


def encoded(image, format):
    out = BytesIO()
    image.save(out, format=format)
    return out.getvalue()


MENU_ATLAS = "grp/fontex00.dds"
MENU_LINE_HEIGHT = 24
MENU_TEXTURE_SCALE = 2


def menu_label_atlas(original, labels):
    atlas = Image.new("RGBA", (1024, 1024), (255, 255, 255, 0))
    atlas.paste(original, (0, 0))
    oversample = 8
    font = ImageFont.truetype(str(MENU_FACE), 18 * oversample)
    sprites = {}
    gutter = 2
    tex_height = MENU_LINE_HEIGHT * MENU_TEXTURE_SCALE
    x, y = original.width + gutter, gutter
    for label in labels:
        rendered = narrow_latin(label)
        left, top, right, bottom = font.getbbox(rendered)
        width = (right - left + oversample - 1) // oversample + 4
        tex_width = width * MENU_TEXTURE_SCALE
        if bottom - top > (MENU_LINE_HEIGHT - 2) * oversample or tex_width + gutter * 2 > atlas.width:
            raise ValueError(f"menu label exceeds its atlas cell: {label}")
        if x + tex_width + gutter > atlas.width:
            y += tex_height + gutter
            x = original.width + gutter if y < original.height else gutter
        if y + tex_height + gutter > atlas.height:
            taller = Image.new("RGBA", (atlas.width, atlas.height * 2), (255, 255, 255, 0))
            taller.paste(atlas, (0, 0))
            atlas = taller
        mask = Image.new("L", (width * oversample, MENU_LINE_HEIGHT * oversample))
        ImageDraw.Draw(mask).text((2 * oversample - left, (mask.height - bottom - top) // 2),
                                  rendered, font=font, fill=255)
        glyph = Image.new("RGBA", (tex_width, tex_height), "white")
        glyph.putalpha(mask.resize(glyph.size, Image.Resampling.LANCZOS))
        atlas.paste(glyph, (x, y))
        sprites[label] = (x, y, width)
        x += tex_width + gutter
    return encoded(atlas, "DDS"), sprites
