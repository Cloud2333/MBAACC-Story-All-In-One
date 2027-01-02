<div align="center">

![MBAACC Story All-in-One — VER. Hologram Summer, Night ON THE BLOOD LIAR](docs/images/banner.jpg)

# MBAACC Story All-in-One

### `VER. Hologram Summer, Night ON THE BLOOD LIAR`

**Steam版『MELTY BLOOD Actress Again Current Code』向け 全ストーリー統合・リアルタイム7言語（日 / 英 / 簡体字中国語 / 韓国語 / ロシア語 / フランス語 / スペイン語）・ロールバック対応カスタム対戦・ギャラリー＆追加モード外付けパッチ**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Русский](README.ru.md) | [Français](README.fr.md) | [Español](README.es.md)

</div>

> [!NOTE]
> **100% AI 個人プロジェクトについて：** 本プロジェクトはコミュニティプロジェクトではなく個人制作のプロジェクトであり、コードおよび翻訳を含め 100% AI で制作されています。AI 制作物に抵抗のある方はご遠慮ください。どうせ何もわかっていない人は「AIはゴミ」と言うだけなので、そういう人には最初からとっとと消えてもらった方が手っ取り早いため、わざわざこの注意書きを載せています。

<div align="center">

![MBAACC Story All-in-One — メインメニュー＆STORY 総合メニュー](docs/images/menu_story_hub.jpg)

</div>

---

## 概要

**MBAACC Story All-in-One（`VER. Hologram Summer, Night ON THE BLOOD LIAR`）** は、Steam版『*MELTY BLOOD Actress Again Current Code*（MBAACC）』向けの非破壊型 `dinput8.dll` 拡張パッチです。

元々は中国語化パッチとして始まりましたが、今やフォルダ名（`MBAACC_CN/`）の枠を大きく超えています。Steam 原版の実行ファイルや `.p` アーカイブには一切手を触れず、『MELTY BLOOD』歴代の主要ストーリー——無印ビジュアルノベル、*Re-ACT*、*Act Cadenza Ver.B*、PS2『*Actress Again*』ボスラッシュ、MBAACC 原作アーケード、公式ドラマCD＆『路地裏ラジオ』、そして『路地裏さつき ヒロイン十二宮編』——をすべてゲーム内の「STORY」メニューに集約し、**再起動なしのリアルタイム7言語切替（初回起動デフォルトは日本語）**、**カスタムオンライン（ロールバック対戦）**、**スペシャル＆ギャラリー**、**トレーニング情報表示（双方入力・判定枠・フレームメーター）**、**システムボイス**、**MBAC Ver.B 日付連動イースターエッグ**、ボーダーレスフルスクリーン、および各種追加対戦モードを収録しています。

> **ランタイムフォルダ名について**：既存の導入環境とセーブデータ（`MBAACC_CN/Saves/`）の互換性を維持するため、実行フォルダ名は引き続き `MBAACC_CN/` を使用します。

---

## スクリーンショット

### オプション画面 — リアルタイム7言語切替・システムボイス＆ボーダーレス（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/options_7lang.jpg)

### カスタムオンライン — 接続設定＆対戦ロビー
![](docs/images/modes_custom_online.jpg)

### スペシャル＆ギャラリー — ムービー・音楽・イラスト・エンディング＆勝利台詞再生
![](docs/images/modes_special_gallery.jpg)

### 各アーケードモード

#### Re-ACT / Act Cadenza Ver.B / AA Boss Rush（簡体字中国語 / 韓国語 / ロシア語）
![](docs/images/arcade_editions.jpg)

#### Actress Again ボスラッシュ（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/arcade_boss_rush.jpg)

### ストーリー＆エクストラモード

#### MELTY BLOOD 無印ビジュアルノベル（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/story_vn.jpg)

#### ドラマCD（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/story_drama.jpg)

#### 路地裏ラジオ（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/story_radio.jpg)

#### Heroine12『路地裏さつき ヒロイン十二宮編』（日 / 英 / 中 / 韓 / 露 / 仏 / 西）
![](docs/images/story_heroine12.jpg)

### 追加対戦・サバイバルモード

#### 2v2 タッグバトル・2v2 チームバトル＆VS 画面
![](docs/images/modes_battle.jpg)

#### サバイバルモード
![](docs/images/modes_survival.jpg)

