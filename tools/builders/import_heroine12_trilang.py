"""Recover Heroine12 dialogue without evaluating the web engine.

--extract updates only Japanese and Chinese source chapters and hub catalogs.
--verify never writes content. Source chapter keys are decimal native PCs;
cuts use the native VM's [resume_pc, utf8_byte_offset] convention.
"""
import argparse
from collections import Counter
from difflib import SequenceMatcher
from hashlib import sha256, md5
from itertools import groupby
import json
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
import build_heroine12 as b
from asset_io import require

ROOT = b.ROOT
SITE = b.SITE
PKG = b.DEFAULT_OUT
CONTENT = ROOT / "source/content"
REPORT = ROOT / ".build/work/heroine12_trilang_audit.json"
LANGS = ("jpn", "zh", "eng")


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def path(lang, name):
    return CONTENT / lang / "heroine12" / (name + ".json")


def runs(script):
    # A leading standalone [r] is still a VM instruction. Two battle
    # macros instead attach a final [r] to the preceding message.
    for is_text, items in groupby(enumerate(script), lambda pair: pair[1]["name"].lower() in ("text", "ruby", "r")):
        if not is_text:
            continue
        chunk = list(items)
        if chunk[0][1]["name"] == "r" and (len(chunk) > 1 or script[chunk[0][0]-1]["name"] == "l"):
            chunk.pop(0)
        if chunk:
            yield [{"idx": i, "kind": x["name"].lower(), "jp": "" if x["name"].lower() == "r" else x["vars"]["text"]["val"]}
                   for i, x in chunk]


def render(nodes):
    out = ruby = ""
    for node in nodes:
        if node["kind"] == "ruby":
            require(not ruby, "stacked ruby")
            ruby = node["jp"]
        elif node["kind"] == "r":
            out += "\n"
        else:
            t = node["jp"]
            out += ("{" + t[0] + "|" + ruby + "}" + t[1:]) if ruby else t
            ruby = ""
    require(not ruby, "unbound ruby")
    return out


