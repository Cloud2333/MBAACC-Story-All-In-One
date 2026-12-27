<div align="center">

# MBAACC Story All-in-One

### `VER. Your Lie in a Chinese Patch`

**Steam版『MELTY BLOOD Actress Again Current Code』向け 全ストーリー統合・リアルタイム5言語（日 / 英 / 簡体字中国語 / 韓国語 / ロシア語）＆追加対戦モード外付けパッチ**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Русский](README.ru.md)

</div>

> [!NOTE]
> **100% AI 個人プロジェクトについて：** 本プロジェクトはコミュニティプロジェクトではなく個人制作のプロジェクトであり、コードおよび翻訳を含め 100% AI で制作されています。AI 制作物に抵抗のある方はご遠慮ください。どうせ何もわかっていない人は「AIはゴミ」と言うだけなので、そういう人には最初からとっとと消えてもらった方が手っ取り早いため、わざわざこの注意書きを載せています。

<div align="center">

![MBAACC Story All-in-One — メインメニュー＆STORY 総合メニュー](docs/images/menu_story_hub.jpg)

</div>

---

## 概要

**MBAACC Story All-in-One（`VER. Your Lie in a Chinese Patch`）** は、Steam版『*MELTY BLOOD Actress Again Current Code*（MBAACC）』向けの非破壊型 `dinput8.dll` 拡張パッチです。

元々は中国語化パッチとして始まりましたが、今やフォルダ名（`MBAACC_CN/`）の枠を大きく超えています。Steam 原版の実行ファイルや `.p` アーカイブには一切手を触れず、『MELTY BLOOD』歴代の主要ストーリー——無印ビジュアルノベル、*Re-ACT*、*Act Cadenza Ver.B*、PS2『*Actress Again*』ボスラッシュ、MBAACC 原作アーケード、公式ドラマCD＆『路地裏ラジオ』、そして『路地裏さつき ヒロイン十二宮編』——をすべてゲーム内の「STORY」メニューに集約し、**再起動なしのリアルタイム5言語切替（日本語 / 英語 / 簡体字中国語 / 韓国語 / ロシア語、初回起動デフォルトは日本語）**、ボーダーレスフルスクリーン、および各種追加対戦モードを収録しています。

> **ランタイムフォルダ名について**：既存の導入環境とセーブデータ（`MBAACC_CN/Saves/`）の互換性を維持するため、実行フォルダ名は引き続き `MBAACC_CN/` を使用します。

---

## スクリーンショット

### オプション画面 — リアルタイム5言語切替＆ボーダーレスフルスクリーン（日 / 英 / 中 / 韓 / 露）
![](docs/images/options_5lang.jpg)

### 各アーケードモード

#### Re-ACT / Act Cadenza Ver.B / AA Boss Rush（簡体字中国語 / 韓国語 / ロシア語）
![](docs/images/arcade_editions.jpg)

#### Actress Again ボスラッシュ（日 / 英 / 中 / 韓 / 露）
![](docs/images/arcade_boss_rush.jpg)

### ストーリー＆エクストラモード

#### MELTY BLOOD 無印ビジュアルノベル（日 / 英 / 中 / 韓 / 露）
![](docs/images/story_vn.jpg)

#### ドラマCD（日 / 英 / 中 / 韓 / 露）
![](docs/images/story_drama.jpg)

#### 路地裏ラジオ（日 / 英 / 中 / 韓 / 露）
![](docs/images/story_radio.jpg)

#### Heroine12『路地裏さつき ヒロイン十二宮編』（日 / 英 / 中 / 韓 / 露）
![](docs/images/story_heroine12.jpg)

### 追加対戦・サバイバルモード

#### 2v2 タッグバトル・2v2 チームバトル＆隠しボス対決
![](docs/images/modes_battle.jpg)

#### サバイバルモード
![](docs/images/modes_survival.jpg)

### 5言語ローカライズ CG・タイトルカード比較（日 / 英 / 中 / 韓 / 露）