### ローカライズ CG・タイトルカード比較（日 / 英 / 中 / 韓 / 露 / 仏 / 西）

#### 無印 VN — ローカライズ背景＆チャプターカード
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — ローカライズキャラクターCG＆エンドカード
![](docs/images/cg_heroine12_localized.jpg)

---

## 収録内容

### 1. リアルタイム7言語切替・システムボイス＆表示機能
- **再起動不要の7言語切替（JP / EN / ZH / KO / RU / FR / ES）**：「OPTIONS → SELECT LANGUAGE」から即座に切替可能。日本語・英語メニューは原作準拠の `DBGFNT02` フォントへ統一し、その他5言語も自然な比率の太字斜体で統一。設定は `System\_App.ini`（`Language=0` JP〜`6` ES、**初回起動は日本語**）に保存され、原作日本語ボイスはそのまま維持されます。
- **ボーダーレスフルスクリーン**：「OPTIONS → SCREEN MODE」の `BORDERLESS`＋`CHANGE SCREEN`、または `Alt+Enter` で切替可能（`Borderless=1/0`）。
- **システムボイス（`OPTIONS → SYSTEM VOICE`）**：内蔵の全キャラクターアナウンスボイスに加え、`MBAACC_CN\Voices\` へ配置したカスタムボイスパックのホットロードに対応。
- **MBAC Ver.B メインメニュー日付イースターエッグ**：システム日付に応じてメニュー文字やインフォメーション欄を自動回避しつつ限定イラスト・装飾を表示：
  - **クリスマス（12月24〜25日）**：クリスマス限定イラスト＋降雪パーティクル。
  - **お正月（1月1〜3日）**：お正月限定イラスト（`1/32` 確率のレア差分あり）＋上部「迎春」扇飾り。
  - **9月誕生日（9月9〜30日）**：誕生日限定イラスト。

### 2. 「STORY」メニュー全 7 モード
1. **MELTY BLOOD（無印本編＆Re-ACT ビジュアルノベル）**：全 59 章・6,728 ノード・バッドエンド 20 種・エンディング 8 種・ネイティブ対戦 29 戦。手動 20＋オート 2 セーブ、既読スキップ、バックログ、オート進行、7言語ローカライズ CG 対応。
2. **MELTY BLOOD Re-ACT アーケード**：全 19 ルートおよび 7 言語字幕付きボイス入りエンディング全 18 種。
3. **MELTY BLOOD Act Cadenza Ver.B アーケード**：全 26 ルート、EX ボス（`damien`、`g_chaos`）、追加ステージ 17 種、原作 BGM・OP ムービーを収録。
4. **Actress Again ボスラッシュ**：PS2 版 2 ルート / 8 連戦＋隠し乱入戦（アーキタイプ：アース）、7言語会話＆進行度セーブ対応。
5. **MBAACC オリジナルアーケード**：Steam 原版の日本語・英語を維持しつつ、簡体字中国語・韓国語・ロシア語・フランス語・スペイン語のシナリオ・コマンド表・ビットマップフォントを実装。
6. **ドラマCD＆『路地裏ラジオ』**：公式ドラマCD 2 作品（『路地裏ピラミッドナイト』10 話、『Ladies in the Water』9 話）＋HD ソース『路地裏ラジオ』2 回分を 7 言語字幕・コメント付きで収録（※MP4 再生には Windows メディア機能パックが必要）。
7. **Heroine12『路地裏さつき ヒロイン十二宮編』**：全 13 話、7言語テキスト＆ローカライズイラスト、RPG 風バトル、予告字幕、バックログ、セーブ対応。

### 3. カスタムオンライン・ギャラリー・トレーニング＆追加対戦機能
- **カスタムオンライン（`CUSTOM ONLINE`、プロトコル `MCN1 1.7`）**：ルームコード＆Steam 招待対応。**1v1 / 2v2 タッグ / 2v2 チーム / 2v1 巨大ボスレイド**（ボス体力 2 倍）、最大 **4 名観戦**、60Hz 追従付き**ロールバック / ディレイ**切替、**自動（P2P＋リレー）/ P2P 専用 / Steam リレー専用**経路選択、遅延 HUD を搭載。
- **スペシャル＆ギャラリー（`GALLERY`）**：歴代 5 作品の OP/特殊ムービー、メニュー復帰後も再生継続できる **248 曲ミュージックプレイヤー**、**2,000 点以上の CG・立ち絵・エンディング画廊**、**391 シーン回想**、7 言語全 2,602 件対応の**勝利台詞プレイヤー**を統合。
- **トレーニング表示拡張（`ポーズメニュー → TRAINING DISPLAY`）**：
  - **双方入力表示（`DUAL INPUT`）**：1P・2P の原作アイコン入力履歴と持続フレームを左右に同時表示。
  - **判定枠表示（`HITBOX VIEWER`）**：押し合い（白）・食らい（緑）・攻撃（赤）・投げ・相殺・飛び道具判定をリアルタイム描画。
  - **フレームメーター（`FRAME METER`）**：1P/2P の発生（`S`）・持続（`A`）・硬直（`R`）・全体（`T`）・有利差（`ADV`）をタイムライン表示。
- **サバイバル＆ジャイアントアタック（Survival / Giant Attack）**：PS2 準拠 1 ラウンド連戦（HP/回路引き継ぎ＆TOP 10 ランキング）および巨大ボス討伐スコアアタック。
- **2v2 タッグ＆2v2 チームバトル**：交代キー設定・相方 HUD・ローカルリプレイ（`v3`）；4 人同時 2v2 チーム戦は常駐キャラクターアウトライン、7 言語 496 通りチーム名、ローカルリプレイに対応。
- **エクリプス・プレイアブル巨大ボス 3 体＆歴代特典**：ローカル VS・タッグ・チームで Eclipse（`E`）および **G秋葉**・**黒G666**・**オシリスの砂** が使用可能。3 作品統合勝利台詞・19 種の特殊イントロ・6 曲ランダム選曲 BGM を収録。

---

## プレイヤー向け導入手順

プレイに Python や Visual Studio は**不要**です。

1. [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) から最新の **`MBAACC_CN_Steam.zip`** をダウンロードします。
2. ゲームを完全に終了し、Steam で右クリック → **管理 → ローカルファイルを閲覧** を開きます（`MBAA.exe` があるフォルダ）。
3. **初回導入時**：既存の別 `dinput8.dll` がある場合はフォルダ外へバックアップしてください。
4. **旧版から更新時**：古い `dinput8.dll` と `MBAACC_CN` フォルダ一式を外へ退避し、**中の `Saves` フォルダを保持してください**（`Voices`・`Replays` も同様）。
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

- **セーブ＆ログ**：`MBAACC_CN\Saves\` に保存。ログ（`MBAACC_CN\hook.log` 等）は 7 日間期限・サイズ上限付きで自動クリーンアップされます。
- **無効化・削除**：ゲーム終了後、`dinput8.dll`（必要に応じて `MBAACC_CN\` も）を取り除くだけで原版へ戻ります。

---

## 単体ローカライズ校正ツール（`MBAACC_Localization_Tool.zip`）

**ソースリポジトリや Python 環境なしに、Mod 導入済みの Steam ゲームフォルダをそのまま選んで全テキストとローカライズ画像を直接編集できる**ネイティブ Win32 GUI ツール **`MBAACC_Localization_Tool.zip`** を [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) にて別途配布しています（ソース：[`tools/text_editor/`](tools/text_editor/)）：

- **ソース不要・ゲームフォルダ自動検出＆7 言語 UI**：Mod 導入済み Steam フォルダ（または `MBAACC_CN`）を自動検出し、OS 言語に合わせて 7 言語 UI を切り替え可能。
- **全 11 モードのテキスト直接編集＆未収録文字の `.fnt` 自動パッチ**：全ストーリー・アーケード・技表・システム INI・Special カタログを並列編集でき、改行幅・VN `|` / `\u2028` / `<ルビ>`・Heroine12 `cuts`・ドラマ 60Hz 検証や UTF-8 BOM CSV 一括入出力に対応。未収録文字を入力しても `.fnt` ビットマップフォントへ自動追加し、保存時に自動バックアップ＆`manifest.json` / `active.json` 自動再署名（次回起動で即反映）・ワンクリック復元が可能です。
- **ローカライズ画像差替＆自動再署名**：透過チェッカー付き並列プレビュー、`.dds`→透過 `.png` 自動変換出力、取込時の元形式再エンコード、`manifest.json` / `active.json` の自動再署名とワンクリック原本復元に対応。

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