# Reviewed v2 dialogue only. Keys are (chapter, native PC), values are
# (exact frozen v1 text, replacement). All original ZH cue offsets still apply.
ZH_CHAPTER_OVERRIDES = {
    (1, 46): (
        "这儿　就是那个女人的家　对吧！！",
        "这里　就是那个女人的　House吧！！"),
    (1, 55): (
        "写作「{玄人|专业人士}门」，读作「Proto门」。\n可是……就这片死气沉沉的废墟，\n也好意思叫「宫殿」？",
        "「玄人」就是{专业人士|Pro no hiTO}，取头尾拼成\n「Proto门」，对吧。可是……\n就这片死气沉沉的废墟，也好意思叫「宫殿」？"),
    (1, 64): (
        "随手一画，MIB立马上门！\n捏着嗓子笑一声，法务部立刻找上你！\n哦，太可怕了！！",
        "随手一画，MIB立马上门！\n捏着嗓子笑一声，法务部就判你出局！\n哦，Terrible！！"),
    (1, 73): (
        "……不对，那位是个水管工。\n虽说他救过王国，救过南国，\n到头来连银河都给救了。",
        "……不对，那位明明只是个水管工，\n却救过王国，救过南国，\n到头来连银河都救了。"),
    (1, 80): (
        "喂——！刚才是谁在这儿说个没完，\n非得把美国和京都那两家\n全得罪光了才甘心啊——！",
        "喂——！刚才谁在那儿说个没完！\n非得让美国和京都那两家的法务部\n一起找上门才甘心吗——！"),
    (1, 104): (
        "……怎么说呢，真不起眼啊……\n我个人倒是又Love又Live的，\n可她这黄金女主角也太缺含金量了吧！！",
        "……怎么说呢，真不起眼啊……\n我个人倒是很想看她来场Love Live！\n可她这黄金女主角也太缺含金量了吧！！"),
    (1, 145): (
        "我不吭声，你们还说上瘾了！？\n小心我学那只老鼠告你们哦！\n不，还是直接咒死你们来得快！！",
        "我不吭声，你们还说上瘾了！？\n小心我祭出老鼠家的法务部告你们哦！\n不，还是直接咒死你们来得快！！"),
    (1, 161): (
        "你也是TM的女主角，\n应该早就看出问题在哪了吧？",
        "你既然也是TM女主角之一，\n应该也明白现状是不对的吧？"),
    (1, 268): (
        "这个就送给你们吧。\n毕竟按RPG的规矩，打完一仗，\n总该触发个「获得道具」的事件嘛。",
        "这个就送给你们吧。\n按RPG的规矩，打完一仗，\n总得立个「获得道具」的Flag嘛。"),
    (1, 526): ("四周只剩「暂停」的回声。", "「暂停」的呼声在四周徒劳地回荡。"),
    (1, 609): (
        "绫香　挨这一下够死好几回了。",
        "绫香　惨遭过量击杀！"),
    (1, 953): (
        "希耶尔　被勾起了惨痛的回忆！",
        "希耶尔的　心理阴影发作了！"),
    (1, 955): (
        "绫香「活该，哈哈哈！」",
        "绫香「活该哈哈哈哈哈」"),
    (1, 1082): (
        "希耶尔　孩子气的决胜术式（Finality）！",
        "希耶尔　毫无风度的决胜术式（Finality）！"),
    (1, 1087): ("绫香「你就没点人情味吗——（泪）！」", "绫香「你们就这么无情，连滴眼泪都没有吗——（泪）！」"),
    (1, 1169): (
        "女主角X潇洒地离去了！",
        "女主角X　耍完酷就走了！"),
    (1, 2133): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (1, 2479): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (2, 57): (
        "（就算骨子里冷酷得像个恶魔，\n　也能把所有女孩都变成灰姑娘……\n　这才是偶像大师的风范啊！）",
        "（哪怕骨子里冷酷得像个恶魔，\n　也能把所有女孩都捧成「灰姑娘女孩」……\n　这才是「偶像大师」啊！）"),
    (2, 93): (
        "……也就是年长又可靠的大姐姐属性。\n这么一来，魅力翻一倍，再翻一倍。\n嘿嘿嘿！按这个公式算……",
        "……也就是年长又可靠的大姐姐属性。\n这么一来，魅力翻一倍，再翻一倍。\n哞嘻嘻！按这个公式算……"),
    (2, 136): (
        "眼镜力和我不相上下……不，等等，\n眼镜系数超过300……列为处决对象！\n请瞄准了再扣扳机！",
        "眼镜力和我不相上下……不，等等，\n眼镜系数超过300，执行对象！\n请慎重瞄准，扣下扳机！"),
    (2, 152): (
        "怎么能这样……！切题倒是切题，\n可这一身重甲裹得严严实实，\n露肤度Zero，谁爱看啊！",
        "怎么能这样……！切题倒是切题，\n可这一身重甲裹得严严实实，\n露肤/Zero，谁爱看啊！"),
    (2, 184): ("巨型什么来着——！！", "Great……什么来着——！！"),
    (3, 127): ("咦？这就唱完了吧……", "咦？不是已经唱完了吗……"),
    (3, 196): (
        "那是自然！CCC刚刚发售，\n余如今可是如日中天！\n某个过气的蓝色家里蹲岂是余的对手！！",
        "那是自然！CCC刚刚发售，余如今可是如日中天！\n某个过气的蓝色尼特岂是余的对手！！"),
    (3, 338): (
        "红Saber　死抓着麦克风不放！\n全员受到伤害！五月一行　全灭了。",
        "红Saber　死抓着麦克风不放！\n全员受到伤害！五月　全灭了。"),
    (3, 405): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 559): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 787): (
        "希耶尔「皇帝唱不了歌，就只剩招人烦了」",
        "希耶尔「不会唱歌的皇帝，只是个烦人角色罢了」"),
    (3, 1274): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 1504): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 1555): ("女主角X「你说谁是蓝色家里蹲！！", "女主角X「你说谁是蓝色尼特！！"),
    (3, 2544): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (3, 2891): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (4, 11): (
        "嗯，一切顺利！\n一开始还挺害怕的，\n现在倒是越来越像出来郊游了呢！",
        "嗯，顺利顺利。一开始还挺害怕的，\n现在倒是越来越像出来郊游了呢！"),
    (4, 274): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 300): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 326): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 350): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 388): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 306): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (4, 362): (
        "希耶尔「终结技！？」",
        "希耶尔「Fatality！终结技！？」"),
    (4, 1360): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (4, 1706): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (5, 16): (
        "那叫「一点余地都没有」。\n《空之境界》可真好啊，\n又不用搞什么多女主角制。",
        "那叫「一点余地都没有」。\n《空境》可真好啊，\n又不用搞什么多女主角制。"),
    (5, 43): (
        "就是《Zero》里那位Saber小姐吧！\n我总觉得，如果是Saber小姐，\n她一定能懂我的！",
        "就是《Zero》里那位Saber小姐吧！\n我总觉得，唯独和Saber小姐，\n我一定能互相理解！"),
    (5, 72): (
        "哇，今天也傻可爱啊哈哈哈！\n啊，可不是说你可爱得要命，\n是说你傻得太可爱啦——！",
        "哇，今天也可爱得要死啊哈哈哈！\n啊，不是说可爱得要死，\n是说蠢得要死，所以才可爱啦——！"),
    (5, 75): (
        "咻——！尽管掏空我们的钱包，\n让自己富起来吧——！\n啊，不过胸前就请继续一贫如洗。",
        "咻——！尽管掏空我们的钱包，\n让自己富得流油吧——！\n啊，唯独胸围请继续保持赤贫。"),
    (5, 120): (
        "「不可能——！」「你是何方神圣——！？」\n还有「求求你饶我一命啊啊啊！」",
        "多来点「不可能——！」「你是何方神圣——！？」\n还有「求求你饶我一命啊啊啊！」之类的，"),
    (6, 33): (
        "好耶，我开动啦！\n我就知道，还是紫苑最好啦！\n好——爸爸我今天要放开肚子吃喽！",
        "好耶，我开动啦！所以说我最喜欢紫苑啦——！\n好——爸爸我今天要放开肚子吃喽！"),
    (6, 169): (
        "我说，会胖哦。普通饭菜也就罢了，\n刚才那么多血，就算按吸血鬼的标准算，\n也差不多超标了哦。",
        "我说，会胖哦。普通饭菜倒也罢了，\n可你是吸血鬼，刚才那么多血，\n差一点就彻底超标了哦。"),
    (6, 290): (
        "没什么，她说的好些事我们都没跟上……\n真要说点什么，就送她这么一句吧——\n「新刊一拖再拖，别以为书迷会等一辈子。」",
        "没什么，她说的好些事我们都没跟上……\n非要说的话，那就是——\n「莫道长久等，书迷与新刊。」"),
    (7, 86): (
        "我在《月姬格斗》里见过她无数次了，\n可这身打扮还是头一回见——\n苍崎青子小姐，女高中生版！",
        "我在《月姬格斗》里见过她无数次了，\n可这位还是头一回见——\n苍崎青子小姐，女高中生版！"),
    (7, 181): (
        "啊，我懂了，这是彩排！\n什么嘛，这就说得通了。\n来，这回咱们正式开演吧！",
        "啊，我懂了，这是彩排！\n什么嘛，原来如此，原来如此。\n来，这回咱们正式开演吧！"),
    (7, 350): ("X一行　全灭了。", "五月一行　全灭了。"),
    (7, 1708): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (7, 2054): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (8, 34): (
        "不至于吧，她应该还是人。\n不过，黄金女主角有强化蘑菇，\n还有1UP蘑菇……",
        "不至于吧，她应该还是人。\n还是人归还是人，黄金女主角可有强化蘑菇，\n还有1UP蘑菇……"),
    (8, 263): (
        "嗨嗨，大家好呀——乖眼镜娘的守护天使，\n眼镜使徒大姐姐来喽——☆\n坏坏的裸眼都在哪儿呀——？",
        "嗨嗨，大家好呀——乖眼镜娘的守护天使，\n眼镜使徒大姐姐来喽——☆\n坏坏的{裸眼|RAGAN}都在哪儿呀——？"),
    (8, 352): ("我再也不要泡黑泥啦——！咕噜咕噜。", "我再也不要泡黑泥啦——！咕噜咕噜咕噜。"),
    (8, 365): (
        "那可太好了！\n这下地球的能源问题，\n还有卫宫家的恩格尔系数问题都解决了！",
        "那可太好了！这下地球的能源问题，\n还有卫宫家那个「饿格尔系数」问题，\n都解决了！"),
    (8, 442): (
        "好啦，其他人也顺道一起上路吧？\n真对不住呀，可裸眼必须死。\n来，念首辞世俳句吧。",
        "好啦，其他人也顺道一起上路吧？\n真对不住呀。裸眼者，死！\n来，咏出你的辞世俳句吧！"),
    (9, 109): (
        "你们要找的黄金女主角，\n是甜食系啦、肉食系啦、森系女孩啦，\n那一类的吗？",
        "你们要找的黄金女主角，是那种\n追潮流的「甜品妹」啦、肉食系啦、\n森系女孩啦，诸如此类的吗？"),
    (9, 125): (
        "打住！准备好挨揍了{没|妹}！？\n照原作推断，第九宫应该是安全区，\n可难保不会有人从远处{狙击|甘德}你！",
        "打住！我这边可已经准备好揍人了，听见{没|妹}！？\n照原作推断，第九宫应该是安全区，\n可难保不会有人从远处{狙击|甘德}你！"),
    (9, 204): (
        "嗯哼——！\n好像找到感觉了！\n接下来要砰砰砰连发喽——！",
        "嗯哼——！好像找到感觉了！\n接下来要PON PON地连发喽——！"),
    (9, 221): (
        "再这样下去，恐怕连整个愚人节企划\n都得让她改得面目全非。\n事已至此，总得抵抗一下才行。",
        "再这样下去，整个{愚人节|April Fool}企划\n怕是都要被她大笔一挥，彻底{改写|Rewrite}了。\n事已至此，总得抵抗一下才行。"),
    (10, 115): (
        "而我就是最极端的例子。\n格斗游戏里演反派，动画里没我的线，\n到了《CCC》更是闹成那样！",
        "我就是最惨的活样板！\n格斗游戏里演反派，动画里压根没我的线，\n到了《CCC》更是……你们也看见了！"),
    (10, 134): (
        "别看我这样，我可是黄金女主角哦！？\n动一根手指就能把你撂倒！\n啊，嗯，现在是字面意思。",
        "别看我这样，我可是黄金女主角哦！？\n动一根手指就能把你撂倒！\n啊，嗯，现在是真的，物理意义上。"),
    (10, 161): (
        "什……这是……！？\n变成吸血鬼……不，还远不止如此……！？",
        "什……这是……！？吸血鬼化……\n不，连吸血鬼化都算不上了吗……！？"),
    (10, 174): (
        "她不只是我的同伴。\n我的世界很小，很少有人愿意依靠我。\n她是我为数不多的挚友。",
        "她不只是同伴。我的人生圈子很小，\n她是那寥寥几个愿意依靠我的人之一，\n是我的挚友。"),
    (10, 182): (
        "好啊，我就陪你玩玩，奥西里斯。\n这么个小不点儿机械人偶，\n看我把它捣成土豆泥！",
        "好啊，我就陪你玩玩，奥西里斯！\n这么个小不点儿机械人偶，\n看我像煮土豆一样把它捏扁！"),
    (10, 219): (
        "　　　　既然要搬出巨型机器人，\n　　　　起码得有精神感应高达那么大吧！」",
        "　　　　既然要搬出巨型机器人，\n　　　　起码也得有精神感应G那么大吧！」"),
    (10, 224): (
        "　　　　　……拟似灵子引擎，三台并联融合。\n　　　　　赫尔墨斯，以千年为单位记录时间」",
        "　　　　　……疑似灵子引擎，三台并联融合。\n　　　　　赫尔墨斯，开始以千年为单位记录时间」"),
    (10, 339): (
        "　　　　居然引爆简并炉来攻击我，\n　　　　你当我是宇宙怪兽吗——！？（泪）」",
        "　　　　居然引爆缩退炉来攻击我，\n　　　　你当我是宇宙怪兽吗——！？（泪）」"),
    (10, 348): (
        "奥西里斯「……一切尽在计算之中。\n　　　　　我这样的女主角，迟早有这一天……\n　　　　　这样……就……好了……」",
        "奥西里斯「……正如……计算所示。\n　　　　　我是注定迎来这种未来的女主角……\n　　　　　这样……就好……了……」"),
    (10, 1332): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (10, 1678): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (11, 76): (
        "说白了，小说才出了第一卷，\n正经戏还好说，\n哪来得及连搞笑的路子也定下来呀——！",
        "说白了，小说才出了一卷啊！\n正经戏还好说，连我该负责玩什么梗\n都还没定下来呢——！"),
    (12, 65): (
        "…………\n很抱歉，请先在这里等候。\n外籍人士另有安排。",
        "…………\n很抱歉，请先在这里等候。\n外籍人士走的是单独招聘通道。"),
    (12, 82): (
        "不管怎么说，来面试还让家长陪同，\n未免有些不合规矩。\n很抱歉，家长就由我们「没收」了。",
        "不管怎么说，面试还让家长陪同，未免有失常识。\n很抱歉，家长就由我们「没收」——\n送下去！"),
    (12, 170): (
        "我以远野家家主远野秋叶的名义宣布，\n没得到我亲口认可的人，\n一律休想见我哥哥！！",
        "我以远野家家主远野秋叶的名义宣布，\n未经我亲口认可之人，想见我哥哥？\n绝不允许！！"),
    (12, 308): (
        "五月「啊，那个，那就……远野同学……\n　　　不……请、请把哥哥交给我吧！！」",
        "五月「啊，那个，那就……远野同学……\n　　　不……请、请把你哥哥交给我吧！！」"),
    (12, 1298): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (12, 1644): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (13, 15): (
        "不对，不是这样的。\n我要砸了那个把整个业界弄得一团糟的圣杯，\n救出莫名其妙被扔进去当燃料的远野同学，",
        "不对，不是这样的。\n我要砸了那个造就如今业界的圣杯，\n救出莫名其妙被投进去当燃料的远野同学，"),
    (13, 73): (
        "　除了那位月之女王（自称），\n　还能有谁呀，远坂同学——（笑））",
        "　怎么看都是那位月之女王（自称），\n　远坂同学吧——（笑））"),
    (13, 91): (
        "我将这个心愿献给圣杯，\n化身为世间唯一的圣像。",
        "我把那份心愿投入圣杯当作燃料，\n化身为世间唯一的圣像。"),
    (13, 126): (
        "好了，就说到这里。\n回来吧，《月姬格斗》里的我。",
        "好了，就说到这里。\n该回归我体内了，《月姬格斗》里的我。"),
    (13, 152): (
        "这、这是什么离谱的结论啊——！\n为什么大家一当上神，\n就只知道走极端了啊——！？",
        "这、这是什么离谱的结论啊——！\n为什么大家一当上神，\n就只剩下非此即彼的想法了啊——！？"),
    (13, 307): (
        "不能忘记那些形象一落千丈的正牌女主角，\n也不能忘记那些愿意陪我们\n一起胡闹的创作者们。",
        "不能忘记那些股价一路狂跌的正牌女主角，\n也不能忘记那些愿意陪我们\n一起胡闹的创作者们。"),
    (13, 392): (
        "五月神「……到此为止了。\n　　　　想让配角当上第一女主角，\n　　　　这个愿望打从一开始就是错的」",
        "五月神「……到此为止了。\n　　　　你想让次要女主角成为第一女主角，\n　　　　这个愿望打从一开始就是错的」"),
    (13, 413): (
        "五月神「就在这里消失吧。\n　　　　一切痛苦都将不复存在」",
        "五月神「就在这里消失吧。\n　　　　一切痛苦，都已经不存在了」"),
    (13, 464): (
        "五月「呜啊啊啊啊——！\n　　　高涨吧，我的软萌力！」",
        "五月「呜啊啊啊啊——！\n　　　燃烧吧，我的软萌力！」"),
    (13, 1471): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (13, 1817): ("女主角X的　挥砍！", "女主角X的　下劈！"),
}


