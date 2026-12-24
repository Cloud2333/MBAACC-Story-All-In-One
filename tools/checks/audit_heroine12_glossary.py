"""Audit cross-chapter glossary consistency, coverage, honorifics and formatting for Heroine12 (v2)."""

import json
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
JPN_DIR = ROOT / "source/content/jpn/heroine12"
ZH_DIR = ROOT / "source/content/zh/heroine12"
GLOSSARY_PATH = ROOT / "source/data/heroine12_glossary.json"

KANA_RE = re.compile(r"[\u3040-\u309F\u30A0-\u30FF]")
FULLWIDTH_ALNUM_RE = re.compile(r"[０-９Ａ-Ｚａ-ｚ]")


def has_forbidden(text: str, bad: str, good: str) -> bool:
    if bad not in text:
        return False
    cleaned = text.replace(good, "") if bad in good else text
    return bad in cleaned


def main():
    glossary = json.loads(GLOSSARY_PATH.read_text(encoding="utf-8"))
    forbidden = glossary["forbidden_variants"]

    errors = []
    warnings = []
    jp_to_zh = defaultdict(set)
    nin_hits = []
    total_units = 0

    for ch in range(1, 14):
        jp_path = JPN_DIR / f"ch{ch:02d}.json"
        zh_path = ZH_DIR / f"ch{ch:02d}.json"
        if not jp_path.exists():
            errors.append(f"MISSING FILE: {jp_path}")
            continue
        if not zh_path.exists():
            errors.append(f"MISSING FILE: {zh_path}")
            continue
        jp_rows = json.loads(jp_path.read_text(encoding="utf-8"))
        zh_rows = json.loads(zh_path.read_text(encoding="utf-8"))
        missing_macros = [m for m in jp_rows if m not in zh_rows]
        extra_macros = [m for m in zh_rows if m not in jp_rows]
        if missing_macros:
            errors.append(f"ch{ch:02d}: missing {len(missing_macros)} macros (e.g. {missing_macros[:5]})")
        if extra_macros:
            errors.append(f"ch{ch:02d}: extra {len(extra_macros)} macros (e.g. {extra_macros[:5]})")

        for macro, jp_row in jp_rows.items():
            if macro not in zh_rows:
                continue
            zh_row = zh_rows[macro]
            uid = jp_row["id"]
            if zh_row.get("id") != uid:
                errors.append(f"ch{ch:02d} macro {macro}: ID mismatch ({zh_row.get('id')!r} != {uid!r})")
                continue
            total_units += 1
            jp = jp_row["text"]
            tr = zh_row.get("text")
            if not isinstance(tr, str) or not tr.strip():
                errors.append(f"{uid}: empty translation")
                continue

            # 1. Leftover kana
            if KANA_RE.search(tr):
                errors.append(f"{uid}: leftover kana in {tr!r}")

            # 2. Full-width ASCII alnum
            if FULLWIDTH_ALNUM_RE.search(tr):
                warnings.append(f"{uid}: full-width alnum in {tr!r}")

            # 3. Unbalanced ruby braces
            if tr.count("{") != tr.count("}"):
                errors.append(f"{uid}: unbalanced ruby braces in {tr!r}")
            for m in re.finditer(r"\{([^}]*)\}", tr):
                if "|" not in m.group(1):
                    errors.append(f"{uid}: ruby missing '|' in {tr!r}")

            # 4. Forbidden glossary variants
            for bad, good in forbidden.items():
                if has_forbidden(tr, bad, good):
                    errors.append(f"{uid}: forbidden variant {bad!r} (should be {good!r}) in {tr!r}")

            # 5. Track identical JP -> ZH consistency (especially battle macros)
            jp_to_zh[jp].add((uid, tr))

            # 6. Audit all occurrences of 您
            if "您" in tr:
                nin_hits.append((uid, macro, jp.replace("\n", " / "), tr.replace("\n", " / ")))

            # 7. Check glossary term presence when JP explicitly uses canonical skill/boss name
            for jp_term, zh_term in glossary["skills"].items():
                if jp_term in jp and zh_term not in tr and macro:
                    warnings.append(f"{uid} ({macro}): JP has skill {jp_term!r}, expected {zh_term!r}, got {tr!r}")

    # Check identical JP translated differently across chapters
    divergent = []
    for jp, items in jp_to_zh.items():
        distinct = {tr for _, tr in items}
        if len(distinct) > 1:
            divergent.append((jp, sorted(distinct), [uid for uid, _ in items][:4]))

    # Audit active v2 ui_and_hub.json (required)
    ui_path = ZH_DIR / "ui_and_hub.json"
    if not ui_path.is_file():
        errors.append(f"MISSING FILE: {ui_path}")
    else:
        ui_obj = json.loads(ui_path.read_text(encoding="utf-8"))
        ui_check = {k: v for k, v in ui_obj.items() if k != "emb_display_names"}
        ui_str = json.dumps(ui_check, ensure_ascii=False)
        for bad, good in forbidden.items():
            if has_forbidden(ui_str, bad, good):
                errors.append(f"ui_and_hub.json: forbidden variant {bad!r} (should be {good!r})")
        for key, value in ui_obj.get("emb_display_names", {}).items():
            if isinstance(value, str):
                for bad, good in forbidden.items():
                    if has_forbidden(value, bad, good):
                        errors.append(
                            f"ui_and_hub.json[emb_display_names.{key}]: forbidden variant {bad!r} (should be {good!r})"
                        )

    print(f"Audited {total_units} dialogue units across 13 chapters + ui_and_hub.json ({ZH_DIR}).")
    print(f"Errors: {len(errors)}, Warnings: {len(warnings)}, Divergent repeated JPs: {len(divergent)}, '您' hits: {len(nin_hits)}")
    if errors:
        print("\n=== ERRORS ===")
        for e in errors[:60]:
            print("  ERROR:", e)
    if divergent:
        print("\n=== DIVERGENT REPEATED JP STRINGS ===")
        for jp, vals, uids in divergent[:40]:
            print(f"  JP={jp!r} ({uids}) -> {vals}")
    if warnings:
        print("\n=== WARNINGS ===")
        for w in warnings[:40]:
            print("  WARN:", w)
    if nin_hits:
        print("\n=== '您' OCCURRENCES (review each!) ===")
        for uid, macro, jp, tr in nin_hits:
            print(f"  {uid} [macro={macro}] JP={jp} => ZH={tr}")

    sys.exit(1 if errors else 0)


if __name__ == "__main__":
    main()
