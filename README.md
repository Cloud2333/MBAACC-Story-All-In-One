<div align="center">

# MBAACC Story All-in-One

**Complete Melty Blood Story Collection & Live Trilingual Expansion (`JP` / `EN` / `ZH`) for Steam *MELTY BLOOD Actress Again Current Code***

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md)

</div>

> [!NOTE]
> **100% AI Personal Project:** This is a personal project, not a community project. Everything here—including code and translations—was built 100% with AI. If you dislike AI-made projects, feel free to skip it. People who know nothing will just call it AI slop anyway, so it is much easier to tell them to get lost up front—that is why this notice is here.<br>
> **100% AI 个人项目说明：** 本项目为个人项目，并非社区项目，全部代码与翻译均为 100% AI 制作。对 AI 反感者请直接忽略。反正什么都不懂的人只会说 AI 垃圾，还不如早点让这些人滚蛋更方便些，所以特地标注这些说明。<br>
> **100% AI 個人プロジェクトについて：** 本プロジェクトはコミュニティプロジェクトではなく個人制作のプロジェクトであり、コードおよび翻訳を含め 100% AI で制作されています。AI 制作物に抵抗のある方はご遠慮ください。どうせ何もわかっていない人は「AIはゴミ」と言うだけなので、そういう人には最初からとっとと消えてもらった方が手っ取り早いため、わざわざこの注意書きを載せています。

<div align="center">

![MBAACC Story All-in-One — Story Hub Menu](docs/images/menu_story_hub.jpg)

</div>

---

## Screenshots

### Options — Live Language Switching & Borderless Fullscreen (`JP` / `EN`)
![](docs/images/options_trilang.jpg)

### Arcade Editions

#### MELTY BLOOD Re-ACT Arcade
![](docs/images/arcade_react.jpg)

#### MELTY BLOOD Act Cadenza Ver.B Arcade
![](docs/images/arcade_mbac.jpg)

#### Actress Again Boss Rush (`JP` / `EN`)
![](docs/images/arcade_boss_rush.jpg)

### Story & Extra Modes

#### MELTY BLOOD Story — Original Visual Novel (`JP` / `EN`)
![](docs/images/story_vn.jpg)

#### Drama CD (`JP` / `EN`)
![](docs/images/story_drama.jpg)

#### Back-Alley Radio (`JP` / `EN`)
![](docs/images/story_radio.jpg)

#### Heroine12: Back-Alley Satsuki — 12 Palaces (`JP` / `EN`)
![](docs/images/story_heroine12.jpg)

### Localized CG & Artwork Comparisons (`JP` / `EN` / `ZH`)

#### Original Visual Novel — Localized Scene & Chapter Cards
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — Localized Character CGs & End Cards
![](docs/images/cg_heroine12_localized.jpg)

---

## Overview

**MBAACC Story All-in-One** is a non-destructive 32-bit x86 `dinput8.dll` proxy and trilingual content suite for the Steam edition of *MELTY BLOOD Actress Again Current Code* (MBAACC).

Without altering a single stock Steam executable or `.p` archive, it brings the **entire *Melty Blood* story experience** directly into MBAACC's in-game **Story** menu—spanning the original *Melty Blood* visual novel, *Re-ACT*, *Act Cadenza Ver.B*, *Actress Again* Boss Rush, MBAACC's native Arcade stories, both official Drama CDs & Back-Alley Radio video broadcasts, and *Heroine12: Back-Alley Satsuki — Chapter Heroine Twelve*—all playable with **instant in-game Japanese / English / Simplified Chinese switching** and **Borderless Fullscreen** support.

> **Note on runtime directory name:** The in-game runtime folder remains `MBAACC_CN/` (with `dinput8.dll` next to `MBAA.exe`) to preserve backward compatibility with existing installs and player saves (`MBAACC_CN/Saves/`).

---

## Included Content & Features