def extract(num, h, *, native=None, site_bytes=None):
    data = b.load_site_chapter(h, site_bytes)
    if native is None:
        native = read(PKG / f"chapters/{num:02}.json")
    cues = {c["pc"]: c for c in native["text_cues"]}
    chunks = iter(runs(data["script"]))
    units, translations, ja, zh = [], {}, {}, {}
    for pc, op in enumerate(native["script"]):
        if op["name"] != "text":
            continue
        cue = cues.get(pc, {"cuts": [], "append_r": False})
        cn = op["vars"]["text"]["val"]
        nodes = next(chunks)
        uid = f"ch{num:02}_{nodes[0]['idx']:04}"
        jp, cuts = render(nodes), []
        byte_count = len(jp.encode()) if cue["cuts"] else 0
        for resume, _ in cue["cuts"]:
            cuts.append([resume, byte_count])
            more = next(chunks)
            require(more[0]["idx"] > nodes[-1]["idx"] + 1, uid)
            nodes.extend(more)
            continuation = render(more)
            byte_count += len(continuation.encode())
            jp += continuation
        if cue["append_r"]:
            require(jp.endswith("\n"), uid + " expected trailing [r]")
            jp = jp[:-1]
        meta = {"id": uid, "append_r": cue["append_r"]}
        ja[str(pc)] = dict(meta, text=jp, cuts=cuts)
        zh[str(pc)] = dict(meta, text=cn, cuts=cue["cuts"])
        units.append({"id": uid, "nodes": nodes})
        translations[uid] = cn
    require(next(chunks, None) is None, f"ch{num} unconsumed runs")
    rebuilt = b.inject_chapter_zh(num, data, translations, units)
    a, c = ([x["name"] for x in q["script"]] for q in (rebuilt, native))
    changes = SequenceMatcher(None,a,c,autojunk=False).get_opcodes() if a != c else [("equal",0,len(a),0,len(c))]
    mapping = {}
    for op, i, j, k, l in changes:
        if op == "equal":
            for idx in range(i,j):
                mapping[idx] = k+idx-i
        else:
            require("text" not in a[i:j]+c[k:l], f"ch{num} text edit")
    for i, x in enumerate(rebuilt["script"]):
        if x["name"] == "text":
            require(x==native["script"][mapping[i]], f"ch{num} text {i}")
    for q in rebuilt["text_cues"]:
        pc = mapping[q["pc"]]
        cuts = [[mapping[r],v] for r,v in q["cuts"]]
        # The shipped ch11 resumes after the added portrait shake.
        if num == 11 and pc == 140 and cuts == [[142, 97]]:
            require(native["script"][142]["name"] == "move", "ch11 shake")
            cuts[0][0] += 1
        require(cues[pc]==dict(q,pc=pc,cuts=cuts), f"ch{num} cue {pc} {cuts} {cues[pc]}")
    # Complete the native script and cue checks above before applying v2 edits.
    for (chapter, pc), (expected_v1_zh, reviewed_v2_zh) in ZH_CHAPTER_OVERRIDES.items():
        if chapter != num:
            continue
        row = zh[str(pc)]
        cn = row["text"]
        require(cn == expected_v1_zh, f"ch{num} PC {pc} v1 ZH drift")
        row["text"] = reviewed_v2_zh
        check_cuts(row, row["id"])
    return ja, zh


# The site embeds these labels in art, not selectable HTML text.
JP_TOP = """西暦20XX年。業界は混乱を極めていた。
あいつぐ娯楽作品の提供。とどまるところを知らない萌え産業の進出。
経済界では萌え株がのたうち、都市部ではキャラ属性のかぶったヒロインたちが縄張りを主張し、姉と妹は憎み合う。
「このままではいけない。毎日アニメを見ていても新作に追いつかない。時空の法則が乱れる！」
もう既に乱れまくっていたが、とにかく間違いに気づいた人類は新たな制度を導引した。
これ以上のヒロイン増加を防ぎ、世界を正しく管理するルール。
聖杯制度――即ち、レギュラースターシステムである。

絶対のメインヒロインを約束され、トップアイドルとして活躍するゴールドヒロイン。
場合によってはゴールドと入れ替わるシルバーヒロイン。
そして、ヒロインでありながら出番が少なく、ＯＰにも登場できないブロンズヒロイン。
このシステムによって世界の平穏は保たれた。
しかし本来ヒロインとは等価値のもの。
ヒロインに上下はなく、ヒロインは他ヒロインの権利を妨げてはならない。
お約束でかたまりきった業界に革命の狼煙をあげるため、いま、五人のブロンズヒロインが立ち上がる！""".splitlines()

JP_BOSS = "沙条綾香 アームド・ゴルゴーン 赤セイバー 両儀式 赤ランサー 石杖カナタ 蒼崎青子 モコゥエイド 日ノ岡ほむら メガ林桜子 ジャンヌ 遠野秋葉 アルティメットさつき".split()
JP_SUB = """原点にして最新！/君よ、本当に活躍の場は来るのか！？
哀しみのシンデレラガール！/迷走Mindよ、思い出をありがとう！
いんぺらとーる……？/赤なの？白なの？どっちなの？
真のゴールドヒロイン！/殺陣無双、クリティカルヒットの恐怖！
ＣＣＣからの刺客！/死を呼ぶ鮮血の超音速！
七年の空白！/危険なＸＸＸ、再開までの無限距離！
あなた、ビームにする？それとも、物理？
天と無と血の惨場
炎を統べるＪＫ！/～今のはファイヤではない、フレアだ～
ありがとう。/その一言さえ言えなくて
ＤＯＧ ＩＳ ＧＯＤ！/黙示録に隠された秘密！
非情のライセンス！/さつきを殺す学歴社会！
さらばさつき……！/ブロンズよ永遠なれ！""".splitlines()

# Positional aliases allow language-neutral keys without copying Japanese
# expression strings into English content. Rebind at package assembly time.
EMB = "satsuki sion ries ciel heroine_x hermes ayaka red_saber shiki aoko giant_sakura akiha satsukigami infinity missing_button".split()
UI_KEYS = "prologue close back story characters battle cleared fast_forward auto history history_help pause resume auto_on auto_off open_history hide_text skip_wait return_clock return_story controls confirm_clock confirm_story ok cancel".split()
JP_UI = """───────────────　前日譚　───────────────
× 閉じる
← 戻る
ストーリー
キャラクター
バトル  
★ クリア済み  
早送り >>
オート
バックログ
↑↓・ホイールで移動　キャンセルで閉じる
ポーズ — 第 %d 話
再開
オート：オン
オート：オフ
バックログを見る
メッセージを隠す
待ち時間をスキップ
十二宮時計に戻る
ストーリーメニューに戻る
←オート　↑履歴　→またはCtrl長押しで早送り
この話を終了して十二宮時計に戻りますか？
この話を終了してストーリーメニューに戻りますか？
決定
キャンセル""".splitlines()


def story_text():
    raw = (SITE / "story.html").read_text(encoding="utf-8-sig")
    blocks = re.findall(r'<p class="text\d?">(.*?)</p>', raw, re.S)
    parts = []
    for block in blocks:
        if "<span" in block:
            parts.extend(re.findall(r"<span[^>]*>(.*?)</span>", block, re.S))
        elif "<strong>" in block:
            parts.extend(re.split(r"</?strong>", block))
        else:
            parts.append(block)
    clean = [re.sub(r"\s*\n\s*", "\n", re.sub("<br>", "\n", t)).strip() for t in parts]
    return [t for t in clean if t]


# These two Chinese cards retain the wording painted on the frozen JPEGs.
V1_ZH_EPISODE_SUBS = {
    1: "既是原点，又是新人！\n你真能等到大显身手的那一天吗！？",
    4: "真正的黄金女主角！\n刀光剑影，见识暴击的可怕吧！",
}


def hub_sources():
    import copy
    manifest = read(PKG / "manifest.json")
    zh = {k: v for k, v in manifest.items() if k not in ("counts", "version")}
    # Guard each reviewed hub change against the frozen manifest.
    episode1, episode4 = zh["palaces"][0], zh["palaces"][3]
    require(episode1["ep_sub"] == V1_ZH_EPISODE_SUBS[1], "v1 episode 1 drift")
    episode1["ep_sub"] = "既是原点，又是最新！\n你真能等到大显身手的那一天吗！？"
    require(episode4["ep_sub"] == V1_ZH_EPISODE_SUBS[4], "v1 episode 4 drift")
    episode4["ep_sub"] = "真正的黄金女主角！\n剑技无双，暴击的恐怖！"
    story = zh["story_paragraphs"][3]
    require(story["text"] == (
        "喊着这句口号，五月、紫苑和莉兹三位青铜女主角从小巷子出发了。\n"
        "她们的目的地，是遥远的圣域——月面电视十二宫。\n"
        "一路上，她们击退了接连来袭的黑铁女主角和白银女主角，\n"
        "又打了不知多少份零工凑旅费，总算赶到了十二宫。"), "v1 story paragraph 3 drift")
    story["text"] = story["text"].replace("黑铁女主角", "黑色女主角")
    episode6 = zh["palaces"][5]
    require(episode6["ep_sub"] == "空白的七年！\n危险的XXX，重逢之路遥遥无期！", "v1 episode 6 drift")
    episode6["ep_sub"] = "空白的七年！\n危险的XXX，重启遥遥无期！"
    # The player now reads its localized labels from the catalog.
    labels = read(path("zh", "ui_and_hub"))["player_ui"]
    require(labels.keys() == set(UI_KEYS) and all(
        isinstance(v, str) and v.strip() for v in labels.values()), "Chinese UI labels")
    zh["player_ui"] = {key: labels[key] for key in UI_KEYS}
    original = zh["emb_display_names"]
    zh["emb_display_names"] = dict(zip(EMB, original.values(), strict=True))
    ja = copy.deepcopy(zh)
    ja["emb_display_names"] = dict(zip(EMB, original, strict=True))
    ja["player_ui"] = dict(zip(UI_KEYS, JP_UI, strict=True))
    ja["top_prologue"] = JP_TOP
    ja["title"] = re.search(r"<title>(.*?)</title>", (SITE / "index.html").read_text(encoding="utf-8")).group(1)
    for row, t in zip(ja["story_paragraphs"], story_text(), strict=True):
        row["text"] = t
    clock = (SITE / "clock.html").read_text(encoding="utf-8")
    buttons = re.findall(r'left: (\d+)px; top: (\d+)px;[^>]*><a href="(\w+).html"', clock)
    for i, (row, (x, y, h)) in enumerate(zip(ja["palaces"], buttons, strict=True)):
        require((row["x"], row["y"], row["hash"]) == (int(x), int(y), h), "clock button")
        row.update(zodiac=list("子丑寅卯辰巳午未申酉戌亥")[i] if i < 12 else "聖杯",
                   name="第" + "一 二 三 四 五 六 七 八 九 十 十一 十二".split()[i] + "宮・" + "鼠牛虎兎龍蛇馬羊猿鶏犬猪"[i] + "宮" if i < 12 else "最上階・大聖杯の間",
                   boss=JP_BOSS[i], ep_title=f"第{i+1}話", ep_sub=JP_SUB[i].replace("/", "\n"))
    for rows, text in zip(ja["yokoku_subtitles"].values(), JP_VOICE, strict=True):
        for cue, t in zip(rows, text.split("|"), strict=True):
            cue["zh"] = t.replace("/", "\n")  # fixed field name consumed by loadManifest
    return ja, zh


