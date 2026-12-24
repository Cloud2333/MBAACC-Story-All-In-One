<div align="center">

# MBAACC Story All-in-One

**Steam版『MELTY BLOOD Actress Again Current Code』向け 全ストーリー統合＆リアルタイム3言語（日本語 / English / 簡体字中国語）対応外付けパッチ**

[English](README.md) | [简体中文](README.zh-CN.md) | [日本語](README.ja.md)

</div>

> [!NOTE]
> **100% AI 個人プロジェクトについて：** 本プロジェクトはコミュニティプロジェクトではなく個人制作のプロジェクトであり、コードおよび翻訳を含め 100% AI で制作されています。AI 制作物に抵抗のある方はご遠慮ください。どうせ何もわかっていない人は「AIはゴミ」と言うだけなので、そういう人には最初からとっとと消えてもらった方が手っ取り早いため、わざわざこの注意書きを載せています。

<div align="center">

![MBAACC Story All-in-One — STORY 総合メニュー](docs/images/menu_story_hub.jpg)

</div>

---

## スクリーンショット

### オプション画面 — リアルタイム言語切替＆ボーダーレスフルスクリーン（日 / 英）
![](docs/images/options_trilang.jpg)

### 各アーケードモード別プレビュー

#### MELTY BLOOD Re-ACT アーケード
![](docs/images/arcade_react.jpg)

#### MELTY BLOOD Act Cadenza Ver.B アーケード
![](docs/images/arcade_mbac.jpg)

#### Actress Again ボスラッシュ（日 / 英）
![](docs/images/arcade_boss_rush.jpg)

### ストーリー＆エクストラモード

#### MELTY BLOOD 無印ビジュアルノベル（日 / 英）
![](docs/images/story_vn.jpg)

#### ドラマCD（日 / 英）
![](docs/images/story_drama.jpg)

#### 路地裏ラジオ（日 / 英）
![](docs/images/story_radio.jpg)

#### Heroine12『路地裏さつき ヒロイン十二宮編』（日 / 英）
![](docs/images/story_heroine12.jpg)

### 3言語ローカライズ CG・タイトルカード比較（日 / 英 / 簡体字中国語）

#### 無印 VN — ローカライズ背景テキスト＆チャプターカード
![](docs/images/cg_vn_localized.jpg)

#### Heroine12 — ローカライズキャラクターCG＆エンドカード
![](docs/images/cg_heroine12_localized.jpg)

---

## プロジェクト概要

**MBAACC Story All-in-One** は、Steam版『*MELTY BLOOD Actress Again Current Code*（MBAACC）』向けの 32bit x86 `dinput8.dll` プロキシおよび3言語対応ストーリー統合拡張パッチです。

Steam オリジナルの実行ファイル（`MBAA.exe`）や `.p` アーカイブには一切手を加えず、外部ディレクトリからの動的ルーティングによって **『MELTY BLOOD』シリーズの歴代ストーリー体験をすべて MBAACC の「STORY」メニュー内に集約** します。無印『MELTY BLOOD』ビジュアルノベル、*Re-ACT*、*Act Cadenza Ver.B*、*Actress Again* ボスラッシュ、MBAACC 原作アーケード、公式ドラマCD＆『路地裏ラジオ』映像放送、そして『路地裏さつき ヒロイン十二宮編』まで、**再起動なしのリアルタイム日本語 / 英語 / 簡体字中国語切り替え** および **ボーダーレスフルスクリーン** 付きでプレイ可能です。

> **ランタイムフォルダ名について**：既存の導入環境やセーブデータ（`MBAACC_CN/Saves/`）との互換性を保つため、ゲーム内の実行ディレクトリ名は引き続き `MBAACC_CN/` を使用します。

---

## 収録コンテンツと主な機能

### 1. リアルタイム3言語切り替え & 表示機能強化
- **再起動不要の言語切り替え（JP / EN / ZH）**：メインメニューの「OPTIONS → SELECT LANGUAGE」から `JAPANESE` / `ENGLISH` / `简体中文` を即座に切り替え可能。設定は `System\_App.ini` の `[System]` セクション（`Language=0` 日本語、`1` 英語、`2` 簡体字中国語、初回起動時デフォルトは簡体字中国語）に保存されます。
- **ボーダーレスフルスクリーン**：「OPTIONS → DISPLAY MODE」で `BORDERLESS` を選んで `CHANGE SCREEN` を実行、または `Alt+Enter` でウィンドウ表示と前回のフルスクリーン表示を切り替えられます（`Borderless=1/0`）。
- **原作リソースの忠実な保持**：原作日本語ボイスはすべてそのまま維持。日本語および英語の MBAACC 原作ストーリー・メニューロゴ・OP 映像・コマンド表は Steam 原版を原則そのまま透過します（英語版は原版の構文・溢れ不具合がある `f_ciel_win.txt` と `riesex_win.txt:WIN:36` の 2 箇所のみ技術修正）。