### 1. Live Trilingual Switching (`JP` / `EN` / `ZH`) & Display QOL
- **Zero-restart language switching**: Switch between `JAPANESE`, `ENGLISH`, and `简体中文` live in `OPTIONS → SELECT LANGUAGE`. Settings persist in `System\_App.ini` (`[System] Language=0` JP, `1` EN, `2` ZH; defaults to Simplified Chinese on first launch).
- **Borderless Fullscreen**: Select `BORDERLESS` in `OPTIONS → DISPLAY MODE` and apply via `CHANGE SCREEN`, or press `Alt+Enter` to toggle between Windowed and your last Fullscreen mode (`System\_App.ini` `Borderless=1/0`).
- **Original voice acting & stock fidelity**: Original Japanese voices remain untouched. Official Steam Japanese & English MBAACC assets pass through untouched (official Steam English base story/UI is preserved verbatim, with only 2 technical script/overflow repairs in `f_ciel_win.txt` and `riesex_win.txt`).

### 2. Seven Complete Modes Under `STORY` + Unified `VS`
1. **MELTY BLOOD (Original Visual Novel + Re-ACT Story)**
   - Full 59-chapter visual novel (6,728 reachable nodes) with branching choices, 20 bad endings, 8 endings, and 29 seamlessly integrated native MBAACC battles (87 win/lose/abort branches).
   - Features 20 manual + 2 auto save slots (pre-battle & pre-choice), cross-save read-skip, history backlog, auto-play, trilingual chapter/location cards, and full keyboard + gamepad navigation.
2. **MELTY BLOOD Re-ACT Arcade**
   - All 19 Arcade routes (131 trilingual battle scripts) plus all 18 voiced timed endings with synchronized trilingual subtitles.
3. **MELTY BLOOD Act Cadenza Ver.B Arcade**
   - All 26 Arcade routes (128 trilingual battle scripts), restored EX boss actors (`damien`, `g_chaos`), 17 variant stages, authentic BGM, and original OP movies.
4. **Actress Again Boss Rush**
   - Complete 2-route / 8-battle Boss Rush with trilingual scripts, restored spoken dialogue pages, localized nameplates, and loudness-calibrated BGM/SE.
5. **MBAACC Original Arcade**
   - Authentic Steam Japanese & English scripts plus thoroughly proofread Simplified Chinese localization with extended Noto Sans SC bitmap fonts (`font.fnt` / `fontl.fnt` / `fonts.fnt` / `fontex00.dds`) and proportional compact Latin rendering.
6. **Drama CDs & Back-Alley Radio (`路地裏ラジオ` / `小巷子广播`)**
   - Both official Drama CDs (*Ladies in the Dark*, 9 tracks; *The Night of the Pyramid*, 10 tracks) plus 2 full 640×360 30fps Back-Alley Radio video broadcasts (HD-sourced) with trilingual subtitles and Nico-style scrolling comments.
   - Controls: `Up`/`Down` switch chapters, `Left` replays the current track, `Enter` / `Esc` / `START` / Confirm / Cancel open the pause menu. *(MP4 video playback requires Windows Media Feature Pack.)*
7. **Heroine12: Back-Alley Satsuki — Chapter Heroine Twelve (`路地裏さつき ヒロイン十二宮編`)**
   - All 13 episodes ported natively in C++17 / D3D9 with trilingual dialogue, localized artwork & episode title cards, interactive RPG battles (198 verified routes), Yokoku preview subtitles, backlog, pause menu, and persistent palace-clear save data.
- **Unified VS Mode Win Quotes**: 42 merged win-quote tables (1,474 lines per language) combining MBAACC, MBAC Ver.B, and Re-ACT, switching dynamically with the active locale.

---

## Player Installation (Ready-to-Play Release)

You do **not** need Python or Visual Studio to play.

