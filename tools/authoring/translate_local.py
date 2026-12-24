"""Draft the extracted Japanese story through a local llama-server."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
from pathlib import Path
import re
import time
from urllib.request import Request, urlopen


TERMS = {
    "遠野志貴": "远野志贵", "七夜志貴": "七夜志贵", "志貴": "志贵",
    "アルクェイド": "爱尔奎特", "シエル": "希耶尔", "秋葉": "秋叶",
    "翡翠": "翡翠", "琥珀": "琥珀", "シオン": "紫苑", "弓塚さつき": "弓冢五月",
    "タタリ": "TATARI", "ワラキア": "瓦拉齐亚", "リーズバイフェ": "莉兹拜斐",
    "ネロ・カオス": "尼禄·卡奥斯", "ロア": "罗亚", "蒼崎青子": "苍崎青子",
    "両儀式": "两仪式", "軋間紅摩": "轧间红摩", "有間都古": "有间都古",
    "メカヒスイ": "机械翡翠", "ネコアルク": "猫姬", "白レン": "白莲", "レン": "莲",
    "エルトナム": "艾尔特纳姆", "死徒": "死徒", "真祖": "真祖", "志貴君": "志贵君",
    "魔眼": "魔眼", "直死": "直死", "空想具現化": "空想具现化", "朱い月": "朱月",
    "檻髪": "槛发", "紅赤朱": "红赤朱", "聖堂教会": "圣堂教会", "埋葬機関": "埋葬机关",
}


def translate(row, url):
    japanese = row["ja"]
    if not japanese or not re.search(r"[\u3040-\u30ff\u3400-\u9fff]", japanese):
        return {"key": row["key"], "source_hash": row["source_hash"], "zh": japanese}
    terms = [f"{ja} 翻译成 {zh}" for ja, zh in TERMS.items() if ja in japanese]
    glossary = "参考下面的翻译：\n" + "\n".join(terms) + "\n\n" if terms else ""
    prompt = glossary + "将以下日语文本翻译为简体中文，注意只需要输出翻译后的结果，不要额外解释：\n\n"
    request = {"messages": [{"role": "user", "content": prompt + japanese}],
               "temperature": 0.15, "max_tokens": 270, "top_p": 0.8}
    for attempt in range(3):
        try:
            body = json.dumps(request).encode("utf-8")
            with urlopen(Request(url, body, {"Content-Type": "application/json"}), timeout=120) as response:
                choice = json.load(response)["choices"][0]
            zh = choice["message"]["content"].strip().replace("\u200b", "")
            if choice.get("finish_reason") == "length" or not zh:
                raise ValueError("empty or truncated translation")
            if zh.startswith("<target>") and zh.endswith("</target>"):
                zh = zh[8:-9].strip()
            zh = zh.replace("<", "〈").replace(">", "〉").replace("\\", "／").replace("■", "　")
            if re.search(r"[\u3041-\u3096\u30a1-\u30fa]", zh):
                raise ValueError("untranslated Japanese kana")
            return {"key": row["key"], "source_hash": row["source_hash"], "zh": zh}
        except (OSError, ValueError, KeyError) as exc:
            if attempt == 2:
                return {"key": row["key"], "failed": str(exc)}
            request["temperature"] += 0.15
            time.sleep(attempt / 3)
    raise AssertionError("unreachable")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("input", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--url", default="http://127.0.0.1:19372/v1/chat/completions")
    p.add_argument("--workers", type=int, default=16)
    args = p.parse_args()
    known = set()
    if args.output.exists():
        for line in args.output.read_text(encoding="utf-8").splitlines():
            row = json.loads(line)
            if "zh" in row:
                known.add(row["key"])
    pending = [row for line in args.input.read_text(encoding="utf-8").splitlines()
               if (row := json.loads(line))["key"] not in known]
    failures = 0
    with args.output.open("a", encoding="utf-8", buffering=1) as dest, ThreadPoolExecutor(args.workers) as pool:
        tasks = [pool.submit(translate, row, args.url) for row in pending]
        for count, task in enumerate(as_completed(tasks), 1):
            row = task.result()
            if "zh" in row:
                print(json.dumps(row, ensure_ascii=False), file=dest)
            else:
                print(row, flush=True)
                failures += 1
            if count % 100 == 0 or count == len(tasks):
                print(f"{count}/{len(tasks)} checked, {failures} need review", flush=True)


if __name__ == "__main__":
    main()