### 2. 「STORY」メニュー全 7 モード + 統合「VS」勝利台詞
1. **MELTY BLOOD（無印本編＆Re-ACT ビジュアルノベル）**
   - 全 59 章・6,728 到達可能ノードを完全収録。選択肢分岐、バッドエンド 20 種、エンディング 8 種、さらに MBAACC ネイティブ対戦へシームレスに移行する全 29 戦（勝敗・中断 87 分岐）を統合。
   - 手動セーブ 20 スロット＋オートセーブ 2 スロット（戦闘前 / 選択肢前）、セーブ横断既読スキップ、バックログ、オート進行、3言語チャプター／ロケーションカード、キーボード＆ゲームパッド完全対応。
2. **MELTY BLOOD Re-ACT アーケード**
   - 全 19 ルート（3言語バトルスクリプト 131 本）および同期 3言語字幕付きのボイス入りエンディング全 18 種を収録。
3. **MELTY BLOOD Act Cadenza Ver.B アーケード**
   - 全 26 ルート（3言語バトルスクリプト 128 本）、EX ボスキャラクター（`damien`、`g_chaos`）、追加バリエーションステージ 17 種、原作 BGM・OP ムービーを収録。
4. **Actress Again ボスラッシュ（Boss Rush）**
   - 全 2 ルート / 8 連戦のボスラッシュモード。3言語会話スクリプト、復元されたボイス付き会話ページ、ローカライズ名札、音量正規化済み BGM/SE を収録。
5. **MBAACC オリジナルアーケード**
   - 日本語・英語は Steam 原作テキストを尊重しつつ、簡体字中国語には複数回のクロスチェックを経た校訂訳と拡張 Noto Sans SC ビットマップフォント（`font.fnt` / `fontl.fnt` / `fonts.fnt` / `grp/fontex00.dds`）を適用。
6. **ドラマCD ＆『路地裏ラジオ』（Back-Alley Radio）**
   - 公式ドラマCD 2 作品（『Ladies in the Dark』全 9 話、『ピラミッドの夜』全 10 話）＋ HD ソース由来の 640×360 30fps『路地裏ラジオ』映像放送 2 回分を 3言語字幕＆コメント付きで収録。
   - 操作：`↑`/`↓` でチャプター切替、`←` で再生中トラックを頭出し、`Enter` / `Esc` / `START` / 決定・キャンセルでポーズメニューを開閉（※MP4 再生には Windows メディア機能パックが必要です）。
7. **Heroine12『路地裏さつき ヒロイン十二宮編』**
   - 全 13 話を C++17 / D3D9 ネイティブ実装で移植。3言語テキスト、ローカライズ済みイラスト＆話数タイトルカード、RPG 風バトル（198 ルート検証済み）、予告字幕、バックログ、ポーズメニュー、十二宮クリアセーブを搭載。
- **統合 VS 勝利台詞**：MBAACC・MBAC Ver.B・Re-ACT の勝利台詞を統合した全 42 テーブル（各言語 1,474 行）を現在の言語設定に応じて自動切替。

---

## プレイヤー向け導入手順（完成済みリリース版）

プレイに Python や Visual Studio は**不要**です。

