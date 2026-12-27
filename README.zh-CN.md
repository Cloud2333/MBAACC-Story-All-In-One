<div align="center">

# MBAACC Story All-in-One

### `VER. Your Lie in a Chinese Patch`

**《MELTY BLOOD Actress Again Current Code》Steam 版全剧情合集、实时五语（日 / 英 / 简中 / 韩 / 俄）与扩展对战模式外置补丁**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Русский](README.ru.md)

</div>

> [!NOTE]
> **100% AI 个人项目说明：** 本项目为个人项目，并非社区项目，全部代码与翻译均为 100% AI 制作。对 AI 反感者请直接忽略。反正什么都不懂的人只会说 AI 垃圾，还不如早点让这些人滚蛋更方便些，所以特地标注这些说明。

<div align="center">

![MBAACC Story All-in-One — 主菜单与七大故事模式](docs/images/menu_story_hub.jpg)

</div>

---

## 项目简介

**MBAACC Story All-in-One（`VER. Your Lie in a Chinese Patch`）** 是面向 Steam 版 *MELTY BLOOD Actress Again Current Code*（MBAACC）的无侵入外置 `dinput8.dll` 扩展补丁。

它最初只是一个汉化补丁，如今内容早已远远超出原来的目录名（`MBAACC_CN/`）。本项目**不修改任何 Steam 原版程序或 `.p` 档案**，将《月姬格斗》历代完整剧情——无印视觉小说、Re-ACT、MBAC Ver.B、PS2《Actress Again》头目连战、MBAACC 原版街机、官方广播剧与《小巷子广播》、以及《小巷子五月 十二宫篇》（Heroine12）——全部整合进主菜单「故事」入口，支持**游戏内免重启即时切换日 / 英 / 简中 / 韩 / 俄五种语言（首次启动默认日语）**、无边框全屏，以及若干额外对战模式。

> **关于运行时目录名**：游戏目录内的外置文件夹继续沿用 `MBAACC_CN/`，仅用于保持与旧版安装及玩家存档（`MBAACC_CN/Saves/`）的兼容。

---

## 实机预览

### 选项界面 — 实时五语切换与无边框全屏（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/options_5lang.jpg)

### 各街机版本预览

#### Re-ACT / Act Cadenza Ver.B / AA Boss Rush（简中 / 韩 / 俄）
![](docs/images/arcade_editions.jpg)

#### Actress Again 头目连战 Boss Rush（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/arcade_boss_rush.jpg)

### 视觉小说、广播剧与拓展剧情

#### MELTY BLOOD 无印本篇视觉小说（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/story_vn.jpg)

#### 广播剧 CD（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/story_drama.jpg)

#### 《小巷子广播》视频电台（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/story_radio.jpg)

#### Heroine12《小巷子五月 十二宫篇》（日 / 英 / 简中 / 韩 / 俄）
![](docs/images/story_heroine12.jpg)

### 对战与生存模式

#### 2v2 搭档战、2v2 团队战与 VS 界面
![](docs/images/modes_battle.jpg)

#### 生存模式（Survival Mode）
![](docs/images/modes_survival.jpg)

### 五语言本地化 CG 与标题卡对照（日 / 英 / 简中 / 韩 / 俄）

#### 无印 VN — 本地化场景与章节标题卡
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — 本地化角色插画与片尾卡
![](docs/images/cg_heroine12_localized.jpg)

---

## 收录内容

### 1. 实时五语切换与显示增强
- **五语言免重启切换（日 / 英 / 简中 / 韩 / 俄）**：在「选项 → 选择语言」（`OPTIONS → SELECT LANGUAGE`）中即时切换，配置保存于 `System\_App.ini`（`[System] Language=0` 日语、`1` 英语、`2` 简体中文、`3` 韩语、`4` 俄语，**首次启动默认日语**）。原作日语配音完整保留。
- **无边框全屏**：在「选项 → 显示模式」中选择「无边框全屏」（`BORDERLESS`）并应用，或按 `Alt+Enter` 快速切换（`System\_App.ini` `Borderless=1/0`）。

### 2. 「故事」菜单七大完整模式
1. **MELTY BLOOD（无印本篇 + Re-ACT 视觉小说）**：完整 59 章、6,728 节点、20 个坏结局、8 个主结局及 29 场原生战斗，支持 20 手动 + 2 自动存档、已读快进、对话回看、自动播放与本地化插图/标题卡。
2. **MELTY BLOOD Re-ACT 街机模式**：完整 19 条路线与 18 段带五语字幕的配音结局。
3. **MELTY BLOOD Act Cadenza Ver.B 街机模式**：完整 26 条路线、还原 EX 头目（`damien`、`g_chaos`）、17 个变体场地、原版配乐与 OP 影片。
4. **AA 头目连战（Boss Rush）**：PS2 版 2 条路线 / 8 场对战外加隐藏乱入战（真祖爱尔奎特），含五语剧情与独立通关存档。
5. **MBAACC 原版街机模式**：保留 Steam 原版日/英语，配套简体中文、韩语、俄语完整剧本、出招表与扩展位图字库。
6. **广播剧与《小巷子广播》**：收录《小巷子金字塔之夜》（10 节）、《水中的女士们》（9 节）及两集 HD 源视频电台，支持五语字幕与滚动评论（视频播放需 Windows 媒体功能）。
7. **Heroine12《小巷子五月 十二宫篇》**：完整 13 话互动剧情、本地化 CG、RPG 战斗、预告字幕、回看与存档支持。

