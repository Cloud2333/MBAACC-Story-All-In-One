"""Replay the v1 extraction and verify the curated v2 message tables.
--extract saves immutable v1 fixtures outside source/content. --verify is read-only.

The package owns event IDs and playable branches. Re-ACT 05.p supplies Japanese
text, never new routes. A pipe separates MS fields or denotes an authored TSV
line break. Other line breaks remain U+2028. Preserve <base,reading> for ruby.
"""
import argparse
from collections import Counter, defaultdict
from difflib import SequenceMatcher
import json
from pathlib import Path
import re
import struct
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
VN = ROOT / "vn_ingame"
PACKAGE = VN / "packages/react-story-opening"
ISO = ROOT / ".build/react_iso/extracted"
DATA = VN / "data"
CONTENT = ROOT / "source/content"
FILES = (CONTENT / "jpn/vn/vn_jp.json", CONTENT / "zh/vn/vn_zh.json",
         ROOT / ".build/work/vn_trilang_audit.json")
FIXTURE_NAMES = ("vn_jp.json", "vn_zh.json", "vn_en_ui.json")
sys.path[:0] = [str(ROOT / "source/patch"), str(VN), str(VN / "research")]
from asset_io import (
    read_unique_json, require, sha256_bytes as digest, sha256_file, unique_pairs as unique,
)
from mb2002_catalog import Pack
from unpack_mb2002 import decode_llif
from pefile import PE
from PIL import Image
import local_opening as lo


# --- Constants, Pins & Localization Tables ---

FIXTURES = ROOT / ".build/fixtures/vn-v1"
# Replay the original package pages and verify revised TSVs separately.
TSV_PINS = {
    "vn_ingame/data/react_result_zh.tsv": "8c142e204f8d1d77acee404920bda37b7d77ad4fc3e5566a56e15c68e11dcdc6",
    "vn_ingame/data/react_route_11_zh.tsv": "e9e03fa8c1f0c4ddb2788d1399f624cd5e8ffb5680c9b8bfd4099b9bc89a3ed5",
    "vn_ingame/data/react_route_12_zh.tsv": "40510fa6834cf6518bbbf3e82bbd89a862f59061542091a0c29b25080ba7322c",
    "vn_ingame/data/react_route_c_zh.tsv": "37e547885e045cfa70c63cd014214006add32735770a7beeafaa19d003ae98d6",
}
TSV_EDITS = {
    "mb02_1532", "mb03_258", "mb03_398", "mb03_676", "mb03_821", "mb03_854", "mb03_900",
    "mb03_1233", "mb03_1278", "mb03_1300", "mb03_1392", "mb03_1397",
    "mb10_1_677", "mb11_1_1215", "mb11_1_1659", "mb12_1_1219",
}
JP_REVIEWS = {
    "d183da9be8ff78d318bcebbda20cac2334addb085fb76ffcaf94fd092033fcfc",  # shipped Japanese reflow
    "d12dece87bdf12f1952742553737c9cd27b63fa176dcda9b02cade337b18ab51",  # revised Japanese reflow
}

SECTIONS = ("story", "overrides", "prologue", "ui", "speakers", "credits")
LS = "\u2028"
UNUSED = "08A 10 11 12 13A 13B 14A 14B 15".split()
RETRY = ("対戦が中断されました。決定で再挑戦します。", "对局中断。确认后可重试。",
         "Battle interrupted. Press Confirm to retry.")