# Edited transcription of the twelve original YOKOKU Oggs. Slash is a
# subtitle line break, pipe separates the existing millisecond cue points.
JP_VOICE = """いきなりサンクチュアリな感じから逸脱しつつある本編。/えっ、じゃあこれ何なの？ビートのエックス？サイレントのナイトの翔？|いけないさつき、その坂を登ったら冥界よ！|次回、路地裏さつき、ヒロイン十二宮編。永遠ブルー、顔色が。/ちょっと待って、それすでに死体じゃない？
全然関係ないけど、エクストラＣＣＣはもう買ってくれたかな？/え、もうあれ赤セイバーじゃなくて白セイバーじゃんって？|あ、あれは嫁セイバーって丹下さんも言ってたよ！|次回、余は褒められて伸びる子。/もしかしたら隠しキャラで私が出てる……わけないですよね！
無課金で快進撃を続ける私たちの前に、名状しがたい強敵登場。/シオンが、リーズが、シエルが、そして謎のヒロインＸさんまでが次々に課金されていく！|次回、はいカット！たかが首がとれただけだ！/えっ、これだとレーティングＤなんですか？
第五の宮に響き渡る竜の咆哮。乱舞するサイリウム。飛ぶように売れるかき氷。/貧血で倒れるオタクの人。なんだかすごく武道館っぽいです、ここ！|でも集まった人たちはどことなく苦しそう。|次回、これそういう竜じゃねえから！/アイドルの法則が乱れてるよ！
夜１０時以降の食事は乙女の敵。でもでも買い置きのミルフィーユには逆らえない！/こうなったら食べた分だけのカロリーをスポーツで発散だ！|次回、スイーツロジウラ！うそ、こんにゃくにカラメルソース！？/まあでも深夜３時まで起きてる時点で美容的にアウトなんですけどね。
ヒロインでアイドルなら、一度は浴びたい憧れのスポットライト。/だけどこのスポットライト、なんだか直にホットでデンジャラス！|きゃあ、シオン！後ろ焦げてる、焦げてるよ！|次回、あなた、ビームにする？それとも、物理？/少子高齢化がはかどります。
みんなには夢ってありますか？私は今、夢の中にいます。/外では今何が起こっているの？怖くて目を開けないよ！|次回、天と無と血の惨場。/姫が飲むヒロインの血は甘辛い。
圧倒的なアルクェイドの力の前に、二人の仲間を失ったブロンズヒロイン。/さらば友よ！私たち、悲しみも屍も踏み越えて進みます！|次回、蒔寺、部活やめるってよ。/君は路地裏で寝たことがあるか？
意気投合した私たちは、ほむらちゃんと共にヌテラ開拓団へ。/リーズさん、ダメ！いきなり種もみ焼くのは焼畑農業じゃないよ！|次回、この種籾は明日への希望……今日より明日なのっ！/そんなファイヤーガールだよ！
残るゴールドヒロインはあと二人！次の敵は、太ももがあざとい、胸があざとい。/セイバーとの違いは色気。一体誰！？|まさに謎の強敵。勝てるのかな？絶対に負けない！|次回、さつき、散る！お楽しみに！/えっ、散るの！？
たどり着いた最後の宮。ぶっちゃけ元ネタから言ってここはちょっと微妙なキャラが出てくるはずだから/安心だよね、と自分を勇気づける私。|ついにまみえる最後のゴールドヒロインとは！？|次回、オレの妹がこんなに赤いわけがない！！/初めまして、ご家族の方！
みんな、応援ありがとう！ぶっちゃけ無茶振りしかない企画だったけど、ここまでたどり着きました！/ラスボスはどうせ琥珀さんだろうし、すっきり倒して解決だ！|次回、新シリーズスタート！衝撃、路地裏メンバー総入れ替え！/よろしくね！……こんなの絶対おかしいよ！""".splitlines()


def graphics():
    """Join editorial copy by filename. Refuse to reindex if the art set changes."""
    result = []
    for src, dst, expected in (("image", "image", 120), ("img", "hub", 18)):
        pairs = [(SITE / src / p.name, p) for p in sorted((PKG / dst).iterdir())]
        changed = [(p, q) for p, q in pairs if p.read_bytes() != q.read_bytes()]
        require(len(changed) == expected, f"{dst} image count")
        if dst == "image":
            signature = sha256("\n".join(p.name for p, _ in changed).encode()).hexdigest()
            require(signature == "f5b424e4c40b18198992a5999da0beb47b2116a79a74c1f9ec7d063e88ddb2d8", "changed chapter art inventory")
        else:
            require([q.name for _, q in changed] == sorted(x for x in b.HUB_FILES if x.startswith(("btn_back", "img_chara", "img_logo", "nav_", "top.", "bg_story"))), "changed hub art inventory")
        result.extend(changed)
    return result