1. Download **`MBAACC_CN_Steam.zip`** from the [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) page.
2. Completely exit the game. In Steam, right-click *MELTY BLOOD Actress Again Current Code* → **Manage → Browse local files** to open the folder containing `MBAA.exe`.
3. **First-time install**: If an existing third-party `dinput8.dll` is present, move it elsewhere as a backup (multiple `dinput8.dll` proxies cannot coexist directly).
4. **Upgrading from an older version**: Move the old `dinput8.dll` and the entire old `MBAACC_CN` folder outside the game directory as a backup—**keep your `MBAACC_CN\Saves` folder!**
5. Extract `MBAACC_CN_Steam.zip` directly beside `MBAA.exe` so the directory layout looks like:
   ```text
   <Steam Game Folder>\
   ├── MBAA.exe
   ├── dinput8.dll
   └── MBAACC_CN\
       ├── active.json
       ├── releases\<rev>\
       ├── licenses\
       └── 玩家说明.txt
   ```
6. If upgrading, copy your backed-up `Saves` folder into `MBAACC_CN\Saves` before launching. *(Do not copy old `packs`, `extra`, `vn_ingame`, or old `active.json`.)*
7. Launch normally from Steam.

- **Saves & Logs**: All Visual Novel / Heroine12 saves, read logs, and ending unlocks live in `MBAACC_CN\Saves\`. Runtime diagnostics are written to `MBAACC_CN\hook.log`.
- **Disable / Uninstall**: Exit the game and remove `dinput8.dll` (and optionally `MBAACC_CN\`; back up `MBAACC_CN\Saves\` first if you want to keep progress). None of the 11 stock Steam files are ever modified.

---

## Architecture & Repository Layout

This repository contains the complete source code, trilingual text/content sources, build pipeline, and verification suites.

> **Important:** Original copyrighted game archives (Steam MBAACC `.p` files, *Melty Blood* 2002 / *Re-ACT* ISOs, *TMFools2013* site assets) and compiled release ZIPs are **not** stored in Git. Developers rebuilding from scratch must supply their own legally owned local donor archives.

```text
├── build.cmd                    # Master v2 release assembler + x86 MSVC dinput8.dll build
├── coverage.json                # Frozen ZH bitmap font coverage & Latin run metadata
├── docs/                        # Architecture design notes
├── source/
│   ├── runtime/                 # x86 C++17 DirectInput8 proxy & native players
│   │   ├── hook.cpp             # Core hook registry, PE verification & entry point
│   │   ├── runtime_*.h          # Modular subsystems (crash, display, drama, heroine12, locale, vn)
│   │   ├── i18n/                # Catalog, SHA-256 verifier, VFS overlay, GDI/D3DX9/Options bridges
│   │   ├── drama_*.h            # Native Drama CD & Media Foundation MP4 Radio player
│   │   ├── heroine12_*.h        # Native Heroine12 VM, OGG mixer & D3D9 renderer
│   │   └── boss_rush.h / edition_ui.h / dinput8.def
│   ├── patch/                   # v2 master assembler, catalog schema, FilePac, font & script libraries
│   ├── content/{jpn,eng,zh}/    # Curated trilingual sources (UI, VN, Legacy Arcades, Heroine12)
│   ├── data/                    # Shared glossaries, templates, lore review & technical fix tables
│   ├── drama/                   # Trilingual Drama CD & Radio scripts/metadata
│   └── fonts/                   # Open/free-commercial fonts used during asset generation
├── vn_ingame/
│   ├── runtime/                 # Shared D3D9/GDI+/Vorbis layer (player_common.h) & VN engine
│   ├── third_party/             # nlohmann/json (MIT) & stb_vorbis (Public Domain / MIT)
│   ├── data/ & research/        # Re-ACT script tables, catalog extractors & offline replay tests
│   └── README.md                # Detailed Visual Novel runtime & script format documentation
└── tools/
    ├── package_release.py       # Signed release ZIP packager with full CRC/SHA-256 readback
    ├── builders/                # Six pinned stage generators (base_ui, vn_v2, legacy, boss, drama, h12)
    ├── checks/                  # Offline Python checkers + 5 Win32 x86 C++17 D3D9 native test suites
    └── authoring/               # Local review & authoring helper tools