1. [GitHub Releases](https://github.com/Cloud2333/MBAACC-Story-All-In-One/releases) から最新の **`MBAACC_CN_Steam.zip`** をダウンロードします。
2. ゲームを完全に終了し、Steam ライブラリで『MELTY BLOOD Actress Again Current Code』を右クリック → **管理 → ローカルファイルを閲覧** を開きます（`MBAA.exe` があるフォルダ）。
3. **初回導入時**：既に別の `dinput8.dll` がある場合は、ゲームフォルダ外へバックアップしてください（同名 DLL の併用はできません）。
4. **旧版からのアップデート時**：古い `dinput8.dll` と古い `MBAACC_CN` フォルダ一式をゲームフォルダ外へバックアップしてください（**中の `Saves` フォルダを必ず保持してください**）。
5. `MBAACC_CN_Steam.zip` を `MBAA.exe` と同じ階層に直接展開します。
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
6. アップデートの場合は起動前に、バックアップした `Saves` フォルダを `MBAACC_CN\Saves` に戻してください（旧版の `packs` / `extra` / `vn_ingame` / 古い `active.json` のコピーは不要です）。
7. Steam から通常通りゲームを起動してください。

- **セーブデータとログ**：ビジュアルノベルや Heroine12 等の進行度・既読記録・ED 解放状況は `MBAACC_CN\Saves\` に保存されます。動作ログは `MBAACC_CN\hook.log` に出力されます。
- **無効化・アンインストール**：ゲーム終了後、`dinput8.dll` を取り除くだけで完全に Steam 原版へ戻せます（必要に応じて `Saves` をバックアップした上で `MBAACC_CN\` を削除してください）。Steam のオリジナル 11 ファイルは一切変更されません。

---

## アーキテクチャとリポジトリ構成（開発者向け）

本リポジトリには、C++17 ランタイムソースコード、3言語テキスト／翻訳ソース、Python v2 ビルドパイプラインおよびオフライン検証スイート一式が含まれています。

> **著作権・素材に関する注意**：著作権保護のため、本 Git リポジトリには市販ゲームの元データ（Steam MBAACC の `.p` アーカイブ、無印／Re-ACT のディスクイメージ、TMFools2013 の元サイト素材等）および大容量リリース ZIP は含まれていません。ローカルでフルリビルドを行う場合は、各自で正規購入したゲーム素材をご準備ください。

```text
├── build.cmd                    # v2 リリース統合アセンブラ＋x86 MSVC dinput8.dll ビルド
├── coverage.json                # 凍結済み中国語ビットマップフォント対応表メタデータ
├── docs/                        # マルチランゲージ設計ドキュメント
├── source/
│   ├── runtime/                 # x86 C++17 DirectInput8 プロキシ＆ネイティブプレイヤー群
│   │   ├── hook.cpp             # コアフックテーブル・PE 署名検証・エントリポイント
│   │   ├── runtime_*.h          # モジュール分割ヘッダ（crash / display / drama / heroine12 / locale / vn）
│   │   ├── i18n/                # カタログ・CNG SHA-256 検証・VFS オーバーレイ・GDI/D3DX9/設定ブリッジ
│   │   ├── drama_*.h            # ドラマCD＆Media Foundation MP4 ラジオプレイヤー
│   │   ├── heroine12_*.h        # Heroine12 スクリプト VM・OGG ミキサー・D3D9 レンダラ
│   │   └── boss_rush.h / edition_ui.h / dinput8.def
│   ├── patch/                   # v2 アセンブラ・カタログ定義・FilePac・フォント／スクリプト処理ライブラリ
│   ├── content/{jpn,eng,zh}/    # 3言語翻訳・UI・VN・旧作アーケード・Heroine12 コンテンツソース
│   ├── data/                    # 共通訳語表・テンプレート・設定考証・技術修正テーブル
│   ├── drama/                   # 3言語ドラマCD／ラジオ字幕メタデータ
│   └── fonts/                   # ビルド用オープンソース／商用利用可能フリーフォント
├── vn_ingame/
│   ├── runtime/                 # 共通 D3D9/GDI+/Vorbis 層（player_common.h）＆無印 VN エンジン
│   ├── third_party/             # nlohmann/json（MIT）・stb_vorbis（Public Domain / MIT）
│   ├── data/ & research/        # Re-ACT 訳文表・解析スクリプト・オフライン再生テスト
│   └── README.md                # ビジュアルノベル詳細仕様・スクリプト形式ドキュメント
└── tools/
    ├── package_release.py       # 配布用 ZIP パッケージャ（PE32 検証・全展開 CRC/SHA-256 照合付き）
    ├── builders/                # 署名ピン留め 6 ステージビルダー（base_ui / vn_v2 / legacy / boss / drama / h12）
    ├── checks/                  # オフライン Python チェッカー＋Win32 x86 C++17 D3D9 ネイティブ検証 5 種
    └── authoring/               # ローカル校正・オーサリング補助ツール
```

### ランタイムマニフェスト（Schema 2 / ABI 1）
- `MBAACC_CN/active.json` が不変リビジョン `MBAACC_CN/releases/<rev>/manifest.json` をアトミックに参照します。
- 起動時に `dinput8.dll` が Windows CNG の SHA-256 で Steam 原版 11 ファイルとリリース整合性を検証し、`(mode, lang)` に応じて `{common, jpn, eng, zh}` へ動的ルーティングします。

---

## ビルドとオフライン検証手順

### 動作要件
- Windows（x86 ビルド対象）、Visual Studio 2022/2026 x86 MSVC ツールチェーン（`build.cmd` が `vswhere.exe` で自動検出）
- Python 3.10 以上（`Pillow`、`numpy`、`opencv-python`、`soundfile`、`scipy`、`pyloudnorm`、`pefile`、`imageio-ffmpeg`）
- ローカルの Steam 版 MBAACC ディレクトリおよび `.build/work/` 配下の 6 ステージ成果物

### 6 ステージビルダー（`STAGE_PINS`）
1. `base_ui`：`python -B source/patch/trilang_base_ui.py`
2. `vn_v2`：`python -B tools/builders/build_vn_trilang.py`
3. `legacy_arcades_v2`：`python -B source/patch/trilang_legacy_arcades.py`
4. `boss_rush`：`python -B tools/builders/prepare_boss_rush.py --v2-output`
5. `drama_v2`：`python -B tools/builders/build_drama.py --v2-output`
6. `heroine12_v2`：`python -B tools/builders/build_heroine12.py --v2-output`

### `dinput8.dll` 単体ビルド（`git clone` のみで即ビルド可能）
本リポジトリにはビルドに必要な生成ヘッダ `.build/work/base_ui/trilang_tables.inc` が同梱されているため、Python や原版素材なしで Visual Studio x86 MSVC のみから直接 `bin\dinput8.dll` をビルドできます：

```bat
build.cmd --dll-only
```

### メインビルド・パッケージング・読み取り専用検証
```bat
:: ステージ成果物を統合し bin\dinput8.dll をビルド（Steam ディレクトリには一切書き込みません）
build.cmd --game "<Steam ゲームフォルダ>"
build.cmd --prune-old-revs --game "<Steam ゲームフォルダ>"

:: 読み取り専用チェック（マニフェスト・6 ステージピン・Steam 原版 11 ファイル）
build.cmd --verify-only --game "<Steam ゲームフォルダ>"

:: 配布用 ZIP の生成（既定出力: release\MBAACC_CN_Steam.zip）
python -B tools/package_release.py --staged --game "<Steam ゲームフォルダ>"
python -B tools/package_release.py --staged --dry-run --game "<Steam ゲームフォルダ>"

:: オフライン回帰テストおよび各種チェッカー
python -B tools/checks/offline_regression.py --staged --game "<Steam ゲームフォルダ>"
python -B tools/checks/check_base_ui_trilang.py --strict-runtime --steam "<Steam ゲームフォルダ>"
python -B tools/checks/check_boss_trilang.py --game "<Steam ゲームフォルダ>"
python -B tools/checks/check_legacy_arcades_trilang.py --game "<Steam ゲームフォルダ>"
python -B tools/checks/check_v2_catalog.py
python -B tools/checks/check_heroine12_release_text.py
python -B tools/checks/audit_heroine12_glossary.py
```

また、5 種類の Win32 x86 C++17 D3D9 ネイティブ検証プログラム（`check_text_native.cpp`、`check_options_native.cpp`、`check_drama_native.cpp`、`check_heroine12_native.cpp`、`vn_ingame/offline_check.cpp`）により、言語ホットスワップ、D3D9 Reset 復帰、Heroine12 全 13 話・無印 VN 全 59 章・ドラマ 63 トラックのオフスクリーン描画および入力デバウンスを検証できます。

---

## クレジット・免責事項

- 『*MELTY BLOOD*』および『月姫』に関するキャラクター・シナリオ・グラフィック・音声・楽曲の著作権はすべて **TYPE-MOON / フランスパン / エコールソフトウェア / 渡辺製作所** に帰属します。本プロジェクトは非公式のファンメイド多言語化・ストーリー統合パッチです。必ず正規の Steam 版をご購入のうえご利用ください。
- **サードパーティ製オープンソース・フォント**：
  - [nlohmann/json](https://github.com/nlohmann/json)（MIT License）
  - [stb_vorbis](https://github.com/nothings/stb)（Public Domain / MIT License）
  - [LXGW WenKai GB Lite](source/fonts/LXGWWenKaiGBLite-OFL.txt)（SIL Open Font License 1.1）
  - Noto Sans SC / Noto Serif SC（SIL Open Font License 1.1）、YouSheBiaoTiHei（個人・商用利用無料）