#### 無印 VN — ローカライズ背景＆チャプターカード
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — ローカライズキャラクターCG＆エンドカード
![](docs/images/cg_heroine12_localized.jpg)

---

## 収録内容

### 1. リアルタイム5言語切替＆表示機能
- **再起動不要の5言語切替（JP / EN / ZH / KO / RU）**：「OPTIONS → SELECT LANGUAGE」から即座に切替可能。設定は `System\_App.ini`（`[System] Language=0` 日本語、`1` 英語、`2` 簡体字中国語、`3` 韓国語、`4` ロシア語、**初回起動デフォルトは日本語**）に保存されます。原作日本語ボイスはそのまま維持されます。
- **ボーダーレスフルスクリーン**：「OPTIONS → SCREEN MODE」の `BORDERLESS`＋`CHANGE SCREEN`、または `Alt+Enter` で切替可能（`Borderless=1/0`）。

### 2. 「STORY」メニュー全 7 モード
1. **MELTY BLOOD（無印本編＆Re-ACT ビジュアルノベル）**：全 59 章・6,728 ノード・バッドエンド 20 種・エンディング 8 種・ネイティブ対戦 29 戦を収録。手動 20＋オート 2 セーブ、既読スキップ、バックログ、オート進行、ローカライズ済み CG/カードに対応。
2. **MELTY BLOOD Re-ACT アーケード**：全 19 ルートおよび 5 言語字幕付きボイス入りエンディング全 18 種。
3. **MELTY BLOOD Act Cadenza Ver.B アーケード**：全 26 ルート、EX ボス（`damien`、`g_chaos`）、追加ステージ 17 種、原作 BGM・OP ムービーを収録。
4. **Actress Again ボスラッシュ**：PS2 版 2 ルート / 8 連戦＋隠し乱入戦（アーキタイプ：アース）、5言語会話＆進行度セーブ対応。
5. **MBAACC オリジナルアーケード**：Steam 原版の日本語・英語を維持しつつ、簡体字中国語・韓国語・ロシア語のシナリオ・コマンド表・ビットマップフォントを実装。
6. **ドラマCD＆『路地裏ラジオ』**：公式ドラマCD 2 作品（『路地裏ピラミッドナイト』10 話、『Ladies in the Water』9 話）＋HD ソース『路地裏ラジオ』2 回分を 5 言語字幕・コメント付きで収録（※MP4 再生には Windows メディア機能パックが必要）。
7. **Heroine12『路地裏さつき ヒロイン十二宮編』**：全 13 話、5言語テキスト＆ローカライズイラスト、RPG 風バトル、予告字幕、バックログ、セーブ対応。

### 3. 追加対戦・アーケード機能
- **サバイバルモード（Survival Mode）**：PS2 準拠の 1 ラウンド連戦モード。HP・回路引き継ぎ、リザルト画面、ローカルランキング TOP 10 を収録。
- **2v2 タッグバトル（Tag Battle）**：交代キー設定・相方ゲージ・ローカルリプレイ対応の 2v2 交代戦。
- **2v2 チームバトル（Team Battle）**：4 人同時 2v2 バトル。5言語対応の 496 通りチーム名とローカルリプレイに対応。
- **エクリプススタイル＆プレイアブル巨大ボス 3 体**：ローカル VS・タッグ・チームで Eclipse（E）スタイルおよび **G秋葉**・**黒G666**・**オシリスの砂** が使用可能。
- **統合 3 作品 VS 勝利台詞・歴代バトル前特殊演出・拡張キャラセレ BGM**：MBAACC / MBAC Ver.B / Re-ACT 統合勝利台詞、19 種の特殊イントロ、6 曲ランダム選曲 BGM を収録。

---

## プレイヤー向け導入手順

プレイに Python や Visual Studio は**不要**です。

