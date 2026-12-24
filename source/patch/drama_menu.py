"""Shared album, radio and menu labels for the patch and Drama builder."""
from asset_io import SOURCE, read_json


def drama_catalog():
    return read_json(SOURCE / "drama/library.json")["albums"]


RADIO_TITLE = "小巷子广播"
RADIO_DESCRIPTION = RADIO_TITLE + r"\n选择附有中文字幕的《小巷子广播》录像。"
RADIO_EPISODES = ("小巷子广播 第1回", "小巷子广播 第2回")
RADIO_HINTS = (
    "紫苑与五月调试设备开启首次直播，参观纸箱屋并迎来神秘嘉宾。",
    "五月还在睡觉，紫苑独自开播，把五月的梦话也播了出去。",
)


def drama_menu_items(albums):
    labels, hints = {}, {}
    for album in albums:
        page = "DRAMA_" + album["id"].upper()
        labels[page] = album["title"]
        hints[page] = album["description"]
        for index, chapter in enumerate(album["chapters"], 1):
            action = f"{page}_{index:02}"
            labels[action] = f'第{index}节 {chapter["title"]}'
            hints[action] = chapter["description"]
    labels["DRAMA_RADIO"] = RADIO_TITLE
    hints["DRAMA_RADIO"] = RADIO_DESCRIPTION
    for i, (title, desc) in enumerate(zip(RADIO_EPISODES, RADIO_HINTS), 1):
        action = f"DRAMA_RADIO_{i:02}"
        labels[action] = title
        hints[action] = desc
    return labels, hints