def art_copy(hubs):
    rows = {}
    def add(ids, *texts):
        for i in ids:
            require(i not in rows and len(texts) == 3, f"art {i}")
            rows[i] = texts
    def lines(i):
        return tuple(x["palaces"][i-1] for x in hubs)
    def episode(i):
        return tuple(x["ep_title"] + "\n" + x["ep_sub"] for x in lines(i))
    def plus(*parts):
        return tuple("\n".join(filter(None, v)) for v in zip(*parts, strict=True))
    title = tuple(x["title"] for x in hubs)
    # Short display copy authored for the artwork, independent of the hub text.
    card_subtitles = {
        45: 'Imperator...?\nRed or White? Make Up Your Mind!',
        62: 'Farewell, Satsuki!\nBronze Forever!',
        81: 'An Assassin from CCC!\nSupersonic Bloodbath!',
        107: 'Beams or Fists?',
        109: lines(1)[2]["ep_sub"].splitlines()[0] + "\nWill You Ever Get Your Big Break?",
        115: 'Cinderella Girl of Sorrow!\nThanks for the Memories, Meisou Mind!',
        118: 'I Never Got to Say\nThank You',
    }
    for i, idx in enumerate([109,115,45,65,81,9,107,67,42,118,106,58,62], 1):
        jp, zh, en = episode(i)
        if idx in card_subtitles:
            en = lines(i)[2]["ep_title"] + "\n" + card_subtitles[idx]
        add([idx], jp, zh, en)
    intro = {
        1: (44, "ネズミー系アイドル AYAKA", "老鼠系偶像 AYAKA", "Mousney Idol AYAKA"),
        2: (119, "アームド・ゴルゴーン", "武装戈尔贡", "Armed Gorgon"),
        3: (95, "アイドル皇帝 赤セイバー", "偶像皇帝 红Saber", "Idol Emperor Red Saber"),
        4: (31, "首きりバニー 両儀式", "斩首兔女郎 两仪式", "Beheading Bunny Ryougi Shiki"),
        5: (10, "CCC48 赤ランサー", "CCC48 红Lancer", "CCC48 Red Lancer"),
        6: (26, "病弱隔離妹アイドル 石杖カナタ", "病弱隔离系妹妹偶像 石杖火铊", "Sickly Kid Sister Idol in Quarantine Ishizue Kanata"),
        7: (100, "未確認飛行アイドル 蒼崎青子", "未确认飞行偶像 苍崎青子", "Unidentified Flying Idol Aozaki Aoko"),
        8: (70, "ふわふわアイドル モコゥエイド", "毛茸茸偶像 毛绒奎特", "Fluffy Idol Fluffcueid"),
        9: (39, "JKアイドル 日ノ岡ほむら", "JK偶像 日之冈焰", "Schoolgirl Idol Hinooka Homura"),
        10: (2, "紅白系アイドル メガ林桜子", "红白系偶像 巨型林樱子", "Red & White Idol Megabayashi Sakurako"),
        11: (74, "神風魔法少女 ジャンヌ", "神风魔法少女 贞德", "Kamikaze Magical Girl Jeanne"),
        12: (11, "面接官 秋葉", "面试官 秋叶", "Interviewer Akiha"),
        13: (77, "アルティメットさつき", "终极五月", "Ultimate Satsuki"),
    }
    for idx, *triple in intro.values():
        add([idx], *triple)
    for idx, n, jp, zh, en in [
        (82,2,"永遠ブルー（顔色が）","永远的蓝（指脸色）","Forever Blue (in the Face)"),
        (114,3,"余は褒められて伸びる子","余这孩子，越夸越有出息","Praise Makes Me Grow!"),
        (55,4,"はいカット！たかが首がとれただけだ！","好，卡！不就掉了颗脑袋嘛！","Cut! It's Just a Head Coming Off!"),
        (104,5,"これそういう竜じゃねえから！","我说的可不是这种龙啊！","Wrong Kind of Dragon!"),
        (23,6,"スイーツロジウラ！うそ、こんにゃくにカラメルソース！？","小巷子甜品时间！不是吧，魔芋配焦糖酱！？","Back Alley Sweets! Caramel on Konjac?!"),
        (86,7,lines(7)[0]["ep_sub"],lines(7)[1]["ep_sub"],card_subtitles[107]),
        (105,9,"蒔寺、部活やめるってよ","听说莳寺要退社","I Hear Makidera's Quitting the Club"),
        (71,10,"この種籾は明日への希望…今日より明日なの！","这把谷种是明天的希望……明天比今天更重要！","These Seeds Are Tomorrow’s Hope! Tomorrow Matters More!"),
        (4,12,"オレの妹がこんなに赤いわけがない！！","我的妹妹哪有这么红！！","My Little Sister Can't Be This Red!!"),
        (22,13,"新シリーズスタート！衝撃、路地裏メンバー総入れ替え！","新系列开播！震惊！小巷子成员大换血！","New Series Begins!\nShock! The Entire Back Alley Cast Is Replaced!")
    ]:
        add([idx], *plus([x["ep_title"] for x in lines(n)], (jp, zh, en)))
    lyric = ("ヒロインめざしてむせる", "为当女主角，呛得直咳嗽", "Choking on my heroine dreams")
    add([1], *plus(episode(8), lyric))
    add([6], *lyric)
    for i, idx in enumerate([97,56,89,20,33], 1):
        add([idx], f"出撃選択 {i}人目", f"出击选择 第{i}人", f"Choose Fighter {i}")
    for line in """0 94 108|月 日 日直|月 日 值日|Month / Day / On Duty
5 8 25 52 99|赤うぜぇ|红真烦|Red is a pain
14 16 34 46 66|偽乳|假胸|Fake boobs
24|諦めない|绝不放弃|Never Give Up
29|さつき、散る！|五月，凋零！|Satsuki Falls!
32|リーズが出撃|莉兹出击|Send Ries
36|やりなおす|重新挑战|Retry
41|お遊戯的な事なら外でやってくんない？|要玩过家家，能不能出去玩啊？|Take your little games outside.
43|来やがれ!! バサァー ボッキューン|怦怦 怦怦 怦怦 / 来吧!! / 嘭—— / 砰——|Bring it on!! / Thump! Thump! Thump! / BA-AAAM! / BOOOING!
48|さつきが出撃|五月出击|Send Satsuki
51|GAME OVER ガメオベラ|GAME OVER 游戏结束|GAME OVER / Gah-meh OH-beh-rah!
59|シエルが出撃|希耶尔出击|Send Ciel
60|シエル、目をおさえる。S.E. ツカァン シエル「目が、目が、ああ、目が、んご、目が」|希耶尔捂住双眼。S.E. 轰—— 希耶尔“眼睛 眼睛 啊啊… 眼睛 呜呜 眼睛”|Ciel covers her eyes. BANG! Ciel: My eyes! My eyes! Aah! My eyes! Urk! My eyes!
63|オレはようやくのぼりはじめたばかりだからな このはてしなく遠いヒロイン坂をよ…|我才刚刚开始往上爬啊 这条无比漫长的女主角之坡…|I've only just begun to climb this endless hill of heroines...
68|ざまぁｗｗｗ|活该 哈哈哈|Serves you right! LOL
69|氏ねばいいのに ×3|怎么不去死啊 ×3|Drop dead. Drop dead. Drop dead.
73|はじめる|开始|Start
78|ヒロインXが出撃|女主角X出击|Send Heroine X
79|食事はカロリー|吃饭就是卡路里|Food is calories!
87|くわっ メッ グッ ガッ シャッ …|唰 唰 咻 刷 唰 刷 咻 咔 / 唰 刷 刷 刷 唰 / ……|Tap! Swipe! Tap! Flick! Tap! Flick! Swipe! Clack! / Flick! Tap! Flick! Tap! Swipe! / ...
93|先に進む|继续前进|Continue
101|面接会場|面试会场|Interviews
102|セイバーとの大きな違いは色気かな？|和Saber最大的区别大概是性感魅力吧？|The big difference from Saber? Sex appeal?
103|シオンが出撃|紫苑出击|Send Sion
112|これだからリア充は ×2|所以说现充真是 ×2|Ugh, people with lives... Ugh, people with lives...
113|さっちん大好き|最喜欢小五月了|Love you, Sacchin!
121 122|戻る|返回|Back
131 132|挑戦する|挑战|Play
133 134|キャラクター|角色介绍|Cast
135 136|ストーリー|剧情背景|Story""".splitlines():
        ids, *values = line.split("|")
        add(map(int, ids.split()), *values)
    add([98,129,130], *title)
    add([54], *plus(title, ("次回予告", "下回预告", "Next Episode")))
    add([120], *plus(title, ("Story", "剧情背景", "Story")))
    cover = ["\n".join(x["top_prologue"]) for x in hubs]
    cover[2] = """The year is 20XX. Show business is in chaos.
New releases come thick and fast. The moe industry knows no bounds.
Moe stocks run wild. In the cities, heroines with overlapping traits fight turf wars. Sister turns against sister.
"This can't go on! I watch anime every day and still can't keep up! The laws of space and time are breaking down!"
They'd broken down ages ago. Still, humanity finally took the hint and adopted a new system.
One rule to stem the tide of heroines and restore order to the world.
The Holy Grail System, also known as the Regular Star System.

Gold Heroines are top idols, guaranteed the leading role.
Silver Heroines can take a Gold's place if the stars align.
Bronze Heroines barely get screen time. They don't even make the opening credits.
And so the world knew peace.
But all heroines are created equal.
No heroine stands above another. No heroine may deny another her rights.
Now five Bronze Heroines rise to spark a revolution in an industry set in its ways!"""
    add([137], *plus(title, cover))
    for i, line in enumerate("""弓塚さつき　トップアイドル……は無理でも、フツーに出番があってフツーにエンディングがある、フツーのヒロインを夢見て上京したブロンズヒロイン。ヒロイン就職氷河期の憂き目にあい、路地裏でインディーズ活動中。|弓冢五月　虽说顶级偶像……大概没戏，但怀揣着“有普通戏份、有普通结局的普通女主角”梦想来到东京的青铜女主角。惨遭女主角就业冰河期的打击，目前正在小巷子从事地下独立偶像活动。|Yumizuka Satsuki — A Bronze who came to Tokyo dreaming of a normal part, a normal ending, a normal heroine's life. A top idol? Fat chance. The heroine hiring freeze left her on the back alley indie circuit.
シオン　さつきの友人。過去にゴールドヒロインだった経歴を持つ。本来はシルバーヒロインだが、さつきへの友情でブロンズヒロインとして路地裏生活に甘んじている。というか、むしろ満喫している。|紫苑　五月的友人，过去曾有过担任黄金女主角的履历。原本是白银女主角，却出于对五月的友情，甘愿作为青铜女主角过着小巷子生活。倒不如说，她其实乐在其中。|Sion Eltnam Atlasia — Satsuki's friend. Once Gold, now Silver by rights. For Satsuki's sake she puts up with Bronze life in the alley. Actually, she loves it.
リーズバイフェ　さつきの友人。本人にその気はないが、ヒロイン登録されている。クールな外見・言動から勘違いされがちだが、最強の面倒くさがり屋。自分がゴールドになる気はさらさらないが、さつきとシオンを全力で応援する。|莉兹拜斐　五月的友人。本人虽然毫无此意，却依然被登记为女主角。常因冷酷的外表与言行遭人误解，实则是史上最强的怕麻烦星人。自己丝毫不想成为黄金女主角，但会全力支持五月与紫苑。|Riesbyfe Stridberg — Satsuki's friend, on the heroine list despite her lack of interest. Her cool looks and manner fool you. She's the world's biggest slacker. No interest in Gold, but she'll give her all for Satsuki and Sion.
シエル　当たり前のように参加している謎のヒロイン。いちばんやる気に満ちあふれている。口癖は「皆殺しにしましょう」|希耶尔　一位神秘的女主角，自然而然就混进了队伍。论干劲，谁也比不过她。口头禅是“把她们统统杀光吧”。|Ciel — A mystery heroine who joined like she belonged here. Nobody's more eager. Favorite line? “Let's kill them all.”
ヒロインＸ　謎の覆面ヒロイン。顔を隠しているので正体は分からない。聖剣を持っている。「セイバー系ヒロインの相手は私に任せてもらおう」やる気満々である。|女主角X　神秘的蒙面女主角。因为蒙着脸，所以没人知道她是谁。手里拿着一把圣剑。“Saber系女主角就交给我来对付吧。”看得出来，她已经跃跃欲试了。|Mysterious Heroine X — Masked, so naturally nobody knows who she is. Carries a holy sword. “Leave the Saberfaces to me.” She's itching for a fight.
ゴールドヒロイン　十二支になぞらえたトップアイドルたち。それぞれの動物をモチーフにした「シャイニードレス」を纏っている。ゴールドヒロインたちは反逆者にして邪魔者であるさつきたちを迎撃する。ある者は後輩を厳しく鍛えるトップアイドルとしての責務として。ある者は業界の秩序を乱すＤＱＮアイドルを粛正する正義感から。ある者はヒロイン制度のいびつさを知りながら甘い汁を吸うために。そしてある者はよく分かんないけど楽しいから。それぞれの正義に基づいた、わかり合えない戦いが始まる。|黄金女主角　以十二生肖为原型的顶级偶像们。每个人都穿着一套以各自属相为主题的“闪耀礼服”。在黄金女主角眼里，五月一行既是反叛者，又是绊脚石。她们决定出面迎战。有人觉得，身为顶级偶像，就该好好磨炼后辈。有人一身正气，决心肃清扰乱业界秩序的不良偶像。有人明知女主角制度有问题，却舍不得到手的甜头。还有人压根没弄明白怎么回事，只觉得“好像挺好玩的”。各有各的正义，谁也说服不了谁。这一战，就此打响。|Gold Heroines — Top idols in Shiny Dresses, one for each zodiac animal. They face Satsuki and her band of meddling rebels. Some feel duty-bound to drill rookies hard. Others would purge unruly idols in justice's name. Some know the system's rigged and milk it. Others have no clue what's going on but love the fun. Each fights for her own justice. They'll never see eye to eye. The battle begins.""".splitlines(), 123):
        add([i], *line.split("|"))


    authors = """中原|中原|Nakahara
下越|下越|Shimokoshi
ろび～な|Robina|Robina
須藤友徳|须藤友德|Tomonori Sudo
ワダアルコ|Wada Arco|Wada Arco
こやまひろかず|小山广和|Hirokazu Koyama
森井しづき|森井静希|Shizuki Morii
Ｂすけ|B-suke|B-suke
BUNBUN|BUNBUN|BUNBUN
蒼月タカオ|苍月誉雄|Takao Aotsuki
近衛乙嗣|近卫乙嗣|Ototsugu Konoe
BLACK|BLACK|BLACK
武内崇|武内崇|Takashi Takeuchi""".splitlines()
    scripts = [
        ("磨伸映一郎", "磨伸映一郎", "Eiichiro Mashin"),
        ("経験値", "经验值", "Keikenchi"),
        ("ACPI",)*3, ("奈須きのこ", "奈须蘑菇", "Kinoko Nasu"),
        ("星空めてお", "星空流星", "Meteo Hoshizora"),
        ("東出祐一郎", "东出祐一郎", "Yuichiro Higashide")
    ]
    for n, (end, credit, hour, writer) in enumerate(zip(
            [19,12,35,111,83,72,91,61,88,117,38,116,15],
            [96,37,53,7,64,27,40,84,57,30,21,80,3],
            [1,2,8,9,10,13,14,15,18,19,20,21,0],
            [0,0,1,2,3,3,2,2,4,0,5,1,3], strict=True), 1):
        artist = authors[n-1].split("|")
        art = intro[n][1:]
        if n == 10:
            # The splash uses the short battle name. Credit the idol by her stage name.
            art = (*art[:2], "Red & White Idol " + lines(n)[2]["boss"])
        notice = (f"次の更新は、４月１日{'午前' if hour<12 else '午後'}{hour%12}時予定です",
                  f"下回预计于4月1日{['凌晨','上午','下午','晚上'][hour//6]}{hour%12}点更新",
                  f"Next update: April 1, {hour%12} {'AM' if hour<12 else 'PM'}")
        footer = ("またみてね！", "下回再见！", "See you next time!")
        if n == 13:
            notice = ("",)*3
            footer = ("ご視聴ありがとうございました！", "感谢收看！", "Thanks for watching!")
        end_artist = artist if n != 4 else ["ufotable"]*3
        notes = ("",)*3
        if n == 4:
            notes = ("両儀式 デザインラフ 羽織は肩かけ 帯 手の詳細 兎のしっぽ 袴っぽいスカート 羽織の紋（首切り兎）手首と足にウサギっぽいファー ぽっくりゲタ",
                     "两仪式 设计草图 羽织披肩 腰带 手部细节 兔尾 袴式裙 羽织纹章（斩首兔）手腕与脚踝配兔毛饰边 厚底木屐",
                     "Shiki concept / Haori over shoulders / Sash / Hand detail / Bunny tail / Hakama skirt / Beheading Bunny crest / Bunny fur at wrists and ankles / Platform geta")
        if n == 13:
            notes = ("モデリング：砂取音幸", "建模：砂取音幸", "Model: Otoyuki Sunatori")
        add([end], *plus(notice, title, art, ("イラスト："+end_artist[0], "插画："+end_artist[1], "Art: "+end_artist[2]), notes, footer))
        writer_labels = ("脚本", "脚本", "Script")
        combat = ("戦闘パート 奈須きのこ", "战斗部分 奈须蘑菇", "Battle: Kinoko Nasu") if n in (1,3,4,7,10) else ("",)*3
        if n == 13:
            writer_labels = ("脚本・戦闘パート", "脚本・战斗部分", "Script & Battle")
        battle = ("",)*3
        if n in (1,3,4,5,7,10,12,13):
            battle = plus(("戦闘パート 演出・スクリプト アザナシ", "战斗部分 导演・脚本 Azanashi", "Battle Direction & Script: Azanashi"),
                          ("戦闘パート グラフィック 経験値 蒼月タカオ","战斗部分 美术 经验值 苍月誉雄","Battle Art: Keikenchi, Takao Aotsuki") if n!=13 else notes,
                          ("戦闘パート エフェクト こやまひろかず","战斗部分 特效 小山广和","Battle FX: Hirokazu Koyama"))
        extra = ("",)*3 if n!=4 else ("仕上げ 松岡美佳・千崎美賀子 コンポジット 寺尾優一・吉川冴","上色 松冈美佳・千崎美贺子 摄影合成 寺尾优一・吉川冴","Color: Mika Matsuoka, Mikako Senzaki / Compositing: Yuichi Terao, Sae Yoshikawa")
        credit_art = ("CCC48 赤ランサー（センター）", "CCC48 红Lancer（C位）", "CCC48 Red Lancer (Center)") if n == 5 else art
        add([credit], *plus(("シリーズ構成・監修 奈須きのこ", "系列构成・监督 奈须蘑菇", "Series & Supervision: Kinoko Nasu"),
                            [" ".join(pair) for pair in zip(writer_labels,scripts[writer])], combat,
                            ("ゴールドヒロイン", "黄金女主角", "Gold Heroine"), credit_art, ("デザイン・作画", "设计・作画", "Design & Art"), artist, extra,
                            ("アドベンチャーパート 演出・スクリプト 清兵衛 グラフィック 武内崇 こやまひろかず BLACK 蒼月タカオ 下越",
                             "冒险部分 导演・脚本 清兵卫 美术 武内崇 小山广和 BLACK 苍月誉雄 下越",
                             "Adventure Direction & Script: Seibee / Art: Takashi Takeuchi, Hirokazu Koyama, BLACK, Takao Aotsuki, Shimokoshi"),battle))
    general = ("音楽・効果音 KATE\nスクリプトエンジン O2 Engine（ノベルスフィア）\nプログラムサポート 笠井翔 b123400\n次回予告ナレーション 南央美\n公式webラジオ「ゆみづからじお！」南央美 仙台エリ 本多陽子 スタジオノワ フロンティアワークス\n公式携帯サイト のきつ（サツキスト） OKSG\n次回予告 森井しづき\n広報 笹谷徳郎\nデザイン WINFANWORKS",
               "音乐・音效 KATE\n脚本引擎 O2 Engine（NovelSphere）\n程序支持 笠井翔 b123400\n下回预告旁白 南央美\n官方网络广播《弓冢广播！》南央美 仙台绘里 本多阳子 Studio NOIX Frontier Works\n官方手机站 Nokitsu（五月教徒） OKSG\n下回预告 森井静希\n宣传 笹谷德郎\n设计 WINFANWORKS",
               "Music & SFX: KATE\nO2 Engine (NovelSphere)\nProgramming Support: Sho Kasai, b123400\nPreview Voice: Omi Minami\nWeb Radio: Yumizuka Radio! — Omi Minami, Eri Sendai, Yoko Honda, Studio NOIX, Frontier Works\nOfficial Mobile Site: Nokitsu (Satsukist), OKSG\nPreviews: Shizuki Morii\nPR: Tokuro Sasatani\nDesign: WINFANWORKS")
    for i in [13,17,18,28,47,49,50,75,76,85,90,92,110]:
        thanks = {
            13: ("French-Bread", "French-Bread", "French-Bread"),
            17: ("ufotable", "ufotable", "ufotable"),
            28: ("フランスパン", "French-Bread", "French-Bread"),
            49: ("Marvelous AQL", "Marvelous AQL", "Marvelous AQL"),
            75: ("Lerche", "Lerche", "Lerche"),
            76: ("Marvelous AQL", "Marvelous AQL", "Marvelous AQL"),
            110: ("アンノウン", "Unknown", "Unknown"),
        }.get(i)
        card_general = tuple("\n".join(ln for ln in g.splitlines()
                                       if not ln.startswith(("次回予告 森井", "下回预告 森井", "Previews: Shizuki")))
                             for g in general) if i == 47 else general
        add([i], *plus(card_general, (("スペシャルサンクス "+thanks[0], "特别鸣谢 "+thanks[1], "Special Thanks: "+thanks[2]) if thanks else ("",)*3),
                       ("制作プロデューサー 武内崇 監督 奈須きのこ 企画・制作 TYPE-MOON",
                        "制作人 武内崇 导演 奈须蘑菇 企划・制作 TYPE-MOON",
                        "Producer: Takashi Takeuchi / Director: Kinoko Nasu / Planning & Production: TYPE-MOON"),
                       rows[5] if i in (13,18,28,85,110) else ("",)*3))
    require(set(rows)==set(range(138)), f"missing art: {set(range(138))-rows.keys()}")
    return rows



