<div align="center">

# MBAACC Story All-in-One

**《MELTY BLOOD Actress Again Current Code》Steam 版全剧情合集与实时三语（日 / 英 / 简中）外置补丁**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md)

</div>

> [!NOTE]
> **100% AI 个人项目说明：** 本项目为个人项目，并非社区项目，全部代码与翻译均为 100% AI 制作。对 AI 反感者请直接忽略。反正什么都不懂的人只会说 AI 垃圾，还不如早点让这些人滚蛋更方便些，所以特地标注这些说明。

<div align="center">

![MBAACC Story All-in-One — 七大故事模式总菜单](docs/images/menu_story_hub.jpg)

</div>

---

## 实机预览

### 选项界面 — 实时语言切换与无边框全屏（日 / 英）
![](docs/images/options_trilang.jpg)

### 各街机版本独立预览

#### MELTY BLOOD Re-ACT 街机模式
![](docs/images/arcade_react.jpg)

#### MELTY BLOOD Act Cadenza Ver.B 街机模式
![](docs/images/arcade_mbac.jpg)

#### Actress Again 头目连战 Boss Rush（日 / 英）
![](docs/images/arcade_boss_rush.jpg)

### 视觉小说、广播剧与拓展模式

#### MELTY BLOOD 无印本篇视觉小说（日 / 英）
![](docs/images/story_vn.jpg)

#### 广播剧 CD（日 / 英）
![](docs/images/story_drama.jpg)

#### 《小巷子广播》视频电台（日 / 英）
![](docs/images/story_radio.jpg)

#### Heroine12《小巷子五月 十二宫篇》（日 / 英）
![](docs/images/story_heroine12.jpg)

### 三语本地化 CG 与标题卡对照（日 / 英 / 简中）

#### 原版无印 VN — 本地化场景与章节标题卡
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — 本地化角色插画与片尾卡
![](docs/images/cg_heroine12_localized.jpg)

---

## 项目简介

**MBAACC Story All-in-One** 是面向 Steam 版 *MELTY BLOOD Actress Again Current Code*（MBAACC）的 32 位 x86 `dinput8.dll` 外置代理与全剧情三语拓展合集。

本项目**不修改 Steam 原版程序及任何原版 `.p` 档案**，通过独立外置目录将 **《月姬格斗》历代核心剧情完整整合进 MBAACC 主菜单的「故事」入口**——涵盖无印《MELTY BLOOD》视觉小说、Re-ACT 街机与配音结局、MBAC Ver.B 街机与追加角色/场地、AA 头目连战（Boss Rush）、MBAACC 原版街机、两部广播剧 CD 与《小巷子广播》视频电台，以及《小巷子五月 十二宫篇》（Heroine12）——并支持**游戏内无需重启即时切换日语 / 英语 / 简体中文**以及**无边框全屏**。

> **运行时目录说明**：游戏根目录内的运行时文件夹沿用 `MBAACC_CN/`（与 `dinput8.dll`、`MBAA.exe` 同级），以保持与旧版安装及玩家存档（`MBAACC_CN/Saves/`）的无缝兼容。

---

## 核心特性与收录内容

### 1. 实时三语热切换与显示增强
- **无需重启实时切换三语（JP / EN / ZH）**：在主菜单「选项 → 语言」（`OPTIONS → SELECT LANGUAGE`）中切换 `JAPANESE`、`ENGLISH` 或 `简体中文`，当前页面立即生效。配置自动保存于 `System\_App.ini` 的 `[System]` 段（`Language=0` 日语、`1` 英语、`2` 简体中文，首次启动默认简体中文）。
- **无边框全屏**：在「选项 → 显示模式」中选择「无边框全屏」（`BORDERLESS`）并点击「应用画面设置」（`CHANGE SCREEN`），同时支持 `Alt+Enter` 快速切换窗口与上次全屏模式（`Borderless=1/0`）。
- **原版资产高度保真**：原作日语配音完整保留；日语与英语的 Steam 原版 MBAACC 剧情、菜单标题、片头影片与出招表默认原样透传（原版英文仅修正 `f_ciel_win.txt` 语法与 `riesex_win.txt:WIN:36` 两处技术缺陷），简体中文则采用多轮校订译文与扩展位图字库。