# Order follows the actual wide literals, including escaped C++ Unicode.
OVERLAY = {
    "resume": ("再開", "Resume"),
    "history": ("バックログ", "Backlog"),
    "auto": ("オート再生", "Auto"),
    "skip_read": ("既読スキップ", "Skip Read Text"),
    "save": ("セーブ", "Save"),
    "load": ("ロード", "Load"),
    "hints": ("操作ガイド", "Controls"),
    "exit": ("ストーリーメニューに戻る", "Back to Story Menu"),
    "unavailable": ("このスロットには有効なデータがありません", "No valid save in this slot."),
    "automatic": ("ストーリー進行時に自動保存されます", "Saved automatically as the story progresses."),
    "overwrite": ("もう一度決定すると上書きします", "Confirm again to overwrite."),
    "failed": ("セーブに失敗しました", "Save failed."),
    "saved": ("セーブしました", "Saved."),
    "title": ("MELTY BLOOD", "MELTY BLOOD"),
    "start": ("はじめから", "New Game"),
    "continue": ("つづきから", "Load Game"),
    "endings": ("エンディング一覧", "Endings"),
    "title_keys": ("← →  選択     A / Enter  決定     B / Esc  戻る", "← →  Select     A / Enter  Confirm     B / Esc  Back"),
    "unknown": ("？？？", "???"),
    "cleared": ("クリア済み", "Cleared"),
    "locked": ("未開放", "Locked"),
    "endings_keys": ("A / Enter / B / Esc  戻る", "A / Enter / B / Esc  Back"),
    "save_title": ("ストーリーをセーブ", "Save Game"),
    "load_title": ("ストーリーをロード", "Load Game"),
    "manual": ("手動セーブ  ", "Manual Saves  "),
    "autosave": ("オートセーブ", "Autosaves"),
    "before_battle": ("対戦前", "Before Battle"),
    "before_choice": ("選択前", "Before Choice"),
    "slot": ("スロット ", "Slot "),
    "empty": ("空き", "Empty"),
    "no_preview": ("サムネイルなし", "No preview"),
    "no_save": ("セーブデータがありません", "No save data"),
    "load_keys": ("↑↓ スロット   ←→ ページ／自動   A / Enter 決定   B / Esc 戻る", "↑↓ Slot   ←→ Page/Auto   A / Enter OK   B / Esc Back"),
    "save_keys": ("↑↓ スロット   ←→ ページ   A / Enter 決定   B / Esc 戻る", "↑↓ Slot   ←→ Page   A / Enter OK   B / Esc Back"),
    "menu": ("ストーリーメニュー", "Story Menu"),
    "hide_hints": ("操作ガイドを隠す", "Hide Controls"),
    "show_hints": ("操作ガイドを表示", "Show Controls"),
    "on": ("オン", "On"),
    "off": ("オフ", "Off"),
    "menu_keys": ("↑↓ 選択   A / Enter 決定   B / Esc 戻る", "↑↓ Select   A / Enter OK   B / Esc Back"),
    "log": ("バックログ", "Backlog"),
    "speaker": ("話者", "Speaker"),
    "text": ("本文", "Text"),
    "dialogue": ("台詞", "Dialogue"),
    "narration": ("地の文", "Narration"),
    "no_history": ("まだ会話がありません", "No dialogue yet."),
    "log_keys": ("↑↓ スクロール   F8 前へ   F7 次へ   B / Esc / F9 戻る", "↑↓ Scroll   F8 Prev   F7 Next   B / Esc / F9 Back"),
    "help": ("F8 / A 次へ   F9 / ← 履歴   F6 自動   F7 早送り   F5 保存   F4 読込   Esc / B メニュー   F1 非表示",
             "F8/A Next  F9/← Log  F6 Auto  F7 Skip  F5 Save  F4 Load  Esc/B Menu  F1 Hide"),
    "enter": ("対戦開始", "Start Battle"),
    "confirm": ("A / F8  決定", "A / F8  Confirm"),
    "game_over": ("GAME OVER", "GAME OVER"),
    "back": ("タイトルに戻る", "Return to Title"),
    "load_game": ("ロードする", "Load Game"),
    "win": ("1 勝利", "1 Win"),
    "loss": ("2 敗北", "2 Loss"),
    "interrupt": ("3 中断", "3 Interrupt"),
}
SPEAKERS = {
    "sion": ("シオン", "紫苑", "Sion"), "shiki": ("遠野志貴", "远野志贵", "Tohno Shiki"),
    "akiha": ("遠野秋葉", "远野秋叶", "Tohno Akiha"), "ciel": ("シエル", "希耶尔", "Ciel"),
    "arcueid": ("アルクェイド", "爱尔奎特", "Arcueid"), "miyako": ("有間都古", "有间都古", "Arima Miyako"),
    "hisui": ("翡翠", "翡翠", "Hisui"), "kohaku": ("琥珀", "琥珀", "Kohaku"),
    "mech": ("メカ翡翠", "机械翡翠", "Mech-Hisui"), "g_akiha": ("Ｇ秋葉", "G秋叶", "G-Akiha"),
    "moon": ("朱い月", "朱月", "Crimson Moon"), "unknown": ("？？？", "？？？", "???"),
    "tatari": ("タタリ", "TATARI", "TATARI"),
}
# Chapter captions are localizations of the package labels. The eight ending
# names also appear in Re-ACT 00.p / OPTION03.EX3, in completion-list order.
TITLES = {
    "00": ("共通 · 序章", "Common · Prologue"),
    "01": ("邂逅と再来", "Encounter and Return"),
    "02": ("アトラスの娘", "Daughter of Atlas"),
    "03": ("アトラスの錬金術師", "The Alchemist of Atlas"),
    "04": ("猛暑、ところにより嘘。", "Extreme Heat with Scattered Lies"),
    "05A": ("謳え、汝ら蠅の如く", "Sing, Ye Flies"),
    "05B": ("出陣するお嬢様たち", "The Young Ladies Take the Field"),
    "06": ("これは困った", "Now We're in Trouble"),
    "07A": ("遠い別れ", "A Distant Farewell"),
    "07B": ("懐かしむこと自体が罪", "Nostalgia Is a Sin"),
    "08A": ("夜にその名を呼べば", "If You Call That Name at Night"),
    "08B": ("自称混沌", "Self-Proclaimed Chaos"),
    "09A": ("自称七夜", "Self-Proclaimed Nanaya"),
    "09B": ("影絵の街で", "In the City of Silhouettes"),
    "10": ("戦え、僕らの○○翡翠", "Fight On, Our ○○ Hisui!"),
    "11": ("幻影の夏、虚言の王", "Summer of Illusions, King of Lies"),
    "12": ("虚言の王", "King of Lies"),
    "13A": ("夜が明けたら", "When Dawn Breaks"),
    "13B": ("幻影の夏", "Summer of Illusions"),
    "14A": ("タタリの夜", "Night of TATARI"),
    "14B": ("閑話月姫", "A Tsukihime Interlude"),
    "15": ("最強の敵", "The Strongest Foe"),
    "15_3": ("真・最強の敵", "The True Strongest Foe"),
}
# Transcribed at physical tile indices, retaining blanks in the common artwork.
STAFF = {
    0: ("MELTY BLOOD　スタッフ", "MELTY BLOOD　制作人员", "MELTY BLOOD Staff"),
    3: ("制作　渡辺製作所／TYPE-MOON", "制作　渡边制作所／TYPE-MOON", "Production　Watanabe Seisakusho / TYPE-MOON"),
    6: ("主犯　なりたのぶや", "主谋　なりたのぶや", "Mastermind　Nobuya Narita"),
    9: ("キャラクターデザイン／原画　武内崇", "角色设计／原画　武内崇", "Character Design / Key Art　Takashi Takeuchi"),
    10: ("シナリオ　奈須きのこ", "剧本　奈须蘑菇", "Scenario　Kinoko Nasu"),
    13: ("プログラム　のはら～", "程序　のはら～", "Programming　Nohara~"),
    17: ("ノベルパート製作", "小说部分制作", "Visual Novel Staff"),
    18: ("シナリオスクリプト　奈須きのこ", "剧情脚本　奈须蘑菇", "Scenario Scripting　Kinoko Nasu"),
    19: ("シナリオスクリプト・サポート　OKSG", "剧情脚本支持　OKSG", "Scripting Support　OKSG"),
    20: ("音楽　KATE", "音乐　KATE", "Music　KATE"),
    21: ("James Harris",)*3, 22: ("NUMBER201",)*3,
    23: ("効果音　KATE", "音效　KATE", "Sound Effects　KATE"),
    24: ("背景　GHQ", "背景　GHQ", "Backgrounds　GHQ"),
    28: ("アクションパート製作", "格斗部分制作", "Fighting Game Staff"),
    29: ("キャラドット　我上院", "角色像素画　我上院", "Character Sprites　Gajoin"),
    30: ("わがつまたけひこ", "わがつまたけひこ", "Takehiko Wagatsuma"),
    31: ("吉原ほのか", "吉原ほのか", "Honoka Yoshihara"),
    32: ("man die",)*3, 33: ("ふみっち", "ふみっち", "Fumicchi"),
    36: ("音楽・SE　来兎", "音乐与音效　来兔", "Music & Sound Effects　Raito"),
    38: ("背景・彩色　GHQ", "背景与上色　GHQ", "Backgrounds & Coloring　GHQ"),
    42: ("OPムービー構成／編集　神月社", "片头动画构成／剪辑　神月社", "Opening Movie / Editing　Yashiro Kanzuki"),
    44: ("OPテーマ", "片头曲", "Opening Theme"),
    45: ("作詞　保堂 京", "作词　保堂 京", "Lyrics　Kyo Hodo"),
    46: ("作曲　来兎", "作曲　来兔", "Composition　Raito"),
    50: ("スペシャルサンクス（敬称略）", "特别鸣谢（敬称略）", "Special Thanks (Honorifics Omitted)"),
    51: ("清兵衛", "清兵卫", "Seibei"), 52: ("こやまひろかず", "こやまひろかず", "Hirokazu Koyama"),
    53: ("BLACK",)*3, 55: ("F崎可憐", "F崎可怜", "F-zaki Karen"),
    56: ("わたなべたいき", "わたなべたいき", "Taiki Watanabe"),
    58: ("くろがねぎん", "くろがねぎん", "Gin Kurogane"),
    59: ("柊★たくみ", "柊★たくみ", "Takumi ★ Hiiragi"),
    60: ("とみやまきさら", "とみやまきさら", "Kisara Tomiyama"),
    62: ("榎本覚", "榎本觉", "Satoru Enomoto"), 63: ("松沼ひろゆき", "松沼ひろゆき", "Hiroyuki Matsunuma"),
    64: ("高宮宏臣", "高宫宏臣", "Hiroomi Takamiya"),
    70: ("1999 - 2001　TYPE-MOON",)*3,
    71: ("2002　渡辺製作所", "2002　渡边制作所", "2002　Watanabe Seisakusho"),
    78: ("END", "完", "END"),
}