```

### Runtime Manifest & Release Schema (Schema 2 / ABI 1)
- `MBAACC_CN/active.json` atomically points to an immutable revision under `MBAACC_CN/releases/<rev>/manifest.json`.
- At startup, `dinput8.dll` verifies the 11 stock Steam files and release files via Windows CNG SHA-256 and routes every virtual path by `(mode, lang)` across `{common, jpn, eng, zh}`.

---

## Building & Offline Verification (Developers)

### Prerequisites
- Windows (x86 target) with Visual Studio 2022/2026 x86 MSVC toolchain (`vswhere.exe` auto-detected by `build.cmd`)
- Python 3.10+ with `Pillow`, `numpy`, `opencv-python`, `soundfile`, `scipy`, `pyloudnorm`, `pefile`, `imageio-ffmpeg`
- Local Steam MBAACC installation (for stock verification) and pre-built stage outputs under `.build/work/`

### Six Signed Stage Builders (`STAGE_PINS`)
1. `base_ui`: `python -B source/patch/trilang_base_ui.py`
2. `vn_v2`: `python -B tools/builders/build_vn_trilang.py`
3. `legacy_arcades_v2`: `python -B source/patch/trilang_legacy_arcades.py`
4. `boss_rush`: `python -B tools/builders/prepare_boss_rush.py --v2-output`
5. `drama_v2`: `python -B tools/builders/build_drama.py --v2-output`
6. `heroine12_v2`: `python -B tools/builders/build_heroine12.py --v2-output`

### Standalone DLL Build (Fresh Git Clone)
This repository tracks the generated lookup header `.build/work/base_ui/trilang_tables.inc`, so anyone can compile `bin\dinput8.dll` directly from a fresh `git clone` using only Visual Studio x86 MSVC (no Python or donor archives required):

```bat
build.cmd --dll-only
```

### Master Build, Packaging & Read-Only Checks
```bat
:: Assemble staged release & compile bin\dinput8.dll (never writes to Steam)
build.cmd --game "<Steam Game Folder>"
build.cmd --prune-old-revs --game "<Steam Game Folder>"

:: Read-only verification (manifest, 6 stage pins, 11 stock files)
build.cmd --verify-only --game "<Steam Game Folder>"

:: Package signed player ZIP (default: release\MBAACC_CN_Steam.zip)
python -B tools/package_release.py --staged --game "<Steam Game Folder>"
python -B tools/package_release.py --staged --dry-run --game "<Steam Game Folder>"

:: Offline regression & specialized checkers
python -B tools/checks/offline_regression.py --staged --game "<Steam Game Folder>"
python -B tools/checks/check_base_ui_trilang.py --strict-runtime --steam "<Steam Game Folder>"
python -B tools/checks/check_boss_trilang.py --game "<Steam Game Folder>"
python -B tools/checks/check_legacy_arcades_trilang.py --game "<Steam Game Folder>"
python -B tools/checks/check_v2_catalog.py
python -B tools/checks/check_heroine12_release_text.py
python -B tools/checks/audit_heroine12_glossary.py
```

The repository also includes 5 native Win32 x86 C++17 D3D9 verification harnesses (`check_text_native.cpp`, `check_options_native.cpp`, `check_drama_native.cpp`, `check_heroine12_native.cpp`, and `vn_ingame/offline_check.cpp`) covering live locale switching, D3D9 Reset recovery, full 13-chapter Heroine12 / 59-chapter VN / 63-track Drama playback, and input debouncing.

---

## Credits & Disclaimer

- *MELTY BLOOD*, *Tsukihime*, and all related characters, scripts, artwork, voices, and music are the property of **TYPE-MOON / French-Bread / Ecole / Watanabe Seisakusho**. This is an unofficial fan-made localization & story-preservation mod. Please support the official Steam release.
- **Third-party open-source components & fonts**:
  - [nlohmann/json](https://github.com/nlohmann/json) (MIT License)
  - [stb_vorbis](https://github.com/nothings/stb) (Public Domain / MIT License)
  - [LXGW WenKai GB Lite](source/fonts/LXGWWenKaiGBLite-OFL.txt) (SIL Open Font License 1.1)
  - Noto Sans SC / Noto Serif SC (SIL Open Font License 1.1) & YouSheBiaoTiHei (Free for personal and commercial use)