### 2. 主菜单「故事」七大完整模式 + 合并「对战」台词
1. **MELTY BLOOD（无印本篇 + Re-ACT 视觉小说）**
   - 完整收录 59 章、6,728 个可达剧情节点，包含全部选项分支、20 个坏结局、8 个主结局，以及 29 场无缝衔接原生 MBAACC 的单场战斗（87 条胜/败/中断分支）。
   - 支持 20 个手动存档槽 + 2 个自动存档槽（战前 / 选项前）、跨存档已读快进、对话回看、自动播放、三语章节卡/地点卡，以及完整键盘与手柄操作。
2. **MELTY BLOOD Re-ACT 街机模式**
   - 完整收录 19 条街机路线（131 个三语对战脚本）与全部 18 段带同步三语字幕的配音结局。
3. **MELTY BLOOD Act Cadenza Ver.B 街机模式**
   - 完整收录 26 条街机路线（128 个三语对战脚本）、还原 EX 头目角色（`damien`、`g_chaos`）、17 个变体场地、原版配乐与片头影片。
4. **AA 头目连战（Boss Rush）**
   - 完整 2 条路线 / 8 场头目连战，含三语过场脚本、补全的配音对话页、三语角色名牌及响度校准的 BGM/SE。
5. **MBAACC 原版街机模式**
   - 日语与英语沿用原版 Steam 文本；简体中文使用多轮交叉审校译文，配合扩展 Noto Sans SC 位图字库（`font.fnt` / `fontl.fnt` / `fonts.fnt` / `grp/fontex00.dds`）与半角紧凑拉丁字形。
6. **广播剧与《小巷子广播》（Back-Alley Radio）**
   - 收录两部官方广播剧（《Ladies in the Dark》9 节 + 《金字塔之夜》10 节）及两集 HD 源 640×360 30fps 视频广播剧，附带三语字幕与弹幕评论。
   - 播控操作：`↑`/`↓` 切换章节、`←` 重播本节、`Enter` / `Esc` / `START` / 确认键 / 取消键打开暂停菜单（视频播放需系统具备 Windows 媒体功能）。
7. **Heroine12《小巷子五月 十二宫篇》**
   - 原生 C++17 / D3D9 移植完整 13 话互动剧情与 RPG 战斗（198 条已验证战斗路线），含三语文本、本地化标题卡与插画、预告字幕、对话回看、暂停菜单及十二宫通关存档。
- **对战模式（VS）合并胜利台词**：整合 MBAACC、MBAC Ver.B 与 Re-ACT 共 42 张胜利台词表（每语种 1,474 条），随当前语言实时切换。

---

## 玩家安装与升级（开箱即用成品包）

普通玩家**无需安装 Python 或 Visual Studio**。

1. 前往本仓库 [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) 下载最新 **`MBAACC_CN_Steam.zip`**。
2. 完全退出游戏。在 Steam 库中右键游戏 → **管理 → 浏览本地文件**，打开 `MBAA.exe` 所在目录。
3. **首次安装**：若目录中已有其他第三方 `dinput8.dll`，请先移出备份（同名代理无法直接叠加）。
4. **旧版升级**：请先把旧版 `dinput8.dll` 和整个旧 `MBAACC_CN` 文件夹移到游戏目录外备份，**务必保留其中的 `Saves` 文件夹**。
5. 将 `MBAACC_CN_Steam.zip` 直接解压到 `MBAA.exe` 同级目录，解压后层级如下：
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
6. 升级用户在启动前，将备份中的 `Saves` 文件夹整体复制回 `MBAACC_CN\Saves` 即可（无需复制旧版 `packs`、`extra`、`vn_ingame` 或旧 `active.json`）。
7. 通过 Steam 正常启动游戏即可游玩。