_OVERLAY_LITERAL_RE = re.compile(r'\{"([a-z_]+)", L"((?:\\.|[^"\\])*)"\}')
_RUBY_SUB_RE = re.compile(r"<([^,<>]+),([^<>]+)>")
_RUBY_TAG_RE = re.compile(r"<[^<>]+,[^<>]+>")
_WS_RE = re.compile(r"\s+")
_BAD_CHARS_RE = re.compile(r"[\x00-\x1f\x7f-\x9f\ufffd\ufeff\ue000-\uf8ff]|锟斤拷|烫烫烫|<unk>|ï¿½|â€|Ã.|Â.")
_EN_CJK_RE = re.compile(r"[一-龥ぁ-ヿ]")
_SUSPICIOUS_RE = re.compile(r"[\x00-\x1f\x7f-\x9f\u200b-\u200f\u2029-\u202e\u2060-\u206f\ud800-\udfff\ufffd\ufeff\ue000-\uf8ff]|锟斤拷|烫烫烫|<unk>|ï¿½|â€|Ã.|Â.")
_EAST_ASIAN_RE = re.compile(r"[\u2e80-\u2fff\u3001-\u9fff\uac00-\ud7af\uf900-\ufaff\uff66-\uff9f\U00020000-\U000323af]")


# --- Source Extraction & Route Audit ---

def overlay_text():
    # Keep the old ZH defaults paired with stable IDs, independent of call order.
    header = (VN / "runtime/overlay.h").read_text("utf8")
    pairs = _OVERLAY_LITERAL_RE.findall(header)
    defaults = unique((key, json.loads('"' + value + '"')) for key, value in pairs)
    require(defaults.keys() == OVERLAY.keys(), "Overlay fallback keys")
    return [defaults[k] for k in OVERLAY]


def read(path, hashes=None):
    return read_unique_json(path, encoding="utf-8-sig", hashes=hashes)


def encode(value):
    # Keep each ID on one physical line even for tools using splitlines().
    return (json.dumps(value, ensure_ascii=False, indent=2).replace(LS, "\\u2028") + "\n").encode()


def group_events(events):
    by_kind = defaultdict(list)
    for row in events:
        by_kind[row[0]].append(row)
    return by_kind


def rows(items, kind):
    if isinstance(items, dict):
        return items.get(kind, [])
    return [r for r in items if r[0] == kind]


def index(items, kind):
    return unique((r[1], r) for r in rows(items, kind))


def ui_tables(add, events):
    chinese = overlay_text()
    require(digest("\n".join(chinese).encode()) == "b3a9c7219394958d897546b4e1f62b875ab552e1dcc2214f793f57ff29bf82de",
            "Overlay literals or ordering changed. Review translations.")
    for (key, (jp, en)), zh in zip(OVERLAY.items(), chinese, strict=True):
        add("ui", key, jp, zh, en)
    for key, triple in SPEAKERS.items():
        add("speakers", key, *triple)
    legacy_zh_speakers = {("G 秋叶" if key == "g_akiha" else t[1]) for key, t in SPEAKERS.items()}
    require({r[3] for r in rows(events, "page") if r[3]} == legacy_zh_speakers, "Speaker set")
    for _, key, zh in rows(events, "chapter-title"):
        chapter = key[2:].rsplit("_", 1)[0]
        jp, en = TITLES["15_3" if chapter == "15_3" else chapter.split("_")[0]]
        prefix = "" if chapter == "00" else zh.split(" · ")[0] + " · "
        add("ui", "chapter." + key, prefix + jp, zh, prefix + en)
    for _, key, zh, subtitle in rows(events, "ending-title"):
        chapter = key[2:].rsplit("_", 1)[0]
        require((zh, subtitle) == lo.ENDING_TITLES[chapter], key)
        jp, en = TITLES["15_3" if chapter == "15_4" else chapter.split("_")[0]]
        add("ui", "ending." + key, jp, zh, en)
        add("ui", "subtitle." + key, subtitle, subtitle, subtitle)
    staff = PACKAGE / "credits/staff.png"
    require(sha256_file(staff) == "70dd11834c7f6aebbcb1c18df3c7e898d2c66f3173ee655d4710234bcf2d5ee2",
            "Credit artwork changed. Review transcription.")
    with Image.open(staff) as im:
        require(im.size == (512, 4800) and list(STAFF) ==
                [i for i in range(80) if im.crop((0, 60*i, 512, 60*i+60)).getbbox()], "Credit slots")
    for slot, triple in STAFF.items():
        add("credits", f"staff_{slot:02}", *triple)