def boxes(d):
    breaks = set(d["speech_breaks"]) | set("p cm er ct position locate current call jump s return label macro endmacro if else elsif endif".split())
    pcs = []
    script = d["script"]
    for i, op in enumerate(script):
        tag = op["name"].lower()
        if tag == "p" and [x["name"] for x in script[i+1:i+3]] == ["r", "text"]:
            continue
        if tag in breaks or (tag == "text" and "o2_cond" in op["vars"]):
            if pcs:
                yield pcs
                pcs = []
        if tag == "text":
            pcs.append(str(i))
    if pcs:
        yield pcs

CJK = re.compile(r"[\u2e80-\u303f\u3040-\u30ff\u3100-\u31ff\u3400-\u9fff\uf900-\ufaff\uff01-\uffef\U00020000-\U000323af]")
RUBY = re.compile(r"\{([^{}|\n]+)\|([^{}|\n]+)\}")


class Advances:
    """Replicate measureGlyphWidth on an in-memory bitmap, including spaces."""
    def __init__(self):
        import ctypes as c
        from functools import lru_cache
        ptr = c.c_void_p
        dll = c.WinDLL("gdiplus")
        token = ptr()
        startup = (ptr * 4)(1, None, None, None)
        def call(name, *args):
            require(getattr(dll, name)(*args) == 0, name)
        def create(name, *args):
            p = ptr()
            call(name, *args, c.byref(p))
            return p
        call("GdiplusStartup", c.byref(token), startup, None)
        bitmap = create("GdipCreateBitmapFromScan0", 16, 16, 0, 0x26200A, None)
        g = create("GdipGetImageGraphicsContext", bitmap)
        call("GdipSetTextRenderingHint", g, 3)
        family = create("GdipCreateFontFamilyFromName", "Segoe UI", None)
        fonts = {s: create("GdipCreateFont", family, c.c_float(s), 1, 2) for s in (12, *range(15, 27))}
        fmt = create("GdipStringFormatGetGenericTypographic")
        flags = c.c_int()
        call("GdipGetStringFormatFlags", fmt, c.byref(flags))
        call("GdipSetStringFormatFlags", fmt, flags.value | 0x800)
        rect = c.c_float * 4
        @lru_cache(None)
        def width(s, size=26):
            box = rect()
            call("GdipMeasureString", g, s, -1, fonts[size], rect(), fmt, box, None, None)
            return box[2] if box[2] >= 1 else size * 0.35
        self.width = width
        def close():
            for f in fonts.values():
                call("GdipDeleteFont", f)
            call("GdipDeleteFontFamily", family)
            call("GdipDeleteStringFormat", fmt)
            call("GdipDeleteGraphics", g)
            call("GdipDisposeImage", bitmap)
            dll.GdiplusShutdown(token)
        self.close = close

    def cells(self, line, size):
        start = 0
        for m in RUBY.finditer(line):
            for ch in line[start:m.start()]:
                yield ch, self.width(ch, size)
            yield m[1], max(self.width(m[1], size), self.width(m[2], 12))
            start = m.end()
        for ch in line[start:]:
            yield ch, self.width(ch, size)