### 3. 额外对战与街机模式
- **生存模式（Survival Mode）**：PS2 规则单回合连战，支持血量/回路继承、结算画面与本地前 10 排行榜。
- **2v2 搭档对战（Tag Battle）**：2v2 换人制对战，支持换人键自定义、搭档状态条与本地录像。
- **2v2 团队对战（Team Battle）**：4 人同屏 2v2 混战，内置 496 组五语队名与本地录像。
- **日食月模式（Eclipse）与 3 名可游玩巨型头目**：在本地 VS、搭档与团队模式中开放 Eclipse（E）月模式及 **G秋叶**、**黑G666**、**奥西里斯之砂**。
- **合并三作 VS 胜利台词、历代战前开场演出与扩展选人 BGM**：整合 MBAACC / MBAC Ver.B / Re-ACT 胜利台词、19 种特殊战前开场演出及 6 首随机选人 BGM。

---

## 玩家安装与升级（成品包）

普通玩家**无需安装 Python 或 Visual Studio**。

1. 前往 [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) 下载最新 **`MBAACC_CN_Steam.zip`**。
2. 完全退出游戏。在 Steam 右键游戏 → **管理 → 浏览本地文件**，打开 `MBAA.exe` 所在目录。
3. **首次安装**：若已有其他 `dinput8.dll`，请先移到游戏目录外备份。
4. **旧版升级**：先把旧 `dinput8.dll` 与整个旧 `MBAACC_CN` 文件夹移出备份，**务必保留其中的 `Saves` 文件夹**。
5. 将 `MBAACC_CN_Steam.zip` 直接解压到 `MBAA.exe` 同级目录：
   ```text
   <Steam 游戏目录>\
   ├── MBAA.exe
   ├── dinput8.dll
   └── MBAACC_CN\
       ├── active.json
       ├── releases\<rev>\
       ├── licenses\
       └── 玩家说明.txt
   ```
6. 升级用户在启动前将备份的 `Saves` 复制回 `MBAACC_CN\Saves`。
7. 通过 Steam 正常启动（首次启动默认日语，可随时在 `OPTION → SELECT LANGUAGE` 切换至简体中文等任意语言）。

- **存档与日志**：存档位于 `MBAACC_CN\Saves\`，运行日志写入 `MBAACC_CN\hook.log`。
- **停用与卸载**：退出游戏后移走 `dinput8.dll`（及可选删除 `MBAACC_CN\`）即可恢复纯原版。

---

## 源码构建（开发者）

> 本仓库不包含任何商业游戏原版封包与成品 ZIP。

### 独立编译 `dinput8.dll`
仓库已保留 `.build/work/base_ui/trilang_tables.inc`，无需 Python 或原版素材，使用 Visual Studio 2022/2026 x86 MSVC 即可直接编译：

```bat
build.cmd --dll-only
```

### 完整装配、校验与打包
需要 Python 3.10+（`Pillow`、`fontTools`、`numpy`、`opencv-python`、`soundfile`、`scipy`、`pyloudnorm`、`pefile`、`imageio-ffmpeg`）、Visual Studio x86 MSVC、本地 Steam 版 MBAACC 及 `.build/work/` 下的阶段产物。

```bat
:: 装配暂存并编译 bin\dinput8.dll（不写入 Steam 目录）
build.cmd --game "<Steam 游戏目录>"

:: 只读校验清单与 11 个原版 Steam 文件
python -B source/patch/build_v2_release.py --verify-only --game "<Steam 游戏目录>"

:: 打包玩家发行 ZIP
python -B tools/package_release.py --staged --output release/MBAACC_CN_Steam.zip
```

---

## 致谢与免责声明

- *MELTY BLOOD*、《月姬》及相关角色、剧本、美术、配音与音乐版权归 **TYPE-MOON / French-Bread / Ecole / 渡边制作所** 所有。本项目为非营利同人补丁，请支持正版 Steam 游戏。
- **第三方开源组件与字体许可**：
  - [nlohmann/json](https://github.com/nlohmann/json)（MIT）、[stb_vorbis](https://github.com/nothings/stb)（Public Domain / MIT）
  - `source/fonts/` 随附字体：[Comforter Brush](source/fonts/ComforterBrush-OFL.txt)、[East Sea Dokdo](source/fonts/EastSeaDokdo-OFL.txt)、[霞鹜文楷 GB 轻便版](source/fonts/LXGWWenKaiGBLite-OFL.txt)、[Black Han Sans](source/fonts/BlackHanSans-OFL.txt)、[Do Hyeon](source/fonts/DoHyeon-OFL.txt)、[Gowun Batang](source/fonts/GowunBatang-OFL.txt)、[Jua](source/fonts/Jua-OFL.txt)、[Nanum Brush Script](source/fonts/NanumBrushScript-OFL.txt)、[Song Myung](source/fonts/SongMyung-OFL.txt)、[站酷快乐体](source/fonts/ZCOOLKuaiLe-OFL.txt)（SIL OFL 1.1）；优设标题黑（个人及商业免费）；Noto Sans SC / Noto Serif SC（SIL OFL 1.1）。