class Scripts:
    """Expose decoded LLIF bytes to the original route-sharing code."""
    def __init__(self, audit):
        self.entries = {}
        self.commands = {}
        pack = Pack(ISO / "05.p")
        require(len(pack.entries) == 179, "05.p entry count")
        for name, entry in sorted(pack.entries.items()):
            if not name[0].isdigit():
                continue
            chapter = name.removesuffix(".EX3")
            raw = pack.read(entry)
            inner = raw[4:64].split(b"\0", 1)[0].decode("cp932")
            require(inner.upper() == chapter + ".TXT", name)
            payload = decode_llif(raw)
            text = payload.decode("cp932")
            require(text.encode("cp932") == payload, name)
            self.entries[inner.upper()] = payload
            lines = text.splitlines()
            commands = []
            for _, pc, op, args, body in lo.entries(self, [chapter]):
                if body is not None:
                    # Recover unflattened ruby from the same command extent.
                    source = []
                    for pos in range(pc, len(lines)):
                        part, end, rest = lines[pos].partition("\\")
                        if part or not end:
                            source.append(part.replace("\t", "　"))
                        if end:
                            require(not rest, (name, pc, rest))
                            break
                    native = LS.join(source) or "　"
                    require(_RUBY_SUB_RE.sub(r"\1（\2）", native) == body, (name, pc))
                    body = native
                commands.append((pc, op, args, body))
            self.commands[chapter] = commands
            audit["scripts"][chapter] = dict(entry=name, inner=inner, sha256=digest(payload),
                commands=dict(Counter(r[1] for r in commands)), pages=sum(r[3] is not None for r in commands),
                controls_sha256=digest(encode([r[:3] for r in commands])),
                boundaries=[r[:3] for r in commands if r[1] in ("BT", "BI", "RT", "MS", "ED")])
        require(len(self.commands) == 68, "05.p numbered entries")

    @staticmethod
    def read(entry):
        return entry

    def compare_unused(self, active):
        require(sorted(self.commands.keys() - active) == UNUSED, "Unused chapter inventory")

        def dialogue(chapter):
            return [_WS_RE.sub("", r[3]) for r in self.commands[chapter] if r[3] is not None]

        output = {}
        for whole in UNUSED:
            original = dialogue(whole)
            parts = sorted(c for c in active if re.fullmatch(whole + r"_\d+", c))
            split = [t for c in parts for t in dialogue(c)]
            matched = SequenceMatcher(None, original, split, autojunk=False).get_matching_blocks()
            output[whole + ".EX3"] = dict(split_chapters=parts, whole_pages=len(original),
                split_pages=len(split), identical_in_order_ignoring_whitespace=sum(m.size for m in matched),
                same_text=original == split, decision="No package node or native route. Keep split scripts.")
        return output


def audit_routes(events, manifest, scripts, audit):
    with PE(str(ISO / "mbr.exe"), fast_load=True) as exe:
        table = exe.get_data(0x780F8, 59 * 32)
    require(digest(table) == manifest["react_story"]["route_table_sha256"], "Route table hash")
    records = list(struct.iter_unpack("<16s4I", table))
    names = [r[0].rstrip(b"\0").decode("ascii") for r in records]
    first_index = {}
    for i, name in enumerate(names):
        first_index.setdefault(name, i)
    require(set(names) == set(manifest["chapters"]), "Route names")
    require(manifest["react_story"]["music_lookup_order"] == ["10.p", "data00.p"]
            and manifest["unavailable_music"] == ["00"], "Music precedence")
    audit["native"] = dict(route_table_sha256=digest(table), source_archives=manifest["source_archives"],
        music_lookup_order=["10.p", "data00.p", "react_ext/bgm", "bgm"], silent=["00"],
        installed_death_alias="08A_1_G", battles={}, deaths=[], endings=[])
    battles = index(events, "battle")
    unlocks = index(events, "battle-unlock")
    credits = index(events, "story-credits")
    deaths = index(events, "gameover")
    entries = manifest["react_story"]["continuations"]
    require(len(battles) == 29 and len(deaths) == 21 and len(credits) == 8 and len(unlocks) == 2, "Branch counts")
    require(rows(events, "start") == [["start", "mb00_2"], ["start", "first_battle"]], "Start IDs")
    for c in names:
        controls = scripts.commands[c]
        if c in lo.STORY_BATTLES:
            preset, battle, retry = lo.STORY_BATTLES[c]
            require([tuple(a) for _, op, a, _ in controls if op == "BT"] == [preset], c)
            _, win, loss, gate, alternate = records[first_index[c]]
            destinations = [names[win], names[loss]] + ([names[alternate]] if gate else [])
            targets = [entries[d]["entry"] for d in destinations]
            row = battles[battle]
            require(row[2:5] == [*targets[:2], retry] and tuple(map(int, row[5:8])) == preset[:3], battle)
            rules = [a for _, op, a, _ in controls if op == "BI"]
            require(list(map(int, row[9:])) == ([rules[0][0] or 2, *rules[0][1:]] if rules else []), battle)
            if gate:
                kind, need = lo.STORY_UNLOCKS[c]
                require(kind == gate and unlocks[battle][2:] == [need[0], targets[2], *need[1:]], battle)
            audit["native"]["battles"][c] = dict(id=battle, retry=retry, outcomes=destinations,
                                                  gate=gate, native_bgm=preset[3], package_bgm=row[8])
        elif c != "00":
            death = c.endswith("_G")
            target = "RT" if death else "ED"
            (pc, args), = [(pc, a) for pc, op, a, _ in controls if op == target]
            key = f"mb{c}_{pc}"
            require(key in (deaths if death else credits) and args == [42 if death else lo.STORY_ENDINGS[c]], key)
            audit["native"]["deaths" if death else "endings"].append(key)