- **存档与日志**：视觉小说、Heroine12 等模式的存档、已读记录与结局解锁均独立保存在 `MBAACC_CN\Saves\`；运行日志写入 `MBAACC_CN\hook.log`。
- **停用与卸载**：退出游戏后移走 `dinput8.dll`（需要彻底清理时再备份 `Saves` 并删除 `MBAACC_CN\`）即可恢复纯原版。11 个原版 Steam 档案始终零修改。

---

## 技术架构与目录结构（开发者）

本仓库提供完整的 C++17 运行时源码、三语翻译内容、Python v2 构建与验证工具链。

> **版权与素材说明**：为遵守版权规范，本 Git 仓库**不包含**任何原版商业游戏封包（Steam MBAACC `.p` 档案、无印/Re-ACT 光盘镜像、TMFools2013 原站素材）及大型成品压缩包。如需从零本地重构建，请使用您合法拥有的本地原版素材。

```text
├── build.cmd                    # v2 主装配脚本 + x86 MSVC dinput8.dll 一键编译
├── coverage.json                # 冻结中文位图字库覆盖与拉丁字符元数据
├── docs/                        # 多语言架构设计文档
├── source/
│   ├── runtime/                 # x86 C++17 DirectInput8 代理与内置播放器
│   │   ├── hook.cpp             # 核心钩子表、PE 签名校验与入口
│   │   ├── runtime_*.h          # 模块化子系统（crash / display / drama / heroine12 / locale / vn）
│   │   ├── i18n/                # 清单解析、CNG SHA-256 校验、虚拟路径路由、GDI/D3DX9/选项桥接
│   │   ├── drama_*.h            # 原生广播剧与 Media Foundation MP4 视频播放器
│   │   ├── heroine12_*.h        # 原生 Heroine12 脚本虚拟机、OGG 混音器与 D3D9 渲染器
│   │   └── boss_rush.h / edition_ui.h / dinput8.def
│   ├── patch/                   # v2 主装配器、清单架构、FilePac 读写、字库与脚本库
│   ├── content/{jpn,eng,zh}/    # 三语内容源（UI、VN、旧版街机、Heroine12）
│   ├── data/                    # 共享译文表、术语表、模板与技术修复表
│   ├── drama/                   # 三语广播剧与电台字幕元数据
│   └── fonts/                   # 构建用开源/免费商用字体
├── vn_ingame/
│   ├── runtime/                 # 共享 D3D9/GDI+/Vorbis 公共层（player_common.h）与无印 VN 引擎
│   ├── third_party/             # nlohmann/json（MIT）与 stb_vorbis（Public Domain / MIT）
│   ├── data/ & research/        # Re-ACT 剧本译文表、提取研究脚本与离线回放测试
│   └── README.md                # 视觉小说模块与指令格式详细说明
└── tools/
    ├── package_release.py       # 成品 ZIP 打包器（含 PE32 校验与逐文件解压 CRC/SHA-256 回读）
    ├── builders/                # 六大签核阶段生成器（base_ui / vn_v2 / legacy / boss / drama / h12）
    ├── checks/                  # 离线 Python 检查器 + 5 套 Win32 x86 C++17 D3D9 原生测试套件
    └── authoring/               # 本地审校与辅助编辑工具