def legal_break(left, right):
    # heroine12_vm.h legalBreak, for English cells including attached ruby.
    if left in "「『（〈【《［〔“｛‘([{" or right in "。，、！？…」』）〉】》］〕”｝’：；—,.!?:;)]} \t":
        return False

    def latin(ch):
        return "!" <= ch <= "~" or "À" <= ch <= "ɏ" or "\u0300" <= ch <= "\u036f" or ch in "’‘“”…‐"

    return left in "-‐" or not latin(left) or not latin(right)


def wrapped_widths(metric, lines, size, limit):
    for line in lines:
        cells = list(metric.cells(line, size))
        start = 0
        while True:
            width = ink = at_break = 0
            last = start
            for i in range(start, len(cells)):
                ch, advance = cells[i]
                if width + advance >= limit and ch not in (" ", "\t") and last > start:
                    yield at_break
                    start = last
                    break
                width += advance
                # wrapRows keeps a trailing separator even past the measure.
                if ch not in (" ", "\t"):
                    ink = width
                if i+1 < len(cells) and legal_break(ch[-1], cells[i+1][0][0]):
                    last, at_break = i+1, ink
            else:
                yield ink
                break


def fit_frame(metric, lines, battle, where):
    # English queueDisplayText reserves 20 px within the ADV margins.
    limit = 740 if battle else 596 - 13 - 8 - 20

    def measure(size):
        return list(wrapped_widths(metric, lines, size, limit))

    def fits(rows, size, height, spacing):
        count = len(rows) - int(rows[-1] == 0)
        step = height + spacing
        return (12 + count * step <= 154 and
                12 + (count - 1) * step + spacing + size <= 154 - 5)

    size = 26
    rows = measure(size)
    if battle:
        require(len(rows) <= 3, f"{where} battle overflow {len(rows)} rows")
    else:
        while size > 20 and not fits(rows, size, 26, 15):
            size -= 1
            rows = measure(size)
        if not fits(rows, size, 26, 15):
            size, spacing = 22, 12
            rows = measure(size)
            while size > 15 and not fits(rows, size, size, spacing):
                if len(rows) > len(lines) or spacing <= 8:
                    size -= 1
                    rows = measure(size)
                else:
                    spacing -= 1
            require(fits(rows, size, size, spacing), f"{where} ADV overflow {len(rows)} rows")
    require(max(rows) < limit, f"{where} overwide row {max(rows)} / {limit}")
    return rows


def inventory(hubs):
    from PIL import Image
    pairs = graphics()
    copy = art_copy(hubs)
    catalog = []
    for h in hubs:
        h["image_text"] = {}
    for i, (p,q) in enumerate(pairs):
        key = q.name
        for h,t in zip(hubs, copy[i], strict=True):
            h["image_text"][key] = t
        with Image.open(p) as im, Image.open(q) as cn:
            require(im.size == cn.size, key)
            catalog.append(dict(path=q.relative_to(PKG).as_posix(), size=list(im.size),
                                original=p.relative_to(SITE).as_posix(),
                                jp_sha256=sha256(p.read_bytes()).hexdigest(),
                                zh_sha256=sha256(q.read_bytes()).hexdigest(),
                                jpn="../../jpn/heroine12/ui_and_hub.json#/image_text/"+key,
                                zh="../../zh/heroine12/ui_and_hub.json#/image_text/"+key,
                                eng=copy[i][2]))
    src = {p.name for p in (SITE/"image").iterdir()}
    dst = {p.name for p in (PKG/"image").iterdir()}
    refs = {Path(v).name for _,h in b.CHAPTER_HASHES for v in b.load_site_chapter(h)["imagelist"].values()}
    alias, actual = "bt_pagebreak .gif", "bt_pagebreak.gif"
    require(refs==dst and len(dst)==514 and src==dst|{alias}, "site image reconciliation")
    data = (SITE/"image"/alias).read_bytes()
    require(data==(SITE/"image"/actual).read_bytes()==(PKG/"image"/actual).read_bytes(), "pagebreak alias")
    return dict(source_root=".build/tmfools2013/site", package_root="extra/heroine12",
                note="JP and ZH are relative JSON Pointer references into the two source catalogs. Text is editorial copy. Retain unchanged lettering, dates and credit marks. Check handwritten notes and name readings against artwork before typesetting.",
                reconciliation=dict(site=len(src), packaged=len(dst), referenced=len(refs), unreferenced_duplicate=alias,
                                    identical_to=actual, sha256=sha256(data).hexdigest()),
                counts={"image":120, "hub":18}, images=catalog)


def parity(template, translated, where):
    require(type(template) == type(translated), where + " type")
    if isinstance(template, dict):
        require(template.keys() == translated.keys(), where + " keys")
        for k, v in template.items():
            parity(v, translated[k], f"{where}/{k}")
    elif isinstance(template, list):
        require(len(template)==len(translated), where + " length")
        for i, (v, t) in enumerate(zip(template, translated)):
            parity(v, t, f"{where}/{i}")
    elif isinstance(template, str):
        require(bool(template.strip()) == bool(translated.strip()), where + " empty value")
        require(re.findall(r"%\w", template)==re.findall(r"%\w", translated), where + " format")
    else:
        require(template == translated, where + " metadata")


# Reviewed English phrase starts at the original scripted gestures.
# Empty suffixes are the two battle attacks ending with a deferred [r].
EN_RESUME = {'ch01_0022': ['No... ', '... I '],
 'ch01_0101': ['Oh, ho'],
 'ch01_0165': ['weak?'],
 'ch01_0274': ['We can'],
 'ch01_0426': ["I can'"],
 'ch01_0525': ['Mainly'],
 'ch01_0541': ["We'll "],
 'ch01_2831': [''],
 'ch01_2853': [''],
 'ch02_0012': ['Two di'],
 'ch02_0038': ['Wrong ', 'Pro wr'],
 'ch02_0183': ['Moo-ho'],
 'ch02_0199': ['AAAAAH'],
 'ch02_0295': ['Care f'],
 'ch02_0408': ['She co'],
 'ch02_0428': ['A sudd'],
 'ch02_0515': ['Enjoyi'],
 'ch02_0588': ['Surely'],
 'ch03_0034': ['Makide'],
 'ch03_0057': ['Nasu?!'],
 'ch03_0082': ['Before'],
 'ch03_0122': [' is so', ' so ha', ' hard ', ' to be', ' bear!'],
 'ch03_0256': [' S C A', ' C A P', ' A P E', ' P E!!', ' E!!', '!!'],
 'ch03_0345': ['I see ', '(Thud.'],
 'ch03_3288': [''],
 'ch03_3310': [''],
 'ch04_0022': ['it wou'],
 'ch04_0053': ['And no'],
 'ch04_0064': ['Hey, e'],
 'ch04_0098': ['It doe'],
 'ch04_0146': ['it jus'],
 'ch04_0355': ['-PLETE', ' VIC-T', '-TO-RY', '-RY!', '!'],
 'ch04_1917': [''],
 'ch04_1939': [''],
 'ch05_0099': ['Excuse'],
 'ch05_0113': ['{me|yo'],
 'ch05_0345': ['A boss'],
 'ch05_0577': ["you'll"],
 'ch06_0015': ['Munch,'],
 'ch06_0356': ['Reveal'],
 'ch07_0010': ['Munch,'],
 'ch07_0127': ['Single'],
 'ch07_0134': ['Oh, ri', 'Wait, '],
 'ch07_0209': ['You on'],
 'ch07_0291': ['All ri'],
 'ch07_0367': ['AA, BB'],
 'ch07_0697': ['Gamali'],
 'ch07_0889': ['Gamali'],
 'ch07_0947': ['Gamali'],
 'ch07_2346': [''],
 'ch07_2368': [''],
 'ch08_0062': ['She wo'],
 'ch08_0133': ['Mmm-hm'],
 'ch08_0201': ['Thud! '],
 'ch08_0239': ['which ', 'Now ch'],
 'ch08_0272': ['Still,'],
 'ch08_0287': ["I'm co"],
 'ch08_0431': ['Wait! '],
 'ch08_0500': ['That w'],
 'ch08_0714': ['But if'],
 'ch08_0786': ['Well t'],
 'ch09_0070': ["That's"],
 'ch09_0123': ["I'm be"],
 'ch09_0145': ['mmmph!'],
 'ch09_0182': ['Someho'],
 'ch09_0268': ['yep!'],
 'ch09_0309': ['(Bows.', 'From h'],
 'ch09_0336': ['—Gwaaa'],
 'ch10_0087': ['Munch,'],
 'ch10_0100': ['Bring '],
 'ch10_0236': ['Oh—yea'],
 'ch10_0532': ['Giant '],
 'ch10_1923': [''],
 'ch10_1945': [''],
 'ch11_0059': ['Woof!'],
 'ch11_0083': ['...Woo'],
 'ch11_0112': ['Endles'],
 'ch11_0125': ['right '],
 'ch11_0132': ['still '],
 'ch11_0145': ['woof!'],
 'ch11_0170': ['woof!'],
 'ch11_0252': ['woof!'],
 'ch11_0332': ['I must'],
 'ch11_0339': ['Woof!'],
 'ch11_0345': ['woof.'],
 'ch11_0381': ['...Woo'],
 'ch11_0528': ['Yes, I'],
 'ch11_0544': ["Let's "],
 'ch12_0021': ['why di'],
 'ch12_0071': ['...Wai'],
 'ch12_0085': ['Please'],
 'ch12_0124': ['I am t'],
 'ch12_0147': ['father'],
 'ch12_0236': ['I shal'],
 'ch12_0243': ['...Um,'],
 'ch12_0264': ['you wo'],
 'ch12_0294': ['{t|.}{', '{i|.}{', '{ll|.}', 'the To'],
 'ch12_0323': ['to con'],
 'ch12_0331': ['Absolu'],
 'ch12_0374': ['(Thud.'],
 'ch12_1901': [''],
 'ch12_1923': [''],
 'ch13_0058': ["that's"],
 'ch13_0242': ['We did'],
 'ch13_0335': ['The ha'],
 'ch13_0834': ['The bu'],
 'ch13_2216': [''],
 'ch13_2238': ['']}