# --- Page Alignment & Validation ---

_PIPE_RE = re.compile(r"\|")
_SEGMENT_EDGE_CHARS = frozenset(("。", "、", "！", "？", "」", "…", LS))


def segment(native, zh):
    """Map TSV breaks only to real JP line boundaries. No content synthesis."""
    count = zh.count("|")
    if not count:
        return native
    # Keep leading narration padding out of the candidate set unless the
    # translation actually calls for empty initial fields.
    padding = len(native) - len(native.lstrip(LS))
    first = max(0, padding - (len(zh) - len(zh.lstrip("|"))))
    breaks = [i for i, char in enumerate(native) if char == LS and i >= first]
    require(len(breaks) >= count, (native, zh))
    # Prefer punctuation and similar relative positions when JP wraps more.
    native_len = len(native)
    zh_len = len(zh)
    start = 0
    chosen = set()
    for n, match in enumerate(_PIPE_RE.finditer(zh)):
        last = len(breaks) - count + n
        target = match.start() / zh_len
        def score(j):
            pos = breaks[j]
            edge = pos > 0 and native[pos - 1] in _SEGMENT_EDGE_CHARS
            return abs(pos / native_len - target) - .12 * edge
        j = min(range(start, last+1), key=score)
        chosen.add(breaks[j])
        start = j + 1
    return "".join("|" if i in chosen else char for i, char in enumerate(native))


def choice(key, args, native, options, actors, audit):
    fields = native.split(LS)
    require(len(fields) == args[1]+1 == len(args)-1, key)
    active = [int(actors[r[2]][2]) for r in options]
    if key == "mb11_3_508":
        require(args[2:] == [7, 0, 1] and active == [7, 0], key)
        audit["excluded_choice"] = dict(key=key, native=native, actor=1, label=fields.pop(),
                                        reason="05.p only. No MB2002 choice target or actor event.")
    else:
        require(args[2:] == active, key)
    translations = {"志贵": "Shiki", "远野志贵": "Tohno Shiki", "紫苑": "Sion", "秋叶": "Akiha",
                    "秋叶（认真模式）": "Akiha (Serious Mode)"}
    return "|".join(fields), "|".join(["Who will fight?", *(translations[r[3]] for r in options)])


def extract_pages(add, events, scripts, audit):
    reviewed = read(FILES[1])["story"]
    changed = set()
    legacy = read(VN / "research/mb2002_presentation.json")["chapters"]
    tables = sorted(DATA.glob("react_*_zh.tsv"))
    translations = unique(line.split("\t", 1) for path in tables for line in path.read_text("utf8").splitlines())
    require(len(tables) == 14 and len(translations) == 4455, "TSV coverage")
    direct = set(translations)
    lo.shared_route_translations(scripts, translations)
    overrides = read(DATA / "react_text_overrides.json")
    require(overrides == read(PACKAGE / "text.json") and len(overrides) == 249, "Overrides")
    pending = index(events, "page")
    windows = index(events, "window")
    actors = index(events, "actor")
    options = defaultdict(list)
    for row in rows(events, "choice"):
        options[row[1]].append(row)
    require(len(options) == 13 and len(actors) == 29, "Choice count")
    for _, battle, _, _, retry, *_ in rows(events, "battle"):
        require(pending.pop(retry)[2:5] == [battle, "", RETRY[1]], retry)
        add("story", retry, *RETRY)
    speaker_ids = {("G 秋叶" if key == "g_akiha" else zh): key for key, (_, zh, _) in SPEAKERS.items()}
    inventory = audit["pages"] = {}
    audit["control_differences"] = []
    require(len(pending) == len(translations) == 4888, "Active page count")
    for chapter in sorted(c[:-4] for c in legacy):
        section = "prologue" if chapter in ("00", "01") else "story"
        old = legacy[chapter + ".TXT"]
        controls = scripts.commands[chapter]
        opcodes = {c["op"] for c in old}
        current = [c for c in controls if c[1] in opcodes]
        for row, (pc, op, args, _) in zip(old, current, strict=True):
            offset = int(chapter == "03" or (chapter == "11_3" and pc > 508))
            require(row["op"] == op and row["line"] + offset == pc, (chapter, row, pc))
            if row["args"] != args:
                require((chapter, pc, op) in {("11_3", 508, "MS"), ("09B", 550, "GB"), ("15_1", 450, "FC")},
                        (chapter, row, args))
                audit["control_differences"].append(dict(chapter=chapter, pc=pc, op=op, source=args,
                                                         mb2002=row["args"], decision="Preserve package controls"))
        native_pages = [(n, r) for n, r in enumerate(controls) if r[3] is not None]
        original = [r for r in old if r["op"] in ("MD", "MP", "MS")]
        for (ordinal, (pc, op, args, body)), ref in zip(native_pages, original, strict=True):
            code = f"{chapter}_{ref['line']}"
            key = "mb" + code
            page = pending.pop(key)
            slot = lo.WINDOWS[args[0]]
            require(windows[key][2:4] == [slot, "append" if op == "MP" else "replace"], key)
            zh = lo.narrow_latin(translations.pop(code))
            en = None
            if op == "MS":
                require(zh.split("|") == [page[4], *(r[3] for r in options[key])], key)
                jp, en = choice(key, args, body, options[key], actors, audit)
            else:
                require(key not in options, key)
                clean = LS.join(part.strip() for part in zh.strip("|").split("|")).strip()
                if clean != page[4].strip():
                    # The TSV corrected the institute name before the catalog rephrased this line.
                    expected = (page[4].strip().replace("阿特拉斯学院", "阿特拉斯院") if key == "mb03_676"
                                else reviewed[key].replace("|", LS))
                    require(key in TSV_EDITS and clean == expected, key)
                    changed.add(key)
                    clean = page[4].strip()
                # 14B_1_297 has two explicit leading pipes that the old compiler strips.
                zh = zh if zh.startswith("|") else LS * (len(page[4])-len(page[4].lstrip(LS))) + clean.replace(LS, "|")
                jp = segment(body, zh)
                require(jp.replace("|", LS) == body, key)
            add(section, key, jp, zh, en)
            inventory[key] = dict(section=section, chapter=chapter, package_pc=ref["line"], source_pc=pc,
                                  event_index=ordinal, op=op, args=args, window=slot, speaker=speaker_ids.get(page[3]),
                                  shared=code not in direct, ruby=_RUBY_TAG_RE.findall(body))
            if key in overrides:
                require(section == "story" and op != "MS", key)
                add("overrides", key, body, overrides.pop(key))
    require(changed == TSV_EDITS, "Unexpected TSV revision set")
    require(not pending and not translations and not overrides, "Unconsumed page, TSV or override")
    audit["pc_offsets"] = {"03": "05.p PC = package PC + 1 for all messages",
                           "11_3": "After MS 508, 05.p adds one label line. No later messages."}
    audit["tsv"] = dict(files=len(tables), direct=len(direct), shared=sum(p["shared"] for p in inventory.values()))