1. [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) から最新の **`MBAACC_CN_Steam.zip`** をダウンロードします。
2. ゲームを完全に終了し、Steam で右クリック → **管理 → ローカルファイルを閲覧** を開きます（`MBAA.exe` があるフォルダ）。
3. **初回導入時**：既存の別 `dinput8.dll` がある場合はフォルダ外へバックアップしてください。
4. **旧版から更新時**：古い `dinput8.dll` と `MBAACC_CN` フォルダ一式を外へ退避し、**中の `Saves` フォルダを保持してください**。
5. `MBAACC_CN_Steam.zip` を `MBAA.exe` と同じ階層に展開します：
   ```text
   <Steam ゲームフォルダ>\
   ├── MBAA.exe
   ├── dinput8.dll
   └── MBAACC_CN\
       ├── active.json
       ├── releases\<rev>\
       ├── licenses\
       └── 玩家说明.txt
   ```
6. 更新時は起動前に `Saves` を `MBAACC_CN\Saves` に戻してください。
7. Steam から通常起動します（初回起動時は日本語、`OPTION → SELECT LANGUAGE` でいつでも切替可能）。

- **セーブ＆ログ**：`MBAACC_CN\Saves\` に保存、ログは `MBAACC_CN\hook.log` に出力されます。
- **無効化・削除**：ゲーム終了後、`dinput8.dll`（必要に応じて `MBAACC_CN\` も）を取り除くだけで原版へ戻ります。

---

## ソースからのビルド（開発者向け）

> 市販ゲームの元データ（Steam `.p` 群、旧作ディスク、TMFools2013 素材）および配布用 ZIP は Git に含まれません。

### `dinput8.dll` 単体ビルド
`.build/work/base_ui/trilang_tables.inc` を同梱しているため、Visual Studio 2022/2026 x86 MSVC のみで即座にビルド可能です：

```bat
build.cmd --dll-only
```

### フルビルド・検証・パッケージング
Python 3.10+（`Pillow`, `fontTools`, `numpy`, `opencv-python`, `soundfile`, `scipy`, `pyloudnorm`, `pefile`, `imageio-ffmpeg`）、Visual Studio x86 MSVC、ローカル Steam 版 MBAACC、および `.build/work/` 配下のステージ成果物が必要です。

```bat
build.cmd --game "<Steam ゲームフォルダ>"
python -B source/patch/build_v2_release.py --verify-only --game "<Steam ゲームフォルダ>"
python -B tools/package_release.py --staged --output release/MBAACC_CN_Steam.zip
```

---

## クレジット・免責事項

- 『*MELTY BLOOD*』および『月姫』関連の著作権はすべて **TYPE-MOON / フランスパン / エコールソフトウェア / 渡辺製作所** に帰属します。非公式のファンメイドパッチですので、正規の Steam 版をご利用ください。
- **オープンソース・同梱フォント**：
  - [nlohmann/json](https://github.com/nlohmann/json)（MIT）、[stb_vorbis](https://github.com/nothings/stb)（Public Domain / MIT）
  - `source/fonts/` 同梱フォント：[Comforter Brush](source/fonts/ComforterBrush-OFL.txt)・[East Sea Dokdo](source/fonts/EastSeaDokdo-OFL.txt)・[LXGW WenKai GB Lite](source/fonts/LXGWWenKaiGBLite-OFL.txt)・[Black Han Sans](source/fonts/BlackHanSans-OFL.txt)・[Do Hyeon](source/fonts/DoHyeon-OFL.txt)・[Gowun Batang](source/fonts/GowunBatang-OFL.txt)・[Jua](source/fonts/Jua-OFL.txt)・[Nanum Brush Script](source/fonts/NanumBrushScript-OFL.txt)・[Song Myung](source/fonts/SongMyung-OFL.txt)・[ZCOOL KuaiLe](source/fonts/ZCOOLKuaiLe-OFL.txt)（SIL OFL 1.1）、YouSheBiaoTiHei（個人・商用利用無料）、Noto Sans SC / Noto Serif SC（SIL OFL 1.1）。