# English readings can span several Japanese characters or omit a redundant
# pronunciation. Only these reviewed native PCs differ from the JP tag count.
EN_RUBY_COUNTS = {
    1: {55: 1, 92: 1, 108: 2, 193: 3},
    2: {91: 1},
    3: {101: 1, 125: 1},
    4: {88: 0, 115: 1},
    5: {13: 1, 19: 1, 28: 1, 107: 4, 134: 1, 173: 1, 297: 1, 308: 1},
    7: {160: 1, 474: 1, 642: 1},
    8: {98: 1, 136: 1, 165: 1, 263: 1, 339: 1, 376: 1, 408: 1},
    9: {97: 1, 99: 0, 115: 1, 117: 2, 122: 1, 125: 1, 127: 1, 144: 1, 209: 2, 221: 2},
    10: {165: 1, 227: 1, 239: 1, 251: 1},
    11: {114: 1, 118: 1},
    12: {49: 1, 153: 1},
    13: {187: 1, 418: 2},
}


def check_cuts(x, where, raw=None):
    if raw is None:
        raw = x["text"].encode()
    last = 0
    for resume, end in x["cuts"]:
        require(type(resume) is int and type(end) is int and last<=end<=len(raw), where+" cut range")
        prefix = raw[:end].decode()
        require(prefix.count("{")==prefix.count("}"), where+" cut inside ruby")
        last = end


def check_english_beats(row, where):
    raw = row["text"].encode()
    starts = [raw[offset:].decode().replace("\n", " ")[:6] for _, offset in row["cuts"]]
    uid = row["id"]
    require(starts == EN_RESUME.get(uid, []), f"{where} English beat anchor")
    # These six-character starts occur twice in the same utterance.
    repeated = {"ch01_0274": (0, 15), "ch03_0256": (3, 62), "ch10_0532": (0, 45)}
    if uid in repeated:
        i, expected = repeated[uid]
        require(row["cuts"][i][1] == expected, f"{where} ambiguous English beat anchor")


def check_chapter(n, h, metric):
    name = f"ch{n:02}"
    ja, zh, en = [read(path(l, name)) for l in LANGS]
    native = read(PKG / f"chapters/{n:02}.json")
    require((ja, zh) == extract(n, h, native=native), name+" source drift")
    require(list(ja)==list(zh)==list(en), name+" PC order")
    counts = Counter()
    for k, jp in ja.items():
        where = f"{name} PC {k}"
        resume_pcs = [p for p, _ in jp["cuts"]]
        english = en[k]["text"].encode()
        for row in (jp, zh[k], en[k]):
            require(row.keys()==jp.keys() and row["id"]==jp["id"], where+" node schema")
            require(row["append_r"] is jp["append_r"], where+" trailing break")
            require([p for p,_ in row["cuts"]] == resume_pcs, where+" resume PCs")
            check_cuts(row, where, english if row is en[k] else None)
        t = en[k]["text"]
        check_english_beats(en[k], where)
        require(t.strip() and "\r" not in t and "~" not in t, where+" invalid text")
        tags = RUBY.findall(t)
        require(not re.search(r"[{}|]", RUBY.sub("", t)) and
                all(s.strip() and s == s.strip() for tag in tags for s in tag),
                where+" malformed ruby")
        if (n, int(k)) in ((1, 193), (8, 136)):
            result = ("37564", "Kill 'em all!")
            require(tags == ([("18782", "A jerk")] * 2 if n == 1 else []) + [result],
                    where+" broken numeric wordplay")
        expected = EN_RUBY_COUNTS.get(n, {}).get(int(k))
        if expected is None:
            expected = len(RUBY.findall(jp["text"]))
        require(len(tags) == expected, f"{where} ruby count {len(tags)} != {expected}")
        counts.update(nodes=1, cuts=len(jp["cuts"]), append_r=int(jp["append_r"]),
                      ruby=len(tags), cues=int(bool(jp["cuts"] or jp["append_r"])))
    require(counts["cues"]==len(native["text_cues"]), name+" cue count")
    groups = list(boxes(native))
    require([k for group in groups for k in group]==list(en), name+" box coverage")
    # Battle event scripts and shared attack macros follow the ADV section.
    battle_start = next((i for i, op in enumerate(native["script"]) if op["name"] == "label"
                         and op["vars"]["name"]["val"].endswith("__event_戦闘開始")),
                        len(native["script"]))
    widest = 0
    for keys in groups:
        # A gesture without [r] resumes on the same line. Both native
        # [lr] and the separate [p][r] sequence advance to a fresh row.
        breaks = []
        for p, q in zip(keys, keys[1:]):
            line_break = ja[p]["append_r"] or any(
                native["script"][pc]["name"] in ("r", "lr") for pc in range(int(p) + 1, int(q)))
            breaks.append((q, line_break))

        def assembled(book):
            result = book[keys[0]]["text"]
            for q, line_break in breaks:
                if line_break:
                    result += "\n"
                elif book is en:
                    require(book[q]["text"][0].isspace(), name+" unspaced continuation "+q)
                result += book[q]["text"]
            return result.split("\n")
        battle = int(keys[0]) >= battle_start
        rows = fit_frame(metric, assembled(en), battle, f"{name} {keys}")
        widest = max(widest, max(rows))
        counts.update(boxes=1, lines=len(rows), four_lines=int(len(rows)==4),
                      battle_boxes=int(battle), continuation_nodes=len(keys)-1)
    return dict(counts, max_px=round(widest,3))


def subtitle_sizes(metric, subtitles):
    sizes = Counter()
    for key, cues in subtitles.items():
        for cue in cues:
            lines = cue["zh"].split("\n")
            require(1 <= len(lines) <= 2, key+" subtitle lines")
            for size in range(23,15,-1):
                if all(max(metric.width(line,size), sum(metric.width(ch,size) for ch in line)) < 732
                       for line in lines):
                    sizes[size] += 1
                    break
            else:
                raise ValueError(f"{key} {cue['t']}ms subtitle overflow")
    return dict(sizes)


def verify():
    hubs = [read(path(l,"ui_and_hub")) for l in LANGS]
    ja, zh, en = hubs
    metric = Advances()
    try:
        chapters = {f"ch{n:02}":check_chapter(n,h,metric) for n,h in b.CHAPTER_HASHES}
        subtitle_fonts = subtitle_sizes(metric, en["yokoku_subtitles"])
    finally:
        metric.close()
    totals = {k:sum(ch[k] for ch in chapters.values()) for k in chapters["ch01"] if k!="max_px"}
    require(totals["nodes"]==2209, "incomplete chapters")
    expected = [*hub_sources(), dict(en)]
    plan = inventory(expected)
    require(hubs==expected, "hub source or image copy drift")
    require(plan==read(path("eng","image_text_plan")), "image catalog drift")
    for l, hub in zip(LANGS,hubs):
        parity(zh,hub,l)
        for p, q in zip(zh["palaces"],hub["palaces"]):
            require(p["hash"]==q["hash"], "palace hash")
        for p, q in zip(zh["story_paragraphs"],hub["story_paragraphs"]):
            require(p["style"]==q["style"], "paragraph style")
    for key in en["yokoku_subtitles"]:
        require((SITE/"sound"/(md5(key.encode()).hexdigest()+".ogg")).is_file(),key)
    hashes = {}
    for file in path("eng","ui_and_hub").parent.glob("*.json"):
        raw = file.read_bytes()
        value = json.dumps(json.loads(raw.decode("utf-8-sig")), ensure_ascii=False)
        require(not CJK.search(value), f"CJK in {file}")
        hashes[file.name] = sha256(raw).hexdigest()
    require(len(hashes)==15, "English inventory")
    return dict(status="pass", chapters=chapters, totals=totals, subtitle_sizes=subtitle_fonts,
                languages=list(LANGS), pc_parity_percent=100, cjk=0, beat_mismatches=0, box_overflows=0,
                scope="Offline English text and grouped continuations. GDI+ Segoe UI Bold, ruby 12 px, battle 740 px/3 rows, ADV 596x154 auto-fit. Does not run or patch the player.",
                hub=dict(palaces=len(en["palaces"]),prologue=len(en["top_prologue"]),story=len(en["story_paragraphs"]),
                         emb=len(en["emb_display_names"]), player_ui=len(en["player_ui"]),
                         previews=len(en["yokoku_subtitles"]),subtitle_cues=sum(map(len,en["yokoku_subtitles"].values()))),
                native_emb_keys=ja["emb_display_names"],
                source_notes=["Edited YOKOKU audio transcripts. Episode cards, top prologue and image copy manually transcribed; small print and proper-name readings need review before typesetting.",
                              "Use native_emb_keys to rebind the locale-neutral expression IDs when building a native manifest. Subtitle display field remains zh for all languages."],
                images=plan["counts"],reconciliation=plan["reconciliation"], english_sha256=hashes)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--extract",action="store_true")
    cli.add_argument("--verify",action="store_true")
    cli.add_argument("--report", type=Path, default=REPORT, help="Verification report destination")
    opts = cli.parse_args()
    if not (opts.extract or opts.verify):
        cli.error("specify --extract and/or --verify")
    if opts.extract:
        hubs = list(hub_sources())
        # The source snapshots can be regenerated before any English files exist.
        inventory([*hubs, dict(hubs[1])])
        for n,h in b.CHAPTER_HASHES:
            for l,content in zip(LANGS[:2], extract(n,h)):
                dst = path(l,f"ch{n:02}")
                if not dst.exists() or read(dst)!=content:
                    save(dst,content)
        for l,hub in zip(LANGS[:2],hubs):
            save(path(l,"ui_and_hub"),hub)
    if opts.verify:
        try:
            audit = verify()
        except Exception as ex:
            save(opts.report, dict(status="failed",error=str(ex)))
            raise
        save(opts.report,audit)
        print(json.dumps({k:v for k,v in audit.items() if k not in ("chapters","native_emb_keys","english_sha256","source_notes")}))


if __name__ == "__main__":
    main()