def validate(jp, zh, en, audit):
    require(jp["meta"].keys() == zh["meta"].keys(), "Metadata parity")
    inventory = audit["inventory"] = {}
    for section in SECTIONS:
        require(list(jp[section]) == list(zh[section]), section)
        require(en[section].keys() <= jp[section].keys(), section)
        if section in ("ui", "speakers", "credits"):
            require(en[section].keys() == jp[section].keys(), section)
        counts = {}
        for k, text in jp[section].items():
            counts[k] = text.count("|") + 1
            jp_mask = [bool(s.strip()) for s in text.split("|")]
            for table in (jp, zh, en):
                if k not in table[section]:
                    continue
                value = table[section][k]
                require(value.strip() and not _BAD_CHARS_RE.search(value), (section, k, value))
                if table is not jp:
                    require(value.count("|") + 1 == counts[k], (section, k, value))
                    require([bool(s.strip()) for s in value.split("|")] == jp_mask, ("Empty segment", section, k))
                if table is en:
                    require(not _EN_CJK_RE.search(value), (k, value))
        inventory[section] = dict(count=len(counts), en_count=len(en[section]), segments_by_id=counts,
                                  segment_histogram=dict(sorted(Counter(counts.values()).items())),
                                  pipes=sum(counts.values())-len(counts))
    require([len(jp[s]) for s in SECTIONS] == [4663, 249, 254, 95, 13, 41], "Section sizes")
    require(len(en["story"]) == 42, "English choices and retry coverage")
    ruby_tags = 0
    page_opcodes = Counter()
    for r in audit["pages"].values():
        ruby_tags += len(r["ruby"])
        page_opcodes[r["op"]] += 1
    audit["checks"] = dict(key_parity=True, pipe_mismatches=0, suspicious_encoding_hits=0,
                           ruby_tags=ruby_tags, page_opcodes=dict(page_opcodes))
    # Keep each override immediately after its base. Keys include the section
    # because the same stable ID is used by the optional override layer.
    work = [(s, k) for k, info in audit["pages"].items() for s in (info["section"], "overrides")
            if k in jp[s] and k not in en[s]]
    require(len(work) == len(set(work)) == 5124, "Translation coverage")
    audit["shards"] = []
    for n in range(4):
        subset = work[n*len(work)//4:(n+1)*len(work)//4]
        keys = [s + "." + k for s, k in subset]
        audit["shards"].append(dict(shard=n+1, first=keys[0], last=keys[-1], count=len(keys),
            sections=dict(Counter(s for s, _ in subset)), jp_characters=sum(len(jp[s][k]) for s, k in subset),
            zh_characters=sum(len(zh[s][k]) for s, k in subset), keys=keys))


def build():
    manifest = read(PACKAGE / "manifest.json")
    pro = read(PACKAGE / "prologue/story.json")["instructions"]
    main = read(PACKAGE / "story.json")["instructions"]
    require(len(rows(pro, "page")) == 254 and len(rows(main, "page")) == 4663, "Profile sizes")
    events = group_events(pro + main)
    sources = [ISO / "05.p", ISO / "mbr.exe", VN / "local_opening.py", VN / "runtime/overlay.h",
               VN / "research/mb2002_presentation.json", PACKAGE / "manifest.json", PACKAGE / "story.json",
               PACKAGE / "prologue/story.json", PACKAGE / "text.json", PACKAGE / "credits/staff.png",
               DATA / "react_text_overrides.json", *sorted(DATA.glob("react_*_zh.tsv"))]
    audit = dict(schema="vn-trilang-audit-1", scripts={},
        inputs={f.relative_to(ROOT).as_posix(): sha256_file(f) for f in sources},
        provenance=dict(story="05.p LLIF CP932, mapped to package IDs and MB2002 control events",
            ui="Localized overlay and package labels. Japanese UI is not 05.p dialogue.",
            credits="Transcribed from staff.png by 60-pixel slot. Name readings are editorial romanizations.",
            overrides="JP repeats native page. ZH retains the separate text.json replacement including U+2028.",
            excluded_inputs=["source/content/eng/vn/vn_en.json", "previous source/content/zh/vn/vn_zh.json"]))
    scripts = Scripts(audit)
    audit["unused_numeric"] = scripts.compare_unused(set(manifest["chapters"]))
    audit_routes(events, manifest, scripts, audit)
    tables = []
    for lang in ("jpn", "zh", "eng"):
        meta = dict(schema="vn-messages-1", language=lang, scope="ui-retry-choice" if lang == "eng" else "complete",
                    ids="Package node ID. See audit.pages for 05.p PC, window and event index.",
                    breaks="MS: prompt|labels. MD/MP: pipe and U+2028 are line breaks. Ruby: <base,reading>.")
        tables.append({"meta": meta, **{s: {} for s in SECTIONS}})

    def add(section, key, jp, zh, en=None):
        require(key not in tables[0][section], key)
        for table, text in zip(tables, (jp, zh, en)):
            if text is not None:
                table[section][key] = text

    ui_tables(add, events)
    extract_pages(add, events, scripts, audit)
    # Reproduce only the frozen v1 fixture here. The live v2 speaker and
    # choice tables use the family-first spellings from the reviewed catalog.
    tables[1]["speakers"]["g_akiha"] = "G 秋叶"
    legacy = tables[2]
    for role in ("shiki", "akiha", "miyako"):
        family, given = legacy["speakers"][role].split()
        legacy["speakers"][role] = f"{given} {family}"
    legacy["story"]["mb02_1840"] = legacy["story"]["mb02_1840"].replace(
        SPEAKERS["shiki"][2], legacy["speakers"]["shiki"])
    validate(*tables, audit)
    audit["outputs"] = {name: digest(encode(t)) for name, t in zip(FIXTURE_NAMES, tables)}
    return (*tables, audit)


# --- Editorial Merge & CLI ---

EN_PATH = CONTENT / "eng/vn/vn_en.json"


AUDIT_SHA256 = "d3cbd47ea8f95b766595e01daff23e6c32b770b968c9b8bdd18774498c2ed703"
STAFF_ZH = FILES[1].with_name("staff_zh.json")


def editorial_tables(jp, zh, audit, hashes=None):
    # v1 records the original extraction. The reviewed full catalog owns v2.
    require(set(zh) == {"meta", *SECTIONS} and zh["meta"] == dict(jp["meta"], language="zh"), FILES[1])
    for section in SECTIONS:
        require(zh[section].keys() == jp[section].keys(), ("ZH keys", section))
    require(OVERLAY.keys() <= zh["ui"].keys(), "Missing overlay labels")
    overlay_text()  # Check the live fallback key set as well.
    if hashes is None:
        hashes = {}
    staff = read(STAFF_ZH, hashes)
    require(hashes[STAFF_ZH] == "fea5908962a528a68b528bc7f18d4ede0fe08fa57cbc1e5e75b63c7e7124c460",
            "Unexpected staff_zh.json revision")
    require(staff.keys() <= zh["credits"].keys(), "Unknown staff slot")
    # Validate both the source values and the seven staff substitutions.
    effective = {**zh, "credits": {**zh["credits"], **staff}}
    en, checks = merged_english(jp, effective, audit, lambda path: read(path, hashes))
    for k in staff:
        orig_zh = zh["credits"][k]
        require(orig_zh.strip() and not _SUSPICIOUS_RE.search(orig_zh), ("encoding", "zh", "credits", k))
        orig_parts = orig_zh.split("|")
        orig_ref = [bool(t.strip()) for t in orig_parts]
        require([bool(t.strip()) for t in jp["credits"][k].split("|")] == orig_ref, ("pipe", "jpn", "credits", k))
        en_parts = en["credits"][k].split("|")
        require([bool(t.strip()) for t in en_parts] == orig_ref, ("pipe", "eng", "credits", k))
        require([t.count(LS) for t in en_parts] == [t.count(LS) for t in orig_parts], ("LS", "credits", k))
    return effective, en, checks


# English paragraphs joined after reviewing the 27 px Segoe UI layout.
# Keep every other authored break, including leading padding and MS fields.
EN_JOIN_STORY = frozenset("""
mb02_184 mb02_191 mb02_267 mb02_1072 mb02_1171 mb02_1481 mb03_130 mb03_361 mb03_1539 mb03_1578 mb03_1594
mb03_1930 mb03_1962 mb03_2265 mb03_2323 mb04_396 mb04_429 mb04_1020 mb04_1082 mb04_1403 mb04_1417 mb05A_476
mb05A_734 mb05A_1065 mb05A_1122 mb05A_1129 mb05A_1145 mb05A_1169 mb05B_793 mb05B_894 mb06_228 mb06_327
mb06_762 mb06_G_65 mb07A_98 mb07A_121 mb07A_204 mb07A_313 mb07A_677 mb07A_1125 mb07A_1161 mb07B_193
mb07B_302 mb07B_666 mb07B_1114 mb07B_1150 mb08A_1_496 mb08A_1_746 mb08A_1_795 mb08A_1_861 mb08A_1_1042
mb08A_1_1053 mb08A_2_122 mb08A_2_164 mb08A_2_168 mb08A_3_122 mb08A_3_164 mb08A_3_168 mb08B_226 mb08B_269
mb08B_507 mb09A_452 mb09A_547 mb09A_G_80 mb09B_87 mb09B_153 mb09B_433 mb09B_463 mb09B_500 mb09B_671
mb09B_G_80 mb10_1_144 mb10_1_421 mb11_1_316 mb11_1_378 mb11_1_455 mb11_1_465 mb11_1_769 mb11_1_959
mb11_1_1049 mb11_1_1053 mb11_1_1083 mb11_1_1179 mb11_1_1410 mb11_1_1428 mb11_1_1473 mb11_1_1605 mb11_1_1633
mb11_1_1654 mb11_1_1739 mb11_1_2008 mb11_2_116 mb11_3_177 mb11_3_355 mb11_4_128 mb11_4_166 mb11_4_220
mb11_4_245 mb11_4_361 mb11_4_374 mb11_4_443 mb11_4_629 mb11_4_691 mb11_4_698 mb11_4_739 mb11_4_786
mb12_1_318 mb12_1_380 mb12_1_457 mb12_1_467 mb12_1_772 mb12_1_962 mb12_1_1052 mb12_1_1056 mb12_1_1087
mb12_1_1183 mb12_1_1566 mb12_1_1799 mb12_1_1912 mb12_1_1919 mb12_1_1968 mb12_1_2050 mb12_1_2062 mb12_2_127
mb12_2_212 mb12_2_224 mb12_2_244 mb12_2_332 mb13A_1_98 mb13A_1_113 mb13A_1_135 mb13A_1_165 mb13A_1_177
mb13A_1_205 mb13A_1_285 mb13A_1_358 mb13A_1_371 mb13A_1_376 mb13A_1_391 mb13A_1_405 mb13A_1_638 mb13A_1_817
mb13A_2_195 mb13A_2_256 mb13A_3_324 mb13A_3_359 mb13A_3_412 mb13B_1_223 mb13B_1_691 mb13B_1_710 mb13B_1_740
mb13B_1_861 mb13B_1_900 mb13B_1_924 mb13B_2_62 mb13B_2_77 mb13B_2_131 mb13B_2_173 mb13B_2_179 mb13B_2_265
mb14A_1_G_70 mb14A_2_176 mb14B_1_80 mb14B_1_168 mb14B_1_173 mb14B_1_213 mb14B_1_257 mb14B_1_271 mb14B_2_271
mb14B_2_348 mb14B_2_365 mb14B_2_432 mb14B_2_450 mb15_1_146 mb15_1_451 mb15_1_G_63 mb15_2_110 mb15_2_177
mb15_3_158 mb15_3_333 mb15_3_407 mb15_3_622 mb15_3_G_70 mb15_3_G_75 mb15_4_95 mb15_4_110
""".split())
EN_JOIN_OVERRIDES = frozenset("""
mb02_267 mb02_417 mb02_426 mb02_1072 mb03_130 mb05B_81 mb06_G_65
""".split())


def merged_english(jp, zh, audit, read_input=read):
    en = {"meta": dict(jp["meta"], language="eng", scope="complete")}
    # The reviewed full table owns every English string.
    source = read_input(EN_PATH)
    require(set(source) == {"meta", *SECTIONS} and source["meta"] == en["meta"], EN_PATH)
    breaks = Counter()
    joined = Counter()
    for s in SECTIONS:
        jp_s, zh_s, src_s = jp[s], zh[s], source[s]
        require(jp_s.keys() == zh_s.keys() == src_s.keys(), s)
        en_s = en[s] = {k: src_s[k] for k in jp_s}
        is_story = s == "story"
        is_overrides = s == "overrides"
        for k, en_text in en_s.items():
            require(not _EAST_ASIAN_RE.search(en_text), ("EN CJK", s, k))
            jp_text, zh_text = jp_s[k], zh_s[k]
            for lang, text in (("jpn", jp_text), ("zh", zh_text), ("eng", en_text)):
                require(text.strip() and not _SUSPICIOUS_RE.search(text), ("encoding", lang, s, k))
            jp_parts = jp_text.split("|")
            zh_parts = zh_text.split("|")
            en_parts = en_text.split("|")
            jp_counts = [t.count(LS) for t in jp_parts]
            zh_counts = [t.count(LS) for t in zh_parts]
            en_counts = [t.count(LS) for t in en_parts]
            jp_total = sum(jp_counts)
            zh_total = sum(zh_counts)
            breaks["jpn"] += jp_total
            breaks["zh"] += zh_total
            breaks["eng"] += sum(en_counts)
            reference = [bool(t.strip()) for t in zh_parts]
            expected = zh_counts
            require([bool(t.strip()) for t in jp_parts] == reference, ("pipe", "jpn", s, k))
            if is_story and k in EN_JOIN_STORY:
                require(audit["pages"][k]["op"] in ("MD", "MP") and all(reference), ("join", s, k))
                # Two pages keep two paragraph breaks. Two others join three clauses.
                keep = 2 if k in ("mb03_1962", "mb10_1_421") else 0
                remove = 2 if k in ("mb11_2_116", "mb13B_1_223") else 1
                require(len(reference) == 1 + keep + remove and not any(expected[1:]), ("join source", k))
                reference = reference[:1 + keep]
                expected = expected[:1 + keep]
                joined["pipes"] += remove
            elif is_overrides and k in EN_JOIN_OVERRIDES:
                require(audit["pages"][k]["op"] in ("MD", "MP") and expected == [1], ("join source", k))
                expected = [0]
                joined["u2028"] += 1
            require([bool(t.strip()) for t in en_parts] == reference, ("pipe", "eng", s, k))
            require(en_counts == expected, ("LS", s, k))
            if jp_total != zh_total:
                breaks["jp_distinct_keys"] += 1
    total = sum(len(en[s]) for s in SECTIONS)
    require(total == 5315, total)
    checks = dict(keys=total, pipe_mismatches=0, en_zh_u2028_mismatches=0, en_cjk=0,
                  suspicious_encoding_hits=0, authored_u2028=dict(breaks),
                  reviewed_en_joins=dict(joined))
    return en, checks


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--extract", action="store_true", help="Save verified v1 extraction fixtures (default)")
    mode.add_argument("--verify", action="store_true", help="Recompute and compare without writing")
    args = cli.parse_args()
    *tables, replay = build()
    hashes = {}
    jp, zh, audit = (read(path, hashes) for path in FILES)
    require(hashes[FILES[-1]] == AUDIT_SHA256, "Unexpected v1 audit revision")
    # Only the runtime header and the explicitly reviewed TSVs may differ.
    # ui_tables() separately verifies the header's literal inventory and order.
    for path, pin in TSV_PINS.items():
        require(replay["inputs"][path] == pin, f"Unapproved TSV: {path}")
    for path in ("vn_ingame/runtime/overlay.h", *TSV_PINS):
        replay["inputs"][path] = audit["inputs"][path]
    require(encode(replay) == encode(audit), "Extraction differs from v1 provenance")
    require(hashes[FILES[0]] in JP_REVIEWS, "Unexpected reviewed Japanese reflow")
    require(hashes[FILES[1]] == digest(encode(zh)), "Noncanonical Chinese catalog")
    _, merged, checks = editorial_tables(jp, zh, audit, hashes)
    require(EN_PATH.read_bytes() == encode(merged), f"Stale English merge: {EN_PATH}")
    print("Verified full JP/EN/ZH", checks)
    for name, table in zip(FIXTURE_NAMES, tables, strict=True):
        path = FIXTURES / name
        raw = encode(table)
        require(digest(raw) == audit["outputs"][name], name)
        if not args.verify and not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as stream:
                stream.write(raw)
        if path.exists():
            require(path.read_bytes() == raw, f"Stale extraction fixture: {path}")
    print("Verified" if args.verify else "Extracted", audit["checks"])
    for section, report in audit["inventory"].items():
        print(section, report["count"], "EN seed", report["en_count"], "pipes", report["pipes"])
    for shard in audit["shards"]:
        print(shard["shard"], shard["first"], shard["last"], shard["count"], shard["jp_characters"])


if __name__ == "__main__":
    main()