```

### 运行时清单机制（Schema 2 / ABI 1）
- `MBAACC_CN/active.json` 原子指向不可变发布目录 `MBAACC_CN/releases/<rev>/manifest.json`。
- 启动时 `dinput8.dll` 调用 Windows CNG 校验全部 11 个原版 Steam 文件与版本清单，按 `(mode, lang)` 动态将请求路由至 `{common, jpn, eng, zh}`。

---

## 本地构建与离线验证

### 环境要求
- Windows（x86 编译目标），Visual Studio 2022/2026 x86 MSVC 工具链（`build.cmd` 通过 `vswhere.exe` 自动探测）
- Python 3.10+，依赖：`Pillow`、`numpy`、`opencv-python`、`soundfile`、`scipy`、`pyloudnorm`、`pefile`、`imageio-ffmpeg`
- 本地 Steam 版 MBAACC 安装目录及 `.build/work/` 下六大签核阶段产物

### 六大签核阶段生成器（`STAGE_PINS`）
1. `base_ui`：`python -B source/patch/trilang_base_ui.py`
2. `vn_v2`：`python -B tools/builders/build_vn_trilang.py`
3. `legacy_arcades_v2`：`python -B source/patch/trilang_legacy_arcades.py`
4. `boss_rush`：`python -B tools/builders/prepare_boss_rush.py --v2-output`
5. `drama_v2`：`python -B tools/builders/build_drama.py --v2-output`
6. `heroine12_v2`：`python -B tools/builders/build_heroine12.py --v2-output`

### 独立编译 `dinput8.dll`（拉取源码即可直接编译）
本仓库已同步保留编译所需的 `.build/work/base_ui/trilang_tables.inc`，无需 Python 或原版素材，仅需 Visual Studio x86 MSVC 即可直接编译出 `bin\dinput8.dll`：

```bat
build.cmd --dll-only
```

### 主装配、打包与只读验收命令
```bat
:: 装配发布暂存并编译 bin\dinput8.dll（绝不写入 Steam 目录）
build.cmd --game "<Steam 游戏目录>"
build.cmd --prune-old-revs --game "<Steam 游戏目录>"

:: 只读校验清单、6 份阶段固定摘要与 11 个原版 Steam 文件
build.cmd --verify-only --game "<Steam 游戏目录>"

:: 打包玩家发行 ZIP（默认输出 release\MBAACC_CN_Steam.zip）
python -B tools/package_release.py --staged --game "<Steam 游戏目录>"
python -B tools/package_release.py --staged --dry-run --game "<Steam 游戏目录>"

:: 离线回归与专项检查
python -B tools/checks/offline_regression.py --staged --game "<Steam 游戏目录>"
python -B tools/checks/check_base_ui_trilang.py --strict-runtime --steam "<Steam 游戏目录>"
python -B tools/checks/check_boss_trilang.py --game "<Steam 游戏目录>"
python -B tools/checks/check_legacy_arcades_trilang.py --game "<Steam 游戏目录>"
python -B tools/checks/check_v2_catalog.py
python -B tools/checks/check_heroine12_release_text.py
python -B tools/checks/audit_heroine12_glossary.py
```

此外，仓库还提供 5 套 Win32 x86 C++17 D3D9 原生离线检查程序（`check_text_native.cpp`、`check_options_native.cpp`、`check_drama_native.cpp`、`check_heroine12_native.cpp`、`vn_ingame/offline_check.cpp`），覆盖三语热切换、D3D9 Reset 恢复、Heroine12 全 13 话 / 无印 VN 全 59 章 / 广播剧 63 轨离屏渲染与输入防连跳回归。

---

## 致谢与免责声明

- *MELTY BLOOD*、《月姬》及相关角色、剧本、美术、配音与音乐版权均归 **TYPE-MOON / French-Bread / Ecole / 渡边制作所** 所有。本项目为非营利同人向多语言本地化与剧情整合补丁，请支持正版 Steam 游戏。
- **第三方开源组件与字体许可**：
  - [nlohmann/json](https://github.com/nlohmann/json)（MIT License）
  - [stb_vorbis](https://github.com/nothings/stb)（Public Domain / MIT License）
  - [霞鹜文楷 GB 轻便版（LXGW WenKai GB Lite）](source/fonts/LXGWWenKaiGBLite-OFL.txt)（SIL OFL 1.1）
  - Noto Sans SC / Noto Serif SC（SIL OFL 1.1）与 优设标题黑（个人及商业免费授权）
