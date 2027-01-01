#pragma once

#include <cstdint>
#include <string_view>
#include "state.h"

namespace team {

struct TeamComboName {
    const char* jpn;
    const char* eng;
    const char* zh;
    const char* kor;
    const char* rus;
    const char* fra;
    const char* spa;
    bool classicMbac; // The Japanese name comes from MBAC Ver.B for Windows.
};

inline constexpr std::uint32_t kTeamSoloCount = kRosterCount;
inline constexpr std::uint32_t kTeamComboPairCount = kTeamSoloCount * (kTeamSoloCount + 1u) / 2u;
static_assert(kTeamSoloCount == 31 && kTeamComboPairCount == 496);

namespace team_names_detail {

// Upper triangle, including mirrors. Pair comments use AACC IDs.
// The 253 classic labels come from MBAC Ver.B PC 00.p (TAGNAMExx_yy.EX3).
// Kouma is 24 there and 28 here. Sort the original IDs again before matching filenames.
// Japanese transcription preserves the long titles that MBAC condensed into 256 x 16.
// Strings are packed per language into flat constexpr pools to stay well below COFF section limits.
inline constexpr char kPoolJpn[] =
    "アトラスの錬金術師\000" // 00+00
    "真祖と錬金術師\000" // 00+01
    "ノーライフ・ノーブラッド\000" // 00+02
    "お嬢様と錬金術師\000" // 00+03
    "キャラ的には被っています。\000" // 00+05
    "遠野家地下の二大博士\000" // 00+06
    "真夏の夜の夢\000" // 00+07
    "エジプティアン・チャイニーキック\000" // 00+08
    "コード：ウロボロス\000" // 00+09
    "貪欲と暴食\000" // 00+10
    "祟りの夜\000" // 00+11
    "ウイルス＆クランケ\000" // 00+12
    "強気なお嬢様と錬金術師\000" // 00+13
    "科学的にありえません\000" // 00+14
    "暗殺者と錬金術師\000" // 00+15
    "錬金術と巨大化の誤算\000" // 00+16
    "元祖　路地裏同盟\000" // 00+17
    "夢魔と錬金術師\000" // 00+18
    "アトラスの銃と聖典\000" // 00+19
    "生物学的にありえません\000" // 00+20
    "クライン・マギス\000" // 00+22
    "第二次　路地裏同盟\000" // 00+23
    "もはや銀河的にありえません\000" // 00+25
    "アトラス兵器超えの黒猫ロボ\000" // 00+27
    "沈黙の共闘者\000" // 00+28
    "学院対抗頭脳戦\000" // 00+29
    "路地裏同盟\000" // 00+30
    "蛇と演算式\000" // 00+31
    "演算の果てに辿り着いた自分\000" // 00+32
    "エーテライトと直死\000" // 00+33
    "アトラスと星の魂\000" // 00+51
    "真祖の姫君\000" // 01+01
    "女の友情・メガトンパンチ\000" // 01+02
    "お嬢様とお姫様\000" // 01+03
    "メイドと姫君\000" // 01+05
    "面白ければなんだっていいのです！コンビ\000" // 01+06
    "ムーンライト・ラバーズ\000" // 01+07
    "お師匠さまはお天気ヴァンプ\000" // 01+08
    "千年の徒労\000" // 01+09
    "真祖と混沌\000" // 01+10
    "ゴールド＆パープル・ヴァンプ\000" // 01+11
    "千年城の姫君たち\000" // 01+12
    "血の令嬢と吸血姫\000" // 01+13
    "吸血ロボメカヒスイ\000" // 01+14
    "ウォーキング・デッド・マン\000" // 01+15
    "特大ヒロイン対決！？\000" // 01+16
    "真・猫と鼠チーム\000" // 01+17
    "元祖・ネコさんチーム\000" // 01+18
    "姫君と吸血鬼狩り\000" // 01+19
    "超しんげったん月姫\000" // 01+20
    "デュエル・オブ・トップ\000" // 01+22
    "味方で噛みあうネコさんチーム\000" // 01+23
    "禁煙しなさいよそこのネコ\000" // 01+25
    "真祖と銀河破壊級スーパー猫ロボ\000" // 01+27
    "２００１万パワーズ\000" // 01+28
    "お姫様の学校見学\000" // 01+29
    "白き姫と盾の騎士\000" // 01+30
    "真祖と死徒の因縁\000" // 01+31
    "滅びの賢者の石と真祖の王族\000" // 01+32
    "姫君と境界の少女\000" // 01+33
    "白と赤の真祖\000" // 01+51
    "埋葬の代行者\000" // 02+02
    "峰より華麗\000" // 02+03
    "シュート！シュート！シュート！\000" // 02+05
    "カレーを巡る闘争\000" // 02+06
    "おそろい眼鏡\000" // 02+07
    "カレーはまだ食べられません\000" // 02+08
    "ブラッドロード・クルセイド\000" // 02+09
    "混沌と代行者\000" // 02+10
    "ブラッドロード・レコンキスタ\000" // 02+11
    "黒と白の処刑人\000" // 02+12
    "三咲町の夜を守る会\000" // 02+13
    "メカとカレー\000" // 02+14
    "ムーンナイトライナー\000" // 02+15
    "巨大令嬢とカレーの先輩\000" // 02+16
    "鷲と鼠チーム\000" // 02+17
    "汝、誘惑するコトなかれ\000" // 02+18
    "第七聖典完全解放\000" // 02+19
    "教えて！知得留先生\000" // 02+20
    "年上お姉さんズ／トップ・オブ・シューター\000" // 02+22
    "夢のカレーケーキショウ\000" // 02+23
    "教えろ！ネコカオス教授\000" // 02+25
    "埋葬機関・謎の巨大猫兵器回収\000" // 02+27
    "鬼と弓\000" // 02+28
    "放課後のカレー同好会\000" // 02+29
    "代行者と盾の騎士\000" // 02+30
    "転生者と代行者\000" // 02+31
    "聖堂教会・異端の賢者の石封印班\000" // 02+32
    "黒鍵と白刃\000" // 02+33
    "埋葬機関と星の姫\000" // 02+51
    "遠野家当主でよろしくて？\000" // 03+03
    "主と使用人（正しい力関係）\000" // 03+05
    "主と使用人（微妙な力関係）\000" // 03+06
    "色々あるけど仲良し兄妹\000" // 03+07
    "レッド・テンション・シスターズ！\000" // 03+08
    "悪夢のジゼル\000" // 03+09
    "暴食と抑圧\000" // 03+10
    "血を吸うお嬢さんたち\000" // 03+11
    "魔王とお嬢様\000" // 03+12
    "反転衝動\000" // 03+13
    "命令系統大混乱\000" // 03+14
    "…たまにならこういうのもいいんですけど\000" // 03+15
    "見たくなかったもう一人の私\000" // 03+16
    "使用人としてなら許してあげます\000" // 03+17
    "当主と飼い猫\000" // 03+18
    "檻髪と聖典\000" // 03+19
    "相容れぬものたち\000" // 03+20
    "お嬢様と魔法使い\000" // 03+22
    "お嬢様倶楽部・性格編\000" // 03+23
    "すごく相容れぬものたち\000" // 03+25
    "当主も呆れる悪の猫要塞\000" // 03+27
    "鬼の末裔\000" // 03+28
    "浅上女学院\000" // 03+29
    "週に一度のお手合わせ\000" // 03+30
    "遠野家の因縁\000" // 03+31
    "掠奪の赤と記憶を積む砂\000" // 03+32
    "遠野と両儀の跡取り\000" // 03+33
    "当主と姫君の晩餐会\000" // 03+51
    "お屋敷の使用人\000" // 05+05
    "翡翠＆琥珀\000" // 05+06
    "貴方が私のご主人様\000" // 05+07
    "鉄拳娘と鉄のカーテン\000" // 05+08
    "タタリの国のアリス\000" // 05+09
    "ダンディとメイドさん\000" // 05+10
    "タタリなシオンとメイドボイルドワンダーランド\000" // 05+11
    "魔王の国のアリス\000" // 05+12
    "おてんば当主を巡る冒険\000" // 05+13
    "どっちが本物？\000" // 05+14
    "遠野邸殺人事件\000" // 05+15
    "秋葉様、お屋敷が壊れます\000" // 05+16
    "引っ込み思案ガールズ\000" // 05+17
    "無口な同居人\000" // 05+18
    "お掃除と浄化\000" // 05+19
    "怖くない怖くない\000" // 05+20
    "メイリッシュ・ウィザーズ\000" // 05+22
    "梅ケーキだけは許せないのよ\000" // 05+23
    "タバコはお体によくありません\000" // 05+25
    "無表情メイドと不死身の鋼鉄猫\000" // 05+27
    "無口な人たち\000" // 05+28
    "お嬢様、お迎えです\000" // 05+29
    "お屋敷の護衛は万全\000" // 05+30
    "蛇はお断りです\000" // 05+31
    "静寂の給仕と永遠の砂時計\000" // 05+32
    "お料理は式さんにお任せ\000" // 05+33
    "千年城のメイドさん\000" // 05+51
    "割烹着の悪魔\000" // 06+06
    "注射は勘弁して下さい\000" // 06+07
    "こはくはすごい\000" // 06+08
    "脚本家と迷監督\000" // 06+09
    "策士と混沌\000" // 06+10
    "世界転覆委員会\000" // 06+11
    "悪魔使いコハクッチ\000" // 06+12
    "絶対騙されてる\000" // 06+13
    "琥珀脅威のテクノロジー\000" // 06+14
    "主と使用人（悪魔が敗北する日）\000" // 06+15
    "第四のスタイル・琥珀の仕業\000" // 06+16
    "新たな手駒ができました\000" // 06+17
    "厨房の仲良しコンビ\000" // 06+18
    "七つ道具と第七聖典\000" // 06+19
    "このコンビは解消です！\000" // 06+20
    "デビルズ・スマイル・フィクサーズ\000" // 06+22
    "ひそかにライバル\000" // 06+23
    "おい割烹着、オレのタバコに火をつけな\000" // 06+25
    "琥珀さん、それ改造しすぎです！\000" // 06+27
    "向日葵と獅子\000" // 06+28
    "お弁当は実験中\000" // 06+29
    "その盾、改造しません？\000" // 06+30
    "不老不死のお薬です\000" // 06+31
    "薬師の微笑みと黄金の錬金砂\000" // 06+32
    "竹箒と日本刀\000" // 06+33
    "千年城お掃除大作戦\000" // 06+51
    "月を穿つ\000" // 07+07
    "とつげきチャイナパラダイス\000" // 07+08
    "ルール・マーダー\000" // 07+09
    "混沌を御するもの\000" // 07+10
    "ごちそうは目の前です\000" // 07+11
    "アポトーシス・オーバードライブ\000" // 07+12
    "兄ガミと鬼妹\000" // 07+13
    "ドリル、ビームはみんなのロマン\000" // 07+14
    "七つの夜の月\000" // 07+15
    "兄さん、覚悟はよろしいですね？\000" // 07+16
    "片思い・ゼロ距離続行中\000" // 07+17
    "ビューティフル・デイ・ドリーム\000" // 07+18
    "先輩、重くないですか\000" // 07+19
    "おいメガネ、猫缶をナイフで切れ\000" // 07+20
    "正義の味方株式会社（社長と秘書）\000" // 07+22
    "ホワイト・スノウ・シンデレラ\000" // 07+23
    "６６６分割\000" // 07+25
    "直死の魔眼 vs 不死身666\000" // 07+27
    "水月鮮影\000" // 07+28
    "兄さん、寄り道禁止です\000" // 07+29
    "ナイフと弦盾\000" // 07+30
    "直死と転生\000" // 07+31
    "死の線と滅びを計算する砂\000" // 07+32
    "二つの直死\000" // 07+33
    "月を殺した少年と姫君\000" // 07+51
    "突撃チャイナガール\000" // 08+08
    "監督、次はエコールものですか？\000" // 08+09
    "大熊猫のいない動物園\000" // 08+10
    "チャイニーズマーケット・スーパーガール\000" // 08+11
    "パワーパフ・ガール＆レディ\000" // 08+12
    "鬼妹と突撃妹\000" // 08+13
    "都古ちゃん木人拳\000" // 08+14
    "パンダへの長い道\000" // 08+15
    "極小拳士と巨大お姉様\000" // 08+16
    "従兄妹とクラスメート\000" // 08+17
    "少女と黒猫\000" // 08+18
    "八極拳と第七聖典\000" // 08+19
    "しゅくめいのライバル\000" // 08+20
    "魔術と拳法をあわせたまったく新しいコンビ\000" // 08+22
    "少女と白猫\000" // 08+23
    "こんとんのライバル\000" // 08+25
    "八極拳で殴るスーパー猫ロボ\000" // 08+27
    "修験道とか拳法とか\000" // 08+28
    "兄争奪戦、再び！\000" // 08+29
    "盾を貸して、お姉ちゃん\000" // 08+30
    "八極拳対雷撃\000" // 08+31
    "砂の巨人へ挑むちびっこ拳士\000" // 08+32
    "素手でも強いよ！\000" // 08+33
    "お姫さまと拳法少女\000" // 08+51
    "ナイト・オン・ザ・ブラッドライアー\000" // 09+09
    "エルダータイトル\000" // 09+10
    "冥界の砂、虚言の王\000" // 09+11
    "エンド・グラン・ギニョール\000" // 09+12
    "ブラックシネマ・メタサディズム\000" // 09+13
    "キルボット・ホラーショウ\000" // 09+14
    "シャドウエンタ・カトリシズム\000" // 09+15
    "悪夢の巨大劇場\000" // 09+16
    "監督と新人\000" // 09+17
    "悪夢と夢魔\000" // 09+18
    "噂を穿つ聖槌\000" // 09+19
    "まさに悪夢\000" // 09+20
    "ブレイカー＆ディーラー\000" // 09+22
    "タタリの残滓\000" // 09+23
    "もっと悪夢\000" // 09+25
    "タタリが生んだ最凶ギャグ兵器\000" // 09+27
    "無音劇団\000" // 09+28
    "女学院の七不思議\000" // 09+29
    "三年前の決着を\000" // 09+30
    "タタリと転生の蛇\000" // 09+31
    "悪夢を継承せし黄金の砂\000" // 09+32
    "終幕を視る眼\000" // 09+33
    "朱い月、最後の幕\000" // 09+51
    "混沌の獣\000" // 10+10
    "タタリと混沌\000" // 10+11
    "魔王と非常食\000" // 10+12
    "ブラッド・ジャンク・ドリンカー\000" // 10+13
    "その発想（メカ）はなかったわ\000" // 10+14
    "キリング・サーカス\000" // 10+15
    "六百六十六の獣と巨大当主\000" // 10+16
    "大先輩と新参者\000" // 10+17
    "夢魔と混沌\000" // 10+18
    "六百六十六と第七\000" // 10+19
    "６６７匹目のお友だち\000" // 10+20
    "コスモス＆カオス\000" // 10+22
    "おじさまとロリータ\000" // 10+23
    "もうつかれたよネコラッシュ\000" // 10+25
    "本家カオスと鋼鉄の666\000" // 10+27
    "鬼と獣\000" // 10+28
    "女学院に動物園が来た\000" // 10+29
    "獣の群れと聖盾\000" // 10+30
    "混沌とアカシャの蛇\000" // 10+31
    "混沌の獣群と秩序の演算砂\000" // 10+32
    "六百六十六の死の線\000" // 10+33
    "星の姫と混沌の獣\000" // 10+51
    "タタリの後継者\000" // 11+11
    "デザートノイズ・ロストワールド\000" // 11+12
    "血の暴走\000" // 11+13
    "…これ、ホントはタタリと関係ないでしょう？\000" // 11+14
    "殺人貴と吸血鬼\000" // 11+15
    "暴走せし紅と黒の衝動\000" // 11+16
    "吸血鬼化進行中\000" // 11+17
    "クライン・バッドドリーム\000" // 11+18
    "吸血鬼に杭を\000" // 11+19
    "猫ではなくネコという生き物なのです\000" // 11+20
    "タタリと魔法使い\000" // 11+22
    "ミクロワールド・デザイナーズ\000" // 11+23
    "…ヒッチ○ックにあやまりなさい\000" // 11+25
    "吸血鬼と宇宙級ネコ型決戦兵器\000" // 11+27
    "鬼と吸血鬼\000" // 11+28
    "制服に血は禁物\000" // 11+29
    "それでも君を守る\000" // 11+30
    "血に潜む蛇\000" // 11+31
    "吸血衝動とヘルメスの終着点\000" // 11+32
    "渇きの終わり\000" // 11+33
    "朱い月と血の渇き\000" // 11+51
    "堕ちた真祖\000" // 12+12
    "トゥ・ファナティック・エンプレス\000" // 12+13
    "魔王新軍・メカノイド\000" // 12+14
    "ドゥームズ・デイ\000" // 12+15
    "理性を捨てた二大暴君\000" // 12+16
    "Ｖ・Ｖ・Ｖ\000" // 12+17
    "魔王と夢魔\000" // 12+18
    "暴走真祖討伐令\000" // 12+19
    "それは猫属性をなくし、それはネコではない\000" // 12+20
    "魔王と魔法使い\000" // 12+22
    "堕ちた精霊たち\000" // 12+23
    "これは魔王軍一番の小物！\000" // 12+25
    "朱い月と666回滅ぶ世界\000" // 12+27
    "鬼と魔王\000" // 12+28
    "校則違反の吸血姫\000" // 12+29
    "爪を受ける聖盾\000" // 12+30
    "血の契り、千年の呪い\000" // 12+31
    "狂気の姫と人類を収める砂\000" // 12+32
    "暴走を断つ刃\000" // 12+33
    "朱い月の二つの顔\000" // 12+51
    "赤主の権現\000" // 13+13
    "…一体いくらなのかしら…？\000" // 13+14
    "反転兄妹\000" // 13+15
    "紅赤朱・超巨大化バージョン\000" // 13+16
    "さっちん、決死のライバル宣言\000" // 13+17
    "化けネコ仲間？\000" // 13+18
    "赤主と黒き聖槌\000" // 13+19
    "真・化けネコ仲間\000" // 13+20
    "……なんか似てない？\000" // 13+22
    "お嬢様倶楽部・ツンデレ編\000" // 13+23
    "だからタバコはやめなさい\000" // 13+25
    "炎の髪とロケット猫パンチ\000" // 13+27
    "紅赤朱\000" // 13+28
    "赤い髪は校則違反？\000" // 13+29
    "赤い髪と弦盾\000" // 13+30
    "遠野に宿る二つの業\000" // 13+31
    "紅蓮の反転と灰燼の砂塵\000" // 13+32
    "反転の果て、境界の先\000" // 13+33
    "紅赤朱と朱い月\000" // 13+51
    "Ｍ×Ｍ×Ｍ×Ｍ\000" // 14+14
    "メカ的には同じご奉仕対象です\000" // 14+15
    "対怪獣用メイドロボ出撃\000" // 14+16
    "ハイパーアーム・グラップラーズ\000" // 14+17
    "長台詞は苦手です\000" // 14+18
    "重武装メイド計画\000" // 14+19
    "ネコとメカメイド\000" // 14+20
    "アイアンメイデン・アフターバーナー\000" // 14+22
    "電子メイドは白猫の夢を見るか\000" // 14+23
    "もう誰も分からない\000" // 14+25
    "夢のロボット大戦（猫入り）\000" // 14+27
    "続・無口な人たち\000" // 14+28
    "通学用メカヒスイ\000" // 14+29
    "装甲と聖盾\000" // 14+30
    "充電は雷でお願いします\000" // 14+31
    "電子演算対決・ヘルメス vs メカ\000" // 14+32
    "機械にも死はある\000" // 14+33
    "千年保証付きです\000" // 14+51
    "殺人貴\000" // 15+15
    "切り刻めぬ巨大なる妹\000" // 15+16
    "九十九折る月下の惨劇\000" // 15+17
    "夢魔と暗殺者\000" // 15+18
    "七夜と第七聖典\000" // 15+19
    "あれ、十八分割しちまった…？\000" // 15+20
    "正義の味方株式会社（社長と汚れ役）\000" // 15+22
    "アンバランス・ウイーピ・ハッピー？\000" // 15+23
    "…ヤニの匂いは消してほしい\000" // 15+25
    "極死・七夜すら跳ね返す装甲\000" // 15+27
    "レッド・ライオン\000" // 15+28
    "夜の校舎にご用心\000" // 15+29
    "暗殺者と守護騎士\000" // 15+30
    "蛇を狩る蜘蛛\000" // 15+31
    "夢の暗殺者と世界を終わらせる砂\000" // 15+32
    "七夜と両儀の刃\000" // 15+33
    "月下の暗殺者と姫\000" // 15+51
    "ダブル巨大秋葉・遠野邸崩壊\000" // 16+16
    "さっちんが見上げる遠野の巨影\000" // 16+17
    "黒猫と天井を突く令嬢\000" // 16+18
    "第七聖典・対巨大目標仕様\000" // 16+19
    "ギャグ時空の巨大被害者\000" // 16+20
    "第五魔法と巨大当主ビーム\000" // 16+22
    "夢魔が笑う巨大化の悲劇\000" // 16+23
    "ボスラッシュ最終審査組\000" // 16+25
    "巨大令嬢 × 巨大黒猫ロボ大決戦\000" // 16+27
    "遠野と軋間・巨躯の激突\000" // 16+28
    "制服サイズオーバー（特大）\000" // 16+29
    "盾でも受け切れぬ平手打ち\000" // 16+30
    "転生の蛇も驚く巨大紅蓮\000" // 16+31
    "AA二大巨頭・紅蓮と黄金の砂\000" // 16+32
    "巨大でも死の線はある\000" // 16+33
    "星を統べる姫と館を壊す妹\000" // 16+51
    "薄幸吸血少女\000" // 17+17
    "夜を走るふたり\000" // 17+18
    "見逃して、シエル先輩！\000" // 17+19
    "げっちゃ２\000" // 17+20
    "新米吸血鬼、怒られる\000" // 17+22
    "第三次　路地裏同盟\000" // 17+23
    "カオスなデジャヴュ\000" // 17+25
    "路地裏同盟・謎の巨大助っ人\000" // 17+27
    "敵・即・極！\000" // 17+28
    "放課後の恋敵\000" // 17+29
    "路地裏の盾と牙\000" // 17+30
    "死徒の新米と大先輩\000" // 17+31
    "枯渇庭園と希望を封じる砂\000" // 17+32
    "枯渇庭園と空の境界\000" // 17+33
    "路地裏から千年城へ\000" // 17+51
    "黒い夢魔\000" // 18+18
    "カレーの夢を見る黒猫\000" // 18+19
    "黒猫とどちらでもないネコ\000" // 18+20
    "夢魔と魔法使い\000" // 18+22
    "白と黒のロンド\000" // 18+23
    "地獄ヶ腹の悪夢\000" // 18+25
    "ちいさな黒猫とでっかい黒猫ロボ\000" // 18+27
    "鬼神と夢魔\000" // 18+28
    "黒猫を鞄に隠して\000" // 18+29
    "子守唄は弦の音\000" // 18+30
    "転生者の見る夢\000" // 18+31
    "夢の使い魔と記憶の砂丘\000" // 18+32
    "夢と現の境界\000" // 18+33
    "姫君と黒い使い魔\000" // 18+51
    "埋葬機関の重火力\000" // 19+19
    "教えて！武装先生\000" // 19+20
    "魔弾と聖典\000" // 19+22
    "聖槌と氷柱\000" // 19+23
    "禁煙は聖典の力で\000" // 19+25
    "完全武装 vs 最終決戦猫ロボ\000" // 19+27
    "金剛と聖槌\000" // 19+28
    "校門前の重武装\000" // 19+29
    "第七聖典と正式外典\000" // 19+30
    "転生を断つ黒い杭\000" // 19+31
    "異端審問・オシリス討滅作戦\000" // 19+32
    "不死を殺す二つの刃\000" // 19+33
    "星に届くか、この聖槌\000" // 19+51
    "サンドバッカーズ\000" // 20+20
    "カニ対エビ\000" // 20+22
    "白猫とモザイク猫\000" // 20+23
    "グレート・オールド・ネコズ\000" // 20+25
    "グレートキャッツ・最終兵器起動\000" // 20+27
    "ネネネの軋間\000" // 20+28
    "浅上女学院ネコ部\000" // 20+29
    "ネコ吸い騎士団\000" // 20+30
    "ネコは九生、蛇は何生？\000" // 20+31
    "ネコ砂扱い厳禁！オシリスの砂\000" // 20+32
    "ネコの境界\000" // 20+33
    "原初のネコ\000" // 20+51
    "マジックガンナー・ミスブルー\000" // 22+22
    "エスケープ・アガシオン\000" // 22+23
    "禁煙してくれない？\000" // 22+25
    "魔法使いと世界滅亡爆弾666\000" // 22+27
    "沙門と弁天\000" // 22+28
    "放課後の魔法教室\000" // 22+29
    "青い光と銀の盾\000" // 22+30
    "第五魔法と転生術\000" // 22+31
    "時間を操る魔法と未来を演算する砂\000" // 22+32
    "境界と魔法\000" // 22+33
    "星の声と第五魔法\000" // 22+51
    "白い夢魔\000" // 23+23
    "ダンディカオスとツンデレロリータ\000" // 23+25
    "白き夢魔と漆黒のG666\000" // 23+27
    "氷と焔\000" // 23+28
    "制服の似合うお嬢様方\000" // 23+29
    "白猫とお昼寝騎士\000" // 23+30
    "氷と雷の協奏曲\000" // 23+31
    "夢の支配者と精神を収める賢者の石\000" // 23+32
    "雪の夜の境界\000" // 23+33
    "白き夢、白き姫\000" // 23+51
    "スーパーサンドバッカーズ\000" // 25+25
    "宿命の対決・相打ちの果てに\000" // 25+27
    "酒もタバコも賭け事も大好きです\000" // 25+28
    "校内は禁煙です！\000" // 25+29
    "盾の裏で吸うな！\000" // 25+30
    "混沌のネコと転生の蛇\000" // 25+31
    "カオス猫とアトラス最終演算\000" // 25+32
    "その煙、斬れるか？\000" // 25+33
    "千年城も禁煙かよ\000" // 25+51
    "ダブルG666・世界滅亡1332回\000" // 27+27
    "鬼の剛拳と鋼鉄ドリル猫\000" // 27+28
    "浅上女学院・巨大猫ロボ襲来\000" // 27+29
    "正式外典 vs 超合金猫ボディ\000" // 27+30
    "永遠の蛇と不死身の666\000" // 27+31
    "ギャグ超兵器とシリアス終末兵器\000" // 27+32
    "ロボットの猫でも殺してみせる\000" // 27+33
    "星の触覚と銀河級カオスロボ\000" // 27+51
    "紅い鬼神\000" // 28+28
    "制服と山籠もり\000" // 28+29
    "不動の拳、不屈の盾\000" // 28+30
    "鬼神と転生の蛇\000" // 28+31
    "業火の鬼と砂漠の賢者の石\000" // 28+32
    "鬼と鬼を斬る者\000" // 28+33
    "紅の鬼神と月の姫\000" // 28+51
    "浅上女学院の双璧\000" // 29+29
    "女学院の臨時護衛\000" // 29+30
    "兄の顔をした蛇\000" // 29+31
    "優等生令嬢と滅亡の演算器\000" // 29+32
    "制服と着物\000" // 29+33
    "女学院に姫君降臨\000" // 29+51
    "ガマリエル二重奏\000" // 30+30
    "聖盾に落ちる雷\000" // 30+31
    "親友を救う盾と変貌した親友\000" // 30+32
    "弦の響きと刃の閃き\000" // 30+33
    "星の姫を守る盾\000" // 30+51
    "無限転生の蛇\000" // 31+31
    "アカシャの蛇とアトラスの終末\000" // 31+32
    "輪廻を断つ直死\000" // 31+33
    "月に焦がれた蛇\000" // 31+51
    "双子ヘルメス・二重演算の終焉\000" // 32+32
    "根源に繋がる瞳と人類史の砂\000" // 32+33
    "星の記憶と人類を記す砂\000" // 32+51
    "式と織の境界\000" // 33+33
    "根源と星の意志\000" // 33+51
    "星の原型\000"; // 51+51
static_assert(sizeof(kPoolJpn) == 14577);

inline constexpr char kPoolEng[] =
    "Alchemists of Atlas\000" // 00+00
    "True Ancestor & Alchemist\000" // 00+01
    "No Life, No Blood\000" // 00+02
    "Lady & Alchemist\000" // 00+03
    "Our Character Types Overlap.\000" // 00+05
    "Two Great Doctors of the Tohno Basement\000" // 00+06
    "A Midsummer Night's Dream\000" // 00+07
    "Egyptian-Chinese Kick\000" // 00+08
    "Code: Ouroboros\000" // 00+09
    "Greed & Gluttony\000" // 00+10
    "Night of TATARI\000" // 00+11
    "Virus & Patient\000" // 00+12
    "Strong-Willed Lady & Alchemist\000" // 00+13
    "Scientifically Impossible\000" // 00+14
    "Assassin & Alchemist\000" // 00+15
    "Alchemy's Giant Miscalculation\000" // 00+16
    "Original Back Alley Alliance\000" // 00+17
    "Succubus & Alchemist\000" // 00+18
    "Gun of Atlas & the Scripture\000" // 00+19
    "Biologically Impossible\000" // 00+20
    "Klein Magis\000" // 00+22
    "Second Back Alley Alliance\000" // 00+23
    "By Now, Galactically Impossible\000" // 00+25
    "Black Cat Robo Outguns Atlas\000" // 00+27
    "Silent Allies\000" // 00+28
    "Inter-Academy Battle of Wits\000" // 00+29
    "Back Alley Alliance\000" // 00+30
    "The Serpent & the Equation\000" // 00+31
    "Myself at Calculation's End\000" // 00+32
    "Etherlite & Mystic Eyes of Death\000" // 00+33
    "Atlas & the Soul of the Planet\000" // 00+51
    "True Ancestor Princess\000" // 01+01
    "Women's Friendship: Megaton Punch\000" // 01+02
    "Lady & Princess\000" // 01+03
    "Maid & Princess\000" // 01+05
    "Anything Goes If It's Fun! Duo\000" // 01+06
    "Moonlight Lovers\000" // 01+07
    "Master Is a Mood-Swing Vampire\000" // 01+08
    "A Millennium in Vain\000" // 01+09
    "True Ancestor & Chaos\000" // 01+10
    "Gold & Purple Vampires\000" // 01+11
    "Millennium Castle Princesses\000" // 01+12
    "Lady of Blood & Vampire Princess\000" // 01+13
    "Vampire Robot Mech-Hisui\000" // 01+14
    "Walking Dead Man\000" // 01+15
    "Extra-Large Heroine Showdown!?\000" // 01+16
    "True Cat & Mouse Team\000" // 01+17
    "Original Cat-San Team\000" // 01+18
    "The Princess & the Vampire Hunter\000" // 01+19
    "Super Shingettan Tsukihime\000" // 01+20
    "Duel of Top\000" // 01+22
    "Cat Team That Bites Its Own Allies\000" // 01+23
    "Quit Smoking Already, You Cat Over There\000" // 01+25
    "True Ancestor & Galaxy-Busting Super Cat Robo\000" // 01+27
    "20,010,000 Powers\000" // 01+28
    "The Princess's School Visit\000" // 01+29
    "White Princess & Knight of the Shield\000" // 01+30
    "Fate of True Ancestor & Dead Apostle\000" // 01+31
    "Ruinous Philosopher's Stone & True Ancestor Royalty\000" // 01+32
    "The Princess & the Girl of the Boundary\000" // 01+33
    "White & Red True Ancestors\000" // 01+51
    "Burial Executors\000" // 02+02
    "Grace Above the Peaks\000" // 02+03
    "Shoot! Shoot! Shoot!\000" // 02+05
    "The Curry Wars\000" // 02+06
    "Matching Glasses\000" // 02+07
    "Can't Eat Curry Yet\000" // 02+08
    "Blood Road Crusade\000" // 02+09
    "Chaos & Executor\000" // 02+10
    "Blood Road Reconquista\000" // 02+11
    "Black & White Executioners\000" // 02+12
    "Society to Protect Misaki's Night\000" // 02+13
    "Mecha & Curry\000" // 02+14
    "Moon Night Liner\000" // 02+15
    "Giant Lady & Curry Senpai\000" // 02+16
    "Eagle & Mouse Team\000" // 02+17
    "Thou Shalt Not Tempt\000" // 02+18
    "Seventh Holy Scripture: Full Release\000" // 02+19
    "Teach Me, Ciel-Sensei!\000" // 02+20
    "Older Sisters / Top of Shooters\000" // 02+22
    "Dream Curry Cake Show\000" // 02+23
    "Teach Me, Prof. Neco-Chaos!\000" // 02+25
    "Burial Agency: Recover the Mysterious Giant Cat Weapon\000" // 02+27
    "Oni & Bow\000" // 02+28
    "After-School Curry Club\000" // 02+29
    "Executor & Knight of the Shield\000" // 02+30
    "Reincarnator & Executor\000" // 02+31
    "Holy Church: Heretical Philosopher's Stone Sealing Squad\000" // 02+32
    "Black Keys & Drawn Blade\000" // 02+33
    "Burial Agency & Princess of the Planet\000" // 02+51
    "Will the Tohno Head Suffice?\000" // 03+03
    "Master & Servant (Proper Hierarchy)\000" // 03+05
    "Master & Servant (Delicate Hierarchy)\000" // 03+06
    "Close Siblings Despite Everything\000" // 03+07
    "Red Tension Sisters!\000" // 03+08
    "Nightmare Giselle\000" // 03+09
    "Gluttony & Restraint\000" // 03+10
    "Bloodsucking Young Ladies\000" // 03+11
    "Demon King & Young Lady\000" // 03+12
    "Inversion Impulse\000" // 03+13
    "Chain of Command in Total Chaos\000" // 03+14
    "...Once in a While, This Isn't Bad\000" // 03+15
    "Another Me I Never Wanted to See\000" // 03+16
    "I'll Allow It—Only as a Servant\000" // 03+17
    "Family Head & Pet Cat\000" // 03+18
    "Caging Hair & the Scripture\000" // 03+19
    "Those Who Cannot Coexist\000" // 03+20
    "Young Lady & Magician\000" // 03+22
    "Young Ladies' Club: Personality Ed.\000" // 03+23
    "Those Who Truly Cannot Coexist\000" // 03+25
    "Evil Cat Fortress Stuns Even the Matriarch\000" // 03+27
    "Descendants of Oni\000" // 03+28
    "Asagami Girls' Academy\000" // 03+29
    "Once-a-Week Sparring Match\000" // 03+30
    "Karma of the Tohno Family\000" // 03+31
    "Plundering Crimson & Sands of Memory\000" // 03+32
    "Heirs of Tohno & Ryougi\000" // 03+33
    "Head & Princess's Evening Banquet\000" // 03+51
    "Servants of the Mansion\000" // 05+05
    "Hisui & Kohaku\000" // 05+06
    "You Are My Master\000" // 05+07
    "Iron-Fist Girl & Iron Curtain\000" // 05+08
    "Alice in TATARI Land\000" // 05+09
    "Dandy & Maid\000" // 05+10
    "Sion TATARI & Maid-Boiled Wonderland\000" // 05+11
    "Alice in Demon King Land\000" // 05+12
    "Adventure of the Tomboy Head\000" // 05+13
    "Which One Is the Real One?\000" // 05+14
    "The Tohno Mansion Murder Case\000" // 05+15
    "Lady Akiha, the Mansion's Falling!\000" // 05+16
    "The Shy Girls\000" // 05+17
    "Quiet Housemates\000" // 05+18
    "Cleaning & Purification\000" // 05+19
    "Not Scary, Not Scary\000" // 05+20
    "Mailish Wizards\000" // 05+22
    "Only Plum Cake I Cannot Forgive\000" // 05+23
    "Smoking Is Bad for Your Health\000" // 05+25
    "Deadpan Maid & Immortal Steel Cat\000" // 05+27
    "The Silent Ones\000" // 05+28
    "Milady, I've Come to Pick You Up\000" // 05+29
    "Mansion Security Is Airtight\000" // 05+30
    "No Snakes Allowed\000" // 05+31
    "Silent Maid & Eternal Hourglass\000" // 05+32
    "Leave the Cooking to Shiki-san\000" // 05+33
    "Maid of the Millennium Castle\000" // 05+51
    "Devil in an Apron\000" // 06+06
    "Please, Spare Me the Injections\000" // 06+07
    "Kohaku Is Amazing\000" // 06+08
    "Scriptwriter & Wayward Director\000" // 06+09
    "Schemer & Chaos\000" // 06+10
    "World Overthrow Committee\000" // 06+11
    "Demon Tamer Kohakucchi\000" // 06+12
    "You're Definitely Being Tricked\000" // 06+13
    "Kohaku's Terrifying Technology\000" // 06+14
    "Master & Servant (Day the Devil Falls)\000" // 06+15
    "The Fourth Style: Kohaku's Handiwork\000" // 06+16
    "I've Gained a New Pawn\000" // 06+17
    "Kitchen Best-Buddy Duo\000" // 06+18
    "Seven Tools & the Seventh Holy Scripture\000" // 06+19
    "This Duo Is Dissolved!\000" // 06+20
    "Devil's Smile Fixers\000" // 06+22
    "Secret Rivals\000" // 06+23
    "Hey Apron, Light My Cigarette\000" // 06+25
    "Kohaku, You Went Too Far!\000" // 06+27
    "Sunflower & Lion\000" // 06+28
    "Bento Currently Under Experiment\000" // 06+29
    "Mind If I Mod That Shield?\000" // 06+30
    "Here's an Elixir of Immortality\000" // 06+31
    "Apothecary's Smile & Golden Alchemical Sand\000" // 06+32
    "Bamboo Broom & Katana\000" // 06+33
    "Millennium Castle Cleanup Operation\000" // 06+51
    "Pierce the Moon\000" // 07+07
    "Charge! China Paradise\000" // 07+08
    "Rule Murder\000" // 07+09
    "One Who Tames Chaos\000" // 07+10
    "The Feast Is Right Before My Eyes\000" // 07+11
    "Apoptosis Overdrive\000" // 07+12
    "Brother-God & Demon Sister\000" // 07+13
    "Drills & Beams Are Everyone's Dream\000" // 07+14
    "Moon of Seven Nights\000" // 07+15
    "Are You Prepared, Brother?\000" // 07+16
    "One-Sided Love: Zero Distance Ongoing\000" // 07+17
    "Beautiful Daydream\000" // 07+18
    "Senpai, Isn't That Heavy?\000" // 07+19
    "Hey Four-Eyes, Cut My Cat Food with That Knife\000" // 07+20
    "Allies of Justice Inc. (CEO & Secretary)\000" // 07+22
    "White Snow Cinderella\000" // 07+23
    "Split into 666 Pieces\000" // 07+25
    "Mystic Eyes of Death Perception vs. Immortal 666\000" // 07+27
    "Bright Moon Reflection on Water\000" // 07+28
    "Brother, No Detours Allowed\000" // 07+29
    "Knife & String Shield\000" // 07+30
    "Mystic Eyes of Death & Reincarnation\000" // 07+31
    "Lines of Death & Sand Predicting Ruin\000" // 07+32
    "Two Mystic Eyes of Death\000" // 07+33
    "Boy Who Killed the Moon & the Princess\000" // 07+51
    "Charging China Girl\000" // 08+08
    "Director, Is the Next One an Ecole Film?\000" // 08+09
    "A Zoo Without Giant Pandas\000" // 08+10
    "Chinese Market Supergirl\000" // 08+11
    "Powerpuff Girl & Lady\000" // 08+12
    "Demon Sister & Charging Sister\000" // 08+13
    "Miyako-chan's Wooden Dummy Fist\000" // 08+14
    "The Long Road to the Panda\000" // 08+15
    "Tiny Martial Artist & Giant Older Sister\000" // 08+16
    "Cousin & Classmate\000" // 08+17
    "Girl & Black Cat\000" // 08+18
    "Bajiquan & the Seventh Holy Scripture\000" // 08+19
    "Fated Rivals\000" // 08+20
    "Brand-New Duo Merging Magecraft & Kung Fu\000" // 08+22
    "Girl & White Cat\000" // 08+23
    "Chaotic Rivals\000" // 08+25
    "Punching a Super Cat Robo with Bajiquan\000" // 08+27
    "Shugendo, Kung Fu, Whatever\000" // 08+28
    "Battle for Big Brother, Once Again!\000" // 08+29
    "Lend Me Your Shield, Big Sis!\000" // 08+30
    "Bajiquan vs. Lightning\000" // 08+31
    "Little Fighter vs. Sand Colossus\000" // 08+32
    "Strong Even Barehanded!\000" // 08+33
    "The Princess & the Kung Fu Girl\000" // 08+51
    "Night on the Blood Liar\000" // 09+09
    "Elder Title\000" // 09+10
    "Sand of the Underworld, King of Lies\000" // 09+11
    "End Grand Guignol\000" // 09+12
    "Black Cinema: Meta-Sadism\000" // 09+13
    "Killbot Horror Show\000" // 09+14
    "Shadow-Enter Catholicism\000" // 09+15
    "Nightmare's Giant Theater\000" // 09+16
    "Director & Newcomer\000" // 09+17
    "Nightmare & Succubus\000" // 09+18
    "Holy Hammer Piercing Rumors\000" // 09+19
    "Truly a Nightmare\000" // 09+20
    "Breaker & Dealer\000" // 09+22
    "Remnants of TATARI\000" // 09+23
    "An Even Worse Nightmare\000" // 09+25
    "TATARI's Deadliest Gag Weapon\000" // 09+27
    "Silent Theater Troupe\000" // 09+28
    "Seven Mysteries of the Girls' Academy\000" // 09+29
    "Settling Our Score from 3 Years Ago\000" // 09+30
    "TATARI & the Reincarnating Serpent\000" // 09+31
    "Golden Sand Inherits the Nightmare\000" // 09+32
    "Eyes That See the Finale\000" // 09+33
    "Crimson Moon, the Final Act\000" // 09+51
    "Beasts of Chaos\000" // 10+10
    "TATARI & Chaos\000" // 10+11
    "Demon King & Emergency Rations\000" // 10+12
    "Blood Junk Drinker\000" // 10+13
    "Never Thought of That (A Mech)\000" // 10+14
    "Killing Circus\000" // 10+15
    "666 Beasts & the Giant Family Head\000" // 10+16
    "Grand Senior & Newcomer\000" // 10+17
    "Succubus & Chaos\000" // 10+18
    "Six Hundred Sixty-Six & the Seventh\000" // 10+19
    "Friend No. 667\000" // 10+20
    "Cosmos & Chaos\000" // 10+22
    "Gentleman & Lolita\000" // 10+23
    "I'm So Tired, Necorash...\000" // 10+25
    "The Original Chaos & the Steel 666\000" // 10+27
    "Oni & Beast\000" // 10+28
    "A Zoo Came to the Girls' Academy\000" // 10+29
    "Pack of Beasts & Holy Shield\000" // 10+30
    "Chaos & Serpent of Akasha\000" // 10+31
    "Beasts of Chaos & Calculating Sand of Order\000" // 10+32
    "666 Lines of Death\000" // 10+33
    "Princess of the Planet & Beast of Chaos\000" // 10+51
    "Heirs to TATARI\000" // 11+11
    "Desert Noise: Lost World\000" // 11+12
    "Blood Rampage\000" // 11+13
    "...This Has Nothing to Do with TATARI, Right?\000" // 11+14
    "Satsujinki & the Vampire\000" // 11+15
    "Runaway Crimson & Black Impulses\000" // 11+16
    "Vampirification in Progress\000" // 11+17
    "Klein Bad Dream\000" // 11+18
    "Drive a Stake into the Vampire\000" // 11+19
    "Not a Cat—A Creature Called Neco\000" // 11+20
    "TATARI & Magician\000" // 11+22
    "Microworld Designers\000" // 11+23
    "...Apologize to Hitchc*ck\000" // 11+25
    "Vampire & Cosmic Cat Superweapon\000" // 11+27
    "Oni & Vampire\000" // 11+28
    "No Blood on the Uniform\000" // 11+29
    "Even So, I Will Protect You\000" // 11+30
    "Serpent Lurking in the Blood\000" // 11+31
    "Bloodlust & the End of Hermes\000" // 11+32
    "The End of Thirst\000" // 11+33
    "Crimson Moon & Thirst for Blood\000" // 11+51
    "Fallen True Ancestors\000" // 12+12
    "Two Fanatic Empresses\000" // 12+13
    "Demon King's New Army: Mechanoids\000" // 12+14
    "Doomsday\000" // 12+15
    "Two Great Tyrants Who Cast Aside Reason\000" // 12+16
    "V.V.V.\000" // 12+17
    "Demon King & Succubus\000" // 12+18
    "Berserk True Ancestor Subjugation Order\000" // 12+19
    "It Lost Its Cat Trait; It Is Not a Neco\000" // 12+20
    "Demon King & Magician\000" // 12+22
    "Fallen Spirits\000" // 12+23
    "The Smallest Fry in the Demon Army!\000" // 12+25
    "Crimson Moon & 666 Ends of the World\000" // 12+27
    "Oni & Demon King\000" // 12+28
    "Vampire Princess Breaking School Rules\000" // 12+29
    "Holy Shield Receiving the Claws\000" // 12+30
    "Blood Pact, a Thousand-Year Curse\000" // 12+31
    "Mad Princess & Sand Holding Humanity\000" // 12+32
    "The Blade That Severs Rampage\000" // 12+33
    "Two Faces of the Crimson Moon\000" // 12+51
    "Avatar of the Vermilion\000" // 13+13
    "...Just How Much Does One Cost...?\000" // 13+14
    "Inverted Siblings\000" // 13+15
    "Crimson Red Vermilion: Super Giant Form\000" // 13+16
    "Sacchin's Desperate Rival Declaration\000" // 13+17
    "Fellow Monster Cats?\000" // 13+18
    "Vermilion & Black Holy Hammer\000" // 13+19
    "True Monster Cat Pals\000" // 13+20
    "...Don't We Look Kinda Alike?\000" // 13+22
    "Young Ladies' Club: Tsundere Ed.\000" // 13+23
    "I Told You, Quit Smoking!\000" // 13+25
    "Flaming Hair & Rocket Cat Punch\000" // 13+27
    "Crimson Red Vermilion\000" // 13+28
    "Is Red Hair Against School Rules?\000" // 13+29
    "Red Hair & String Shield\000" // 13+30
    "Two Karmas Dwelling in House Tohno\000" // 13+31
    "Crimson Inversion & Sand of Ashes\000" // 13+32
    "End of Inversion, Beyond the Boundary\000" // 13+33
    "Crimson Red Vermilion & Crimson Moon\000" // 13+51
    "M x M x M x M\000" // 14+14
    "Mechanically the Same Service Target\000" // 14+15
    "Anti-Kaiju Maid-Robo Sortie\000" // 14+16
    "Hyper Arm Grapplers\000" // 14+17
    "Not Good with Long Lines\000" // 14+18
    "Heavily Armed Maid Project\000" // 14+19
    "Neco & Mecha Maid\000" // 14+20
    "Iron Maiden Afterburner\000" // 14+22
    "Do Electronic Maids Dream of White Cats?\000" // 14+23
    "Nobody Understands Anymore\000" // 14+25
    "Super Robot Wars of Dreams (With Cats)\000" // 14+27
    "The Silent Ones: Sequel\000" // 14+28
    "Commuter-Model Mech-Hisui\000" // 14+29
    "Armor & Holy Shield\000" // 14+30
    "Please Recharge Me with Lightning\000" // 14+31
    "Digital Duel: Hermes vs. Mech\000" // 14+32
    "Even Machines Have Death\000" // 14+33
    "Comes with a 1,000-Year Warranty\000" // 14+51
    "Satsujinki\000" // 15+15
    "Little Sister Too Big to Slice\000" // 15+16
    "Winding Tragedy Under the Moon\000" // 15+17
    "Succubus & Assassin\000" // 15+18
    "Nanaya & the Seventh Holy Scripture\000" // 15+19
    "Huh, Did I Cut It into 18 Pieces...?\000" // 15+20
    "Allies of Justice Inc. (CEO & Fixer)\000" // 15+22
    "Unbalanced, Weepy, Happy?\000" // 15+23
    "...Get Rid of That Tar Smell\000" // 15+25
    "Armor That Defies Kyokushi: Nanaya\000" // 15+27
    "Red Lion\000" // 15+28
    "Beware the School Building at Night\000" // 15+29
    "Assassin & Guardian Knight\000" // 15+30
    "The Spider That Hunts the Serpent\000" // 15+31
    "Dream Assassin & World-Ending Sand\000" // 15+32
    "Blades of Nanaya & Ryougi\000" // 15+33
    "Moonlit Assassin & the Princess\000" // 15+51
    "Two Giant Akihas: Tohno Mansion Falls\000" // 16+16
    "Sacchin Looks Up at Tohno's Shadow\000" // 16+17
    "Black Cat & the Ceiling-Piercing Lady\000" // 16+18
    "Seventh Holy Scripture: Anti-Giant Spec\000" // 16+19
    "Giant Victim of the Gag Dimension\000" // 16+20
    "Fifth Magic & Giant Matriarch Beam\000" // 16+22
    "A Succubus Laughs at Giant Tragedy\000" // 16+23
    "Boss Rush Final Screening Team\000" // 16+25
    "Giant Lady vs. Giant Black Cat Robo\000" // 16+27
    "Tohno & Kishima: Clash of Titans\000" // 16+28
    "Uniform Size Exceeded (Extra-Large)\000" // 16+29
    "A Slap Too Huge Even for a Shield\000" // 16+30
    "Giant Flame That Startles the Serpent\000" // 16+31
    "AA Giant Bosses: Crimson & Golden Sand\000" // 16+32
    "Even Giants Have Lines of Death\000" // 16+33
    "Princess Who Rules the Planet & Mansion-Wrecking Little Sister\000" // 16+51
    "Ill-Fated Vampire Girls\000" // 17+17
    "Two Who Run the Night\000" // 17+18
    "Spare Me, Ciel-Senpai!\000" // 17+19
    "Geccha 2\000" // 17+20
    "Rookie Vampire Gets Scolded\000" // 17+22
    "Third Back Alley Alliance\000" // 17+23
    "Chaotic Deja Vu\000" // 17+25
    "Back Alley Alliance: A Giant Ally\000" // 17+27
    "Foe! Instant! Finish!\000" // 17+28
    "After-School Love Rivals\000" // 17+29
    "Back Alley's Shield & Fang\000" // 17+30
    "Dead Apostle Rookie & Grand Senior\000" // 17+31
    "Depletion Garden & Hope-Sealing Sand\000" // 17+32
    "Depletion Garden & Garden of Sinners\000" // 17+33
    "From the Back Alley to Millennium Castle\000" // 17+51
    "Black Succubi\000" // 18+18
    "Black Cat Dreaming of Curry\000" // 18+19
    "Black Cat & Neither-One Neco\000" // 18+20
    "Succubus & Magician\000" // 18+22
    "White & Black Rondo\000" // 18+23
    "Nightmare of Hell's Belly\000" // 18+25
    "Tiny Black Cat & Giant Black Cat Robo\000" // 18+27
    "Demon God & Succubus\000" // 18+28
    "Hiding a Black Cat in the Bag\000" // 18+29
    "A Lullaby of Resonant Strings\000" // 18+30
    "The Dream a Reincarnator Sees\000" // 18+31
    "Dream Familiar & Dunes of Memory\000" // 18+32
    "Boundary of Dream & Reality\000" // 18+33
    "The Princess & the Black Familiar\000" // 18+51
    "Burial Agency Heavy Firepower\000" // 19+19
    "Teach Me, Armed Sensei!\000" // 19+20
    "Magic Bullets & the Scripture\000" // 19+22
    "Holy Hammer & Icicles\000" // 19+23
    "Quit Smoking by the Scripture's Power\000" // 19+25
    "Powered Ciel vs. Final Cat Robo\000" // 19+27
    "Adamant & Holy Hammer\000" // 19+28
    "Heavy Armament at the School Gate\000" // 19+29
    "Seventh Holy Scripture & True Apocrypha\000" // 19+30
    "Black Stake Severing Reincarnation\000" // 19+31
    "Inquisition: Destroy Osiris\000" // 19+32
    "Two Blades That Slay Immortality\000" // 19+33
    "Can This Holy Hammer Reach the Planet?\000" // 19+51
    "The Punching Bags\000" // 20+20
    "Crab vs. Shrimp\000" // 20+22
    "White Cat & Mosaic Cat\000" // 20+23
    "Great Old Necos\000" // 20+25
    "Great Cats: Final Weapon Activated\000" // 20+27
    "Ne-Ne-Ne no Kishima\000" // 20+28
    "Asagami Girls' Academy Neco Club\000" // 20+29
    "Order of the Cat-Huffing Knights\000" // 20+30
    "Cats Have Nine Lives—How Many for a Snake?\000" // 20+31
    "Dust of Osiris Is Not Cat Litter!\000" // 20+32
    "Boundary of Necos\000" // 20+33
    "Primordial Neco\000" // 20+51
    "Magic Gunner Miss Blue\000" // 22+22
    "Escape Agathion\000" // 22+23
    "Won't You Quit Smoking?\000" // 22+25
    "Magician & Doomsday Bomb 666\000" // 22+27
    "Shamon & Benzaiten\000" // 22+28
    "After-School Magic Classroom\000" // 22+29
    "Blue Light & Silver Shield\000" // 22+30
    "Fifth Magic & Reincarnation Art\000" // 22+31
    "Time Magic & Sand That Computes the Future\000" // 22+32
    "Boundary & Magic\000" // 22+33
    "Voice of the Planet & the Fifth Magic\000" // 22+51
    "White Succubi\000" // 23+23
    "Dandy Chaos & Tsundere Lolita\000" // 23+25
    "White Succubus & Pitch-Black G666\000" // 23+27
    "Ice & Flame\000" // 23+28
    "Young Ladies Who Suit Uniforms\000" // 23+29
    "White Cat & the Napping Knight\000" // 23+30
    "Concerto of Ice & Thunder\000" // 23+31
    "Dream Ruler & Mind-Holding Philosopher's Stone\000" // 23+32
    "Boundary of a Snowy Night\000" // 23+33
    "White Dream, White Princess\000" // 23+51
    "Super Punching Bags\000" // 25+25
    "Fated Duel: After the Double KO\000" // 25+27
    "I Love Booze, Smokes, and Gambling\000" // 25+28
    "No Smoking on Campus!\000" // 25+29
    "Don't Smoke Behind the Shield!\000" // 25+30
    "Chaos Neco & Reincarnating Serpent\000" // 25+31
    "Chaos Cat & Atlas's Final Calculation\000" // 25+32
    "Can You Cut That Smoke?\000" // 25+33
    "Millennium Castle Is No-Smoking Too?!\000" // 25+51
    "Double G666: 1,332 Apocalypses\000" // 27+27
    "Oni's Iron Fist & the Steel Drill Cat\000" // 27+28
    "Asagami Girls' Academy: Giant Cat Robo Raid\000" // 27+29
    "True Apocrypha vs. Super-Alloy Cat Body\000" // 27+30
    "The Eternal Serpent & the Immortal 666\000" // 27+31
    "Gag Superweapon & Serious Doomsday Weapon\000" // 27+32
    "Even If It's a Robot Cat, I'll Kill It\000" // 27+33
    "Planet's Tactile Sense & Galaxy-Class Chaos Robo\000" // 27+51
    "Crimson Demon Gods\000" // 28+28
    "School Uniform & Mountain Retreat\000" // 28+29
    "Immovable Fist, Indomitable Shield\000" // 28+30
    "Demon God & Reincarnating Serpent\000" // 28+31
    "Hellfire Oni & the Desert's Philosopher's Stone\000" // 28+32
    "Oni & One Who Slays Oni\000" // 28+33
    "Crimson Demon God & Moon Princess\000" // 28+51
    "Twin Pillars of Asagami Girls' Academy\000" // 29+29
    "Girls' Academy Temporary Bodyguard\000" // 29+30
    "The Serpent Wearing Brother's Face\000" // 29+31
    "Honor Student & Doomsday Calculator\000" // 29+32
    "School Uniform & Kimono\000" // 29+33
    "A Princess Descends on the Academy\000" // 29+51
    "Gamaliel Duet\000" // 30+30
    "Lightning Striking the Holy Shield\000" // 30+31
    "Shield of Devotion & Transformed Friend\000" // 30+32
    "Resonating Strings & Flashing Blade\000" // 30+33
    "The Shield Guarding the Planet's Princess\000" // 30+51
    "Serpent of Infinite Reincarnation\000" // 31+31
    "Serpent of Akasha & End of Atlas\000" // 31+32
    "Mystic Eyes Severing Reincarnation\000" // 31+33
    "The Serpent Who Yearned for the Moon\000" // 31+51
    "Twin Hermes: End of Dual Calculation\000" // 32+32
    "Eyes of the Root & Sands of History\000" // 32+33
    "Planet's Memory & Sand of Humanity\000" // 32+51
    "Boundary of Shiki & SHIKI\000" // 33+33
    "The Root & the Planet's Will\000" // 33+51
    "Archetype of the Planet\000"; // 51+51
static_assert(sizeof(kPoolEng) == 13928);

inline constexpr char kPoolZh[] =
    "阿特拉斯的炼金术师\000" // 00+00
    "真祖与炼金术师\000" // 00+01
    "无生命，无鲜血\000" // 00+02
    "大小姐与炼金术师\000" // 00+03
    "人设上有些撞车了。\000" // 00+05
    "远野家地下的两大博士\000" // 00+06
    "仲夏夜之梦\000" // 00+07
    "埃及中华踢\000" // 00+08
    "代号·衔尾蛇\000" // 00+09
    "贪婪与暴食\000" // 00+10
    "TATARI之夜\000" // 00+11
    "病毒与病人\000" // 00+12
    "强势的大小姐与炼金术师\000" // 00+13
    "从科学上来说不可能\000" // 00+14
    "暗杀者与炼金术师\000" // 00+15
    "炼金术与巨大化的误算\000" // 00+16
    "元祖·小巷子同盟\000" // 00+17
    "梦魔与炼金术师\000" // 00+18
    "阿特拉斯之枪与圣典\000" // 00+19
    "从生物学上来说不可能\000" // 00+20
    "克莱因魔术\000" // 00+22
    "第二次小巷子同盟\000" // 00+23
    "已经从银河层面上不可能了\000" // 00+25
    "超越阿特拉斯兵器的黑猫机器人\000" // 00+27
    "沉默的战友\000" // 00+28
    "学院对抗头脑战\000" // 00+29
    "小巷子同盟\000" // 00+30
    "蛇与演算式\000" // 00+31
    "演算尽头所抵达的自我\000" // 00+32
    "以太光纤与直死\000" // 00+33
    "阿特拉斯与星之魂\000" // 00+51
    "真祖的公主\000" // 01+01
    "女人的友情·百万吨重拳\000" // 01+02
    "大小姐与公主\000" // 01+03
    "女仆与公主\000" // 01+05
    "只要有趣怎样都无所谓！二人组\000" // 01+06
    "月下恋人\000" // 01+07
    "师父是阴晴不定的吸血鬼\000" // 01+08
    "千年徒劳\000" // 01+09
    "真祖与混沌\000" // 01+10
    "金与紫的吸血鬼\000" // 01+11
    "千年城的公主们\000" // 01+12
    "鲜血千金与吸血姬\000" // 01+13
    "吸血机器人机械翡翠\000" // 01+14
    "行尸走肉\000" // 01+15
    "特大号女主角对决！？\000" // 01+16
    "真·猫鼠队\000" // 01+17
    "元祖·猫咪队\000" // 01+18
    "公主与吸血鬼猎人\000" // 01+19
    "超真月谭月姬\000" // 01+20
    "巅峰对决\000" // 01+22
    "连队友都互咬的猫咪队\000" // 01+23
    "那边的猫，给我戒烟啊\000" // 01+25
    "真祖与银河破坏级超级猫机器人\000" // 01+27
    "两千零一万力量\000" // 01+28
    "公主的校园参观\000" // 01+29
    "白之公主与盾之骑士\000" // 01+30
    "真祖与死徒的因缘\000" // 01+31
    "毁灭的贤者之石与真祖王族\000" // 01+32
    "公主与境界少女\000" // 01+33
    "白与红的真祖\000" // 01+51
    "埋葬机关的代行者\000" // 02+02
    "比山峰更华丽\000" // 02+03
    "射击！射击！射击！\000" // 02+05
    "咖喱争夺战\000" // 02+06
    "同款眼镜\000" // 02+07
    "还不能吃咖喱\000" // 02+08
    "血路十字军\000" // 02+09
    "混沌与代行者\000" // 02+10
    "血路光复战\000" // 02+11
    "黑与白的处刑人\000" // 02+12
    "守护三咲町夜晚之会\000" // 02+13
    "机械与咖喱\000" // 02+14
    "月夜特快\000" // 02+15
    "巨型大小姐与咖喱学姐\000" // 02+16
    "鹰与鼠队\000" // 02+17
    "汝不可诱惑他人\000" // 02+18
    "第七圣典完全解放\000" // 02+19
    "教教我吧！知得留老师\000" // 02+20
    "年上大姐姐组／顶尖射手\000" // 02+22
    "梦幻咖喱蛋糕秀\000" // 02+23
    "快教我！混沌猫教授\000" // 02+25
    "埋葬机关·神秘巨大猫兵器回收\000" // 02+27
    "鬼与弓\000" // 02+28
    "放学后的咖喱同好会\000" // 02+29
    "代行者与盾之骑士\000" // 02+30
    "转生者与代行者\000" // 02+31
    "圣堂教会·异端贤者之石封印班\000" // 02+32
    "黑键与白刃\000" // 02+33
    "埋葬机关与星之公主\000" // 02+51
    "远野家当主这样可以吗？\000" // 03+03
    "主与佣人（正确的主从关系）\000" // 03+05
    "主与佣人（微妙的主从关系）\000" // 03+06
    "虽有波折仍是亲密兄妹\000" // 03+07
    "热血红姐妹！\000" // 03+08
    "噩梦中的吉赛尔\000" // 03+09
    "暴食与压抑\000" // 03+10
    "吸血的大小姐们\000" // 03+11
    "魔王与大小姐\000" // 03+12
    "反转冲动\000" // 03+13
    "命令系统大混乱\000" // 03+14
    "……偶尔这样也不坏嘛\000" // 03+15
    "最不想见到的另一个我\000" // 03+16
    "如果是当佣人的话，我可以允许\000" // 03+17
    "当主与家猫\000" // 03+18
    "槛发与圣典\000" // 03+19
    "水火不容之辈\000" // 03+20
    "大小姐与魔法使\000" // 03+22
    "大小姐俱乐部·性格篇\000" // 03+23
    "绝对水火不容之辈\000" // 03+25
    "连当主都无语的邪恶猫要塞\000" // 03+27
    "鬼之末裔\000" // 03+28
    "浅上女学院\000" // 03+29
    "每周一次的切磋\000" // 03+30
    "远野家的因缘\000" // 03+31
    "掠夺之红与堆积记忆之砂\000" // 03+32
    "远野与两仪的继承人\000" // 03+33
    "当主与公主的晚宴\000" // 03+51
    "大宅里的佣人\000" // 05+05
    "翡翠与琥珀\000" // 05+06
    "您就是我的主人\000" // 05+07
    "铁拳少女与铁幕\000" // 05+08
    "爱丽丝梦游TATARI国\000" // 05+09
    "绅士与女仆小姐\000" // 05+10
    "TATARI紫苑与冷酷女仆仙境\000" // 05+11
    "爱丽丝梦游魔王国\000" // 05+12
    "寻淘气当主冒险记\000" // 05+13
    "哪边才是本尊？\000" // 05+14
    "远野邸杀人事件\000" // 05+15
    "秋叶大人，宅邸要塌了\000" // 05+16
    "内向怕生少女组\000" // 05+17
    "沉默的同居人\000" // 05+18
    "打扫与净化\000" // 05+19
    "不怕不怕\000" // 05+20
    "女仆咖啡厅魔法师\000" // 05+22
    "唯独梅子蛋糕绝不能原谅\000" // 05+23
    "吸烟有害您的身体健康\000" // 05+25
    "面无表情女仆与不死钢铁猫\000" // 05+27
    "沉默寡言的人们\000" // 05+28
    "大小姐，我来接您了\000" // 05+29
    "宅邸护卫万无一失\000" // 05+30
    "谢绝蛇类入内\000" // 05+31
    "静谧侍者与永恒沙漏\000" // 05+32
    "料理就交给式小姐吧\000" // 05+33
    "千年城的女仆小姐\000" // 05+51
    "围裙恶魔\000" // 06+06
    "打针就饶了我吧\000" // 06+07
    "琥珀好厉害\000" // 06+08
    "编剧与迷糊导演\000" // 06+09
    "谋士与混沌\000" // 06+10
    "颠覆世界委员会\000" // 06+11
    "恶魔使小琥珀\000" // 06+12
    "绝对被骗了\000" // 06+13
    "琥珀的恐怖科技\000" // 06+14
    "主与佣人（恶魔败北之日）\000" // 06+15
    "第四模式·琥珀的手笔\000" // 06+16
    "又多了一枚棋子\000" // 06+17
    "厨房好搭档二人组\000" // 06+18
    "七件道具与第七圣典\000" // 06+19
    "这组合解散了！\000" // 06+20
    "恶魔微笑的幕后操盘手\000" // 06+22
    "暗中的对手\000" // 06+23
    "喂围裙，给本大爷点根烟\000" // 06+25
    "琥珀小姐，你改造得太过头了！\000" // 06+27
    "向日葵与狮子\000" // 06+28
    "便当正在实验中\000" // 06+29
    "那面盾，不拿来改造一下吗？\000" // 06+30
    "这是长生不老药哦\000" // 06+31
    "药师的微笑与黄金炼金砂\000" // 06+32
    "竹扫帚与日本刀\000" // 06+33
    "千年城大扫除作战\000" // 06+51
    "贯穿月亮\000" // 07+07
    "突击中华乐园\000" // 07+08
    "规则谋杀\000" // 07+09
    "驾驭混沌之人\000" // 07+10
    "大餐就在眼前\000" // 07+11
    "凋亡超载\000" // 07+12
    "兄神与鬼妹\000" // 07+13
    "钻头与光束是大家的浪漫\000" // 07+14
    "七夜之月\000" // 07+15
    "哥哥，你做好觉悟了吗？\000" // 07+16
    "单恋·零距离持续中\000" // 07+17
    "美丽的白日梦\000" // 07+18
    "学姐，那不重吗？\000" // 07+19
    "喂眼镜，拿小刀切开猫罐头\000" // 07+20
    "正义的伙伴株式会社（社长与秘书）\000" // 07+22
    "白雪灰姑娘\000" // 07+23
    "666分割\000" // 07+25
    "直死之魔眼 vs 不死之身666\000" // 07+27
    "水月鲜影\000" // 07+28
    "哥哥，禁止绕路\000" // 07+29
    "小刀与弦盾\000" // 07+30
    "直死与转生\000" // 07+31
    "死之线与计算毁灭之砂\000" // 07+32
    "双重直死\000" // 07+33
    "弑月少年与公主\000" // 07+51
    "突击中华少女\000" // 08+08
    "导演，下一部拍Ecole系吗？\000" // 08+09
    "没有大熊猫的动物园\000" // 08+10
    "中华街超级少女\000" // 08+11
    "飞天小女警与淑女\000" // 08+12
    "鬼妹与突击妹\000" // 08+13
    "小都古的木人拳\000" // 08+14
    "通往熊猫的漫漫长路\000" // 08+15
    "娇小拳士与巨大姐姐\000" // 08+16
    "表妹与同班同学\000" // 08+17
    "少女与黑猫\000" // 08+18
    "八极拳与第七圣典\000" // 08+19
    "宿命的对手\000" // 08+20
    "融合魔术与拳法的全新组合\000" // 08+22
    "少女与白猫\000" // 08+23
    "混沌的对手\000" // 08+25
    "用八极拳硬撼超级猫机器人\000" // 08+27
    "修验道啦拳法啦之类的\000" // 08+28
    "哥哥争夺战，再开！\000" // 08+29
    "把盾借我一下嘛，大姐姐\000" // 08+30
    "八极拳对雷击\000" // 08+31
    "挑战砂之巨人的小小拳士\000" // 08+32
    "空手也很强哦！\000" // 08+33
    "公主与拳法少女\000" // 08+51
    "血之伪夜\000" // 09+09
    "元老之名\000" // 09+10
    "冥界之砂，谎言之王\000" // 09+11
    "恐怖剧场终幕\000" // 09+12
    "黑色电影·超施虐狂\000" // 09+13
    "杀戮机器人恐怖秀\000" // 09+14
    "暗影娱乐·天主教\000" // 09+15
    "噩梦的巨大剧场\000" // 09+16
    "导演与新人\000" // 09+17
    "噩梦与梦魔\000" // 09+18
    "击穿流言的圣锤\000" // 09+19
    "简直是噩梦\000" // 09+20
    "破局者与庄家\000" // 09+22
    "TATARI残滓\000" // 09+23
    "更可怕的噩梦\000" // 09+25
    "由TATARI诞生的最凶搞笑兵器\000" // 09+27
    "无声剧团\000" // 09+28
    "女学院七大不可思议\000" // 09+29
    "了结三年前的胜负\000" // 09+30
    "TATARI与转生之蛇\000" // 09+31
    "继承噩梦的黄金之砂\000" // 09+32
    "直视终幕之眼\000" // 09+33
    "朱月，最后的帷幕\000" // 09+51
    "混沌之兽\000" // 10+10
    "TATARI与混沌\000" // 10+11
    "魔王与应急口粮\000" // 10+12
    "嗜血狂饮者\000" // 10+13
    "居然还有（机械）这种脑洞\000" // 10+14
    "杀戮马戏团\000" // 10+15
    "六百六十六之兽与巨大当主\000" // 10+16
    "大前辈与新人\000" // 10+17
    "梦魔与混沌\000" // 10+18
    "六百六十六与第七\000" // 10+19
    "第667只小伙伴\000" // 10+20
    "秩序与混沌\000" // 10+22
    "大叔与洛丽塔\000" // 10+23
    "我已经累了，猫特拉修……\000" // 10+25
    "正牌混沌与钢铁666\000" // 10+27
    "鬼与兽\000" // 10+28
    "动物园开进女学院了\000" // 10+29
    "兽群与圣盾\000" // 10+30
    "混沌与阿卡夏之蛇\000" // 10+31
    "混沌兽群与秩序演算砂\000" // 10+32
    "六百六十六条死之线\000" // 10+33
    "星之公主与混沌之兽\000" // 10+51
    "TATARI继承者\000" // 11+11
    "沙漠杂音·失落世界\000" // 11+12
    "血之暴走\000" // 11+13
    "……这其实跟TATARI没关系吧？\000" // 11+14
    "杀人贵与吸血鬼\000" // 11+15
    "失控的绯红与漆黑冲动\000" // 11+16
    "吸血鬼化进行中\000" // 11+17
    "克莱因噩梦\000" // 11+18
    "刺向吸血鬼之桩\000" // 11+19
    "不是猫，是叫作猫姬的生物\000" // 11+20
    "TATARI与魔法使\000" // 11+22
    "微观世界设计师\000" // 11+23
    "……快向希区○克道歉\000" // 11+25
    "吸血鬼与宇宙级猫型决战兵器\000" // 11+27
    "鬼与吸血鬼\000" // 11+28
    "制服上沾血绝对不行\000" // 11+29
    "即便如此也要守护你\000" // 11+30
    "潜伏血中的蛇\000" // 11+31
    "吸血冲动与赫尔墨斯的终点\000" // 11+32
    "干渴的尽头\000" // 11+33
    "朱月与嗜血之渴\000" // 11+51
    "堕落的真祖\000" // 12+12
    "狂热双女帝\000" // 12+13
    "魔王新军·机械兵\000" // 12+14
    "末日审判\000" // 12+15
    "舍弃理性的两大暴君\000" // 12+16
    "Ｖ·Ｖ·Ｖ\000" // 12+17
    "魔王与梦魔\000" // 12+18
    "暴走真祖讨伐令\000" // 12+19
    "失去猫属性，已非猫姬\000" // 12+20
    "魔王与魔法使\000" // 12+22
    "堕落的精灵们\000" // 12+23
    "这可是魔王军头号小喽啰！\000" // 12+25
    "朱月与毁灭666次的世界\000" // 12+27
    "鬼与魔王\000" // 12+28
    "违反校规的吸血姬\000" // 12+29
    "挡下利爪的圣盾\000" // 12+30
    "血契与千年诅咒\000" // 12+31
    "疯狂之姬与收容人类之砂\000" // 12+32
    "斩断暴走之刃\000" // 12+33
    "朱月的两张面孔\000" // 12+51
    "赤主显现\000" // 13+13
    "……这到底要花多少钱呀……？\000" // 13+14
    "反转兄妹\000" // 13+15
    "红赤朱·超巨大化版本\000" // 13+16
    "小五月，拼死的对手宣言\000" // 13+17
    "同为妖猫？\000" // 13+18
    "赤主与漆黑圣锤\000" // 13+19
    "真·妖猫同伴\000" // 13+20
    "……是不是有点像？\000" // 13+22
    "大小姐俱乐部·傲娇篇\000" // 13+23
    "都说了叫你别抽烟了\000" // 13+25
    "炎之长发与火箭猫飞拳\000" // 13+27
    "红赤朱\000" // 13+28
    "红发也算违反校规？\000" // 13+29
    "赤发与弦盾\000" // 13+30
    "寄宿于远野的两重宿业\000" // 13+31
    "红莲反转与灰烬砂尘\000" // 13+32
    "反转尽头，境界彼岸\000" // 13+33
    "红赤朱与朱月\000" // 13+51
    "Ｍ×Ｍ×Ｍ×Ｍ\000" // 14+14
    "按机械判定属于同一侍奉对象\000" // 14+15
    "对怪兽用女仆机器人出击\000" // 14+16
    "超腕力摔跤手\000" // 14+17
    "不擅长长台词\000" // 14+18
    "重武装女仆计划\000" // 14+19
    "猫姬与机械女仆\000" // 14+20
    "铁处女·加力燃烧室\000" // 14+22
    "电子女仆会梦见白猫吗\000" // 14+23
    "已经没人能看懂了\000" // 14+25
    "梦幻机器人大战（含猫）\000" // 14+27
    "续·沉默寡言的人们\000" // 14+28
    "通学用机械翡翠\000" // 14+29
    "装甲与圣盾\000" // 14+30
    "充电请用雷电\000" // 14+31
    "电子演算对决·赫尔墨斯 vs 机械\000" // 14+32
    "机械也有死\000" // 14+33
    "附带千年质保\000" // 14+51
    "杀人贵\000" // 15+15
    "难以切碎的巨大妹妹\000" // 15+16
    "九十九折的月下惨剧\000" // 15+17
    "梦魔与暗杀者\000" // 15+18
    "七夜与第七圣典\000" // 15+19
    "咦，不小心切成十八块了……？\000" // 15+20
    "正义的伙伴株式会社（社长与干脏活的人）\000" // 15+22
    "失衡·泪眼·幸福？\000" // 15+23
    "……把烟油味给我弄掉\000" // 15+25
    "连极死·七夜都能弹开的装甲\000" // 15+27
    "赤狮\000" // 15+28
    "小心夜晚的教学楼\000" // 15+29
    "暗杀者与守护骑士\000" // 15+30
    "猎蛇之蛛\000" // 15+31
    "梦境暗杀者与终结世界之砂\000" // 15+32
    "七夜与两仪之刃\000" // 15+33
    "月下的暗杀者与公主\000" // 15+51
    "双倍巨型秋叶·远野邸崩塌\000" // 16+16
    "小五月仰望的远野巨影\000" // 16+17
    "黑猫与顶破天花板的大小姐\000" // 16+18
    "第七圣典·对巨大目标规格\000" // 16+19
    "搞笑时空的巨大受害者\000" // 16+20
    "第五魔法与巨大当主光束\000" // 16+22
    "梦魔嗤笑的巨大化悲剧\000" // 16+23
    "头目连战最终审查组\000" // 16+25
    "巨型千金对决巨型黑猫机器人\000" // 16+27
    "远野与轧间·巨躯激突\000" // 16+28
    "制服尺码严重超标（特大）\000" // 16+29
    "连盾牌都挡不住的巨掌\000" // 16+30
    "连转生之蛇都惊愕的巨大红莲\000" // 16+31
    "AA两大巨型头目·红莲与黄金之砂\000" // 16+32
    "再巨大也有死之线\000" // 16+33
    "统御星球之姬与拆毁宅邸之妹\000" // 16+51
    "薄幸的吸血少女\000" // 17+17
    "夜奔的两人\000" // 17+18
    "希耶尔学姐，饶了我吧！\000" // 17+19
    "月姬茶话会２\000" // 17+20
    "新手吸血鬼挨训了\000" // 17+22
    "第三次小巷子同盟\000" // 17+23
    "混沌的既视感\000" // 17+25
    "小巷子同盟·神秘巨大帮手\000" // 17+27
    "见敌·即·极！\000" // 17+28
    "放学后的情敌\000" // 17+29
    "小巷子的盾与獠牙\000" // 17+30
    "死徒新人与大前辈\000" // 17+31
    "枯竭庭园与封印希望之砂\000" // 17+32
    "枯竭庭园与空之境界\000" // 17+33
    "从小巷子到千年城\000" // 17+51
    "黑色梦魔\000" // 18+18
    "梦见咖喱的黑猫\000" // 18+19
    "黑猫与非黑非白的猫\000" // 18+20
    "梦魔与魔法使\000" // 18+22
    "白与黑的轮舞曲\000" // 18+23
    "地狱之腹的噩梦\000" // 18+25
    "小小黑猫与巨型黑猫机器人\000" // 18+27
    "鬼神与梦魔\000" // 18+28
    "把黑猫藏进书包里\000" // 18+29
    "弦音作摇篮曲\000" // 18+30
    "转生者所见之梦\000" // 18+31
    "梦之使魔与记忆沙丘\000" // 18+32
    "梦与现实的境界\000" // 18+33
    "公主与黑色使魔\000" // 18+51
    "埋葬机关重火力\000" // 19+19
    "教教我吧！武装老师\000" // 19+20
    "魔弹与圣典\000" // 19+22
    "圣锤与冰柱\000" // 19+23
    "靠圣典之力戒烟\000" // 19+25
    "完全武装 vs 最终决战猫机器人\000" // 19+27
    "金刚与圣锤\000" // 19+28
    "校门前的重武装\000" // 19+29
    "第七圣典与正式外典\000" // 19+30
    "断绝转生的黑桩\000" // 19+31
    "异端审问·奥西里斯讨灭作战\000" // 19+32
    "斩杀不死的双刃\000" // 19+33
    "这柄圣锤能否触及星球？\000" // 19+51
    "沙包二人组\000" // 20+20
    "螃蟹对大虾\000" // 20+22
    "白猫与马赛克猫\000" // 20+23
    "旧日支配猫\000" // 20+25
    "伟大猫族·最终兵器启动\000" // 20+27
    "喵喵喵的轧间\000" // 20+28
    "浅上女学院猫咪部\000" // 20+29
    "吸猫骑士团\000" // 20+30
    "猫有九命，蛇有几世？\000" // 20+31
    "严禁当猫砂！奥西里斯之砂\000" // 20+32
    "猫之境界\000" // 20+33
    "原初之猫\000" // 20+51
    "魔弹射手·蓝小姐\000" // 22+22
    "遁逃·阿伽西翁\000" // 22+23
    "能请你戒烟吗？\000" // 22+25
    "魔法使与世界毁灭炸弹666\000" // 22+27
    "沙门与弁天\000" // 22+28
    "放学后的魔法教室\000" // 22+29
    "蓝光与银盾\000" // 22+30
    "第五魔法与转生术\000" // 22+31
    "操纵时间的魔法与演算未来之砂\000" // 22+32
    "境界与魔法\000" // 22+33
    "星之声与第五魔法\000" // 22+51
    "白色梦魔\000" // 23+23
    "混沌绅士与傲娇萝莉\000" // 23+25
    "纯白梦魔与漆黑G666\000" // 23+27
    "冰与焰\000" // 23+28
    "很衬制服的大小姐们\000" // 23+29
    "白猫与午睡骑士\000" // 23+30
    "冰与雷的协奏曲\000" // 23+31
    "梦境支配者与收容精神的贤者之石\000" // 23+32
    "雪夜的境界\000" // 23+33
    "白色的梦，白色的公主\000" // 23+51
    "超级沙包二人组\000" // 25+25
    "宿命对决·同归于尽的尽头\000" // 25+27
    "酒、烟、赌博我都最喜欢了\000" // 25+28
    "校内禁止吸烟！\000" // 25+29
    "别躲在盾后面抽烟！\000" // 25+30
    "混沌之猫与转生之蛇\000" // 25+31
    "混沌猫与阿特拉斯最终演算\000" // 25+32
    "那缕烟，你斩得断吗？\000" // 25+33
    "连千年城也禁烟啊\000" // 25+51
    "双倍G666·世界毁灭1332次\000" // 27+27
    "恶鬼刚拳与钢铁钻头猫\000" // 27+28
    "浅上女学院·巨大猫机器人袭来\000" // 27+29
    "正式外典 vs 超合金猫身躯\000" // 27+30
    "永恒之蛇与不死之身666\000" // 27+31
    "搞笑超级兵器与严肃终末兵器\000" // 27+32
    "就算是机器人猫我也杀给你看\000" // 27+33
    "星球触觉与银河级混沌机器人\000" // 27+51
    "赤红鬼神\000" // 28+28
    "制服与深山闭关\000" // 28+29
    "不动之拳，不屈之盾\000" // 28+30
    "鬼神与转生之蛇\000" // 28+31
    "业火恶鬼与沙漠贤者之石\000" // 28+32
    "鬼与斩鬼之人\000" // 28+33
    "赤红鬼神与月之公主\000" // 28+51
    "浅上女学院双璧\000" // 29+29
    "女学院临时护卫\000" // 29+30
    "长着哥哥面孔的蛇\000" // 29+31
    "优等生大小姐与灭亡演算器\000" // 29+32
    "制服与和服\000" // 29+33
    "公主降临女学院\000" // 29+51
    "伽马列二重奏\000" // 30+30
    "落于圣盾之雷\000" // 30+31
    "拯救挚友之盾与异变的挚友\000" // 30+32
    "弦之共鸣与刃之闪光\000" // 30+33
    "守护星之公主的盾\000" // 30+51
    "无限转生之蛇\000" // 31+31
    "阿卡夏之蛇与阿特拉斯的终末\000" // 31+32
    "斩断轮回的直死\000" // 31+33
    "痴恋明月之蛇\000" // 31+51
    "双子赫尔墨斯·双重演算的终焉\000" // 32+32
    "连接根源之瞳与人类史之砂\000" // 32+33
    "星球记忆与记录人类之砂\000" // 32+51
    "式与织的境界\000" // 33+33
    "根源与星之意志\000" // 33+51
    "星之原型\000"; // 51+51
static_assert(sizeof(kPoolZh) == 12210);

inline constexpr char kPoolKor[] =
    "아틀라스의 연금술사\000" // 00+00
    "진조와 연금술사\000" // 00+01
    "노 라이프·노 블러드\000" // 00+02
    "아가씨와 연금술사\000" // 00+03
    "캐릭터성이 겹칩니다.\000" // 00+05
    "토오노가 지하의 양대 박사\000" // 00+06
    "한여름 밤의 꿈\000" // 00+07
    "이집션 차이니 킥\000" // 00+08
    "코드: 우로보로스\000" // 00+09
    "탐욕과 폭식\000" // 00+10
    "타타리의 밤\000" // 00+11
    "바이러스 & 환자\000" // 00+12
    "기가 센 아가씨와 연금술사\000" // 00+13
    "과학적으로 있을 수 없습니다\000" // 00+14
    "암살자와 연금술사\000" // 00+15
    "연금술과 거대화의 오산\000" // 00+16
    "원조 뒷골목 동맹\000" // 00+17
    "몽마와 연금술사\000" // 00+18
    "아틀라스의 총과 성전\000" // 00+19
    "생물학적으로 있을 수 없습니다\000" // 00+20
    "클라인 마기스\000" // 00+22
    "제2차 뒷골목 동맹\000" // 00+23
    "이젠 은하적으로 있을 수 없습니다\000" // 00+25
    "아틀라스 병기를 넘은 흑묘 로봇\000" // 00+27
    "침묵의 전우\000" // 00+28
    "학원 대항 두뇌전\000" // 00+29
    "뒷골목 동맹\000" // 00+30
    "뱀과 연산식\000" // 00+31
    "연산 끝에 도달한 자신\000" // 00+32
    "에테라이트와 직사\000" // 00+33
    "아틀라스와 별의 혼\000" // 00+51
    "진조의 공주님\000" // 01+01
    "여자의 우정·메가톤 펀치\000" // 01+02
    "아가씨와 공주님\000" // 01+03
    "메이드와 공주님\000" // 01+05
    "재미있으면 뭐든지 OK! 콤비\000" // 01+06
    "문라이트 러버즈\000" // 01+07
    "사부님은 변덕쟁이 뱀파이어\000" // 01+08
    "천 년의 헛수고\000" // 01+09
    "진조와 혼돈\000" // 01+10
    "골드 & 퍼플 뱀프\000" // 01+11
    "천년성의 공주님들\000" // 01+12
    "피의 영애와 흡혈희\000" // 01+13
    "흡혈 로봇 메카히스이\000" // 01+14
    "워킹 데드 맨\000" // 01+15
    "특대 히로인 대결!?\000" // 01+16
    "진·고양이와 쥐 팀\000" // 01+17
    "원조·고양이 팀\000" // 01+18
    "공주님과 흡혈귀 사냥꾼\000" // 01+19
    "초 진월담 월희\000" // 01+20
    "듀얼 오브 톱\000" // 01+22
    "아군끼리 물어뜯는 고양이 팀\000" // 01+23
    "거기 고양이, 금연 좀 하라고\000" // 01+25
    "진조와 은하파괴급 슈퍼 고양이 로봇\000" // 01+27
    "2001만 파워즈\000" // 01+28
    "공주님의 학교 견학\000" // 01+29
    "하얀 공주와 방패의 기사\000" // 01+30
    "진조와 사도의 인연\000" // 01+31
    "멸망을 부를 현자의 돌과 진조 왕족\000" // 01+32
    "공주님과 경계의 소녀\000" // 01+33
    "하얀 진조와 붉은 진조\000" // 01+51
    "매장기관의 대행자\000" // 02+02
    "봉우리보다 화려하게\000" // 02+03
    "슛! 슛! 슛!\000" // 02+05
    "카레를 둘러싼 투쟁\000" // 02+06
    "똑같은 안경\000" // 02+07
    "카레는 아직 못 먹어요\000" // 02+08
    "블러드 로드 크루세이드\000" // 02+09
    "혼돈과 대행자\000" // 02+10
    "블러드 로드 레콩키스타\000" // 02+11
    "흑과 백의 처형인\000" // 02+12
    "미사키초의 밤을 지키는 모임\000" // 02+13
    "메카와 카레\000" // 02+14
    "문 나이트 라이너\000" // 02+15
    "거대 영애와 카레 선배\000" // 02+16
    "독수리와 쥐 팀\000" // 02+17
    "그대, 유혹하지 말지어다\000" // 02+18
    "제7성전 완전 해방\000" // 02+19
    "알려줘요! 시엘 선생님\000" // 02+20
    "연상 누님즈 / 톱 오브 슈터\000" // 02+22
    "꿈의 카레 케이크 쇼\000" // 02+23
    "알려줘! 네코 카오스 교수\000" // 02+25
    "매장기관·의문의 거대 고양이 병기 회수\000" // 02+27
    "오니와 활\000" // 02+28
    "방과 후 카레 동호회\000" // 02+29
    "대행자와 방패의 기사\000" // 02+30
    "전생자와 대행자\000" // 02+31
    "성당교회·이단 현자의 돌 봉인반\000" // 02+32
    "흑건과 서슬 퍼런 칼날\000" // 02+33
    "매장기관과 별의 공주\000" // 02+51
    "토오노가 당주로 괜찮으시죠?\000" // 03+03
    "주인과 사용인(올바른 역학관계)\000" // 03+05
    "주인과 사용인(미묘한 역학관계)\000" // 03+06
    "사연은 많지만 사이좋은 남매\000" // 03+07
    "레드 텐션 시스터즈!\000" // 03+08
    "악몽의 지젤\000" // 03+09
    "폭식과 억압\000" // 03+10
    "피를 빠는 아가씨들\000" // 03+11
    "마왕과 아가씨\000" // 03+12
    "반전충동\000" // 03+13
    "명령 계통 대혼란\000" // 03+14
    "...가끔은 이런 것도 괜찮은데요\000" // 03+15
    "보고 싶지 않던 또 하나의 나\000" // 03+16
    "사용인으로라면 허락해 드리죠\000" // 03+17
    "당주와 집고양이\000" // 03+18
    "함발과 성전\000" // 03+19
    "상극인 자들\000" // 03+20
    "아가씨와 마법사\000" // 03+22
    "아가씨 클럽·성격 편\000" // 03+23
    "지독하게 상극인 자들\000" // 03+25
    "당주도 기가 막히는 악의 고양이 요새\000" // 03+27
    "오니의 후예\000" // 03+28
    "아사가미 여학원\000" // 03+29
    "일주일에 한 번 대련\000" // 03+30
    "토오노가의 인연\000" // 03+31
    "약탈의 붉은빛과 기억을 쌓는 모래\000" // 03+32
    "토오노와 료우기의 후계자\000" // 03+33
    "당주와 공주님의 만찬회\000" // 03+51
    "저택의 사용인\000" // 05+05
    "히스이 & 코하쿠\000" // 05+06
    "당신이 저의 주인님\000" // 05+07
    "철권 소녀와 철의 장막\000" // 05+08
    "타타리 나라의 앨리스\000" // 05+09
    "댄디와 메이드 아가씨\000" // 05+10
    "타타리 시온과 메이드보일드 원더랜드\000" // 05+11
    "마왕 나라의 앨리스\000" // 05+12
    "말괄량이 당주를 둘러싼 모험\000" // 05+13
    "어느 쪽이 진짜?\000" // 05+14
    "토오노 저택 살인사건\000" // 05+15
    "아키하 님, 저택이 무너집니다\000" // 05+16
    "소심한 소녀들\000" // 05+17
    "과묵한 동거인\000" // 05+18
    "청소와 정화\000" // 05+19
    "무섭지 않아, 무섭지 않아\000" // 05+20
    "메이리시 위저즈\000" // 05+22
    "매실 케이크만은 용서 못 해\000" // 05+23
    "담배는 몸에 좋지 않습니다\000" // 05+25
    "무표정 메이드와 불사신 강철 고양이\000" // 05+27
    "과묵한 사람들\000" // 05+28
    "아가씨, 마중 나왔습니다\000" // 05+29
    "저택 경비는 완벽합니다\000" // 05+30
    "뱀은 사양하겠습니다\000" // 05+31
    "정적의 시종과 영원의 모래시계\000" // 05+32
    "요리는 료우기 씨께 맡겨요\000" // 05+33
    "천년성의 메이드 아가씨\000" // 05+51
    "앞치마의 악마\000" // 06+06
    "주사만은 제발 봐주세요\000" // 06+07
    "코하쿠는 굉장해\000" // 06+08
    "각본가와 엉터리 감독\000" // 06+09
    "책사와 혼돈\000" // 06+10
    "세계 전복 위원회\000" // 06+11
    "악마술사 코하쿳치\000" // 06+12
    "분명 속고 있어\000" // 06+13
    "코하쿠의 위협적인 테크놀로지\000" // 06+14
    "주인과 사용인(악마가 패배하는 날)\000" // 06+15
    "제4의 스타일·코하쿠의 소행\000" // 06+16
    "새로운 장기말이 생겼습니다\000" // 06+17
    "주방의 단짝 콤비\000" // 06+18
    "일곱 가지 도구와 제7성전\000" // 06+19
    "이 콤비는 해체입니다!\000" // 06+20
    "데빌즈 스마일 픽서즈\000" // 06+22
    "남몰래 라이벌\000" // 06+23
    "어이 앞치마, 내 담배에 불 좀 붙여\000" // 06+25
    "코하쿠 씨, 개조가 과해요!\000" // 06+27
    "해바라기와 사자\000" // 06+28
    "도시락은 실험 중\000" // 06+29
    "그 방패, 개조해 볼까요?\000" // 06+30
    "불로불사의 약이랍니다\000" // 06+31
    "약사의 미소와 황금 연금 모래\000" // 06+32
    "대나무 빗자루와 일본도\000" // 06+33
    "천년성 대청소 작전\000" // 06+51
    "달을 꿰뚫다\000" // 07+07
    "돌격 차이나 파라다이스\000" // 07+08
    "룰 머더\000" // 07+09
    "혼돈을 다스리는 자\000" // 07+10
    "진수성찬이 눈앞에 있습니다\000" // 07+11
    "아포토시스 오버드라이브\000" // 07+12
    "오빠신과 귀신 여동생\000" // 07+13
    "드릴, 빔은 모두의 로망\000" // 07+14
    "일곱 밤의 달\000" // 07+15
    "오라버니, 각오는 되셨겠죠?\000" // 07+16
    "짝사랑·거리 0, 여전히 진행 중\000" // 07+17
    "뷰티풀 데이드림\000" // 07+18
    "선배, 안 무거우세요?\000" // 07+19
    "어이 안경, 고양이 캔 좀 칼로 따\000" // 07+20
    "정의의 사도 주식회사(사장과 비서)\000" // 07+22
    "화이트 스노우 신데렐라\000" // 07+23
    "666분할\000" // 07+25
    "직사의 마안 vs 불사신 666\000" // 07+27
    "수월선영\000" // 07+28
    "오라버니, 딴 데 들르지 마세요\000" // 07+29
    "나이프와 현방패\000" // 07+30
    "직사와 전생\000" // 07+31
    "죽음의 선과 멸망을 연산하는 모래\000" // 07+32
    "두 개의 직사\000" // 07+33
    "달을 죽인 소년과 공주님\000" // 07+51
    "돌격 차이나 걸\000" // 08+08
    "감독님, 다음은 에콜 작품인가요?\000" // 08+09
    "자이언트 판다 없는 동물원\000" // 08+10
    "차이니즈 마켓·슈퍼 걸\000" // 08+11
    "파워퍼프 걸 & 레이디\000" // 08+12
    "귀신 여동생과 돌격 여동생\000" // 08+13
    "미야코의 목인권\000" // 08+14
    "판다를 향한 머나먼 길\000" // 08+15
    "꼬마 권사와 거대 언니\000" // 08+16
    "사촌 여동생과 반 친구\000" // 08+17
    "소녀와 검은 고양이\000" // 08+18
    "팔극권과 제7성전\000" // 08+19
    "숙명의 라이벌\000" // 08+20
    "마술과 권법을 합친 완전히 새로운 콤비\000" // 08+22
    "소녀와 흰 고양이\000" // 08+23
    "혼돈의 라이벌\000" // 08+25
    "팔극권으로 때리는 슈퍼 고양이 로봇\000" // 08+27
    "수험도라든가 권법이라든가\000" // 08+28
    "오빠 쟁탈전, 다시 한번!\000" // 08+29
    "방패 좀 빌려줘, 언니!\000" // 08+30
    "팔극권 대 뇌격\000" // 08+31
    "모래 거인과 맞붙는 꼬마 권사\000" // 08+32
    "맨손으로도 강하다고!\000" // 08+33
    "공주님과 권법 소녀\000" // 08+51
    "나이트 온 더 블러드 라이어\000" // 09+09
    "엘더 타이틀\000" // 09+10
    "명계의 모래, 거짓말의 왕\000" // 09+11
    "엔드 그랑 기뇰\000" // 09+12
    "블랙 시네마·메타 사디즘\000" // 09+13
    "킬봇 호러 쇼\000" // 09+14
    "섀도 엔터·가톨리시즘\000" // 09+15
    "악몽의 거대 극장\000" // 09+16
    "감독과 신인\000" // 09+17
    "악몽과 몽마\000" // 09+18
    "소문을 꿰뚫는 성철퇴\000" // 09+19
    "그야말로 악몽\000" // 09+20
    "브레이커 & 딜러\000" // 09+22
    "타타리의 잔재\000" // 09+23
    "더 지독한 악몽\000" // 09+25
    "타타리가 낳은 최흉 개그 병기\000" // 09+27
    "무음 극단\000" // 09+28
    "여학원 7대 불가사의\000" // 09+29
    "3년 전 못다 한 승부를\000" // 09+30
    "타타리와 전생의 뱀\000" // 09+31
    "악몽을 계승한 황금 모래\000" // 09+32
    "종막을 보는 눈\000" // 09+33
    "붉은 달, 마지막 막\000" // 09+51
    "혼돈의 짐승\000" // 10+10
    "타타리와 혼돈\000" // 10+11
    "마왕과 비상식량\000" // 10+12
    "블러드 정크 드링커\000" // 10+13
    "그 발상(메카)은 못 했군\000" // 10+14
    "킬링 서커스\000" // 10+15
    "666마리 짐승과 거대 당주\000" // 10+16
    "대선배와 신참\000" // 10+17
    "몽마와 혼돈\000" // 10+18
    "666과 제7\000" // 10+19
    "667번째 친구\000" // 10+20
    "코스모스 & 카오스\000" // 10+22
    "아저씨와 로리타\000" // 10+23
    "나 이제 지쳤어, 네코라슈\000" // 10+25
    "원조 카오스와 강철의 666\000" // 10+27
    "오니와 짐승\000" // 10+28
    "여학원에 동물원이 왔다\000" // 10+29
    "짐승 떼와 성스러운 방패\000" // 10+30
    "혼돈과 아카샤의 뱀\000" // 10+31
    "혼돈의 짐승 떼와 질서의 연산 모래\000" // 10+32
    "666개의 죽음의 선\000" // 10+33
    "별의 공주와 혼돈의 짐승\000" // 10+51
    "타타리의 후계자\000" // 11+11
    "데저트 노이즈·로스트 월드\000" // 11+12
    "피의 폭주\000" // 11+13
    "...이거 사실 타타리랑 상관없죠?\000" // 11+14
    "살인귀와 흡혈귀\000" // 11+15
    "폭주한 진홍과 칠흑의 충동\000" // 11+16
    "흡혈귀화 진행 중\000" // 11+17
    "클라인 배드 드림\000" // 11+18
    "흡혈귀에게 말뚝을\000" // 11+19
    "고양이가 아니라 네코라는 생물입니다\000" // 11+20
    "타타리와 마법사\000" // 11+22
    "마이크로월드 디자이너즈\000" // 11+23
    "...히치○크에게 사과하세요\000" // 11+25
    "흡혈귀와 우주급 고양이형 결전 병기\000" // 11+27
    "오니와 흡혈귀\000" // 11+28
    "교복에 피는 금물\000" // 11+29
    "그래도 너를 지키겠어\000" // 11+30
    "피에 숨어든 뱀\000" // 11+31
    "흡혈 충동과 헤르메스의 종착점\000" // 11+32
    "갈증의 끝\000" // 11+33
    "붉은 달과 피의 갈증\000" // 11+51
    "타락한 진조\000" // 12+12
    "투 파나틱 엠프레스\000" // 12+13
    "마왕 신군·메카노이드\000" // 12+14
    "둠스데이\000" // 12+15
    "이성을 버린 양대 폭군\000" // 12+16
    "V·V·V\000" // 12+17
    "마왕과 몽마\000" // 12+18
    "폭주 진조 토벌령\000" // 12+19
    "고양이 속성을 잃었으니 네코가 아니다\000" // 12+20
    "마왕과 마법사\000" // 12+22
    "타락한 정령들\000" // 12+23
    "이놈은 마왕군 최고의 잔챙이!\000" // 12+25
    "붉은 달과 666번 멸망하는 세계\000" // 12+27
    "오니와 마왕\000" // 12+28
    "교칙 위반 흡혈희\000" // 12+29
    "발톱을 막는 성스러운 방패\000" // 12+30
    "피의 맹약, 천 년의 저주\000" // 12+31
    "광기의 공주와 인류를 담은 모래\000" // 12+32
    "폭주를 끊는 칼날\000" // 12+33
    "붉은 달의 두 얼굴\000" // 12+51
    "적주의 화신\000" // 13+13
    "...도대체 얼마짜리인 걸까...?\000" // 13+14
    "반전 남매\000" // 13+15
    "홍적주·초거대화 버전\000" // 13+16
    "삿칭, 결사의 라이벌 선언\000" // 13+17
    "요괴 고양이 동료?\000" // 13+18
    "적주와 칠흑의 성철퇴\000" // 13+19
    "진·요괴 고양이 동료\000" // 13+20
    "......뭔가 닮지 않았어?\000" // 13+22
    "아가씨 클럽·츤데레 편\000" // 13+23
    "그러니까 담배 좀 끊으라니까\000" // 13+25
    "불꽃 머리카락과 로켓 냥펀치\000" // 13+27
    "홍적주\000" // 13+28
    "붉은 머리는 교칙 위반?\000" // 13+29
    "붉은 머리와 현방패\000" // 13+30
    "토오노에 깃든 두 업보\000" // 13+31
    "홍련의 반전과 잿더미의 모래바람\000" // 13+32
    "반전의 끝, 경계의 너머\000" // 13+33
    "홍적주와 붉은 달\000" // 13+51
    "M×M×M×M\000" // 14+14
    "메카에겐 똑같이 모셔야 할 분\000" // 14+15
    "대괴수용 메이드 로봇 출격\000" // 14+16
    "하이퍼 암 그래플러즈\000" // 14+17
    "긴 대사는 잘 못합니다\000" // 14+18
    "중무장 메이드 계획\000" // 14+19
    "네코와 메카 메이드\000" // 14+20
    "아이언 메이든·애프터버너\000" // 14+22
    "전자 메이드는 흰 고양이의 꿈을 꾸는가\000" // 14+23
    "이제 아무도 모른다\000" // 14+25
    "꿈의 로봇대전(고양이 포함)\000" // 14+27
    "속·과묵한 사람들\000" // 14+28
    "등교용 메카히스이\000" // 14+29
    "장갑과 성스러운 방패\000" // 14+30
    "충전은 번개로 부탁드립니다\000" // 14+31
    "전자연산 대결·헤르메스 vs 메카\000" // 14+32
    "기계에도 죽음은 있다\000" // 14+33
    "천 년 보증 포함입니다\000" // 14+51
    "살인귀\000" // 15+15
    "썰어낼 수 없는 거대한 여동생\000" // 15+16
    "굽이치는 월하의 참극\000" // 15+17
    "몽마와 암살자\000" // 15+18
    "나나야와 제7성전\000" // 15+19
    "어라, 18분할해 버렸나...?\000" // 15+20
    "정의의 사도 주식회사(사장과 궂은일 담당)\000" // 15+22
    "언밸런스·위피·해피?\000" // 15+23
    "...찌든 담배 냄새 좀 빼 줬으면 해\000" // 15+25
    "극사·나나야도 튕겨내는 장갑\000" // 15+27
    "레드 라이온\000" // 15+28
    "밤의 학교를 조심하세요\000" // 15+29
    "암살자와 수호기사\000" // 15+30
    "뱀을 사냥하는 거미\000" // 15+31
    "꿈의 암살자와 세계를 끝내는 모래\000" // 15+32
    "나나야와 료우기의 칼날\000" // 15+33
    "월하의 암살자와 공주\000" // 15+51
    "더블 거대 아키하·토오노 저택 붕괴\000" // 16+16
    "삿칭이 올려다보는 토오노의 거대한 그림자\000" // 16+17
    "검은 고양이와 천장을 뚫는 영애\000" // 16+18
    "제7성전·거대 표적용\000" // 16+19
    "개그 시공의 거대 피해자\000" // 16+20
    "제5마법과 거대 당주 빔\000" // 16+22
    "몽마가 비웃는 거대화의 비극\000" // 16+23
    "보스 러시 최종 심사조\000" // 16+25
    "거대 영애 × 거대 흑묘 로봇 대결전\000" // 16+27
    "토오노와 키시마·거구의 격돌\000" // 16+28
    "교복 사이즈 초과(특대)\000" // 16+29
    "방패로도 못 막는 따귀\000" // 16+30
    "전생의 뱀도 놀란 거대 홍련\000" // 16+31
    "AA 양대 거두·홍련과 황금 모래\000" // 16+32
    "거대해도 죽음의 선은 있다\000" // 16+33
    "별을 다스리는 공주와 저택을 부수는 여동생\000" // 16+51
    "박복한 흡혈 소녀\000" // 17+17
    "밤을 달리는 두 사람\000" // 17+18
    "봐주세요, 시엘 선배!\000" // 17+19
    "겟차 2\000" // 17+20
    "신참 흡혈귀, 혼나다\000" // 17+22
    "제3차 뒷골목 동맹\000" // 17+23
    "카오스한 데자뷔\000" // 17+25
    "뒷골목 동맹·의문의 거대 조력자\000" // 17+27
    "적·즉·극!\000" // 17+28
    "방과 후의 연적\000" // 17+29
    "뒷골목의 방패와 송곳니\000" // 17+30
    "사도 신참과 대선배\000" // 17+31
    "고갈정원과 희망을 봉인하는 모래\000" // 17+32
    "고갈정원과 공의 경계\000" // 17+33
    "뒷골목에서 천년성으로\000" // 17+51
    "검은 몽마\000" // 18+18
    "카레 꿈을 꾸는 검은 고양이\000" // 18+19
    "검은 고양이와 이도 저도 아닌 네코\000" // 18+20
    "몽마와 마법사\000" // 18+22
    "백과 흑의 론도\000" // 18+23
    "지옥뱃속의 악몽\000" // 18+25
    "작은 검은 고양이와 커다란 흑묘 로봇\000" // 18+27
    "귀신과 몽마\000" // 18+28
    "검은 고양이를 가방에 숨기고\000" // 18+29
    "자장가는 현의 울림\000" // 18+30
    "전생자가 꾸는 꿈\000" // 18+31
    "꿈의 사역마와 기억의 사구\000" // 18+32
    "꿈과 현실의 경계\000" // 18+33
    "공주님과 검은 사역마\000" // 18+51
    "매장기관의 중화력\000" // 19+19
    "알려줘요! 무장 선생님\000" // 19+20
    "마탄과 성전\000" // 19+22
    "성철퇴와 고드름\000" // 19+23
    "금연은 성전의 힘으로\000" // 19+25
    "완전무장 vs 최종결전 고양이 로봇\000" // 19+27
    "금강과 성철퇴\000" // 19+28
    "교문 앞의 중무장\000" // 19+29
    "제7성전과 정식외전\000" // 19+30
    "전생을 끊는 검은 말뚝\000" // 19+31
    "이단심문·오시리스 토멸 작전\000" // 19+32
    "불사를 죽이는 두 칼날\000" // 19+33
    "별에 닿을까, 이 성철퇴\000" // 19+51
    "샌드백커즈\000" // 20+20
    "게 대 새우\000" // 20+22
    "흰 고양이와 모자이크 고양이\000" // 20+23
    "그레이트 올드 네코즈\000" // 20+25
    "그레이트 캣츠·최종병기 기동\000" // 20+27
    "네네네의 키시마\000" // 20+28
    "아사가미 여학원 네코부\000" // 20+29
    "네코 흡입 기사단\000" // 20+30
    "고양이 목숨은 아홉, 뱀은 몇?\000" // 20+31
    "고양이 모래 취급 엄금! 오시리스의 모래\000" // 20+32
    "네코의 경계\000" // 20+33
    "원초의 네코\000" // 20+51
    "매직 거너·미스 블루\000" // 22+22
    "이스케이프 아가시온\000" // 22+23
    "금연해 주지 않을래?\000" // 22+25
    "마법사와 세계 멸망 폭탄 666\000" // 22+27
    "사문과 변재천\000" // 22+28
    "방과 후 마법 교실\000" // 22+29
    "푸른 빛과 은빛 방패\000" // 22+30
    "제5마법과 전생술\000" // 22+31
    "시간을 다루는 마법과 미래를 연산하는 모래\000" // 22+32
    "경계와 마법\000" // 22+33
    "별의 목소리와 제5마법\000" // 22+51
    "하얀 몽마\000" // 23+23
    "댄디 카오스와 츤데레 로리타\000" // 23+25
    "하얀 몽마와 칠흑의 G666\000" // 23+27
    "얼음과 불꽃\000" // 23+28
    "교복이 어울리는 아가씨들\000" // 23+29
    "흰 고양이와 낮잠 기사\000" // 23+30
    "얼음과 번개의 협주곡\000" // 23+31
    "꿈의 지배자와 정신을 담은 현자의 돌\000" // 23+32
    "눈 내리는 밤의 경계\000" // 23+33
    "하얀 꿈, 하얀 공주\000" // 23+51
    "슈퍼 샌드백커즈\000" // 25+25
    "숙명의 대결·동귀어진의 끝에\000" // 25+27
    "술도 담배도 도박도 너무 좋아합니다\000" // 25+28
    "교내는 금연입니다!\000" // 25+29
    "방패 뒤에서 피우지 마!\000" // 25+30
    "혼돈의 네코와 전생의 뱀\000" // 25+31
    "카오스 고양이와 아틀라스 최종 연산\000" // 25+32
    "그 연기, 벨 수 있나?\000" // 25+33
    "천년성도 금연이냐고\000" // 25+51
    "더블 G666·세계 멸망 1332회\000" // 27+27
    "오니의 강권과 강철 드릴 고양이\000" // 27+28
    "아사가미 여학원·거대 고양이 로봇 습격\000" // 27+29
    "정식외전 vs 초합금 고양이 보디\000" // 27+30
    "영원의 뱀과 불사신 666\000" // 27+31
    "개그 초병기와 진지한 종말 병기\000" // 27+32
    "로봇 고양이라도 죽여 보이겠어\000" // 27+33
    "별의 촉각과 은하급 카오스 로봇\000" // 27+51
    "붉은 귀신\000" // 28+28
    "교복과 입산 수행\000" // 28+29
    "부동의 주먹, 불굴의 방패\000" // 28+30
    "귀신과 전생의 뱀\000" // 28+31
    "업화의 오니와 사막의 현자의 돌\000" // 28+32
    "오니와 오니를 베는 자\000" // 28+33
    "붉은 귀신과 달의 공주\000" // 28+51
    "아사가미 여학원의 쌍벽\000" // 29+29
    "여학원의 임시 호위\000" // 29+30
    "오라버니 얼굴을 한 뱀\000" // 29+31
    "우등생 영애와 멸망의 연산기\000" // 29+32
    "교복과 기모노\000" // 29+33
    "여학원에 공주님 강림\000" // 29+51
    "가말리엘 이중주\000" // 30+30
    "성스러운 방패에 떨어지는 번개\000" // 30+31
    "절친을 구하는 방패와 변해 버린 절친\000" // 30+32
    "현의 울림과 칼날의 섬광\000" // 30+33
    "별의 공주를 지키는 방패\000" // 30+51
    "무한전생의 뱀\000" // 31+31
    "아카샤의 뱀과 아틀라스의 종말\000" // 31+32
    "윤회를 끊는 직사\000" // 31+33
    "달을 사모한 뱀\000" // 31+51
    "쌍둥이 헤르메스·이중 연산의 종언\000" // 32+32
    "근원에 닿은 눈동자와 인류사의 모래\000" // 32+33
    "별의 기억과 인류를 기록하는 모래\000" // 32+51
    "식(式)과 직(織)의 경계\000" // 33+33
    "근원과 별의 의지\000" // 33+51
    "별의 원형\000"; // 51+51
static_assert(sizeof(kPoolKor) == 14922);

inline constexpr char kPoolRus[] =
    "Алхимики Атласа\000" // 00+00
    "Истинный Предок и алхимик\000" // 00+01
    "Без жизни, без крови\000" // 00+02
    "Барышня и алхимик\000" // 00+03
    "Наши типажи совпадают.\000" // 00+05
    "Два доктора подвала Тоно\000" // 00+06
    "Сон в летнюю ночь\000" // 00+07
    "Египетско-китайский пинок\000" // 00+08
    "Код: Уроборос\000" // 00+09
    "Алчность и обжорство\000" // 00+10
    "Ночь ТАТАРИ\000" // 00+11
    "Вирус и пациент\000" // 00+12
    "Дерзкая барышня и алхимик\000" // 00+13
    "Научно невозможно\000" // 00+14
    "Убийца и алхимик\000" // 00+15
    "Просчёт алхимии и гигантизма\000" // 00+16
    "Первый Альянс Подворотни\000" // 00+17
    "Суккуб и алхимик\000" // 00+18
    "Пистолет Атласа и Писание\000" // 00+19
    "Биологически невозможно\000" // 00+20
    "Клейн-Магис\000" // 00+22
    "Второй Альянс Подворотни\000" // 00+23
    "Уже галактически невозможно\000" // 00+25
    "Чёрный кот-робот сильнее оружия Атласа\000" // 00+27
    "Молчаливые союзники\000" // 00+28
    "Битва умов академий\000" // 00+29
    "Альянс Подворотни\000" // 00+30
    "Змей и уравнение\000" // 00+31
    "Та я, к которой вёл расчёт\000" // 00+32
    "Эфирлайт и восприятие смерти\000" // 00+33
    "Атлас и душа планеты\000" // 00+51
    "Принцесса Истинных Предков\000" // 01+01
    "Женская дружба: мегатонный удар\000" // 01+02
    "Барышня и принцесса\000" // 01+03
    "Горничная и принцесса\000" // 01+05
    "Дуэт «Лишь бы было весело!»\000" // 01+06
    "Влюблённые под луной\000" // 01+07
    "Наставница — капризный вампир\000" // 01+08
    "Тысяча лет впустую\000" // 01+09
    "Истинный Предок и Хаос\000" // 01+10
    "Золотой и пурпурный вампиры\000" // 01+11
    "Принцессы Тысячелетнего замка\000" // 01+12
    "Барышня крови и принцесса-вампир\000" // 01+13
    "Робот-вампир Меха-Хисуи\000" // 01+14
    "Ходячий мертвец\000" // 01+15
    "Битва героинь размера XXL?!\000" // 01+16
    "Настоящие кошки-мышки\000" // 01+17
    "Первая кошачья команда\000" // 01+18
    "Принцесса и охотница на вампиров\000" // 01+19
    "Супер Сингэттан Цукихимэ\000" // 01+20
    "Дуэль на вершине\000" // 01+22
    "Грызущаяся кошачья команда\000" // 01+23
    "Эй, кот, бросай курить!\000" // 01+25
    "Истинный Предок и кот-робот, гроза галактик\000" // 01+27
    "20,01 миллиона сил\000" // 01+28
    "Экскурсия принцессы по школе\000" // 01+29
    "Белая принцесса и рыцарь щита\000" // 01+30
    "Судьба Истинного Предка и Мёртвого Апостола\000" // 01+31
    "Род Предков и гибельный Философский камень\000" // 01+32
    "Принцесса и девушка границы\000" // 01+33
    "Белый и алый Истинные Предки\000" // 01+51
    "Исполнители Агентства Захоронения\000" // 02+02
    "Великолепнее вершин\000" // 02+03
    "Стреляй! Стреляй! Стреляй!\000" // 02+05
    "Битва за карри\000" // 02+06
    "Парные очки\000" // 02+07
    "Карри тебе ещё рано\000" // 02+08
    "Кровавый путь: Крестовый поход\000" // 02+09
    "Хаос и Исполнитель\000" // 02+10
    "Кровавый путь: Реконкиста\000" // 02+11
    "Чёрный и белый палачи\000" // 02+12
    "Клуб защиты ночного Мисаки\000" // 02+13
    "Меха и карри\000" // 02+14
    "Лунный экспресс\000" // 02+15
    "Гигантша и сэмпай с карри\000" // 02+16
    "Команда орла и мыши\000" // 02+17
    "Не вводи во искушение\000" // 02+18
    "Седьмое Священное Писание: полное высвобождение\000" // 02+19
    "Научите, сэнсэй Сиэль!\000" // 02+20
    "Старшие сёстры / Топ-стрелки\000" // 02+22
    "Шоу карри-торта мечты\000" // 02+23
    "Научи, профессор Неко-Хаос!\000" // 02+25
    "Агентство Захоронения забирает которобота\000" // 02+27
    "Они и лук\000" // 02+28
    "Школьный клуб любителей карри\000" // 02+29
    "Исполнитель и рыцарь щита\000" // 02+30
    "Перерожденец и Исполнитель\000" // 02+31
    "Святая Церковь: отряд печати еретического Философского камня\000" // 02+32
    "Чёрные Ключи и блеск клинка\000" // 02+33
    "Агентство Захоронения и принцесса планеты\000" // 02+51
    "Глава дома Тоно вас устроит?\000" // 03+03
    "Хозяйка и слуга (как положено)\000" // 03+05
    "Хозяйка и слуга (шаткая власть)\000" // 03+06
    "Брат и сестра: дружны вопреки\000" // 03+07
    "Сестрички красного накала!\000" // 03+08
    "Кошмарная Жизель\000" // 03+09
    "Обжорство и подавление\000" // 03+10
    "Барышни-кровопийцы\000" // 03+11
    "Владыка демонов и барышня\000" // 03+12
    "Импульс инверсии\000" // 03+13
    "Полный хаос в субординации\000" // 03+14
    "...Изредка и так неплохо\000" // 03+15
    "Другая я, которую лучше не видеть\000" // 03+16
    "Как служанку я вас потерплю\000" // 03+17
    "Глава дома и домашняя кошка\000" // 03+18
    "Пленяющие волосы и Писание\000" // 03+19
    "Несовместимые\000" // 03+20
    "Барышня и волшебница\000" // 03+22
    "Клуб барышень: характер\000" // 03+23
    "Абсолютно несовместимые\000" // 03+25
    "Злая котокрепость: глава в шоке\000" // 03+27
    "Потомки они\000" // 03+28
    "Женская академия Асагами\000" // 03+29
    "Спарринг раз в неделю\000" // 03+30
    "Рок семьи Тоно\000" // 03+31
    "Алый отъём и песок памяти\000" // 03+32
    "Наследницы Тоно и Рёги\000" // 03+33
    "Званый ужин главы и принцессы\000" // 03+51
    "Слуги особняка\000" // 05+05
    "Хисуи и Кохаку\000" // 05+06
    "Вы мой господин\000" // 05+07
    "Железный кулак и железный занавес\000" // 05+08
    "Алиса в Стране ТАТАРИ\000" // 05+09
    "Денди и горничная\000" // 05+10
    "Сион-ТАТАРИ: Страна крутых горничных\000" // 05+11
    "Алиса в Стране Владыки\000" // 05+12
    "Охота на строптивую главу\000" // 05+13
    "Кто настоящая?\000" // 05+14
    "Убийство в особняке Тоно\000" // 05+15
    "Госпожа Акиха, дом рухнет\000" // 05+16
    "Застенчивые девушки\000" // 05+17
    "Молчаливые соседки\000" // 05+18
    "Уборка и очищение\000" // 05+19
    "Не страшно, не страшно\000" // 05+20
    "Мейлиш-волшебницы\000" // 05+22
    "Сливовый торт я не прощу\000" // 05+23
    "Курение вредно для здоровья\000" // 05+25
    "Невозмутимая горничная и бессмертный стальной кот\000" // 05+27
    "Молчаливые люди\000" // 05+28
    "Барышня, я за вами\000" // 05+29
    "Охрана особняка безупречна\000" // 05+30
    "Змеям вход воспрещён\000" // 05+31
    "Тихая служанка и вечные песочные часы\000" // 05+32
    "Готовку доверим Сики-сан\000" // 05+33
    "Горничная Тысячелетнего замка\000" // 05+51
    "Дьявол в фартуке\000" // 06+06
    "Только без уколов, прошу!\000" // 06+07
    "Кохаку потрясающая!\000" // 06+08
    "Сценарист и горе-режиссёр\000" // 06+09
    "Интриганка и Хаос\000" // 06+10
    "Комитет по захвату мира\000" // 06+11
    "Укротительница демонов Кохакутти\000" // 06+12
    "Её точно надули\000" // 06+13
    "Жуткие технологии Кохаку\000" // 06+14
    "Хозяин и слуга (поражение дьявола)\000" // 06+15
    "Четвёртый стиль: дело рук Кохаку\000" // 06+16
    "Появилась новая пешка\000" // 06+17
    "Дружный дуэт на кухне\000" // 06+18
    "Семь орудий и Седьмое Священное Писание\000" // 06+19
    "Этот дуэт распущен!\000" // 06+20
    "Кукловоды с улыбкой дьявола\000" // 06+22
    "Тайные соперницы\000" // 06+23
    "Эй, фартук, дай прикурить\000" // 06+25
    "Кохаку-сан, хватит улучшать!\000" // 06+27
    "Подсолнух и лев\000" // 06+28
    "Бэнто на стадии опытов\000" // 06+29
    "Может, улучшим ваш щит?\000" // 06+30
    "Вот снадобье бессмертия\000" // 06+31
    "Улыбка знахарки и золотой песок алхимии\000" // 06+32
    "Бамбуковая метла и катана\000" // 06+33
    "Уборка Тысячелетнего замка\000" // 06+51
    "Пронзая луну\000" // 07+07
    "Вперёд! Китайский рай\000" // 07+08
    "Убийца правил\000" // 07+09
    "Укротитель хаоса\000" // 07+10
    "Угощение прямо перед глазами\000" // 07+11
    "Апоптоз-овердрайв\000" // 07+12
    "Брат-бог и сестра-демон\000" // 07+13
    "Буры и лучи — общая мечта\000" // 07+14
    "Луна семи ночей\000" // 07+15
    "Брат, ты уже готов?\000" // 07+16
    "Невзаимная любовь в упор\000" // 07+17
    "Прекрасный сон наяву\000" // 07+18
    "Сэмпай, вам не тяжело?\000" // 07+19
    "Эй, очкарик, вскрой ножом банку кошачьего корма\000" // 07+20
    "АО «Справедливость» (шеф и секретарь)\000" // 07+22
    "Белоснежная Золушка\000" // 07+23
    "На 666 кусков\000" // 07+25
    "Мистические Глаза Восприятия Смерти vs Бессмертный 666\000" // 07+27
    "Яркая луна на воде\000" // 07+28
    "Брат, без обходных путей!\000" // 07+29
    "Нож и струнный щит\000" // 07+30
    "Восприятие смерти и перерождение\000" // 07+31
    "Линии Смерти и песок, вычисляющий гибель\000" // 07+32
    "Двойное восприятие смерти\000" // 07+33
    "Убийца луны и принцесса\000" // 07+51
    "Боевая девчонка в ципао\000" // 08+08
    "Режиссёр, дальше фильм от Ecole?\000" // 08+09
    "Зоопарк без панд\000" // 08+10
    "Супергёрл с китайского рынка\000" // 08+11
    "Суперкрошка и суперледи\000" // 08+12
    "Сестра-демон и сестра-таран\000" // 08+13
    "Кулак манекена Мияко-тян\000" // 08+14
    "Долгий путь к панде\000" // 08+15
    "Кроха-боец и гигантская сестра\000" // 08+16
    "Кузина и одноклассница\000" // 08+17
    "Девочка и чёрная кошка\000" // 08+18
    "Бацзицюань и Седьмое Священное Писание\000" // 08+19
    "Заклятые соперники\000" // 08+20
    "Новейший дуэт магии и кэмпо\000" // 08+22
    "Девочка и белая кошка\000" // 08+23
    "Хаотичные соперники\000" // 08+25
    "Бацзицюань по супер-котороботу\000" // 08+27
    "Сюгэндо там, кэмпо всякое\000" // 08+28
    "Снова битва за брата!\000" // 08+29
    "Сестричка, одолжи щит!\000" // 08+30
    "Бацзицюань против молнии\000" // 08+31
    "Кроха-боец против колосса песка\000" // 08+32
    "Я и без оружия сильна!\000" // 08+33
    "Принцесса и девочка-боец\000" // 08+51
    "Ночь Кровавого Лжеца\000" // 09+09
    "Титул Прародителей\000" // 09+10
    "Песок Аида, король лжи\000" // 09+11
    "Финал Гран-Гиньоля\000" // 09+12
    "Нуар-кино: мета-садизм\000" // 09+13
    "Хоррор-шоу киллботов\000" // 09+14
    "Теневое шоу: католицизм\000" // 09+15
    "Гигантский театр кошмаров\000" // 09+16
    "Режиссёр и дебютантка\000" // 09+17
    "Кошмар и суккуб\000" // 09+18
    "Святой молот против слухов\000" // 09+19
    "Сущий кошмар\000" // 09+20
    "Разрушитель и крупье\000" // 09+22
    "Осколки ТАТАРИ\000" // 09+23
    "Кошмар ещё хуже\000" // 09+25
    "Самое грозное оружие-шутка ТАТАРИ\000" // 09+27
    "Немая труппа\000" // 09+28
    "Семь тайн женской академии\000" // 09+29
    "Счёт трёхлетней давности\000" // 09+30
    "ТАТАРИ и змей перерождений\000" // 09+31
    "Золотой песок — наследник кошмара\000" // 09+32
    "Глаза, видящие финал\000" // 09+33
    "Алая Луна: последний акт\000" // 09+51
    "Звери Хаоса\000" // 10+10
    "ТАТАРИ и Хаос\000" // 10+11
    "Владыка демонов и сухпаёк\000" // 10+12
    "Запойные кровопийцы\000" // 10+13
    "О таком (мехе) я не думал\000" // 10+14
    "Цирк убийств\000" // 10+15
    "666 зверей и гигант-глава\000" // 10+16
    "Старейшина и новичок\000" // 10+17
    "Суккуб и Хаос\000" // 10+18
    "666 и Седьмое\000" // 10+19
    "667-й дружок\000" // 10+20
    "Космос и Хаос\000" // 10+22
    "Дяденька и лолита\000" // 10+23
    "Я так устал, Некораш...\000" // 10+25
    "Истинный Хаос и стальной 666\000" // 10+27
    "Они и зверь\000" // 10+28
    "В академию приехал зоопарк\000" // 10+29
    "Стая зверей и святой щит\000" // 10+30
    "Хаос и Змей Акаши\000" // 10+31
    "Стая зверей хаоса и вычисляющий песок порядка\000" // 10+32
    "666 линий смерти\000" // 10+33
    "Принцесса планеты и зверь Хаоса\000" // 10+51
    "Наследники ТАТАРИ\000" // 11+11
    "Шум пустыни: Затерянный мир\000" // 11+12
    "Буйство крови\000" // 11+13
    "...А ТАТАРИ тут вообще ни при чём, да?\000" // 11+14
    "Сацудзинки и вампир\000" // 11+15
    "Безудержный ало-чёрный порыв\000" // 11+16
    "Вампиризация в процессе\000" // 11+17
    "Кошмар Клейна\000" // 11+18
    "Кол для вампира\000" // 11+19
    "Не кошка, а существо Неко\000" // 11+20
    "ТАТАРИ и волшебница\000" // 11+22
    "Дизайнеры микромира\000" // 11+23
    "...Извинись перед Хичк*ком\000" // 11+25
    "Вампир и космический которобот\000" // 11+27
    "Они и вампир\000" // 11+28
    "Ни капли крови на форму\000" // 11+29
    "И всё же я защищу тебя\000" // 11+30
    "Змей, таящийся в крови\000" // 11+31
    "Жажда крови и предел Гермеса\000" // 11+32
    "Конец жажды\000" // 11+33
    "Алая Луна и жажда крови\000" // 11+51
    "Падшие Истинные Предки\000" // 12+12
    "Две одержимые императрицы\000" // 12+13
    "Новая армия Владыки: механоиды\000" // 12+14
    "Судный день\000" // 12+15
    "Две тиранши без рассудка\000" // 12+16
    "V.V.V.\000" // 12+17
    "Владыка демонов и суккуб\000" // 12+18
    "Приказ: усмирить буйного Истинного Предка\000" // 12+19
    "Утратив суть кота, оно не Неко\000" // 12+20
    "Владыка демонов и волшебница\000" // 12+22
    "Падшие элементали\000" // 12+23
    "Мельчайшая сошка армии Владыки!\000" // 12+25
    "Алая Луна и 666 концов света\000" // 12+27
    "Они и Владыка демонов\000" // 12+28
    "Вампирша вне школьных правил\000" // 12+29
    "Святой щит против когтей\000" // 12+30
    "Кровный обет, проклятье тысячи лет\000" // 12+31
    "Безумная принцесса и песок-ковчег\000" // 12+32
    "Клинок, рубящий безумие\000" // 12+33
    "Два лика Алой Луны\000" // 12+51
    "Воплощение Алой\000" // 13+13
    "...И сколько же это стоит?..\000" // 13+14
    "Брат и сестра в инверсии\000" // 13+15
    "Алая Киноварь: гигантская версия\000" // 13+16
    "Саттин бросает отчаянный вызов\000" // 13+17
    "Кошки-монстры?\000" // 13+18
    "Алая и чёрный святой молот\000" // 13+19
    "Настоящие кошки-монстры\000" // 13+20
    "...Мы не похожи?\000" // 13+22
    "Клуб барышень: цундэрэ\000" // 13+23
    "Сказала же, брось сигарету!\000" // 13+25
    "Огненные пряди и ракетный кото-удар\000" // 13+27
    "Алая Киноварь\000" // 13+28
    "Красные волосы против правил?\000" // 13+29
    "Алые волосы и струнный щит\000" // 13+30
    "Два рока дома Тоно\000" // 13+31
    "Алая инверсия и пепельный песок\000" // 13+32
    "Край инверсии, за гранью\000" // 13+33
    "Алая Киноварь и Алая Луна\000" // 13+51
    "M x M x M x M\000" // 14+14
    "Для меха объект службы один\000" // 14+15
    "Вылет мехи против кайдзю\000" // 14+16
    "Грэпплеры с суперруками\000" // 14+17
    "Не любим длинных речей\000" // 14+18
    "Проект «Тяжёлая горничная»\000" // 14+19
    "Неко и меха-горничная\000" // 14+20
    "Железная дева: форсаж\000" // 14+22
    "Снятся ли электрогорничной белые кошки?\000" // 14+23
    "Уже никто ничего не понимает\000" // 14+25
    "Битва роботов мечты (с котом)\000" // 14+27
    "Молчаливые люди 2\000" // 14+28
    "Школьная Меха-Хисуи\000" // 14+29
    "Броня и святой щит\000" // 14+30
    "Заряжайте меня молнией\000" // 14+31
    "Битва ЭВМ: Гермес vs Меха\000" // 14+32
    "И у машин есть смерть\000" // 14+33
    "С гарантией на 1000 лет\000" // 14+51
    "Сацудзинки\000" // 15+15
    "Сестрёнка, которую не нарезать\000" // 15+16
    "Извилистая трагедия под луной\000" // 15+17
    "Суккуб и убийца\000" // 15+18
    "Наная и Седьмое Священное Писание\000" // 15+19
    "Ой, вышло 18 кусков?..\000" // 15+20
    "АО «Справедливость» (шеф и чистильщик)\000" // 15+22
    "Шатко, слёзно, счастливо?\000" // 15+23
    "...Убери этот запах табака\000" // 15+25
    "Броня, отбившая Кёкуси: Наная\000" // 15+27
    "Красный лев\000" // 15+28
    "Берегись ночной школы\000" // 15+29
    "Убийца и рыцарь-страж\000" // 15+30
    "Паук, охотящийся на змея\000" // 15+31
    "Убийца из снов и песок, несущий конец света\000" // 15+32
    "Клинки Наная и Рёги\000" // 15+33
    "Лунный убийца и принцесса\000" // 15+51
    "Две G-Акихи: крах особняка Тоно\000" // 16+16
    "Саттин перед колоссом Тоно\000" // 16+17
    "Чёрная кошка и барышня до крыши\000" // 16+18
    "Седьмое Священное Писание против гигантов\000" // 16+19
    "Гигантская жертва гэгов\000" // 16+20
    "Пятая Истинная Магия и гигантский луч главы рода\000" // 16+22
    "Трагедия роста на смех суккубу\000" // 16+23
    "Финальный отбор «Босс-раша»\000" // 16+25
    "Битва великанов: барышня и чёрный кот-робот\000" // 16+27
    "Тоно и Кисима: битва титанов\000" // 16+28
    "Форма мала (размер XXL)\000" // 16+29
    "Пощёчина, пробивающая щит\000" // 16+30
    "Огромный жар, пугающий змея\000" // 16+31
    "Гиганты AA: пламя и златой песок\000" // 16+32
    "Линии смерти есть и у гиганта\000" // 16+33
    "Принцесса планеты и сестрёнка, крушащая дом\000" // 16+51
    "Невезучие вампирши\000" // 17+17
    "Бегущие сквозь ночь\000" // 17+18
    "Пощадите, сэмпай Сиэль!\000" // 17+19
    "Гэття 2\000" // 17+20
    "Вампиршу-новичка отчитали\000" // 17+22
    "Третий Альянс Подворотни\000" // 17+23
    "Хаотичное дежавю\000" // 17+25
    "Альянс Подворотни: загадочный гигант-помощник\000" // 17+27
    "Враг. Миг. Разгром!\000" // 17+28
    "Соперницы после уроков\000" // 17+29
    "Щит и клыки подворотни\000" // 17+30
    "Новичок и ветеран среди Мёртвых Апостолов\000" // 17+31
    "Сад Истощения и песок без надежд\000" // 17+32
    "Сад Истощения и Граница пустоты\000" // 17+33
    "Из подворотни в Тысячелетний замок\000" // 17+51
    "Чёрные суккубы\000" // 18+18
    "Сны чёрной кошки о карри\000" // 18+19
    "Чёрная кошка и кот ни то ни сё\000" // 18+20
    "Суккуб и волшебница\000" // 18+22
    "Рондо белого и чёрного\000" // 18+23
    "Кошмар Адского Брюха\000" // 18+25
    "Чёрный котёнок и огромный чёрный кот-робот\000" // 18+27
    "Бог-демон и суккуб\000" // 18+28
    "Чёрная кошка в портфеле\000" // 18+29
    "Колыбельная на струнах\000" // 18+30
    "Сон перерожденца\000" // 18+31
    "Фамильяр снов и дюна памяти\000" // 18+32
    "Граница сна и яви\000" // 18+33
    "Принцесса и чёрный фамильяр\000" // 18+51
    "Орудия Агентства Захоронения\000" // 19+19
    "Научите, вооружённый сэнсэй!\000" // 19+20
    "Магические пули и Писание\000" // 19+22
    "Святой молот и сосульки\000" // 19+23
    "Бросай курить силой Писания\000" // 19+25
    "Полное вооружение vs кот-робот решающей битвы\000" // 19+27
    "Адамант и святой молот\000" // 19+28
    "Тяжёлое вооружение у ворот школы\000" // 19+29
    "Седьмое Священное Писание и Официальный Апокриф\000" // 19+30
    "Чёрный кол против перерождений\000" // 19+31
    "Инквизиция: казнь Осириса\000" // 19+32
    "Два клинка, убивающие бессмертие\000" // 19+33
    "Достанет ли молот до планеты?\000" // 19+51
    "Боксёрские груши\000" // 20+20
    "Краб против креветки\000" // 20+22
    "Белая кошка и мозаичный кот\000" // 20+23
    "Великие Древние Неко\000" // 20+25
    "Великие Коты: запуск супероружия\000" // 20+27
    "Нэ-Нэ-Нэ но Кисима\000" // 20+28
    "Кошачий клуб академии Асагами\000" // 20+29
    "Орден нюхателей котов\000" // 20+30
    "У кота 9 жизней, а у змея?\000" // 20+31
    "Не для лотка! Прах Осириса\000" // 20+32
    "Граница Неко\000" // 20+33
    "Изначальный Неко\000" // 20+51
    "Магический стрелок Мисс Блю\000" // 22+22
    "Побег Агатиона\000" // 22+23
    "Может, бросишь курить?\000" // 22+25
    "Волшебница и бомба конца света 666\000" // 22+27
    "Сямон и Бэнтэн\000" // 22+28
    "Кружок магии после уроков\000" // 22+29
    "Синий свет и серебряный щит\000" // 22+30
    "Пятая Истинная Магия и искусство перерождения\000" // 22+31
    "Магия времени и песок, вычисляющий будущее\000" // 22+32
    "Граница и магия\000" // 22+33
    "Голос планеты и Пятая Истинная Магия\000" // 22+51
    "Белые суккубы\000" // 23+23
    "Денди Хаос и лолита-цундэрэ\000" // 23+25
    "Белый суккуб и Чёрный G666\000" // 23+27
    "Лёд и пламя\000" // 23+28
    "Барышни, которым к лицу форма\000" // 23+29
    "Белая кошка и сонный рыцарь\000" // 23+30
    "Концерт льда и молнии\000" // 23+31
    "Хозяйка снов и Философский камень, хранящий сознания\000" // 23+32
    "Граница снежной ночи\000" // 23+33
    "Белый сон, белая принцесса\000" // 23+51
    "Супер боксёрские груши\000" // 25+25
    "Бой судьбы: обоюдный крах\000" // 25+27
    "Люблю выпивку, табак и азарт\000" // 25+28
    "В школе курить запрещено!\000" // 25+29
    "Не кури за щитом!\000" // 25+30
    "Кот Хаоса и змей перерождений\000" // 25+31
    "Кот Хаоса и последний расчёт Атласа\000" // 25+32
    "А этот дым разрубишь?\000" // 25+33
    "И в Тысячелетнем замке нельзя курить?!\000" // 25+51
    "Два G666: 1332 конца света\000" // 27+27
    "Кулак они и стальной кот-бур\000" // 27+28
    "Гигантский кот-робот атакует академию Асагами\000" // 27+29
    "Официальный Апокриф против кота из суперсплава\000" // 27+30
    "Вечный змей и бессмертный 666\000" // 27+31
    "Шуточное супероружие и настоящее оружие Судного дня\000" // 27+32
    "Я убью даже кота-робота\000" // 27+33
    "Орган чувств планеты и хаос-робот галактического масштаба\000" // 27+51
    "Алые боги-демоны\000" // 28+28
    "Форма и отшельничество в горах\000" // 28+29
    "Незыблемый кулак, стойкий щит\000" // 28+30
    "Бог-демон и змей перерождений\000" // 28+31
    "Огненный демон и Философский камень пустыни\000" // 28+32
    "Они и рубящая они\000" // 28+33
    "Алый бог-демон и принцесса луны\000" // 28+51
    "Две гордости Женской академии Асагами\000" // 29+29
    "Временная охрана академии\000" // 29+30
    "Змей с лицом брата\000" // 29+31
    "Отличница и вычислитель конца\000" // 29+32
    "Форма и кимоно\000" // 29+33
    "Принцесса явилась в академию\000" // 29+51
    "Дуэт Гамалиила\000" // 30+30
    "Молния в святой щит\000" // 30+31
    "Щит спасения и другая подруга\000" // 30+32
    "Звон струн и блеск клинка\000" // 30+33
    "Щит принцессы планеты\000" // 30+51
    "Змей вечных перерождений\000" // 31+31
    "Змей Акаши и финал Атласа\000" // 31+32
    "Глаза смерти, рвущие сансару\000" // 31+33
    "Змей, тоскующий по луне\000" // 31+51
    "Гермесы-близнецы: конец двойного расчёта\000" // 32+32
    "Очи, связанные с Истоком, и песок истории людей\000" // 32+33
    "Память планеты и песок, летописец человечества\000" // 32+51
    "Граница Сики и СИКИ\000" // 33+33
    "Исток и воля планеты\000" // 33+51
    "Архетип планеты\000"; // 51+51
static_assert(sizeof(kPoolRus) == 23085);

inline constexpr char kPoolFra[] =
    "Alchimistes d'Atlas\000" // 00+00
    "Vraie Ancêtre et alchimiste\000" // 00+01
    "Ni vie ni sang\000" // 00+02
    "Demoiselle et alchimiste\000" // 00+03
    "Nos deux personnages se ressemblent.\000" // 00+05
    "Les deux grandes savantes du sous-sol des Tohno\000" // 00+06
    "Le Songe d'une nuit d'été\000" // 00+07
    "Coup de pied sino-égyptien\000" // 00+08
    "Code : Ouroboros\000" // 00+09
    "Avidité et gloutonnerie\000" // 00+10
    "La nuit de TATARI\000" // 00+11
    "Virus et patiente\000" // 00+12
    "Demoiselle au caractère bien trempé et alchimiste\000" // 00+13
    "Scientifiquement impossible\000" // 00+14
    "Assassin et alchimiste\000" // 00+15
    "Alchimie et gigantisme : une erreur de taille\000" // 00+16
    "L'Alliance de la Ruelle originelle\000" // 00+17
    "Succube et alchimiste\000" // 00+18
    "Pistolet d'Atlas et Écriture\000" // 00+19
    "Biologiquement impossible\000" // 00+20
    "Klein Magis\000" // 00+22
    "Deuxième Alliance de la Ruelle\000" // 00+23
    "Là, c'est galactiquement impossible\000" // 00+25
    "Le chat-robot noir surpasse les armes d'Atlas\000" // 00+27
    "Alliés taciturnes\000" // 00+28
    "Duel de cerveaux entre académies\000" // 00+29
    "Alliance de la Ruelle\000" // 00+30
    "Le serpent et l'équation\000" // 00+31
    "Moi, au terme des calculs\000" // 00+32
    "Etherlite et Perception de la Mort\000" // 00+33
    "Atlas et l'âme de la Planète\000" // 00+51
    "Princesse des Vrais Ancêtres\000" // 01+01
    "Amitié féminine : coup de poing d'une mégatonne\000" // 01+02
    "Demoiselle et princesse\000" // 01+03
    "Servante et princesse\000" // 01+05
    "Duo « Tout est permis tant qu'on s'amuse ! »\000" // 01+06
    "Amants au clair de lune\000" // 01+07
    "Mon maître est une vampire lunatique\000" // 01+08
    "Mille ans de peine perdue\000" // 01+09
    "Vraie Ancêtre et Chaos\000" // 01+10
    "Vampires d'or et de pourpre\000" // 01+11
    "Princesses du Château Millénaire\000" // 01+12
    "Dame de sang et princesse vampire\000" // 01+13
    "Mech-Hisui, le robot vampire\000" // 01+14
    "Un mort qui marche\000" // 01+15
    "Duel d'héroïnes taille XXL ?!\000" // 01+16
    "La vraie équipe du chat et de la souris\000" // 01+17
    "L'équipe originelle des minous\000" // 01+18
    "Princesse et chasseuse de vampires\000" // 01+19
    "Super Shingettan Tsukihime\000" // 01+20
    "Duel au sommet\000" // 01+22
    "L'équipe des minous qui se mordent entre eux\000" // 01+23
    "Hé, le chat, arrête de fumer !\000" // 01+25
    "Vraie Ancêtre et super chat-robot brise-galaxies\000" // 01+27
    "20 010 000 de puissance\000" // 01+28
    "La princesse visite l'école\000" // 01+29
    "Princesse blanche et chevalier au bouclier\000" // 01+30
    "Vraie Ancêtre et Apôtre Mort, destins liés\000" // 01+31
    "Pierre philosophale de la ruine et princesse des Vrais Ancêtres\000" // 01+32
    "Princesse et fille de la frontière\000" // 01+33
    "Vraies Ancêtres blanche et rouge\000" // 01+51
    "Exécuteurs de l'Agence d'Inhumation\000" // 02+02
    "D'une grâce plus relevée que les cimes\000" // 02+03
    "Tirez ! Tirez ! Tirez !\000" // 02+05
    "La guerre du curry\000" // 02+06
    "Lunettes assorties\000" // 02+07
    "Pas encore de curry pour moi\000" // 02+08
    "Croisade sur la route du sang\000" // 02+09
    "Chaos et l'Exécuteur\000" // 02+10
    "Reconquête de la route du sang\000" // 02+11
    "Bourreaux en noir et blanc\000" // 02+12
    "Comité de défense des nuits de Misaki\000" // 02+13
    "Mécha et curry\000" // 02+14
    "L'express de la nuit lunaire\000" // 02+15
    "Demoiselle géante et senpai du curry\000" // 02+16
    "L'aigle et la souris\000" // 02+17
    "Tu ne tenteras point ton prochain\000" // 02+18
    "Libération totale de la Septième Écriture\000" // 02+19
    "Expliquez-moi, prof Chiel !\000" // 02+20
    "Grandes sœurs, fines gâchettes\000" // 02+22
    "Spectacle de rêve : le gâteau au curry\000" // 02+23
    "Explique, prof Neco-Chaos !\000" // 02+25
    "Agence d'Inhumation : récupérer la mystérieuse arme féline géante\000" // 02+27
    "L'oni et l'arc\000" // 02+28
    "Club du curry après les cours\000" // 02+29
    "Exécuteur et chevalier au bouclier\000" // 02+30
    "Le réincarné et l'Exécuteur\000" // 02+31
    "Sainte Église : unité de scellement de la Pierre philosophale hérétique\000" // 02+32
    "Clés Noires et lame nue\000" // 02+33
    "Agence d'Inhumation et princesse de la Planète\000" // 02+51
    "La cheffe des Tohno vous convient-elle ?\000" // 03+03
    "Maîtresse et servante (hiérarchie respectée)\000" // 03+05
    "Maîtresse et servante (hiérarchie délicate)\000" // 03+06
    "Frère et sœur soudés malgré tout\000" // 03+07
    "Sœurs rouges sous tension !\000" // 03+08
    "Giselle de cauchemar\000" // 03+09
    "Gloutonnerie et refoulement\000" // 03+10
    "Demoiselles buveuses de sang\000" // 03+11
    "Roi-démon et demoiselle\000" // 03+12
    "Pulsion d'Inversion\000" // 03+13
    "Chaos dans la chaîne de commandement\000" // 03+14
    "... De temps en temps, ce n'est pas si mal.\000" // 03+15
    "Ce double que je ne voulais pas voir\000" // 03+16
    "Soit, mais comme servante.\000" // 03+17
    "La matriarche et son chat\000" // 03+18
    "Prison de Cheveux et Écriture\000" // 03+19
    "Incompatibles\000" // 03+20
    "Demoiselle et Magicienne\000" // 03+22
    "Club des demoiselles, volet caractère\000" // 03+23
    "Radicalement incompatibles\000" // 03+25
    "La forteresse du chat maléfique laisse même la matriarche sans voix\000" // 03+27
    "Descendants des oni\000" // 03+28
    "Académie Asagami pour jeunes filles\000" // 03+29
    "Un duel d'entraînement par semaine\000" // 03+30
    "La fatalité des Tohno\000" // 03+31
    "Rouge qui dérobe et sable qui accumule les souvenirs\000" // 03+32
    "Héritières des Tohno et des Ryougi\000" // 03+33
    "Dîner de la matriarche et de la princesse\000" // 03+51
    "Servantes du manoir\000" // 05+05
    "Hisui et Kohaku\000" // 05+06
    "Vous êtes mon maître\000" // 05+07
    "Fille aux poings de fer et rideau de fer\000" // 05+08
    "Alice au pays de TATARI\000" // 05+09
    "Le dandy et la servante\000" // 05+10
    "Sion TATARI et le pays des servantes dures à cuire\000" // 05+11
    "Alice au pays du Roi-démon\000" // 05+12
    "Aventures autour de la matriarche espiègle\000" // 05+13
    "Laquelle est la vraie ?\000" // 05+14
    "Meurtre au Manoir des Tohno\000" // 05+15
    "Mlle Akiha, le manoir s'écroule !\000" // 05+16
    "Les grandes timides\000" // 05+17
    "Colocataires taciturnes\000" // 05+18
    "Ménage et purification\000" // 05+19
    "Même pas peur, même pas peur\000" // 05+20
    "Magiciennes du café Mailish\000" // 05+22
    "Le gâteau aux prunes ? Impardonnable !\000" // 05+23
    "Fumer nuit à votre santé.\000" // 05+25
    "Servante impassible et chat d'acier immortel\000" // 05+27
    "Les taiseux\000" // 05+28
    "Mademoiselle, je viens vous chercher.\000" // 05+29
    "Manoir sous bonne garde\000" // 05+30
    "Serpents non admis\000" // 05+31
    "Servante silencieuse et sablier éternel\000" // 05+32
    "Confions la cuisine à Mlle Shiki\000" // 05+33
    "Servante du Château Millénaire\000" // 05+51
    "Le diable en tablier\000" // 06+06
    "Pitié, pas de piqûre !\000" // 06+07
    "Kohaku, elle est trop forte !\000" // 06+08
    "Scénariste et réalisateur dans la lune\000" // 06+09
    "La stratège et le Chaos\000" // 06+10
    "Comité pour renverser le monde\000" // 06+11
    "Kohakucchi, dompteuse de démons\000" // 06+12
    "C'est sûr, on vous mène en bateau\000" // 06+13
    "La technologie terrifiante de Kohaku\000" // 06+14
    "Maître et servante (le jour où le diable perd)\000" // 06+15
    "4e style : un coup de Kohaku\000" // 06+16
    "Et un pion de plus pour moi !\000" // 06+17
    "Complices en cuisine\000" // 06+18
    "Sept outils et Septième Écriture\000" // 06+19
    "Ce duo, c'est fini !\000" // 06+20
    "Tireuses de ficelles au sourire diabolique\000" // 06+22
    "Rivales en secret\000" // 06+23
    "Hé, Tablier, allume ma clope !\000" // 06+25
    "Mlle Kohaku, vous êtes allée trop loin dans les modifications !\000" // 06+27
    "Le tournesol et le lion\000" // 06+28
    "Bento expérimental\000" // 06+29
    "Et si on modifiait votre bouclier ?\000" // 06+30
    "Élixir de jeunesse et de vie éternelles\000" // 06+31
    "Sourire d'apothicaire et sable d'or alchimique\000" // 06+32
    "Balai de bambou et katana\000" // 06+33
    "Opération grand ménage au Château Millénaire\000" // 06+51
    "Transpercer la lune\000" // 07+07
    "À l'assaut du paradis chinois !\000" // 07+08
    "Meurtre dans les règles\000" // 07+09
    "Celui qui dompte le Chaos\000" // 07+10
    "Le festin est juste sous mes yeux\000" // 07+11
    "Apoptose à plein régime\000" // 07+12
    "Frère divin et sœur oni\000" // 07+13
    "Foreuses et rayons, le rêve de tous\000" // 07+14
    "La lune des sept nuits\000" // 07+15
    "Tu es prêt, mon frère ?\000" // 07+16
    "Amour à sens unique, toujours à distance zéro\000" // 07+17
    "Un si beau rêve éveillé\000" // 07+18
    "Senpai, ce n'est pas lourd ?\000" // 07+19
    "Hé, binoclard ! Ouvre la boîte de pâtée au couteau !\000" // 07+20
    "Justiciers S.A. (PDG et secrétaire)\000" // 07+22
    "Cendrillon blanche comme neige\000" // 07+23
    "Découpe en 666 morceaux\000" // 07+25
    "Œil Mystique de Perception de la Mort contre 666 l'immortel\000" // 07+27
    "Clair reflet de lune sur l'eau\000" // 07+28
    "Pas de détour, mon frère.\000" // 07+29
    "Couteau et bouclier à cordes\000" // 07+30
    "Perception de la Mort et réincarnation\000" // 07+31
    "Lignes de Mort et sable qui calcule la fin du monde\000" // 07+32
    "Double Perception de la Mort\000" // 07+33
    "La princesse et le garçon qui a tué la lune\000" // 07+51
    "Petite Chinoise à l'assaut !\000" // 08+08
    "Monsieur le réalisateur, un film Ecole ensuite ?\000" // 08+09
    "Un zoo sans panda géant\000" // 08+10
    "Super-héroïne du quartier chinois\000" // 08+11
    "Super Nana et grande dame\000" // 08+12
    "Petite sœur oni et petite sœur à l'assaut\000" // 08+13
    "Le poing du mannequin de bois de Miyako\000" // 08+14
    "La longue route du panda\000" // 08+15
    "Minuscule combattante et grande sœur géante\000" // 08+16
    "La cousine et la camarade de classe\000" // 08+17
    "La fillette et le chat noir\000" // 08+18
    "Bajiquan et Septième Écriture\000" // 08+19
    "Rivales prédestinées\000" // 08+20
    "Duo inédit : thaumaturgie et kung-fu\000" // 08+22
    "La fillette et le chat blanc\000" // 08+23
    "Rivaux du Chaos\000" // 08+25
    "Un coup de bajiquan pour le super chat-robot\000" // 08+27
    "Shugendô, kung-fu et tout ça\000" // 08+28
    "À qui le grand frère ? La revanche !\000" // 08+29
    "Tu me prêtes ton bouclier, grande sœur ?\000" // 08+30
    "Bajiquan contre foudre\000" // 08+31
    "La petite combattante défie le géant de sable\000" // 08+32
    "Même à mains nues, je suis forte !\000" // 08+33
    "Princesse et jeune adepte du kung-fu\000" // 08+51
    "Nuit du mensonge sanglant\000" // 09+09
    "Le titre des Anciens\000" // 09+10
    "Sable des enfers et roi des mensonges\000" // 09+11
    "Dernier acte du Grand-Guignol\000" // 09+12
    "Film noir et métasadisme\000" // 09+13
    "Le spectacle d'horreur du robot tueur\000" // 09+14
    "Théâtre d'ombres et catholicisme\000" // 09+15
    "Le théâtre géant des cauchemars\000" // 09+16
    "Le réalisateur et la débutante\000" // 09+17
    "Cauchemar et Succube\000" // 09+18
    "Le marteau sacré pourfend la rumeur\000" // 09+19
    "Un vrai cauchemar\000" // 09+20
    "Briseuse de jeu et croupier\000" // 09+22
    "Vestiges de TATARI\000" // 09+23
    "Un cauchemar encore pire\000" // 09+25
    "L'arme comique la plus redoutable de TATARI\000" // 09+27
    "Troupe du silence\000" // 09+28
    "Les sept mystères de l'académie de jeunes filles\000" // 09+29
    "Trois ans après, réglons nos comptes\000" // 09+30
    "TATARI et le serpent des réincarnations\000" // 09+31
    "Le sable d'or hérite du cauchemar\000" // 09+32
    "Les yeux qui voient le rideau tomber\000" // 09+33
    "Lune Pourpre, dernier acte\000" // 09+51
    "Bêtes du Chaos\000" // 10+10
    "TATARI et Chaos\000" // 10+11
    "Roi-démon et ration de secours\000" // 10+12
    "Accros au sang\000" // 10+13
    "Un mécha ? Je n'y avais pas pensé !\000" // 10+14
    "Le cirque du carnage\000" // 10+15
    "666 bêtes et la matriarche géante\000" // 10+16
    "Le vétéran et la novice\000" // 10+17
    "Succube et Chaos\000" // 10+18
    "Le 666 et la Septième\000" // 10+19
    "Le 667e petit compagnon\000" // 10+20
    "Cosmos et Chaos\000" // 10+22
    "Monsieur et Lolita\000" // 10+23
    "Je suis si fatigué, Necotrasche...\000" // 10+25
    "Le Chaos originel et le 666 d'acier\000" // 10+27
    "L'oni et la bête\000" // 10+28
    "Le zoo s'invite à l'académie de jeunes filles\000" // 10+29
    "La meute et le bouclier sacré\000" // 10+30
    "Chaos et le Serpent d'Akasha\000" // 10+31
    "Bêtes du Chaos et sable calculateur de l'Ordre\000" // 10+32
    "666 Lignes de Mort\000" // 10+33
    "Princesse de la Planète et bête du Chaos\000" // 10+51
    "Héritières de TATARI\000" // 11+11
    "Bruits du désert, monde perdu\000" // 11+12
    "Le sang se déchaîne\000" // 11+13
    "... Aucun rapport avec TATARI, si ?\000" // 11+14
    "Le Noble Tueur et la vampire\000" // 11+15
    "Pulsions rouges et noires en folie\000" // 11+16
    "Vampirisation en cours\000" // 11+17
    "Cauchemar de Klein\000" // 11+18
    "Un pieu pour la vampire\000" // 11+19
    "Un chat ? Non, ça s'appelle un Neco.\000" // 11+20
    "TATARI et la Magicienne\000" // 11+22
    "Créatrices de micromondes\000" // 11+23
    "... Va t'excuser auprès de Hitchc*ck.\000" // 11+25
    "Vampire et arme féline ultime de taille cosmique\000" // 11+27
    "Oni et vampire\000" // 11+28
    "Pas de sang sur l'uniforme !\000" // 11+29
    "Malgré tout, je te protégerai\000" // 11+30
    "Le serpent tapi dans le sang\000" // 11+31
    "Soif de sang et terminus d'Hermès\000" // 11+32
    "La fin de la soif\000" // 11+33
    "Lune Pourpre et soif de sang\000" // 11+51
    "Vraies Ancêtres déchues\000" // 12+12
    "Deux impératrices fanatiques\000" // 12+13
    "Mécanoïdes, nouvelle armée du Roi-démon\000" // 12+14
    "Le jour du Jugement\000" // 12+15
    "Deux tyrans qui ont renoncé à la raison\000" // 12+16
    "V.V.V.\000" // 12+17
    "Roi-démon et Succube\000" // 12+18
    "Ordre d'abattre la Vraie Ancêtre en furie\000" // 12+19
    "Sans ses traits de chat, ce n'est plus un Neco\000" // 12+20
    "Roi-démon et Magicienne\000" // 12+22
    "Esprits déchus\000" // 12+23
    "Premier sous-fifre de l'armée du Roi-démon !\000" // 12+25
    "Lune Pourpre et 666 fins du monde\000" // 12+27
    "Oni et Roi-démon\000" // 12+28
    "La princesse vampire enfreint le règlement scolaire\000" // 12+29
    "Le bouclier sacré pare les griffes\000" // 12+30
    "Pacte de sang, malédiction millénaire\000" // 12+31
    "Princesse folle et sable qui abrite l'humanité\000" // 12+32
    "La lame qui tranche la fureur\000" // 12+33
    "Les deux visages de la Lune Pourpre\000" // 12+51
    "Incarnation de la Maîtresse écarlate\000" // 13+13
    "... Combien ça peut bien coûter... ?\000" // 13+14
    "Frère et sœur en pleine Inversion\000" // 13+15
    "Vermillon Écarlate, taille XXL\000" // 13+16
    "Sacchin se déclare rivale au péril de sa vie\000" // 13+17
    "Entre chats démons ?\000" // 13+18
    "Maîtresse écarlate et marteau sacré noir\000" // 13+19
    "Vrais complices, vrais chats démons\000" // 13+20
    "... On se ressemble un peu, non ?\000" // 13+22
    "Club des demoiselles, volet tsundere\000" // 13+23
    "Je t'ai dit d'arrêter de fumer !\000" // 13+25
    "Cheveux de feu et coup de patte-fusée\000" // 13+27
    "Vermillon Écarlate\000" // 13+28
    "Le règlement interdit les cheveux rouges ?\000" // 13+29
    "Cheveux rouges et bouclier à cordes\000" // 13+30
    "Le double karma des Tohno\000" // 13+31
    "Inversion écarlate et nuage de sable et de cendres\000" // 13+32
    "Au bout de l'Inversion, au-delà de la frontière\000" // 13+33
    "Vermillon Écarlate et Lune Pourpre\000" // 13+51
    "M × M × M × M\000" // 14+14
    "Analyse mécanique : même maître à servir\000" // 14+15
    "Servante-robot contre les monstres géants !\000" // 14+16
    "Lutteuses aux bras surpuissants\000" // 14+17
    "Les longues répliques, ce n'est pas notre fort\000" // 14+18
    "Projet Servante lourdement armée\000" // 14+19
    "Neco et la servante mécanique\000" // 14+20
    "Vierge de fer en postcombustion\000" // 14+22
    "Les servantes électroniques rêvent-elles de chats blancs ?\000" // 14+23
    "Plus personne n'y comprend rien\000" // 14+25
    "Guerre des robots de rêve (avec chats)\000" // 14+27
    "Les taiseux, le retour\000" // 14+28
    "Mech-Hisui, modèle scolaire\000" // 14+29
    "Blindage et bouclier sacré\000" // 14+30
    "Rechargez-moi à la foudre, merci.\000" // 14+31
    "Duel de calcul électronique : Hermès contre Mécha\000" // 14+32
    "Même les machines meurent\000" // 14+33
    "Garantie mille ans comprise\000" // 14+51
    "Le Noble Tueur\000" // 15+15
    "Ma petite sœur géante, impossible à découper\000" // 15+16
    "Drame aux multiples détours au clair de lune\000" // 15+17
    "Succube et assassin\000" // 15+18
    "Nanaya et la Septième Écriture\000" // 15+19
    "Tiens, j'en ai fait dix-huit morceaux... ?\000" // 15+20
    "Justiciers S.A. (PDG et homme de main)\000" // 15+22
    "Déséquilibrés, en larmes, heureux ?\000" // 15+23
    "... Chasse-moi cette odeur de tabac froid.\000" // 15+25
    "Blindage à l'épreuve de « Mort absolue : Nanaya »\000" // 15+27
    "Le lion rouge\000" // 15+28
    "Méfiez-vous de l'école la nuit\000" // 15+29
    "Assassin et chevalier gardien\000" // 15+30
    "L'araignée chasse le serpent\000" // 15+31
    "Assassin des rêves et sable de la fin du monde\000" // 15+32
    "Lames des Nanaya et des Ryougi\000" // 15+33
    "Assassin et princesse au clair de lune\000" // 15+51
    "Deux Akiha géantes, effondrement du Manoir des Tohno\000" // 16+16
    "Sacchin lève les yeux vers l'ombre géante des Tohno\000" // 16+17
    "Chat noir et demoiselle qui perce le plafond\000" // 16+18
    "Septième Écriture anti-géants\000" // 16+19
    "Victime géante du monde des gags\000" // 16+20
    "Cinquième Magie et rayon géant de la matriarche\000" // 16+22
    "La Succube se rit du drame du gigantisme\000" // 16+23
    "Jury final du Boss Rush\000" // 16+25
    "Duel de géants : demoiselle et chat-robot noir\000" // 16+27
    "Tohno et Kishima, choc des titans\000" // 16+28
    "Trop grande même pour l'uniforme XXL\000" // 16+29
    "Même un bouclier ne peut parer cette gifle\000" // 16+30
    "Le brasier géant surprend même le serpent des réincarnations\000" // 16+31
    "Les deux géants d'AA : flammes et sable d'or\000" // 16+32
    "Même les géants ont des Lignes de Mort\000" // 16+33
    "Souveraine de la Planète et petite sœur qui détruit le manoir\000" // 16+51
    "Jeunes vampires malchanceuses\000" // 17+17
    "Course à deux dans la nuit\000" // 17+18
    "Épargne-moi, Ciel-senpai !\000" // 17+19
    "Geccha 2\000" // 17+20
    "La vampire débutante se fait gronder\000" // 17+22
    "Troisième Alliance de la Ruelle\000" // 17+23
    "Un air de déjà-vu chaotique\000" // 17+25
    "Alliance de la Ruelle : mystérieux renfort géant\000" // 17+27
    "Un ennemi ? Aussitôt maîtrisé !\000" // 17+28
    "Rivales en amour après les cours\000" // 17+29
    "Croc et bouclier de la Ruelle\000" // 17+30
    "Apôtres Morts, novice et vétéran\000" // 17+31
    "Jardin de l'Épuisement et sable qui scelle l'espoir\000" // 17+32
    "Jardin de l'Épuisement et frontière du vide\000" // 17+33
    "De la Ruelle au Château Millénaire\000" // 17+51
    "Succubes noires\000" // 18+18
    "Le chat noir rêve de curry\000" // 18+19
    "Chat noir et Neco ni noir ni blanc\000" // 18+20
    "Succube et Magicienne\000" // 18+22
    "Rondo en blanc et noir\000" // 18+23
    "Cauchemar du ventre infernal\000" // 18+25
    "Petit chat noir et gros chat-robot noir\000" // 18+27
    "Dieu-démon et Succube\000" // 18+28
    "Un chat noir caché dans le cartable\000" // 18+29
    "Le son des cordes pour berceuse\000" // 18+30
    "Le rêve du réincarné\000" // 18+31
    "Familier des rêves et dunes de mémoire\000" // 18+32
    "Frontière entre rêve et réalité\000" // 18+33
    "La princesse et le Familier noir\000" // 18+51
    "Artillerie lourde de l'Agence d'Inhumation\000" // 19+19
    "Expliquez-moi, prof en armes !\000" // 19+20
    "Balles magiques et Écriture\000" // 19+22
    "Marteau sacré et stalactites de glace\000" // 19+23
    "L'Écriture pour arrêter de fumer\000" // 19+25
    "Armement complet contre chat-robot ultime\000" // 19+27
    "Vajra et marteau sacré\000" // 19+28
    "Armée jusqu'aux dents devant l'école\000" // 19+29
    "Septième Écriture et Apocryphe Officiel\000" // 19+30
    "Le pieu noir qui brise le cycle des réincarnations\000" // 19+31
    "Inquisition : opération d'anéantissement d'Osiris\000" // 19+32
    "Deux lames pour tuer l'immortalité\000" // 19+33
    "Ce marteau sacré touchera-t-il la Planète ?\000" // 19+51
    "Les sacs de frappe\000" // 20+20
    "Crabe contre crevette\000" // 20+22
    "Chat blanc et chat pixélisé\000" // 20+23
    "Les Grands Anciens Necos\000" // 20+25
    "Grands Chats, arme ultime activée !\000" // 20+27
    "Né-Né-Né no Kishima\000" // 20+28
    "Club Neco de l'Académie Asagami\000" // 20+29
    "Les chevaliers renifleurs de chats\000" // 20+30
    "Le chat a neuf vies. Et le serpent ?\000" // 20+31
    "Ne faites pas de la Poussière d'Osiris une litière pour chat !\000" // 20+32
    "La frontière des Necos\000" // 20+33
    "Le Neco primordial\000" // 20+51
    "Miss Blue, tireuse de balles magiques\000" // 22+22
    "Évasion d'Agathion\000" // 22+23
    "Tu veux bien arrêter de fumer ?\000" // 22+25
    "Magicienne et bombe 666 de fin du monde\000" // 22+27
    "Le moine et Benzaiten\000" // 22+28
    "Cours de Magie après la classe\000" // 22+29
    "Lueur bleue et bouclier d'argent\000" // 22+30
    "Cinquième Magie et art de la réincarnation\000" // 22+31
    "Magie du temps et sable qui calcule l'avenir\000" // 22+32
    "La frontière et la Magie\000" // 22+33
    "Voix de la Planète et Cinquième Magie\000" // 22+51
    "Succubes blanches\000" // 23+23
    "Chaos le dandy et Lolita la tsundere\000" // 23+25
    "Succube blanche et G666 noir de jais\000" // 23+27
    "Glace et flamme\000" // 23+28
    "Demoiselles ravissantes en uniforme\000" // 23+29
    "Chat blanc et chevalier à la sieste\000" // 23+30
    "Concerto de glace et de foudre\000" // 23+31
    "Souveraine des rêves et Pierre philosophale qui abrite les esprits\000" // 23+32
    "Frontière d'une nuit de neige\000" // 23+33
    "Rêve blanc, princesse blanche\000" // 23+51
    "Les super sacs de frappe\000" // 25+25
    "Duel du destin, après le double KO\000" // 25+27
    "La picole, la clope, le jeu, j'adore !\000" // 25+28
    "Défense de fumer à l'école !\000" // 25+29
    "Ne fume pas derrière le bouclier !\000" // 25+30
    "Neco du Chaos et serpent des réincarnations\000" // 25+31
    "Neco-Chaos et l'ultime calcul d'Atlas\000" // 25+32
    "Tu peux trancher cette fumée ?\000" // 25+33
    "Interdit de fumer même au Château Millénaire ?!\000" // 25+51
    "Double G666, 1 332 fins du monde\000" // 27+27
    "Poing puissant de l'oni et chat à foreuse d'acier\000" // 27+28
    "Un chat-robot géant attaque l'Académie Asagami\000" // 27+29
    "Apocryphe Officiel contre chat en superalliage\000" // 27+30
    "Serpent éternel et 666 immortel\000" // 27+31
    "Superarme comique et arme de fin du monde très sérieuse\000" // 27+32
    "Chat-robot ou pas, je le tuerai.\000" // 27+33
    "Organe sensoriel de la Planète et robot Chaos galactique\000" // 27+51
    "Dieux-démons écarlates\000" // 28+28
    "Uniforme et retraite en montagne\000" // 28+29
    "Poing immuable, bouclier indomptable\000" // 28+30
    "Dieu-démon et serpent des réincarnations\000" // 28+31
    "Oni du feu infernal et Pierre philosophale du désert\000" // 28+32
    "L'oni et la pourfendeuse d'oni\000" // 28+33
    "Dieu-démon rouge et princesse de la lune\000" // 28+51
    "Les deux piliers de l'Académie Asagami\000" // 29+29
    "Garde provisoire de l'académie de jeunes filles\000" // 29+30
    "Le serpent au visage de mon frère\000" // 29+31
    "Élève modèle de bonne famille et calculateur de la fin du monde\000" // 29+32
    "Uniforme et kimono\000" // 29+33
    "Arrivée d'une princesse à l'académie de jeunes filles\000" // 29+51
    "Duo pour Gamaliel\000" // 30+30
    "La foudre frappe le bouclier sacré\000" // 30+31
    "Le bouclier qui sauve son amie et l'amie métamorphosée\000" // 30+32
    "Cordes qui vibrent, lame qui brille\000" // 30+33
    "Le bouclier qui protège la princesse de la Planète\000" // 30+51
    "Le serpent aux réincarnations infinies\000" // 31+31
    "Serpent d'Akasha et fin d'Atlas\000" // 31+32
    "La Perception de la Mort brise le cycle des vies\000" // 31+33
    "Le serpent épris de la lune\000" // 31+51
    "Hermès jumeaux, fin du double calcul\000" // 32+32
    "Yeux reliés à la Racine et sable de l'histoire humaine\000" // 32+33
    "Mémoire de la Planète et sable qui consigne l'histoire des hommes\000" // 32+51
    "La frontière entre Shiki et SHIKI\000" // 33+33
    "La Racine et la volonté de la Planète\000" // 33+51
    "Archétype de la Planète\000"; // 51+51
static_assert(sizeof(kPoolFra) == 16814);

inline constexpr char kPoolSpa[] =
    "Alquimistas de Atlas\000" // 00+00
    "Ancestro Verdadero y alquimista\000" // 00+01
    "Sin vida, sin sangre\000" // 00+02
    "Señorita y alquimista\000" // 00+03
    "Nuestros roles se superponen.\000" // 00+05
    "Las dos grandes doctoras del sótano de los Tohno\000" // 00+06
    "Sueño de una noche de verano\000" // 00+07
    "Patada egipcio-china\000" // 00+08
    "Código: Uróboros\000" // 00+09
    "Avaricia y gula\000" // 00+10
    "Noche de TATARI\000" // 00+11
    "Virus y paciente\000" // 00+12
    "Señorita altiva y alquimista\000" // 00+13
    "Científicamente imposible\000" // 00+14
    "Asesino y alquimista\000" // 00+15
    "Alquimia y un error de cálculo gigante\000" // 00+16
    "Alianza del Callejón original\000" // 00+17
    "Súcubo y alquimista\000" // 00+18
    "Pistola de Atlas y Escritura\000" // 00+19
    "Biológicamente imposible\000" // 00+20
    "Klein Magis\000" // 00+22
    "Segunda Alianza del Callejón\000" // 00+23
    "Ya es galácticamente imposible\000" // 00+25
    "El gato robot negro supera al arsenal de Atlas\000" // 00+27
    "Aliados silenciosos\000" // 00+28
    "Guerra de ingenio entre academias\000" // 00+29
    "Alianza del Callejón\000" // 00+30
    "La serpiente y la ecuación\000" // 00+31
    "Mi otro yo al final de los cálculos\000" // 00+32
    "Etherlite y Percepción de la Muerte\000" // 00+33
    "Atlas y el alma del planeta\000" // 00+51
    "Princesa de los Ancestros Verdaderos\000" // 01+01
    "Amistad femenina: puñetazo de un megatón\000" // 01+02
    "Señorita y princesa\000" // 01+03
    "Sirvienta y princesa\000" // 01+05
    "Dúo «¡Todo vale si nos divierte!»\000" // 01+06
    "Amantes a la luz de la luna\000" // 01+07
    "Mi maestra es una vampira voluble\000" // 01+08
    "Un milenio en vano\000" // 01+09
    "Ancestro Verdadero y caos\000" // 01+10
    "Vampiras de oro y púrpura\000" // 01+11
    "Princesas del Castillo Milenario\000" // 01+12
    "Dama de sangre y princesa vampira\000" // 01+13
    "Robot vampiro Mech-Hisui\000" // 01+14
    "Cadáver andante\000" // 01+15
    "¡¿Duelo de heroínas XXL?!\000" // 01+16
    "El auténtico dúo del gato y el ratón\000" // 01+17
    "El equipo Gatito original\000" // 01+18
    "La princesa y la cazavampiros\000" // 01+19
    "Súper Shingettan Tsukihime\000" // 01+20
    "Duelo en la cima\000" // 01+22
    "Equipo Gatito: mordiscos entre amigas\000" // 01+23
    "¡Eh, tú, gato! ¡Deja de fumar!\000" // 01+25
    "Ancestro Verdadero y gato robot rompegalaxias\000" // 01+27
    "20 010 000 puntos de poder\000" // 01+28
    "La princesa visita la escuela\000" // 01+29
    "Princesa blanca y caballera del escudo\000" // 01+30
    "El destino que une a la Ancestra Verdadera y al Apóstol Muerto\000" // 01+31
    "Piedra filosofal del fin y realeza de los Ancestros Verdaderos\000" // 01+32
    "La princesa y la chica de la frontera\000" // 01+33
    "Ancestros Verdaderos blanco y rojo\000" // 01+51
    "Ejecutoras de la Agencia de Sepultura\000" // 02+02
    "Más allá de las cumbres: elegancia y curry\000" // 02+03
    "¡Dispara! ¡Dispara! ¡Dispara!\000" // 02+05
    "La guerra por el curry\000" // 02+06
    "Lentes a juego\000" // 02+07
    "Aún no puedo comer curry\000" // 02+08
    "Cruzada del Camino de Sangre\000" // 02+09
    "Caos y Ejecutora\000" // 02+10
    "Reconquista del Camino de Sangre\000" // 02+11
    "Verdugos de negro y blanco\000" // 02+12
    "Sociedad protectora de la noche de Misaki\000" // 02+13
    "Mecha y curry\000" // 02+14
    "Expreso de la noche lunar\000" // 02+15
    "Señorita gigante y senpai del curry\000" // 02+16
    "Equipo del águila y el ratón\000" // 02+17
    "No tentarás al prójimo\000" // 02+18
    "Séptima Escritura: liberación total\000" // 02+19
    "¡Enséñame, profesora Chiel!\000" // 02+20
    "Hermanas mayores / Reinas del disparo\000" // 02+22
    "Pastel de curry: un espectáculo de ensueño\000" // 02+23
    "¡Enséñame ya, profesor Neco-Chaos!\000" // 02+25
    "Agencia de Sepultura: recuperar la misteriosa arma felina gigante\000" // 02+27
    "Oni y arco\000" // 02+28
    "Club de curry tras las clases\000" // 02+29
    "Ejecutora y caballera del escudo\000" // 02+30
    "Reencarnado y Ejecutora\000" // 02+31
    "Santa Iglesia: equipo para sellar la Piedra filosofal herética\000" // 02+32
    "Llaves Negras y filo desnudo\000" // 02+33
    "Agencia de Sepultura y princesa del planeta\000" // 02+51
    "¿Le basta con la matriarca de los Tohno?\000" // 03+03
    "Ama y sirvienta (jerarquía correcta)\000" // 03+05
    "Ama y sirvienta (jerarquía delicada)\000" // 03+06
    "Hermanos unidos pese a todo\000" // 03+07
    "¡Hermanas al rojo vivo!\000" // 03+08
    "Giselle de la pesadilla\000" // 03+09
    "Gula y represión\000" // 03+10
    "Señoritas chupasangre\000" // 03+11
    "Reina Demonio y señorita\000" // 03+12
    "Impulso de Inversión\000" // 03+13
    "Caos total en la cadena de mando\000" // 03+14
    "...De vez en cuando no está mal\000" // 03+15
    "Otro yo que jamás quise ver\000" // 03+16
    "Te acepto, pero solo como sirvienta\000" // 03+17
    "Matriarca y gata doméstica\000" // 03+18
    "Prisión de Cabellos y Escritura\000" // 03+19
    "Los irreconciliables\000" // 03+20
    "Señorita y usuaria de Magia\000" // 03+22
    "Club de señoritas: cuestión de carácter\000" // 03+23
    "Los totalmente irreconciliables\000" // 03+25
    "La fortaleza felina del mal deja muda a la matriarca\000" // 03+27
    "Descendientes de oni\000" // 03+28
    "Academia femenina Asagami\000" // 03+29
    "Combate semanal de práctica\000" // 03+30
    "El karma de los Tohno\000" // 03+31
    "Carmesí que roba y arena que guarda recuerdos\000" // 03+32
    "Herederas de Tohno y Ryougi\000" // 03+33
    "Banquete de la matriarca y la princesa\000" // 03+51
    "Sirvientas de la mansión\000" // 05+05
    "Hisui y Kohaku\000" // 05+06
    "Usted es mi amo\000" // 05+07
    "Chica de puños de hierro y telón de acero\000" // 05+08
    "Alicia en el país de TATARI\000" // 05+09
    "Dandi y sirvienta\000" // 05+10
    "Sion TATARI y un despiadado país de sirvientas\000" // 05+11
    "Alicia en el país de la Reina Demonio\000" // 05+12
    "Las aventuras de la matriarca traviesa\000" // 05+13
    "¿Cuál es la auténtica?\000" // 05+14
    "Asesinato en la Mansión de los Tohno\000" // 05+15
    "Señorita Akiha, ¡la mansión se derrumba!\000" // 05+16
    "Chicas tímidas\000" // 05+17
    "Compañeras de pocas palabras\000" // 05+18
    "Limpieza y purificación\000" // 05+19
    "No da miedo, no da miedo\000" // 05+20
    "Magas del café Mailish\000" // 05+22
    "El pastel de ciruela sí que no lo perdono\000" // 05+23
    "El tabaco perjudica su salud\000" // 05+25
    "Sirvienta inexpresiva y gato de acero inmortal\000" // 05+27
    "Los de pocas palabras\000" // 05+28
    "Señorita, he venido a recogerla\000" // 05+29
    "La mansión está bien protegida\000" // 05+30
    "Prohibida la entrada a serpientes\000" // 05+31
    "Sirvienta silenciosa y reloj de arena eterno\000" // 05+32
    "La cocina, en manos de la Srta. Ryougi\000" // 05+33
    "Sirvienta del Castillo Milenario\000" // 05+51
    "Demonio con delantal\000" // 06+06
    "Por favor, ahórrame las inyecciones\000" // 06+07
    "Kohaku es increíble\000" // 06+08
    "Guionista y director sin dirección\000" // 06+09
    "Estratega y caos\000" // 06+10
    "Comité para la subversión del mundo\000" // 06+11
    "Kohakucchi, domadora de demonios\000" // 06+12
    "Seguro que te está engañando\000" // 06+13
    "La aterradora tecnología de Kohaku\000" // 06+14
    "Amo y sirvienta (el día en que cae el demonio)\000" // 06+15
    "El cuarto estilo: obra de Kohaku\000" // 06+16
    "Ya tengo un nuevo peón\000" // 06+17
    "Dúo inseparable de la cocina\000" // 06+18
    "Siete artilugios y la Séptima Escritura\000" // 06+19
    "¡Este dúo queda disuelto!\000" // 06+20
    "Maquinadoras de sonrisa diabólica\000" // 06+22
    "Rivales en secreto\000" // 06+23
    "Oye, delantal, enciéndeme el cigarro\000" // 06+25
    "¡Kohaku, te pasaste con las mejoras!\000" // 06+27
    "Girasol y león\000" // 06+28
    "Almuerzo en fase de prueba\000" // 06+29
    "¿Y si modificamos ese escudo?\000" // 06+30
    "Le traigo un elixir de inmortalidad\000" // 06+31
    "Sonrisa de boticaria y arena alquímica dorada\000" // 06+32
    "Escoba de bambú y katana\000" // 06+33
    "Operación limpieza del Castillo Milenario\000" // 06+51
    "Perforar la luna\000" // 07+07
    "¡Al ataque, paraíso chino!\000" // 07+08
    "Asesinato de las reglas\000" // 07+09
    "Quien domina el caos\000" // 07+10
    "El festín está justo delante\000" // 07+11
    "Sobrecarga de apoptosis\000" // 07+12
    "Hermano dios y hermana oni\000" // 07+13
    "Taladros y rayos, el sueño de todos\000" // 07+14
    "Luna de las siete noches\000" // 07+15
    "Hermano, ¿estás preparado?\000" // 07+16
    "Amor no correspondido: aún a distancia cero\000" // 07+17
    "Hermosa ensoñación diurna\000" // 07+18
    "Senpai, ¿no pesa demasiado?\000" // 07+19
    "¡Cuatro ojos, abre la lata para gatos con el cuchillo!\000" // 07+20
    "Aliados de la Justicia, S. A. (jefa y secretario)\000" // 07+22
    "Cenicienta de blanca nieve\000" // 07+23
    "En 666 pedazos\000" // 07+25
    "Ojos Místicos de Percepción de la Muerte vs. el 666 inmortal\000" // 07+27
    "Brillante reflejo lunar sobre el agua\000" // 07+28
    "Hermano, nada de desvíos\000" // 07+29
    "Cuchillo y escudo de cuerdas\000" // 07+30
    "Percepción de la Muerte y ciclo de reencarnación\000" // 07+31
    "Líneas de la Muerte y arena que calcula la ruina\000" // 07+32
    "Doble Percepción de la Muerte\000" // 07+33
    "La princesa y el chico que mató a la luna\000" // 07+51
    "Chica china al ataque\000" // 08+08
    "Director, ¿la próxima será de Ecole?\000" // 08+09
    "Un zoológico sin pandas gigantes\000" // 08+10
    "Superchica del mercado chino\000" // 08+11
    "Chica y dama superpoderosas\000" // 08+12
    "Hermana oni y hermana al ataque\000" // 08+13
    "Miyako y el puño del muñeco de madera\000" // 08+14
    "El largo camino hacia el panda\000" // 08+15
    "Diminuta artista marcial y hermana mayor gigante\000" // 08+16
    "Prima y compañera de clase\000" // 08+17
    "La niña y la gata negra\000" // 08+18
    "Puños de Bajiquan y Séptima Escritura\000" // 08+19
    "Rivales por destino\000" // 08+20
    "Dúo inédito que une hechicería y kung-fu\000" // 08+22
    "La niña y la gata blanca\000" // 08+23
    "Rivales por obra del caos\000" // 08+25
    "¡A golpes de Bajiquan contra el supergato robot!\000" // 08+27
    "Shugendo, kung-fu y esas cosas\000" // 08+28
    "¡Otra pelea por el hermano mayor!\000" // 08+29
    "¡Hermana, préstame tu escudo!\000" // 08+30
    "Bajiquan contra relámpagos\000" // 08+31
    "Pequeña artista marcial ante el gigante de arena\000" // 08+32
    "¡También soy fuerte sin armas!\000" // 08+33
    "La princesa y la chica del kung-fu\000" // 08+51
    "La Noche del Mentiroso Sangriento\000" // 09+09
    "Título ancestral\000" // 09+10
    "Arena del inframundo, Rey de la Mentira\000" // 09+11
    "Gran Guiñol final\000" // 09+12
    "Cine negro: metasadismo\000" // 09+13
    "Robot asesino: función de terror\000" // 09+14
    "Teatro de sombras: catolicismo\000" // 09+15
    "El teatro gigante de la pesadilla\000" // 09+16
    "Director y novata\000" // 09+17
    "Pesadilla y súcubo\000" // 09+18
    "Martillo sagrado que perfora los rumores\000" // 09+19
    "Una auténtica pesadilla\000" // 09+20
    "Destructora y crupier\000" // 09+22
    "Vestigios de TATARI\000" // 09+23
    "Una pesadilla aún peor\000" // 09+25
    "El arma de broma más letal de TATARI\000" // 09+27
    "Compañía de teatro mudo\000" // 09+28
    "Los siete misterios de la academia femenina\000" // 09+29
    "Saldemos la cuenta de hace tres años\000" // 09+30
    "TATARI y la serpiente de la reencarnación\000" // 09+31
    "Arena dorada que hereda la pesadilla\000" // 09+32
    "Ojos que contemplan el acto final\000" // 09+33
    "Luna Carmesí, último acto\000" // 09+51
    "Bestias del caos\000" // 10+10
    "TATARI y caos\000" // 10+11
    "Reina Demonio y ración de emergencia\000" // 10+12
    "Bebedor compulsivo de sangre\000" // 10+13
    "Eso no se me ocurrió (¡un robot!)\000" // 10+14
    "Circo asesino\000" // 10+15
    "Las 666 bestias y la matriarca gigante\000" // 10+16
    "Gran veterano y recién llegada\000" // 10+17
    "Súcubo y caos\000" // 10+18
    "666 y la Séptima\000" // 10+19
    "El amiguito número 667\000" // 10+20
    "Cosmos y caos\000" // 10+22
    "Caballero maduro y lolita\000" // 10+23
    "Ya estoy cansado, Necorash...\000" // 10+25
    "El Chaos original y el 666 de acero\000" // 10+27
    "Oni y bestia\000" // 10+28
    "El zoológico visita la academia femenina\000" // 10+29
    "Jauría de bestias y escudo sagrado\000" // 10+30
    "Caos y Serpiente de Akasha\000" // 10+31
    "Bestias del caos y arena calculadora del orden\000" // 10+32
    "666 Líneas de la Muerte\000" // 10+33
    "Princesa del planeta y bestia del caos\000" // 10+51
    "Herederas de TATARI\000" // 11+11
    "Ruido del desierto: mundo perdido\000" // 11+12
    "Frenesí de sangre\000" // 11+13
    "...Esto no tiene nada que ver con TATARI, ¿o sí?\000" // 11+14
    "Satsujinki y la vampira\000" // 11+15
    "Rojo y negro: impulsos sin freno\000" // 11+16
    "Vampirización en curso\000" // 11+17
    "Mal sueño de Klein\000" // 11+18
    "Una estaca para la vampira\000" // 11+19
    "No es un gato. Es un Neco.\000" // 11+20
    "TATARI y usuaria de Magia\000" // 11+22
    "Diseñadoras de mundos en miniatura\000" // 11+23
    "...Pide perdón a Hitchc*ck\000" // 11+25
    "Vampira y superarma felina de escala cósmica\000" // 11+27
    "Oni y vampira\000" // 11+28
    "Ni una gota de sangre en el uniforme\000" // 11+29
    "Aun así, te protegeré\000" // 11+30
    "La serpiente oculta en la sangre\000" // 11+31
    "Sed de sangre y destino final de Hermes\000" // 11+32
    "El fin de la sed\000" // 11+33
    "Luna Carmesí y sed de sangre\000" // 11+51
    "Ancestros Verdaderos caídos\000" // 12+12
    "Dos emperatrices fanáticas\000" // 12+13
    "Mecanoides, nuevo ejército de la Reina Demonio\000" // 12+14
    "Día del Juicio Final\000" // 12+15
    "Dos tiranas que renunciaron a la razón\000" // 12+16
    "V.V.V.\000" // 12+17
    "Reina Demonio y súcubo\000" // 12+18
    "Orden de caza contra la Ancestra Verdadera desatada\000" // 12+19
    "Sin su lado gatuno, ya no es un Neco\000" // 12+20
    "Reina Demonio y usuaria de Magia\000" // 12+22
    "Espíritus caídos\000" // 12+23
    "¡El esbirro más insignificante del ejército de la Reina Demonio!\000" // 12+25
    "Luna Carmesí y un mundo destruido 666 veces\000" // 12+27
    "Oni y Reina Demonio\000" // 12+28
    "Princesa vampira contra el reglamento escolar\000" // 12+29
    "Escudo sagrado contra garras\000" // 12+30
    "Pacto de sangre, maldición milenaria\000" // 12+31
    "Princesa demente y arena que contiene a la humanidad\000" // 12+32
    "La hoja que corta el frenesí\000" // 12+33
    "Los dos rostros de la Luna Carmesí\000" // 12+51
    "Encarnación del Bermellón\000" // 13+13
    "...¿Cuánto costará en realidad...?\000" // 13+14
    "Hermanos en plena Inversión\000" // 13+15
    "Bermellón Carmesí en tamaño colosal\000" // 13+16
    "Sacchin: declaración desesperada de rivalidad\000" // 13+17
    "¿Un dúo de gatas monstruosas?\000" // 13+18
    "Bermellón y martillo sagrado negro\000" // 13+19
    "El auténtico dúo de gatas monstruosas\000" // 13+20
    "...¿No nos parecemos un poco?\000" // 13+22
    "Club de señoritas: edición tsundere\000" // 13+23
    "¡Que dejes de fumar, te digo!\000" // 13+25
    "Melena de fuego y puño cohete felino\000" // 13+27
    "Bermellón Carmesí\000" // 13+28
    "¿El reglamento prohíbe el pelo rojo?\000" // 13+29
    "Cabellos rojos y escudo de cuerdas\000" // 13+30
    "El doble karma de los Tohno\000" // 13+31
    "Inversión carmesí y arena de cenizas\000" // 13+32
    "Al final de la Inversión, más allá de la frontera\000" // 13+33
    "Bermellón Carmesí y Luna Carmesí\000" // 13+51
    "M x M x M x M\000" // 14+14
    "Mi sistema los reconoce como el mismo amo\000" // 14+15
    "¡Sirvienta robot antikaiju en acción!\000" // 14+16
    "Especialistas en agarres hiperpotentes\000" // 14+17
    "No se me dan bien las frases largas\000" // 14+18
    "Proyecto de sirvienta fuertemente armada\000" // 14+19
    "Neco y sirvienta mecha\000" // 14+20
    "Doncella de hierro con postquemador\000" // 14+22
    "¿Sueñan las sirvientas electrónicas con gatos blancos?\000" // 14+23
    "Ya nadie entiende nada\000" // 14+25
    "Guerra de robots soñada (con gatos)\000" // 14+27
    "Los de pocas palabras: la secuela\000" // 14+28
    "Mech-Hisui modelo escolar\000" // 14+29
    "Blindaje y escudo sagrado\000" // 14+30
    "Recárgueme con relámpagos, por favor\000" // 14+31
    "Duelo digital: Hermes vs. Mech\000" // 14+32
    "Hasta las máquinas pueden morir\000" // 14+33
    "Incluye garantía de mil años\000" // 14+51
    "Satsujinki\000" // 15+15
    "Hermana gigante imposible de hacer pedazos\000" // 15+16
    "Tragedia serpenteante bajo la luna\000" // 15+17
    "Súcubo y asesino\000" // 15+18
    "Nanaya y la Séptima Escritura\000" // 15+19
    "¿Eh? ¿Lo corté en 18 pedazos...?\000" // 15+20
    "Aliados de la Justicia, S. A. (jefa y encargado del trabajo sucio)\000" // 15+22
    "¿Desequilibrado, lloroso y feliz?\000" // 15+23
    "...Quita ese olor a tabaco\000" // 15+25
    "Blindaje que repele hasta Kyokushi: Nanaya\000" // 15+27
    "León rojo\000" // 15+28
    "Cuidado con la escuela de noche\000" // 15+29
    "Asesino y caballera guardiana\000" // 15+30
    "La araña que caza a la serpiente\000" // 15+31
    "Asesino de sueños y arena del fin del mundo\000" // 15+32
    "Filos de Nanaya y Ryougi\000" // 15+33
    "Asesino y princesa bajo la luna\000" // 15+51
    "Doble Akiha gigante: ruina de la Mansión de los Tohno\000" // 16+16
    "Sacchin alza la vista hacia la sombra colosal de Tohno\000" // 16+17
    "Gata negra y señorita que rompe el techo\000" // 16+18
    "Séptima Escritura: modelo antigigantes\000" // 16+19
    "Víctima gigante de la dimensión cómica\000" // 16+20
    "Quinta Magia y rayo de la matriarca gigante\000" // 16+22
    "La súcubo se ríe de una tragedia gigante\000" // 16+23
    "Jurado final de Boss Rush\000" // 16+25
    "Duelo de gigantes: señorita y gato robot negro\000" // 16+27
    "Tohno y Kishima: choque de titanes\000" // 16+28
    "Uniforme demasiado pequeño (talla extragrande)\000" // 16+29
    "Ni un escudo detiene esa bofetada\000" // 16+30
    "Fuego colosal que asombra a la serpiente de la reencarnación\000" // 16+31
    "Colosos de AA: fuego carmesí y arena dorada\000" // 16+32
    "Hasta las gigantes tienen Líneas de la Muerte\000" // 16+33
    "Princesa que rige el planeta y hermana que derriba la mansión\000" // 16+51
    "Vampiras desdichadas\000" // 17+17
    "Dos que corren por la noche\000" // 17+18
    "¡Déjame ir, Ciel-senpai!\000" // 17+19
    "Geccha 2\000" // 17+20
    "Regañan a la vampira novata\000" // 17+22
    "Tercera Alianza del Callejón\000" // 17+23
    "Déjà vu caótico\000" // 17+25
    "Alianza del Callejón: misterioso refuerzo gigante\000" // 17+27
    "¡Enemigo a la vista, remate al instante!\000" // 17+28
    "Rivales en el amor después de clase\000" // 17+29
    "Escudo y colmillo del Callejón\000" // 17+30
    "Apóstoles Muertos: novata y veterano\000" // 17+31
    "Jardín del Agotamiento y arena que sella la esperanza\000" // 17+32
    "Jardín del Agotamiento y El límite del vacío\000" // 17+33
    "Del Callejón al Castillo Milenario\000" // 17+51
    "Súcubos de negro\000" // 18+18
    "Gata negra que sueña con curry\000" // 18+19
    "Gata negra y Neco ni negra ni blanca\000" // 18+20
    "Súcubo y usuaria de Magia\000" // 18+22
    "Rondó en blanco y negro\000" // 18+23
    "Pesadilla del vientre infernal\000" // 18+25
    "Gatita negra y gato robot negro gigante\000" // 18+27
    "Dios demonio y súcubo\000" // 18+28
    "Una gata negra escondida en la mochila\000" // 18+29
    "Canción de cuna al son de las cuerdas\000" // 18+30
    "El sueño del reencarnado\000" // 18+31
    "Familiar de los sueños y dunas de la memoria\000" // 18+32
    "Frontera entre sueño y realidad\000" // 18+33
    "La princesa y su familiar de negro\000" // 18+51
    "Artillería pesada de la Agencia de Sepultura\000" // 19+19
    "¡Enséñame, profe armada!\000" // 19+20
    "Balas mágicas y la Escritura\000" // 19+22
    "Martillo sagrado y estalactitas de hielo\000" // 19+23
    "La Escritura te hará dejar de fumar\000" // 19+25
    "Ciel armada contra el gato robot definitivo\000" // 19+27
    "Diamante y martillo sagrado\000" // 19+28
    "Armamento pesado ante la puerta de la escuela\000" // 19+29
    "Séptima Escritura y Apócrifo Oficial\000" // 19+30
    "Estaca negra que corta la reencarnación\000" // 19+31
    "Inquisición: misión de exterminio de Osiris\000" // 19+32
    "Dos filos que matan lo inmortal\000" // 19+33
    "¿Llegará este martillo sagrado al planeta?\000" // 19+51
    "Sacos de boxeo\000" // 20+20
    "Cangrejo contra camarón\000" // 20+22
    "Gata blanca y gato pixelado\000" // 20+23
    "Los Grandes Necos Antiguos\000" // 20+25
    "Grandes Gatos: arma definitiva activada\000" // 20+27
    "Ne-Ne-Ne no Kishima\000" // 20+28
    "Club Neco de la Academia femenina Asagami\000" // 20+29
    "Orden de los Caballeros Olfateagatos\000" // 20+30
    "El gato tiene nueve vidas. ¿Y la serpiente?\000" // 20+31
    "¡El Polvo de Osiris no es arena para gatos!\000" // 20+32
    "El límite de los Necos\000" // 20+33
    "Neco primordial\000" // 20+51
    "Pistolera mágica Miss Blue\000" // 22+22
    "Fuga de Agathion\000" // 22+23
    "¿Podrías dejar de fumar?\000" // 22+25
    "Usuaria de Magia y bomba 666 del fin del mundo\000" // 22+27
    "El monje y Benzaiten\000" // 22+28
    "Lección de Magia después de clase\000" // 22+29
    "Luz azul y escudo plateado\000" // 22+30
    "Quinta Magia y arte de la reencarnación\000" // 22+31
    "Magia temporal y arena que calcula el futuro\000" // 22+32
    "Frontera y Magia\000" // 22+33
    "La voz del planeta y la Quinta Magia\000" // 22+51
    "Súcubos de blanco\000" // 23+23
    "Chaos el dandi y la lolita tsundere\000" // 23+25
    "Súcubo de blanco y G666 negro azabache\000" // 23+27
    "Hielo y llamas\000" // 23+28
    "A estas señoritas les sienta bien el uniforme\000" // 23+29
    "Gata blanca y caballera de la siesta\000" // 23+30
    "Concierto de hielo y trueno\000" // 23+31
    "Dueña de los sueños y Piedra filosofal que alberga mentes\000" // 23+32
    "Frontera de una noche nevada\000" // 23+33
    "Sueño blanco, princesa blanca\000" // 23+51
    "Supersacos de boxeo\000" // 25+25
    "Duelo del destino: tras el doble KO\000" // 25+27
    "¡Me encanta beber, fumar y apostar!\000" // 25+28
    "¡Prohibido fumar en la escuela!\000" // 25+29
    "¡No fumes detrás del escudo!\000" // 25+30
    "Neco del caos y serpiente de la reencarnación\000" // 25+31
    "Neco-Chaos y el cálculo final de Atlas\000" // 25+32
    "¿Puedes cortar ese humo?\000" // 25+33
    "¿Tampoco se fuma en el Castillo Milenario?\000" // 25+51
    "Doble G666: 1332 fines del mundo\000" // 27+27
    "Puño férreo del oni y gato taladro de acero\000" // 27+28
    "Academia Asagami: invasión del gato robot gigante\000" // 27+29
    "Apócrifo Oficial contra gato de superaleación\000" // 27+30
    "La serpiente eterna y el 666 inmortal\000" // 27+31
    "Superarma cómica y arma apocalíptica seria\000" // 27+32
    "Aunque sea un gato robot, lo mataré\000" // 27+33
    "Sentido táctil del planeta y robot Chaos galáctico\000" // 27+51
    "Dioses demonio carmesíes\000" // 28+28
    "Uniforme escolar y retiro en la montaña\000" // 28+29
    "Puño inamovible, escudo indomable\000" // 28+30
    "Dios demonio y serpiente de la reencarnación\000" // 28+31
    "Oni del fuego infernal y Piedra filosofal del desierto\000" // 28+32
    "El oni y quien taja a los oni\000" // 28+33
    "Dios demonio carmesí y princesa de la luna\000" // 28+51
    "Los dos pilares de la Academia Asagami\000" // 29+29
    "Escolta temporal de la academia femenina\000" // 29+30
    "La serpiente con el rostro de mi hermano\000" // 29+31
    "Alumna ejemplar y máquina que calcula el fin del mundo\000" // 29+32
    "Uniforme escolar y kimono\000" // 29+33
    "Una princesa llega a la academia\000" // 29+51
    "Dúo de Gamaliel\000" // 30+30
    "Un rayo sobre el escudo sagrado\000" // 30+31
    "El escudo que salva a su mejor amiga y la amiga transformada\000" // 30+32
    "Eco de las cuerdas y destello del filo\000" // 30+33
    "El escudo que protege a la princesa del planeta\000" // 30+51
    "Serpiente que se reencarna sin fin\000" // 31+31
    "Serpiente de Akasha y el fin de Atlas\000" // 31+32
    "Percepción de la Muerte que corta el ciclo de vidas\000" // 31+33
    "La serpiente que anhelaba la luna\000" // 31+51
    "Hermes gemelos: fin del cálculo doble\000" // 32+32
    "Ojos ligados a la Raíz y arena de la historia humana\000" // 32+33
    "Memoria del planeta y arena que registra a la humanidad\000" // 32+51
    "Frontera entre Shiki y SHIKI\000" // 33+33
    "La Raíz y la voluntad del planeta\000" // 33+51
    "Arquetipo del planeta\000"; // 51+51
static_assert(sizeof(kPoolSpa) == 16459);

inline constexpr TeamComboName kNames[] = {
    /* 00+00 */ { kPoolJpn + 0, kPoolEng + 0, kPoolZh + 0, kPoolKor + 0, kPoolRus + 0, kPoolFra + 0, kPoolSpa + 0, true },
    /* 00+01 */ { kPoolJpn + 28, kPoolEng + 20, kPoolZh + 28, kPoolKor + 29, kPoolRus + 30, kPoolFra + 20, kPoolSpa + 21, true },
    /* 00+02 */ { kPoolJpn + 50, kPoolEng + 46, kPoolZh + 50, kPoolKor + 52, kPoolRus + 78, kPoolFra + 49, kPoolSpa + 53, true },
    /* 00+03 */ { kPoolJpn + 87, kPoolEng + 64, kPoolZh + 72, kPoolKor + 81, kPoolRus + 115, kPoolFra + 64, kPoolSpa + 74, true },
    /* 00+05 */ { kPoolJpn + 112, kPoolEng + 81, kPoolZh + 97, kPoolKor + 107, kPoolRus + 148, kPoolFra + 89, kPoolSpa + 97, true },
    /* 00+06 */ { kPoolJpn + 152, kPoolEng + 110, kPoolZh + 125, kPoolKor + 137, kPoolRus + 190, kPoolFra + 126, kPoolSpa + 127, true },
    /* 00+07 */ { kPoolJpn + 183, kPoolEng + 150, kPoolZh + 156, kPoolKor + 174, kPoolRus + 236, kPoolFra + 174, kPoolSpa + 177, true },
    /* 00+08 */ { kPoolJpn + 202, kPoolEng + 176, kPoolZh + 172, kPoolKor + 195, kPoolRus + 268, kPoolFra + 202, kPoolSpa + 207, true },
    /* 00+09 */ { kPoolJpn + 251, kPoolEng + 198, kPoolZh + 188, kPoolKor + 219, kPoolRus + 317, kPoolFra + 230, kPoolSpa + 228, true },
    /* 00+10 */ { kPoolJpn + 279, kPoolEng + 214, kPoolZh + 206, kPoolKor + 243, kPoolRus + 342, kPoolFra + 247, kPoolSpa + 247, true },
    /* 00+11 */ { kPoolJpn + 295, kPoolEng + 231, kPoolZh + 222, kPoolKor + 260, kPoolRus + 381, kPoolFra + 272, kPoolSpa + 263, true },
    /* 00+12 */ { kPoolJpn + 308, kPoolEng + 247, kPoolZh + 235, kPoolKor + 277, kPoolRus + 403, kPoolFra + 290, kPoolSpa + 279, true },
    /* 00+13 */ { kPoolJpn + 336, kPoolEng + 263, kPoolZh + 251, kPoolKor + 299, kPoolRus + 432, kPoolFra + 308, kPoolSpa + 296, true },
    /* 00+14 */ { kPoolJpn + 370, kPoolEng + 294, kPoolZh + 285, kPoolKor + 336, kPoolRus + 480, kPoolFra + 360, kPoolSpa + 326, true },
    /* 00+15 */ { kPoolJpn + 401, kPoolEng + 320, kPoolZh + 313, kPoolKor + 376, kPoolRus + 514, kPoolFra + 388, kPoolSpa + 353, true },
    /* 00+16 */ { kPoolJpn + 426, kPoolEng + 341, kPoolZh + 338, kPoolKor + 402, kPoolRus + 545, kPoolFra + 411, kPoolSpa + 374, false },
    /* 00+17 */ { kPoolJpn + 457, kPoolEng + 372, kPoolZh + 369, kPoolKor + 435, kPoolRus + 599, kPoolFra + 457, kPoolSpa + 414, true },
    /* 00+18 */ { kPoolJpn + 482, kPoolEng + 401, kPoolZh + 393, kPoolKor + 459, kPoolRus + 646, kPoolFra + 492, kPoolSpa + 445, true },
    /* 00+19 */ { kPoolJpn + 504, kPoolEng + 422, kPoolZh + 415, kPoolKor + 482, kPoolRus + 677, kPoolFra + 514, kPoolSpa + 466, false },
    /* 00+20 */ { kPoolJpn + 532, kPoolEng + 451, kPoolZh + 443, kPoolKor + 512, kPoolRus + 725, kPoolFra + 544, kPoolSpa + 495, true },
    /* 00+22 */ { kPoolJpn + 566, kPoolEng + 475, kPoolZh + 474, kPoolKor + 555, kPoolRus + 771, kPoolFra + 570, kPoolSpa + 521, true },
    /* 00+23 */ { kPoolJpn + 591, kPoolEng + 487, kPoolZh + 490, kPoolKor + 575, kPoolRus + 793, kPoolFra + 582, kPoolSpa + 533, true },
    /* 00+25 */ { kPoolJpn + 619, kPoolEng + 514, kPoolZh + 515, kPoolKor + 600, kPoolRus + 840, kPoolFra + 614, kPoolSpa + 563, true },
    /* 00+27 */ { kPoolJpn + 659, kPoolEng + 546, kPoolZh + 552, kPoolKor + 647, kPoolRus + 893, kPoolFra + 651, kPoolSpa + 595, false },
    /* 00+28 */ { kPoolJpn + 699, kPoolEng + 575, kPoolZh + 595, kPoolKor + 691, kPoolRus + 965, kPoolFra + 697, kPoolSpa + 642, true },
    /* 00+29 */ { kPoolJpn + 718, kPoolEng + 589, kPoolZh + 611, kPoolKor + 708, kPoolRus + 1003, kPoolFra + 716, kPoolSpa + 662, false },
    /* 00+30 */ { kPoolJpn + 740, kPoolEng + 618, kPoolZh + 633, kPoolKor + 732, kPoolRus + 1040, kPoolFra + 750, kPoolSpa + 696, false },
    /* 00+31 */ { kPoolJpn + 756, kPoolEng + 638, kPoolZh + 649, kPoolKor + 749, kPoolRus + 1074, kPoolFra + 772, kPoolSpa + 718, false },
    /* 00+32 */ { kPoolJpn + 772, kPoolEng + 665, kPoolZh + 665, kPoolKor + 766, kPoolRus + 1105, kPoolFra + 798, kPoolSpa + 746, false },
    /* 00+33 */ { kPoolJpn + 812, kPoolEng + 693, kPoolZh + 696, kPoolKor + 797, kPoolRus + 1152, kPoolFra + 824, kPoolSpa + 783, false },
    /* 00+51 */ { kPoolJpn + 840, kPoolEng + 726, kPoolZh + 718, kPoolKor + 823, kPoolRus + 1206, kPoolFra + 859, kPoolSpa + 820, false },
    /* 01+01 */ { kPoolJpn + 865, kPoolEng + 757, kPoolZh + 743, kPoolKor + 850, kPoolRus + 1244, kPoolFra + 890, kPoolSpa + 848, true },
    /* 01+02 */ { kPoolJpn + 881, kPoolEng + 780, kPoolZh + 759, kPoolKor + 870, kPoolRus + 1295, kPoolFra + 920, kPoolSpa + 885, true },
    /* 01+03 */ { kPoolJpn + 918, kPoolEng + 814, kPoolZh + 792, kPoolKor + 905, kPoolRus + 1354, kPoolFra + 971, kPoolSpa + 928, true },
    /* 01+05 */ { kPoolJpn + 940, kPoolEng + 830, kPoolZh + 811, kPoolKor + 928, kPoolRus + 1391, kPoolFra + 995, kPoolSpa + 949, true },
    /* 01+06 */ { kPoolJpn + 959, kPoolEng + 846, kPoolZh + 827, kPoolKor + 951, kPoolRus + 1432, kPoolFra + 1017, kPoolSpa + 970, true },
    /* 01+07 */ { kPoolJpn + 1017, kPoolEng + 877, kPoolZh + 870, kPoolKor + 988, kPoolRus + 1482, kPoolFra + 1064, kPoolSpa + 1008, true },
    /* 01+08 */ { kPoolJpn + 1051, kPoolEng + 894, kPoolZh + 883, kPoolKor + 1011, kPoolRus + 1521, kPoolFra + 1088, kPoolSpa + 1036, true },
    /* 01+09 */ { kPoolJpn + 1091, kPoolEng + 925, kPoolZh + 917, kPoolKor + 1050, kPoolRus + 1578, kPoolFra + 1126, kPoolSpa + 1070, true },
    /* 01+10 */ { kPoolJpn + 1107, kPoolEng + 946, kPoolZh + 930, kPoolKor + 1071, kPoolRus + 1613, kPoolFra + 1152, kPoolSpa + 1089, true },
    /* 01+11 */ { kPoolJpn + 1123, kPoolEng + 968, kPoolZh + 946, kPoolKor + 1088, kPoolRus + 1655, kPoolFra + 1176, kPoolSpa + 1115, true },
    /* 01+12 */ { kPoolJpn + 1166, kPoolEng + 991, kPoolZh + 968, kPoolKor + 1111, kPoolRus + 1707, kPoolFra + 1204, kPoolSpa + 1142, true },
    /* 01+13 */ { kPoolJpn + 1191, kPoolEng + 1020, kPoolZh + 990, kPoolKor + 1137, kPoolRus + 1764, kPoolFra + 1239, kPoolSpa + 1175, true },
    /* 01+14 */ { kPoolJpn + 1216, kPoolEng + 1053, kPoolZh + 1015, kPoolKor + 1164, kPoolRus + 1825, kPoolFra + 1273, kPoolSpa + 1209, true },
    /* 01+15 */ { kPoolJpn + 1244, kPoolEng + 1078, kPoolZh + 1043, kPoolKor + 1194, kPoolRus + 1869, kPoolFra + 1302, kPoolSpa + 1234, true },
    /* 01+16 */ { kPoolJpn + 1284, kPoolEng + 1095, kPoolZh + 1056, kPoolKor + 1212, kPoolRus + 1899, kPoolFra + 1321, kPoolSpa + 1251, false },
    /* 01+17 */ { kPoolJpn + 1315, kPoolEng + 1126, kPoolZh + 1087, kPoolKor + 1238, kPoolRus + 1946, kPoolFra + 1353, kPoolSpa + 1280, true },
    /* 01+18 */ { kPoolJpn + 1340, kPoolEng + 1148, kPoolZh + 1102, kPoolKor + 1264, kPoolRus + 1987, kPoolFra + 1394, kPoolSpa + 1320, true },
    /* 01+19 */ { kPoolJpn + 1371, kPoolEng + 1170, kPoolZh + 1120, kPoolKor + 1286, kPoolRus + 2030, kPoolFra + 1426, kPoolSpa + 1346, false },
    /* 01+20 */ { kPoolJpn + 1396, kPoolEng + 1204, kPoolZh + 1145, kPoolKor + 1319, kPoolRus + 2091, kPoolFra + 1461, kPoolSpa + 1376, true },
    /* 01+22 */ { kPoolJpn + 1424, kPoolEng + 1231, kPoolZh + 1164, kPoolKor + 1340, kPoolRus + 2138, kPoolFra + 1488, kPoolSpa + 1404, true },
    /* 01+23 */ { kPoolJpn + 1458, kPoolEng + 1243, kPoolZh + 1177, kPoolKor + 1358, kPoolRus + 2169, kPoolFra + 1503, kPoolSpa + 1421, true },
    /* 01+25 */ { kPoolJpn + 1501, kPoolEng + 1278, kPoolZh + 1208, kPoolKor + 1398, kPoolRus + 2220, kPoolFra + 1549, kPoolSpa + 1459, true },
    /* 01+27 */ { kPoolJpn + 1538, kPoolEng + 1319, kPoolZh + 1239, kPoolKor + 1437, kPoolRus + 2261, kPoolFra + 1582, kPoolSpa + 1493, false },
    /* 01+28 */ { kPoolJpn + 1584, kPoolEng + 1365, kPoolZh + 1282, kPoolKor + 1487, kPoolRus + 2341, kPoolFra + 1632, kPoolSpa + 1539, true },
    /* 01+29 */ { kPoolJpn + 1612, kPoolEng + 1383, kPoolZh + 1304, kPoolKor + 1505, kPoolRus + 2371, kPoolFra + 1656, kPoolSpa + 1566, false },
    /* 01+30 */ { kPoolJpn + 1637, kPoolEng + 1411, kPoolZh + 1326, kPoolKor + 1532, kPoolRus + 2425, kPoolFra + 1685, kPoolSpa + 1596, false },
    /* 01+31 */ { kPoolJpn + 1662, kPoolEng + 1449, kPoolZh + 1354, kPoolKor + 1566, kPoolRus + 2480, kPoolFra + 1728, kPoolSpa + 1635, false },
    /* 01+32 */ { kPoolJpn + 1687, kPoolEng + 1486, kPoolZh + 1379, kPoolKor + 1593, kPoolRus + 2562, kPoolFra + 1774, kPoolSpa + 1699, false },
    /* 01+33 */ { kPoolJpn + 1727, kPoolEng + 1538, kPoolZh + 1416, kPoolKor + 1641, kPoolRus + 2642, kPoolFra + 1839, kPoolSpa + 1762, false },
    /* 01+51 */ { kPoolJpn + 1752, kPoolEng + 1578, kPoolZh + 1438, kPoolKor + 1671, kPoolRus + 2694, kPoolFra + 1875, kPoolSpa + 1800, false },
    /* 02+02 */ { kPoolJpn + 1771, kPoolEng + 1605, kPoolZh + 1457, kPoolKor + 1702, kPoolRus + 2747, kPoolFra + 1909, kPoolSpa + 1835, true },
    /* 02+03 */ { kPoolJpn + 1790, kPoolEng + 1622, kPoolZh + 1482, kPoolKor + 1728, kPoolRus + 2812, kPoolFra + 1946, kPoolSpa + 1873, true },
    /* 02+05 */ { kPoolJpn + 1806, kPoolEng + 1644, kPoolZh + 1501, kPoolKor + 1757, kPoolRus + 2850, kPoolFra + 1987, kPoolSpa + 1918, true },
    /* 02+06 */ { kPoolJpn + 1852, kPoolEng + 1665, kPoolZh + 1529, kPoolKor + 1772, kPoolRus + 2898, kPoolFra + 2011, kPoolSpa + 1951, true },
    /* 02+07 */ { kPoolJpn + 1877, kPoolEng + 1680, kPoolZh + 1545, kPoolKor + 1799, kPoolRus + 2925, kPoolFra + 2030, kPoolSpa + 1974, true },
    /* 02+08 */ { kPoolJpn + 1896, kPoolEng + 1697, kPoolZh + 1558, kPoolKor + 1816, kPoolRus + 2947, kPoolFra + 2049, kPoolSpa + 1989, true },
    /* 02+09 */ { kPoolJpn + 1936, kPoolEng + 1717, kPoolZh + 1577, kPoolKor + 1847, kPoolRus + 2983, kPoolFra + 2078, kPoolSpa + 2015, true },
    /* 02+10 */ { kPoolJpn + 1976, kPoolEng + 1736, kPoolZh + 1593, kPoolKor + 1880, kPoolRus + 3040, kPoolFra + 2108, kPoolSpa + 2044, true },
    /* 02+11 */ { kPoolJpn + 1995, kPoolEng + 1753, kPoolZh + 1612, kPoolKor + 1900, kPoolRus + 3075, kPoolFra + 2130, kPoolSpa + 2061, true },
    /* 02+12 */ { kPoolJpn + 2038, kPoolEng + 1776, kPoolZh + 1628, kPoolKor + 1933, kPoolRus + 3123, kPoolFra + 2162, kPoolSpa + 2094, true },
    /* 02+13 */ { kPoolJpn + 2060, kPoolEng + 1803, kPoolZh + 1650, kPoolKor + 1957, kPoolRus + 3163, kPoolFra + 2189, kPoolSpa + 2121, true },
    /* 02+14 */ { kPoolJpn + 2088, kPoolEng + 1837, kPoolZh + 1678, kPoolKor + 1997, kPoolRus + 3213, kPoolFra + 2229, kPoolSpa + 2163, true },
    /* 02+15 */ { kPoolJpn + 2107, kPoolEng + 1851, kPoolZh + 1694, kPoolKor + 2014, kPoolRus + 3236, kPoolFra + 2245, kPoolSpa + 2177, true },
    /* 02+16 */ { kPoolJpn + 2138, kPoolEng + 1868, kPoolZh + 1707, kPoolKor + 2038, kPoolRus + 3266, kPoolFra + 2274, kPoolSpa + 2203, false },
    /* 02+17 */ { kPoolJpn + 2172, kPoolEng + 1894, kPoolZh + 1738, kPoolKor + 2069, kPoolRus + 3313, kPoolFra + 2312, kPoolSpa + 2240, true },
    /* 02+18 */ { kPoolJpn + 2191, kPoolEng + 1913, kPoolZh + 1751, kPoolKor + 2090, kPoolRus + 3349, kPoolFra + 2333, kPoolSpa + 2271, true },
    /* 02+19 */ { kPoolJpn + 2225, kPoolEng + 1934, kPoolZh + 1773, kPoolKor + 2124, kPoolRus + 3389, kPoolFra + 2367, kPoolSpa + 2296, false },
    /* 02+20 */ { kPoolJpn + 2250, kPoolEng + 1971, kPoolZh + 1798, kPoolKor + 2149, kPoolRus + 3479, kPoolFra + 2412, kPoolSpa + 2334, true },
    /* 02+22 */ { kPoolJpn + 2278, kPoolEng + 1994, kPoolZh + 1829, kPoolKor + 2180, kPoolRus + 3520, kPoolFra + 2440, kPoolSpa + 2365, true },
    /* 02+23 */ { kPoolJpn + 2339, kPoolEng + 2026, kPoolZh + 1863, kPoolKor + 2217, kPoolRus + 3572, kPoolFra + 2473, kPoolSpa + 2403, true },
    /* 02+25 */ { kPoolJpn + 2373, kPoolEng + 2048, kPoolZh + 1885, kPoolKor + 2245, kPoolRus + 3612, kPoolFra + 2514, kPoolSpa + 2448, true },
    /* 02+27 */ { kPoolJpn + 2407, kPoolEng + 2076, kPoolZh + 1913, kPoolKor + 2280, kPoolRus + 3662, kPoolFra + 2542, kPoolSpa + 2486, false },
    /* 02+28 */ { kPoolJpn + 2450, kPoolEng + 2131, kPoolZh + 1955, kPoolKor + 2335, kPoolRus + 3742, kPoolFra + 2613, kPoolSpa + 2552, true },
    /* 02+29 */ { kPoolJpn + 2460, kPoolEng + 2141, kPoolZh + 1965, kPoolKor + 2349, kPoolRus + 3759, kPoolFra + 2628, kPoolSpa + 2563, false },
    /* 02+30 */ { kPoolJpn + 2491, kPoolEng + 2165, kPoolZh + 1993, kPoolKor + 2377, kPoolRus + 3815, kPoolFra + 2659, kPoolSpa + 2593, false },
    /* 02+31 */ { kPoolJpn + 2516, kPoolEng + 2197, kPoolZh + 2018, kPoolKor + 2407, kPoolRus + 3863, kPoolFra + 2695, kPoolSpa + 2626, false },
    /* 02+32 */ { kPoolJpn + 2538, kPoolEng + 2221, kPoolZh + 2040, kPoolKor + 2430, kPoolRus + 3914, kPoolFra + 2726, kPoolSpa + 2650, false },
    /* 02+33 */ { kPoolJpn + 2584, kPoolEng + 2278, kPoolZh + 2082, kPoolKor + 2475, kPoolRus + 4028, kPoolFra + 2802, kPoolSpa + 2714, false },
    /* 02+51 */ { kPoolJpn + 2600, kPoolEng + 2303, kPoolZh + 2098, kPoolKor + 2506, kPoolRus + 4079, kPoolFra + 2827, kPoolSpa + 2743, false },
    /* 03+03 */ { kPoolJpn + 2625, kPoolEng + 2342, kPoolZh + 2126, kPoolKor + 2536, kPoolRus + 4158, kPoolFra + 2875, kPoolSpa + 2787, true },
    /* 03+05 */ { kPoolJpn + 2662, kPoolEng + 2371, kPoolZh + 2160, kPoolKor + 2576, kPoolRus + 4210, kPoolFra + 2916, kPoolSpa + 2829, true },
    /* 03+06 */ { kPoolJpn + 2702, kPoolEng + 2407, kPoolZh + 2200, kPoolKor + 2620, kPoolRus + 4265, kPoolFra + 2964, kPoolSpa + 2867, true },
    /* 03+07 */ { kPoolJpn + 2742, kPoolEng + 2445, kPoolZh + 2240, kPoolKor + 2664, kPoolRus + 4322, kPoolFra + 3011, kPoolSpa + 2905, true },
    /* 03+08 */ { kPoolJpn + 2776, kPoolEng + 2479, kPoolZh + 2271, kPoolKor + 2704, kPoolRus + 4376, kPoolFra + 3048, kPoolSpa + 2933, true },
    /* 03+09 */ { kPoolJpn + 2825, kPoolEng + 2500, kPoolZh + 2290, kPoolKor + 2732, kPoolRus + 4426, kPoolFra + 3077, kPoolSpa + 2958, true },
    /* 03+10 */ { kPoolJpn + 2844, kPoolEng + 2518, kPoolZh + 2312, kPoolKor + 2749, kPoolRus + 4458, kPoolFra + 3098, kPoolSpa + 2982, true },
    /* 03+11 */ { kPoolJpn + 2860, kPoolEng + 2539, kPoolZh + 2328, kPoolKor + 2766, kPoolRus + 4501, kPoolFra + 3126, kPoolSpa + 3000, true },
    /* 03+12 */ { kPoolJpn + 2891, kPoolEng + 2565, kPoolZh + 2350, kPoolKor + 2793, kPoolRus + 4537, kPoolFra + 3155, kPoolSpa + 3023, true },
    /* 03+13 */ { kPoolJpn + 2910, kPoolEng + 2589, kPoolZh + 2369, kPoolKor + 2813, kPoolRus + 4585, kPoolFra + 3180, kPoolSpa + 3049, true },
    /* 03+14 */ { kPoolJpn + 2923, kPoolEng + 2607, kPoolZh + 2382, kPoolKor + 2826, kPoolRus + 4617, kPoolFra + 3200, kPoolSpa + 3071, true },
    /* 03+15 */ { kPoolJpn + 2945, kPoolEng + 2639, kPoolZh + 2404, kPoolKor + 2850, kPoolRus + 4667, kPoolFra + 3238, kPoolSpa + 3104, true },
    /* 03+16 */ { kPoolJpn + 3003, kPoolEng + 2674, kPoolZh + 2435, kPoolKor + 2893, kPoolRus + 4710, kPoolFra + 3282, kPoolSpa + 3137, false },
    /* 03+17 */ { kPoolJpn + 3043, kPoolEng + 2707, kPoolZh + 2466, kPoolKor + 2932, kPoolRus + 4771, kPoolFra + 3319, kPoolSpa + 3166, true },
    /* 03+18 */ { kPoolJpn + 3089, kPoolEng + 2741, kPoolZh + 2509, kPoolKor + 2974, kPoolRus + 4822, kPoolFra + 3346, kPoolSpa + 3202, true },
    /* 03+19 */ { kPoolJpn + 3108, kPoolEng + 2763, kPoolZh + 2525, kPoolKor + 2997, kPoolRus + 4873, kPoolFra + 3372, kPoolSpa + 3230, false },
    /* 03+20 */ { kPoolJpn + 3124, kPoolEng + 2791, kPoolZh + 2541, kPoolKor + 3014, kPoolRus + 4923, kPoolFra + 3403, kPoolSpa + 3263, true },
    /* 03+22 */ { kPoolJpn + 3149, kPoolEng + 2816, kPoolZh + 2560, kPoolKor + 3031, kPoolRus + 4950, kPoolFra + 3417, kPoolSpa + 3284, true },
    /* 03+23 */ { kPoolJpn + 3174, kPoolEng + 2838, kPoolZh + 2582, kPoolKor + 3054, kPoolRus + 4989, kPoolFra + 3442, kPoolSpa + 3313, true },
    /* 03+25 */ { kPoolJpn + 3205, kPoolEng + 2874, kPoolZh + 2612, kPoolKor + 3083, kPoolRus + 5033, kPoolFra + 3481, kPoolSpa + 3356, true },
    /* 03+27 */ { kPoolJpn + 3239, kPoolEng + 2905, kPoolZh + 2637, kPoolKor + 3113, kPoolRus + 5079, kPoolFra + 3508, kPoolSpa + 3388, false },
    /* 03+28 */ { kPoolJpn + 3273, kPoolEng + 2948, kPoolZh + 2674, kPoolKor + 3164, kPoolRus + 5137, kPoolFra + 3578, kPoolSpa + 3441, true },
    /* 03+29 */ { kPoolJpn + 3286, kPoolEng + 2967, kPoolZh + 2687, kPoolKor + 3181, kPoolRus + 5159, kPoolFra + 3598, kPoolSpa + 3462, false },
    /* 03+30 */ { kPoolJpn + 3302, kPoolEng + 2990, kPoolZh + 2703, kPoolKor + 3204, kPoolRus + 5206, kPoolFra + 3635, kPoolSpa + 3488, false },
    /* 03+31 */ { kPoolJpn + 3333, kPoolEng + 3017, kPoolZh + 2725, kPoolKor + 3232, kPoolRus + 5246, kPoolFra + 3671, kPoolSpa + 3517, false },
    /* 03+32 */ { kPoolJpn + 3352, kPoolEng + 3043, kPoolZh + 2744, kPoolKor + 3255, kPoolRus + 5273, kPoolFra + 3694, kPoolSpa + 3539, false },
    /* 03+33 */ { kPoolJpn + 3386, kPoolEng + 3080, kPoolZh + 2778, kPoolKor + 3302, kPoolRus + 5320, kPoolFra + 3748, kPoolSpa + 3586, false },
    /* 03+51 */ { kPoolJpn + 3414, kPoolEng + 3104, kPoolZh + 2806, kPoolKor + 3338, kPoolRus + 5362, kPoolFra + 3785, kPoolSpa + 3614, false },
    /* 05+05 */ { kPoolJpn + 3442, kPoolEng + 3138, kPoolZh + 2831, kPoolKor + 3371, kPoolRus + 5417, kPoolFra + 3828, kPoolSpa + 3653, true },
    /* 05+06 */ { kPoolJpn + 3464, kPoolEng + 3162, kPoolZh + 2850, kPoolKor + 3391, kPoolRus + 5445, kPoolFra + 3848, kPoolSpa + 3679, true },
    /* 05+07 */ { kPoolJpn + 3480, kPoolEng + 3177, kPoolZh + 2866, kPoolKor + 3413, kPoolRus + 5472, kPoolFra + 3864, kPoolSpa + 3694, true },
    /* 05+08 */ { kPoolJpn + 3508, kPoolEng + 3195, kPoolZh + 2888, kPoolKor + 3440, kPoolRus + 5501, kPoolFra + 3887, kPoolSpa + 3710, true },
    /* 05+09 */ { kPoolJpn + 3539, kPoolEng + 3225, kPoolZh + 2910, kPoolKor + 3471, kPoolRus + 5564, kPoolFra + 3928, kPoolSpa + 3754, true },
    /* 05+10 */ { kPoolJpn + 3567, kPoolEng + 3246, kPoolZh + 2935, kPoolKor + 3501, kPoolRus + 5604, kPoolFra + 3952, kPoolSpa + 3783, true },
    /* 05+11 */ { kPoolJpn + 3598, kPoolEng + 3259, kPoolZh + 2957, kPoolKor + 3531, kPoolRus + 5637, kPoolFra + 3976, kPoolSpa + 3801, true },
    /* 05+12 */ { kPoolJpn + 3665, kPoolEng + 3296, kPoolZh + 2991, kPoolKor + 3583, kPoolRus + 5705, kPoolFra + 4028, kPoolSpa + 3849, true },
    /* 05+13 */ { kPoolJpn + 3690, kPoolEng + 3321, kPoolZh + 3016, kPoolKor + 3610, kPoolRus + 5747, kPoolFra + 4056, kPoolSpa + 3888, true },
    /* 05+14 */ { kPoolJpn + 3724, kPoolEng + 3350, kPoolZh + 3041, kPoolKor + 3650, kPoolRus + 5795, kPoolFra + 4100, kPoolSpa + 3927, true },
    /* 05+15 */ { kPoolJpn + 3746, kPoolEng + 3377, kPoolZh + 3063, kPoolKor + 3672, kPoolRus + 5822, kPoolFra + 4124, kPoolSpa + 3953, true },
    /* 05+16 */ { kPoolJpn + 3768, kPoolEng + 3407, kPoolZh + 3085, kPoolKor + 3702, kPoolRus + 5868, kPoolFra + 4152, kPoolSpa + 3991, false },
    /* 05+17 */ { kPoolJpn + 3805, kPoolEng + 3442, kPoolZh + 3116, kPoolKor + 3743, kPoolRus + 5915, kPoolFra + 4187, kPoolSpa + 4035, true },
    /* 05+18 */ { kPoolJpn + 3836, kPoolEng + 3456, kPoolZh + 3138, kPoolKor + 3763, kPoolRus + 5953, kPoolFra + 4207, kPoolSpa + 4051, true },
    /* 05+19 */ { kPoolJpn + 3855, kPoolEng + 3473, kPoolZh + 3157, kPoolKor + 3783, kPoolRus + 5989, kPoolFra + 4231, kPoolSpa + 4081, false },
    /* 05+20 */ { kPoolJpn + 3874, kPoolEng + 3497, kPoolZh + 3173, kPoolKor + 3800, kPoolRus + 6022, kPoolFra + 4255, kPoolSpa + 4106, true },
    /* 05+22 */ { kPoolJpn + 3899, kPoolEng + 3518, kPoolZh + 3186, kPoolKor + 3835, kPoolRus + 6063, kPoolFra + 4286, kPoolSpa + 4131, true },
    /* 05+23 */ { kPoolJpn + 3936, kPoolEng + 3534, kPoolZh + 3211, kPoolKor + 3858, kPoolRus + 6097, kPoolFra + 4315, kPoolSpa + 4155, true },
    /* 05+25 */ { kPoolJpn + 3976, kPoolEng + 3566, kPoolZh + 3245, kPoolKor + 3896, kPoolRus + 6142, kPoolFra + 4355, kPoolSpa + 4198, true },
    /* 05+27 */ { kPoolJpn + 4019, kPoolEng + 3597, kPoolZh + 3276, kPoolKor + 3933, kPoolRus + 6194, kPoolFra + 4383, kPoolSpa + 4227, false },
    /* 05+28 */ { kPoolJpn + 4062, kPoolEng + 3631, kPoolZh + 3313, kPoolKor + 3983, kPoolRus + 6288, kPoolFra + 4428, kPoolSpa + 4274, true },
    /* 05+29 */ { kPoolJpn + 4081, kPoolEng + 3647, kPoolZh + 3335, kPoolKor + 4003, kPoolRus + 6318, kPoolFra + 4440, kPoolSpa + 4296, false },
    /* 05+30 */ { kPoolJpn + 4109, kPoolEng + 3680, kPoolZh + 3363, kPoolKor + 4037, kPoolRus + 6351, kPoolFra + 4478, kPoolSpa + 4329, false },
    /* 05+31 */ { kPoolJpn + 4137, kPoolEng + 3709, kPoolZh + 3388, kPoolKor + 4070, kPoolRus + 6402, kPoolFra + 4502, kPoolSpa + 4362, false },
    /* 05+32 */ { kPoolJpn + 4159, kPoolEng + 3727, kPoolZh + 3407, kPoolKor + 4099, kPoolRus + 6441, kPoolFra + 4521, kPoolSpa + 4396, false },
    /* 05+33 */ { kPoolJpn + 4196, kPoolEng + 3759, kPoolZh + 3435, kPoolKor + 4142, kPoolRus + 6511, kPoolFra + 4562, kPoolSpa + 4441, false },
    /* 05+51 */ { kPoolJpn + 4230, kPoolEng + 3790, kPoolZh + 3463, kPoolKor + 4179, kPoolRus + 6557, kPoolFra + 4596, kPoolSpa + 4480, false },
    /* 06+06 */ { kPoolJpn + 4258, kPoolEng + 3820, kPoolZh + 3488, kPoolKor + 4212, kPoolRus + 6614, kPoolFra + 4629, kPoolSpa + 4513, true },
    /* 06+07 */ { kPoolJpn + 4277, kPoolEng + 3838, kPoolZh + 3501, kPoolKor + 4232, kPoolRus + 6645, kPoolFra + 4650, kPoolSpa + 4534, true },
    /* 06+08 */ { kPoolJpn + 4308, kPoolEng + 3870, kPoolZh + 3523, kPoolKor + 4265, kPoolRus + 6691, kPoolFra + 4675, kPoolSpa + 4571, true },
    /* 06+09 */ { kPoolJpn + 4330, kPoolEng + 3888, kPoolZh + 3539, kPoolKor + 4288, kPoolRus + 6728, kPoolFra + 4705, kPoolSpa + 4592, true },
    /* 06+10 */ { kPoolJpn + 4352, kPoolEng + 3920, kPoolZh + 3561, kPoolKor + 4318, kPoolRus + 6776, kPoolFra + 4746, kPoolSpa + 4628, true },
    /* 06+11 */ { kPoolJpn + 4368, kPoolEng + 3936, kPoolZh + 3577, kPoolKor + 4335, kPoolRus + 6809, kPoolFra + 4771, kPoolSpa + 4645, true },
    /* 06+12 */ { kPoolJpn + 4390, kPoolEng + 3962, kPoolZh + 3599, kPoolKor + 4359, kPoolRus + 6853, kPoolFra + 4803, kPoolSpa + 4683, true },
    /* 06+13 */ { kPoolJpn + 4418, kPoolEng + 3985, kPoolZh + 3618, kPoolKor + 4385, kPoolRus + 6916, kPoolFra + 4836, kPoolSpa + 4716, true },
    /* 06+14 */ { kPoolJpn + 4440, kPoolEng + 4017, kPoolZh + 3634, kPoolKor + 4406, kPoolRus + 6945, kPoolFra + 4872, kPoolSpa + 4747, true },
    /* 06+15 */ { kPoolJpn + 4474, kPoolEng + 4048, kPoolZh + 3656, kPoolKor + 4448, kPoolRus + 6992, kPoolFra + 4909, kPoolSpa + 4783, true },
    /* 06+16 */ { kPoolJpn + 4520, kPoolEng + 4087, kPoolZh + 3693, kPoolKor + 4496, kPoolRus + 7055, kPoolFra + 4958, kPoolSpa + 4831, false },
    /* 06+17 */ { kPoolJpn + 4560, kPoolEng + 4124, kPoolZh + 3723, kPoolKor + 4535, kPoolRus + 7115, kPoolFra + 4987, kPoolSpa + 4864, true },
    /* 06+18 */ { kPoolJpn + 4594, kPoolEng + 4147, kPoolZh + 3745, kPoolKor + 4574, kPoolRus + 7156, kPoolFra + 5017, kPoolSpa + 4888, true },
    /* 06+19 */ { kPoolJpn + 4622, kPoolEng + 4170, kPoolZh + 3770, kPoolKor + 4598, kPoolRus + 7196, kPoolFra + 5038, kPoolSpa + 4918, false },
    /* 06+20 */ { kPoolJpn + 4650, kPoolEng + 4211, kPoolZh + 3798, kPoolKor + 4633, kPoolRus + 7270, kPoolFra + 5073, kPoolSpa + 4959, true },
    /* 06+22 */ { kPoolJpn + 4684, kPoolEng + 4234, kPoolZh + 3820, kPoolKor + 4664, kPoolRus + 7306, kPoolFra + 5094, kPoolSpa + 4987, true },
    /* 06+23 */ { kPoolJpn + 4733, kPoolEng + 4255, kPoolZh + 3851, kPoolKor + 4694, kPoolRus + 7358, kPoolFra + 5137, kPoolSpa + 5022, true },
    /* 06+25 */ { kPoolJpn + 4758, kPoolEng + 4269, kPoolZh + 3867, kPoolKor + 4714, kPoolRus + 7390, kPoolFra + 5155, kPoolSpa + 5041, true },
    /* 06+27 */ { kPoolJpn + 4813, kPoolEng + 4299, kPoolZh + 3901, kPoolKor + 4761, kPoolRus + 7436, kPoolFra + 5187, kPoolSpa + 5079, false },
    /* 06+28 */ { kPoolJpn + 4859, kPoolEng + 4325, kPoolZh + 3944, kPoolKor + 4797, kPoolRus + 7488, kPoolFra + 5253, kPoolSpa + 5117, true },
    /* 06+29 */ { kPoolJpn + 4878, kPoolEng + 4342, kPoolZh + 3963, kPoolKor + 4820, kPoolRus + 7517, kPoolFra + 5277, kPoolSpa + 5133, false },
    /* 06+30 */ { kPoolJpn + 4900, kPoolEng + 4375, kPoolZh + 3985, kPoolKor + 4844, kPoolRus + 7559, kPoolFra + 5297, kPoolSpa + 5160, false },
    /* 06+31 */ { kPoolJpn + 4934, kPoolEng + 4402, kPoolZh + 4025, kPoolKor + 4877, kPoolRus + 7601, kPoolFra + 5333, kPoolSpa + 5191, false },
    /* 06+32 */ { kPoolJpn + 4962, kPoolEng + 4434, kPoolZh + 4050, kPoolKor + 4909, kPoolRus + 7646, kPoolFra + 5375, kPoolSpa + 5227, false },
    /* 06+33 */ { kPoolJpn + 5002, kPoolEng + 4478, kPoolZh + 4084, kPoolKor + 4950, kPoolRus + 7720, kPoolFra + 5422, kPoolSpa + 5274, false },
    /* 06+51 */ { kPoolJpn + 5021, kPoolEng + 4500, kPoolZh + 4106, kPoolKor + 4983, kPoolRus + 7768, kPoolFra + 5448, kPoolSpa + 5300, false },
    /* 07+07 */ { kPoolJpn + 5049, kPoolEng + 4536, kPoolZh + 4131, kPoolKor + 5010, kPoolRus + 7819, kPoolFra + 5497, kPoolSpa + 5343, true },
    /* 07+08 */ { kPoolJpn + 5062, kPoolEng + 4552, kPoolZh + 4144, kPoolKor + 5027, kPoolRus + 7843, kPoolFra + 5517, kPoolSpa + 5360, true },
    /* 07+09 */ { kPoolJpn + 5102, kPoolEng + 4575, kPoolZh + 4163, kPoolKor + 5060, kPoolRus + 7883, kPoolFra + 5550, kPoolSpa + 5389, true },
    /* 07+10 */ { kPoolJpn + 5127, kPoolEng + 4587, kPoolZh + 4176, kPoolKor + 5071, kPoolRus + 7909, kPoolFra + 5575, kPoolSpa + 5413, true },
    /* 07+11 */ { kPoolJpn + 5152, kPoolEng + 4607, kPoolZh + 4195, kPoolKor + 5098, kPoolRus + 7941, kPoolFra + 5601, kPoolSpa + 5434, true },
    /* 07+12 */ { kPoolJpn + 5183, kPoolEng + 4641, kPoolZh + 4214, kPoolKor + 5137, kPoolRus + 7995, kPoolFra + 5635, kPoolSpa + 5465, true },
    /* 07+13 */ { kPoolJpn + 5229, kPoolEng + 4661, kPoolZh + 4227, kPoolKor + 5172, kPoolRus + 8029, kPoolFra + 5661, kPoolSpa + 5489, true },
    /* 07+14 */ { kPoolJpn + 5248, kPoolEng + 4688, kPoolZh + 4243, kPoolKor + 5202, kPoolRus + 8072, kPoolFra + 5687, kPoolSpa + 5516, true },
    /* 07+15 */ { kPoolJpn + 5294, kPoolEng + 4724, kPoolZh + 4277, kPoolKor + 5234, kPoolRus + 8119, kPoolFra + 5724, kPoolSpa + 5553, true },
    /* 07+16 */ { kPoolJpn + 5313, kPoolEng + 4745, kPoolZh + 4290, kPoolKor + 5252, kPoolRus + 8148, kPoolFra + 5747, kPoolSpa + 5578, false },
    /* 07+17 */ { kPoolJpn + 5359, kPoolEng + 4772, kPoolZh + 4324, kPoolKor + 5290, kPoolRus + 8182, kPoolFra + 5773, kPoolSpa + 5607, true },
    /* 07+18 */ { kPoolJpn + 5393, kPoolEng + 4810, kPoolZh + 4351, kPoolKor + 5332, kPoolRus + 8228, kPoolFra + 5822, kPoolSpa + 5652, true },
    /* 07+19 */ { kPoolJpn + 5439, kPoolEng + 4829, kPoolZh + 4370, kPoolKor + 5355, kPoolRus + 8267, kPoolFra + 5849, kPoolSpa + 5680, false },
    /* 07+20 */ { kPoolJpn + 5470, kPoolEng + 4855, kPoolZh + 4395, kPoolKor + 5384, kPoolRus + 8307, kPoolFra + 5878, kPoolSpa + 5709, true },
    /* 07+22 */ { kPoolJpn + 5516, kPoolEng + 4902, kPoolZh + 4432, kPoolKor + 5428, kPoolRus + 8394, kPoolFra + 5935, kPoolSpa + 5765, true },
    /* 07+23 */ { kPoolJpn + 5565, kPoolEng + 4943, kPoolZh + 4481, kPoolKor + 5476, kPoolRus + 8463, kPoolFra + 5972, kPoolSpa + 5815, true },
    /* 07+25 */ { kPoolJpn + 5608, kPoolEng + 4965, kPoolZh + 4497, kPoolKor + 5509, kPoolRus + 8501, kPoolFra + 6003, kPoolSpa + 5842, true },
    /* 07+27 */ { kPoolJpn + 5624, kPoolEng + 4987, kPoolZh + 4507, kPoolKor + 5519, kPoolRus + 8523, kPoolFra + 6028, kPoolSpa + 5857, false },
    /* 07+28 */ { kPoolJpn + 5656, kPoolEng + 5036, kPoolZh + 4542, kPoolKor + 5553, kPoolRus + 8621, kPoolFra + 6089, kPoolSpa + 5920, true },
    /* 07+29 */ { kPoolJpn + 5669, kPoolEng + 5068, kPoolZh + 4555, kPoolKor + 5566, kPoolRus + 8655, kPoolFra + 6120, kPoolSpa + 5958, false },
    /* 07+30 */ { kPoolJpn + 5703, kPoolEng + 5096, kPoolZh + 4577, kPoolKor + 5608, kPoolRus + 8701, kPoolFra + 6148, kPoolSpa + 5984, false },
    /* 07+31 */ { kPoolJpn + 5722, kPoolEng + 5118, kPoolZh + 4593, kPoolKor + 5631, kPoolRus + 8735, kPoolFra + 6178, kPoolSpa + 6013, false },
    /* 07+32 */ { kPoolJpn + 5738, kPoolEng + 5155, kPoolZh + 4609, kPoolKor + 5648, kPoolRus + 8797, kPoolFra + 6218, kPoolSpa + 6064, false },
    /* 07+33 */ { kPoolJpn + 5775, kPoolEng + 5193, kPoolZh + 4640, kPoolKor + 5695, kPoolRus + 8872, kPoolFra + 6270, kPoolSpa + 6114, false },
    /* 07+51 */ { kPoolJpn + 5791, kPoolEng + 5218, kPoolZh + 4653, kPoolKor + 5713, kPoolRus + 8921, kPoolFra + 6299, kPoolSpa + 6145, false },
    /* 08+08 */ { kPoolJpn + 5822, kPoolEng + 5257, kPoolZh + 4675, kPoolKor + 5747, kPoolRus + 8965, kPoolFra + 6345, kPoolSpa + 6188, true },
    /* 08+09 */ { kPoolJpn + 5850, kPoolEng + 5277, kPoolZh + 4694, kPoolKor + 5768, kPoolRus + 9009, kPoolFra + 6375, kPoolSpa + 6210, true },
    /* 08+10 */ { kPoolJpn + 5896, kPoolEng + 5318, kPoolZh + 4730, kPoolKor + 5813, kPoolRus + 9063, kPoolFra + 6425, kPoolSpa + 6250, true },
    /* 08+11 */ { kPoolJpn + 5927, kPoolEng + 5345, kPoolZh + 4758, kPoolKor + 5850, kPoolRus + 9094, kPoolFra + 6450, kPoolSpa + 6284, true },
    /* 08+12 */ { kPoolJpn + 5985, kPoolEng + 5370, kPoolZh + 4780, kPoolKor + 5882, kPoolRus + 9148, kPoolFra + 6486, kPoolSpa + 6313, true },
    /* 08+13 */ { kPoolJpn + 6025, kPoolEng + 5392, kPoolZh + 4805, kPoolKor + 5911, kPoolRus + 9193, kPoolFra + 6512, kPoolSpa + 6341, true },
    /* 08+14 */ { kPoolJpn + 6044, kPoolEng + 5423, kPoolZh + 4824, kPoolKor + 5948, kPoolRus + 9244, kPoolFra + 6557, kPoolSpa + 6373, true },
    /* 08+15 */ { kPoolJpn + 6069, kPoolEng + 5455, kPoolZh + 4846, kPoolKor + 5971, kPoolRus + 9290, kPoolFra + 6597, kPoolSpa + 6413, true },
    /* 08+16 */ { kPoolJpn + 6094, kPoolEng + 5482, kPoolZh + 4874, kPoolKor + 6002, kPoolRus + 9326, kPoolFra + 6622, kPoolSpa + 6444, false },
    /* 08+17 */ { kPoolJpn + 6125, kPoolEng + 5523, kPoolZh + 4902, kPoolKor + 6033, kPoolRus + 9383, kPoolFra + 6668, kPoolSpa + 6493, true },
    /* 08+18 */ { kPoolJpn + 6156, kPoolEng + 5542, kPoolZh + 4924, kPoolKor + 6064, kPoolRus + 9426, kPoolFra + 6704, kPoolSpa + 6521, true },
    /* 08+19 */ { kPoolJpn + 6172, kPoolEng + 5559, kPoolZh + 4940, kPoolKor + 6091, kPoolRus + 9468, kPoolFra + 6732, kPoolSpa + 6546, false },
    /* 08+20 */ { kPoolJpn + 6197, kPoolEng + 5597, kPoolZh + 4965, kPoolKor + 6115, kPoolRus + 9541, kPoolFra + 6764, kPoolSpa + 6586, true },
    /* 08+22 */ { kPoolJpn + 6228, kPoolEng + 5610, kPoolZh + 4981, kPoolKor + 6135, kPoolRus + 9577, kPoolFra + 6787, kPoolSpa + 6606, true },
    /* 08+23 */ { kPoolJpn + 6289, kPoolEng + 5652, kPoolZh + 5018, kPoolKor + 6189, kPoolRus + 9628, kPoolFra + 6825, kPoolSpa + 6650, true },
    /* 08+25 */ { kPoolJpn + 6305, kPoolEng + 5669, kPoolZh + 5034, kPoolKor + 6213, kPoolRus + 9668, kPoolFra + 6854, kPoolSpa + 6676, true },
    /* 08+27 */ { kPoolJpn + 6333, kPoolEng + 5684, kPoolZh + 5050, kPoolKor + 6233, kPoolRus + 9706, kPoolFra + 6870, kPoolSpa + 6702, false },
    /* 08+28 */ { kPoolJpn + 6373, kPoolEng + 5724, kPoolZh + 5087, kPoolKor + 6283, kPoolRus + 9764, kPoolFra + 6915, kPoolSpa + 6752, true },
    /* 08+29 */ { kPoolJpn + 6401, kPoolEng + 5752, kPoolZh + 5118, kPoolKor + 6321, kPoolRus + 9811, kPoolFra + 6946, kPoolSpa + 6783, false },
    /* 08+30 */ { kPoolJpn + 6426, kPoolEng + 5788, kPoolZh + 5146, kPoolKor + 6354, kPoolRus + 9850, kPoolFra + 6985, kPoolSpa + 6818, false },
    /* 08+31 */ { kPoolJpn + 6460, kPoolEng + 5818, kPoolZh + 5180, kPoolKor + 6384, kPoolRus + 9891, kPoolFra + 7028, kPoolSpa + 6850, false },
    /* 08+32 */ { kPoolJpn + 6479, kPoolEng + 5841, kPoolZh + 5199, kPoolKor + 6405, kPoolRus + 9938, kPoolFra + 7051, kPoolSpa + 6878, false },
    /* 08+33 */ { kPoolJpn + 6519, kPoolEng + 5874, kPoolZh + 5233, kPoolKor + 6446, kPoolRus + 9997, kPoolFra + 7099, kPoolSpa + 6928, false },
    /* 08+51 */ { kPoolJpn + 6544, kPoolEng + 5898, kPoolZh + 5255, kPoolKor + 6476, kPoolRus + 10037, kPoolFra + 7136, kPoolSpa + 6961, false },
    /* 09+09 */ { kPoolJpn + 6572, kPoolEng + 5930, kPoolZh + 5277, kPoolKor + 6503, kPoolRus + 10083, kPoolFra + 7173, kPoolSpa + 6996, true },
    /* 09+10 */ { kPoolJpn + 6624, kPoolEng + 5954, kPoolZh + 5290, kPoolKor + 6541, kPoolRus + 10122, kPoolFra + 7199, kPoolSpa + 7030, true },
    /* 09+11 */ { kPoolJpn + 6649, kPoolEng + 5966, kPoolZh + 5303, kPoolKor + 6558, kPoolRus + 10158, kPoolFra + 7220, kPoolSpa + 7048, true },
    /* 09+12 */ { kPoolJpn + 6677, kPoolEng + 6003, kPoolZh + 5331, kPoolKor + 6593, kPoolRus + 10199, kPoolFra + 7258, kPoolSpa + 7088, true },
    /* 09+13 */ { kPoolJpn + 6717, kPoolEng + 6021, kPoolZh + 5350, kPoolKor + 6614, kPoolRus + 10234, kPoolFra + 7288, kPoolSpa + 7107, true },
    /* 09+14 */ { kPoolJpn + 6763, kPoolEng + 6047, kPoolZh + 5377, kPoolKor + 6649, kPoolRus + 10275, kPoolFra + 7314, kPoolSpa + 7131, true },
    /* 09+15 */ { kPoolJpn + 6800, kPoolEng + 6067, kPoolZh + 5402, kPoolKor + 6667, kPoolRus + 10314, kPoolFra + 7352, kPoolSpa + 7165, true },
    /* 09+16 */ { kPoolJpn + 6843, kPoolEng + 6092, kPoolZh + 5426, kPoolKor + 6698, kPoolRus + 10358, kPoolFra + 7387, kPoolSpa + 7196, false },
    /* 09+17 */ { kPoolJpn + 6865, kPoolEng + 6118, kPoolZh + 5448, kPoolKor + 6722, kPoolRus + 10407, kPoolFra + 7422, kPoolSpa + 7230, true },
    /* 09+18 */ { kPoolJpn + 6881, kPoolEng + 6138, kPoolZh + 5464, kPoolKor + 6739, kPoolRus + 10448, kPoolFra + 7455, kPoolSpa + 7248, true },
    /* 09+19 */ { kPoolJpn + 6897, kPoolEng + 6159, kPoolZh + 5480, kPoolKor + 6756, kPoolRus + 10477, kPoolFra + 7476, kPoolSpa + 7268, false },
    /* 09+20 */ { kPoolJpn + 6916, kPoolEng + 6187, kPoolZh + 5502, kPoolKor + 6786, kPoolRus + 10527, kPoolFra + 7513, kPoolSpa + 7309, true },
    /* 09+22 */ { kPoolJpn + 6932, kPoolEng + 6205, kPoolZh + 5518, kPoolKor + 6806, kPoolRus + 10551, kPoolFra + 7531, kPoolSpa + 7334, true },
    /* 09+23 */ { kPoolJpn + 6966, kPoolEng + 6222, kPoolZh + 5537, kPoolKor + 6828, kPoolRus + 10590, kPoolFra + 7559, kPoolSpa + 7356, true },
    /* 09+25 */ { kPoolJpn + 6985, kPoolEng + 6241, kPoolZh + 5550, kPoolKor + 6848, kPoolRus + 10618, kPoolFra + 7578, kPoolSpa + 7376, true },
    /* 09+27 */ { kPoolJpn + 7001, kPoolEng + 6265, kPoolZh + 5569, kPoolKor + 6869, kPoolRus + 10647, kPoolFra + 7603, kPoolSpa + 7400, false },
    /* 09+28 */ { kPoolJpn + 7044, kPoolEng + 6295, kPoolZh + 5606, kPoolKor + 6910, kPoolRus + 10710, kPoolFra + 7647, kPoolSpa + 7438, true },
    /* 09+29 */ { kPoolJpn + 7057, kPoolEng + 6317, kPoolZh + 5619, kPoolKor + 6924, kPoolRus + 10734, kPoolFra + 7665, kPoolSpa + 7464, false },
    /* 09+30 */ { kPoolJpn + 7082, kPoolEng + 6355, kPoolZh + 5647, kPoolKor + 6952, kPoolRus + 10784, kPoolFra + 7716, kPoolSpa + 7508, false },
    /* 09+31 */ { kPoolJpn + 7104, kPoolEng + 6391, kPoolZh + 5672, kPoolKor + 6982, kPoolRus + 10831, kPoolFra + 7755, kPoolSpa + 7546, false },
    /* 09+32 */ { kPoolJpn + 7129, kPoolEng + 6426, kPoolZh + 5694, kPoolKor + 7009, kPoolRus + 10881, kPoolFra + 7796, kPoolSpa + 7589, false },
    /* 09+33 */ { kPoolJpn + 7163, kPoolEng + 6461, kPoolZh + 5722, kPoolKor + 7043, kPoolRus + 10945, kPoolFra + 7831, kPoolSpa + 7626, false },
    /* 09+51 */ { kPoolJpn + 7182, kPoolEng + 6486, kPoolZh + 5741, kPoolKor + 7064, kPoolRus + 10983, kPoolFra + 7868, kPoolSpa + 7660, false },
    /* 10+10 */ { kPoolJpn + 7207, kPoolEng + 6514, kPoolZh + 5766, kPoolKor + 7090, kPoolRus + 11028, kPoolFra + 7895, kPoolSpa + 7688, true },
    /* 10+11 */ { kPoolJpn + 7220, kPoolEng + 6530, kPoolZh + 5779, kPoolKor + 7107, kPoolRus + 11050, kPoolFra + 7911, kPoolSpa + 7705, true },
    /* 10+12 */ { kPoolJpn + 7239, kPoolEng + 6545, kPoolZh + 5795, kPoolKor + 7127, kPoolRus + 11075, kPoolFra + 7927, kPoolSpa + 7719, true },
    /* 10+13 */ { kPoolJpn + 7258, kPoolEng + 6576, kPoolZh + 5817, kPoolKor + 7150, kPoolRus + 11123, kPoolFra + 7959, kPoolSpa + 7757, true },
    /* 10+14 */ { kPoolJpn + 7304, kPoolEng + 6595, kPoolZh + 5833, kPoolKor + 7177, kPoolRus + 11161, kPoolFra + 7974, kPoolSpa + 7786, true },
    /* 10+15 */ { kPoolJpn + 7347, kPoolEng + 6626, kPoolZh + 5870, kPoolKor + 7210, kPoolRus + 11205, kPoolFra + 8012, kPoolSpa + 7822, true },
    /* 10+16 */ { kPoolJpn + 7375, kPoolEng + 6641, kPoolZh + 5886, kPoolKor + 7227, kPoolRus + 11229, kPoolFra + 8033, kPoolSpa + 7836, false },
    /* 10+17 */ { kPoolJpn + 7412, kPoolEng + 6676, kPoolZh + 5923, kPoolKor + 7261, kPoolRus + 11273, kPoolFra + 8069, kPoolSpa + 7875, true },
    /* 10+18 */ { kPoolJpn + 7434, kPoolEng + 6700, kPoolZh + 5942, kPoolKor + 7281, kPoolRus + 11312, kPoolFra + 8095, kPoolSpa + 7907, true },
    /* 10+19 */ { kPoolJpn + 7450, kPoolEng + 6717, kPoolZh + 5958, kPoolKor + 7298, kPoolRus + 11337, kPoolFra + 8112, kPoolSpa + 7922, false },
    /* 10+20 */ { kPoolJpn + 7475, kPoolEng + 6753, kPoolZh + 5983, kPoolKor + 7310, kPoolRus + 11359, kPoolFra + 8135, kPoolSpa + 7940, true },
    /* 10+22 */ { kPoolJpn + 7506, kPoolEng + 6768, kPoolZh + 6002, kPoolKor + 7327, kPoolRus + 11379, kPoolFra + 8159, kPoolSpa + 7964, true },
    /* 10+23 */ { kPoolJpn + 7531, kPoolEng + 6783, kPoolZh + 6018, kPoolKor + 7352, kPoolRus + 11404, kPoolFra + 8175, kPoolSpa + 7978, true },
    /* 10+25 */ { kPoolJpn + 7559, kPoolEng + 6802, kPoolZh + 6037, kPoolKor + 7375, kPoolRus + 11437, kPoolFra + 8194, kPoolSpa + 8004, true },
    /* 10+27 */ { kPoolJpn + 7599, kPoolEng + 6828, kPoolZh + 6074, kPoolKor + 7410, kPoolRus + 11477, kPoolFra + 8230, kPoolSpa + 8034, false },
    /* 10+28 */ { kPoolJpn + 7630, kPoolEng + 6863, kPoolZh + 6099, kPoolKor + 7444, kPoolRus + 11527, kPoolFra + 8266, kPoolSpa + 8070, true },
    /* 10+29 */ { kPoolJpn + 7640, kPoolEng + 6875, kPoolZh + 6109, kPoolKor + 7461, kPoolRus + 11548, kPoolFra + 8284, kPoolSpa + 8083, false },
    /* 10+30 */ { kPoolJpn + 7671, kPoolEng + 6908, kPoolZh + 6137, kPoolKor + 7494, kPoolRus + 11598, kPoolFra + 8332, kPoolSpa + 8125, false },
    /* 10+31 */ { kPoolJpn + 7693, kPoolEng + 6937, kPoolZh + 6153, kPoolKor + 7528, kPoolRus + 11643, kPoolFra + 8363, kPoolSpa + 8161, false },
    /* 10+32 */ { kPoolJpn + 7721, kPoolEng + 6963, kPoolZh + 6178, kPoolKor + 7555, kPoolRus + 11675, kPoolFra + 8392, kPoolSpa + 8188, false },
    /* 10+33 */ { kPoolJpn + 7758, kPoolEng + 7007, kPoolZh + 6209, kPoolKor + 7603, kPoolRus + 11760, kPoolFra + 8440, kPoolSpa + 8235, false },
    /* 10+51 */ { kPoolJpn + 7786, kPoolEng + 7026, kPoolZh + 6237, kPoolKor + 7627, kPoolRus + 11788, kPoolFra + 8459, kPoolSpa + 8260, false },
    /* 11+11 */ { kPoolJpn + 7811, kPoolEng + 7066, kPoolZh + 6265, kPoolKor + 7661, kPoolRus + 11847, kPoolFra + 8502, kPoolSpa + 8299, true },
    /* 11+12 */ { kPoolJpn + 7833, kPoolEng + 7082, kPoolZh + 6281, kPoolKor + 7684, kPoolRus + 11881, kPoolFra + 8525, kPoolSpa + 8319, true },
    /* 11+13 */ { kPoolJpn + 7879, kPoolEng + 7107, kPoolZh + 6308, kPoolKor + 7722, kPoolRus + 11932, kPoolFra + 8556, kPoolSpa + 8353, true },
    /* 11+14 */ { kPoolJpn + 7892, kPoolEng + 7121, kPoolZh + 6321, kPoolKor + 7736, kPoolRus + 11958, kPoolFra + 8578, kPoolSpa + 8372, true },
    /* 11+15 */ { kPoolJpn + 7956, kPoolEng + 7167, kPoolZh + 6361, kPoolKor + 7780, kPoolRus + 12023, kPoolFra + 8614, kPoolSpa + 8423, true },
    /* 11+16 */ { kPoolJpn + 7978, kPoolEng + 7192, kPoolZh + 6383, kPoolKor + 7803, kPoolRus + 12060, kPoolFra + 8643, kPoolSpa + 8447, false },
    /* 11+17 */ { kPoolJpn + 8009, kPoolEng + 7225, kPoolZh + 6414, kPoolKor + 7840, kPoolRus + 12114, kPoolFra + 8678, kPoolSpa + 8480, true },
    /* 11+18 */ { kPoolJpn + 8031, kPoolEng + 7253, kPoolZh + 6436, kPoolKor + 7864, kPoolRus + 12159, kPoolFra + 8701, kPoolSpa + 8504, true },
    /* 11+19 */ { kPoolJpn + 8068, kPoolEng + 7269, kPoolZh + 6452, kPoolKor + 7888, kPoolRus + 12185, kPoolFra + 8720, kPoolSpa + 8524, false },
    /* 11+20 */ { kPoolJpn + 8087, kPoolEng + 7300, kPoolZh + 6474, kPoolKor + 7914, kPoolRus + 12214, kPoolFra + 8744, kPoolSpa + 8551, true },
    /* 11+22 */ { kPoolJpn + 8139, kPoolEng + 7335, kPoolZh + 6511, kPoolKor + 7966, kPoolRus + 12260, kPoolFra + 8782, kPoolSpa + 8578, true },
    /* 11+23 */ { kPoolJpn + 8164, kPoolEng + 7353, kPoolZh + 6530, kPoolKor + 7989, kPoolRus + 12297, kPoolFra + 8806, kPoolSpa + 8604, true },
    /* 11+25 */ { kPoolJpn + 8207, kPoolEng + 7374, kPoolZh + 6552, kPoolKor + 8024, kPoolRus + 12335, kPoolFra + 8833, kPoolSpa + 8640, true },
    /* 11+27 */ { kPoolJpn + 8253, kPoolEng + 7400, kPoolZh + 6583, kPoolKor + 8062, kPoolRus + 12382, kPoolFra + 8872, kPoolSpa + 8668, false },
    /* 11+28 */ { kPoolJpn + 8296, kPoolEng + 7433, kPoolZh + 6623, kPoolKor + 8112, kPoolRus + 12440, kPoolFra + 8922, kPoolSpa + 8714, true },
    /* 11+29 */ { kPoolJpn + 8312, kPoolEng + 7447, kPoolZh + 6639, kPoolKor + 8132, kPoolRus + 12463, kPoolFra + 8937, kPoolSpa + 8728, false },
    /* 11+30 */ { kPoolJpn + 8334, kPoolEng + 7471, kPoolZh + 6667, kPoolKor + 8156, kPoolRus + 12506, kPoolFra + 8966, kPoolSpa + 8765, false },
    /* 11+31 */ { kPoolJpn + 8359, kPoolEng + 7499, kPoolZh + 6695, kPoolKor + 8186, kPoolRus + 12546, kPoolFra + 8998, kPoolSpa + 8789, false },
    /* 11+32 */ { kPoolJpn + 8375, kPoolEng + 7528, kPoolZh + 6714, kPoolKor + 8207, kPoolRus + 12587, kPoolFra + 9027, kPoolSpa + 8822, false },
    /* 11+33 */ { kPoolJpn + 8415, kPoolEng + 7558, kPoolZh + 6751, kPoolKor + 8250, kPoolRus + 12640, kPoolFra + 9062, kPoolSpa + 8862, false },
    /* 11+51 */ { kPoolJpn + 8434, kPoolEng + 7576, kPoolZh + 6767, kPoolKor + 8264, kPoolRus + 12662, kPoolFra + 9080, kPoolSpa + 8879, false },
    /* 12+12 */ { kPoolJpn + 8459, kPoolEng + 7608, kPoolZh + 6789, kPoolKor + 8292, kPoolRus + 12705, kPoolFra + 9109, kPoolSpa + 8909, true },
    /* 12+13 */ { kPoolJpn + 8475, kPoolEng + 7630, kPoolZh + 6805, kPoolKor + 8309, kPoolRus + 12748, kPoolFra + 9135, kPoolSpa + 8938, true },
    /* 12+14 */ { kPoolJpn + 8524, kPoolEng + 7652, kPoolZh + 6821, kPoolKor + 8336, kPoolRus + 12797, kPoolFra + 9165, kPoolSpa + 8966, true },
    /* 12+15 */ { kPoolJpn + 8555, kPoolEng + 7686, kPoolZh + 6845, kPoolKor + 8367, kPoolRus + 12854, kPoolFra + 9209, kPoolSpa + 9014, true },
    /* 12+16 */ { kPoolJpn + 8580, kPoolEng + 7695, kPoolZh + 6858, kPoolKor + 8380, kPoolRus + 12876, kPoolFra + 9229, kPoolSpa + 9036, false },
    /* 12+17 */ { kPoolJpn + 8611, kPoolEng + 7735, kPoolZh + 6886, kPoolKor + 8411, kPoolRus + 12922, kPoolFra + 9271, kPoolSpa + 9076, true },
    /* 12+18 */ { kPoolJpn + 8627, kPoolEng + 7742, kPoolZh + 6900, kPoolKor + 8419, kPoolRus + 12929, kPoolFra + 9278, kPoolSpa + 9083, true },
    /* 12+19 */ { kPoolJpn + 8643, kPoolEng + 7764, kPoolZh + 6916, kPoolKor + 8436, kPoolRus + 12975, kPoolFra + 9300, kPoolSpa + 9107, false },
    /* 12+20 */ { kPoolJpn + 8665, kPoolEng + 7804, kPoolZh + 6938, kPoolKor + 8460, kPoolRus + 13053, kPoolFra + 9343, kPoolSpa + 9159, true },
    /* 12+22 */ { kPoolJpn + 8726, kPoolEng + 7844, kPoolZh + 6969, kPoolKor + 8513, kPoolRus + 13108, kPoolFra + 9390, kPoolSpa + 9196, true },
    /* 12+23 */ { kPoolJpn + 8748, kPoolEng + 7866, kPoolZh + 6988, kPoolKor + 8533, kPoolRus + 13162, kPoolFra + 9415, kPoolSpa + 9229, true },
    /* 12+25 */ { kPoolJpn + 8770, kPoolEng + 7881, kPoolZh + 7007, kPoolKor + 8553, kPoolRus + 13196, kPoolFra + 9431, kPoolSpa + 9248, true },
    /* 12+27 */ { kPoolJpn + 8807, kPoolEng + 7917, kPoolZh + 7044, kPoolKor + 8594, kPoolRus + 13255, kPoolFra + 9478, kPoolSpa + 9316, false },
    /* 12+28 */ { kPoolJpn + 8838, kPoolEng + 7954, kPoolZh + 7075, kPoolKor + 8635, kPoolRus + 13304, kPoolFra + 9512, kPoolSpa + 9361, true },
    /* 12+29 */ { kPoolJpn + 8851, kPoolEng + 7971, kPoolZh + 7088, kPoolKor + 8652, kPoolRus + 13344, kPoolFra + 9530, kPoolSpa + 9381, false },
    /* 12+30 */ { kPoolJpn + 8876, kPoolEng + 8010, kPoolZh + 7113, kPoolKor + 8676, kPoolRus + 13398, kPoolFra + 9583, kPoolSpa + 9427, false },
    /* 12+31 */ { kPoolJpn + 8898, kPoolEng + 8042, kPoolZh + 7135, kPoolKor + 8713, kPoolRus + 13444, kPoolFra + 9619, kPoolSpa + 9456, false },
    /* 12+32 */ { kPoolJpn + 8929, kPoolEng + 8076, kPoolZh + 7157, kPoolKor + 8746, kPoolRus + 13508, kPoolFra + 9659, kPoolSpa + 9494, false },
    /* 12+33 */ { kPoolJpn + 8966, kPoolEng + 8113, kPoolZh + 7191, kPoolKor + 8790, kPoolRus + 13571, kPoolFra + 9707, kPoolSpa + 9547, false },
    /* 12+51 */ { kPoolJpn + 8985, kPoolEng + 8143, kPoolZh + 7210, kPoolKor + 8814, kPoolRus + 13615, kPoolFra + 9737, kPoolSpa + 9577, false },
    /* 13+13 */ { kPoolJpn + 9010, kPoolEng + 8173, kPoolZh + 7232, kPoolKor + 8839, kPoolRus + 13649, kPoolFra + 9773, kPoolSpa + 9613, true },
    /* 13+14 */ { kPoolJpn + 9026, kPoolEng + 8197, kPoolZh + 7245, kPoolKor + 8856, kPoolRus + 13679, kPoolFra + 9812, kPoolSpa + 9641, true },
    /* 13+15 */ { kPoolJpn + 9066, kPoolEng + 8232, kPoolZh + 7288, kPoolKor + 8896, kPoolRus + 13726, kPoolFra + 9851, kPoolSpa + 9679, true },
    /* 13+16 */ { kPoolJpn + 9079, kPoolEng + 8250, kPoolZh + 7301, kPoolKor + 8910, kPoolRus + 13771, kPoolFra + 9887, kPoolSpa + 9708, false },
    /* 13+17 */ { kPoolJpn + 9119, kPoolEng + 8290, kPoolZh + 7331, kPoolKor + 8941, kPoolRus + 13832, kPoolFra + 9919, kPoolSpa + 9747, true },
    /* 13+18 */ { kPoolJpn + 9162, kPoolEng + 8328, kPoolZh + 7365, kPoolKor + 8976, kPoolRus + 13890, kPoolFra + 9966, kPoolSpa + 9794, true },
    /* 13+19 */ { kPoolJpn + 9184, kPoolEng + 8349, kPoolZh + 7381, kPoolKor + 9001, kPoolRus + 13917, kPoolFra + 9988, kPoolSpa + 9826, false },
    /* 13+20 */ { kPoolJpn + 9206, kPoolEng + 8379, kPoolZh + 7403, kPoolKor + 9031, kPoolRus + 13966, kPoolFra + 10032, kPoolSpa + 9862, true },
    /* 13+22 */ { kPoolJpn + 9231, kPoolEng + 8401, kPoolZh + 7421, kPoolKor + 9060, kPoolRus + 14011, kPoolFra + 10069, kPoolSpa + 9902, true },
    /* 13+23 */ { kPoolJpn + 9262, kPoolEng + 8431, kPoolZh + 7449, kPoolKor + 9091, kPoolRus + 14038, kPoolFra + 10103, kPoolSpa + 9933, true },
    /* 13+25 */ { kPoolJpn + 9299, kPoolEng + 8464, kPoolZh + 7479, kPoolKor + 9123, kPoolRus + 14080, kPoolFra + 10140, kPoolSpa + 9971, true },
    /* 13+27 */ { kPoolJpn + 9336, kPoolEng + 8490, kPoolZh + 7507, kPoolKor + 9163, kPoolRus + 14130, kPoolFra + 10174, kPoolSpa + 10002, false },
    /* 13+28 */ { kPoolJpn + 9373, kPoolEng + 8522, kPoolZh + 7538, kPoolKor + 9203, kPoolRus + 14196, kPoolFra + 10213, kPoolSpa + 10040, true },
    /* 13+29 */ { kPoolJpn + 9383, kPoolEng + 8544, kPoolZh + 7548, kPoolKor + 9213, kPoolRus + 14222, kPoolFra + 10233, kPoolSpa + 10060, false },
    /* 13+30 */ { kPoolJpn + 9411, kPoolEng + 8578, kPoolZh + 7576, kPoolKor + 9245, kPoolRus + 14277, kPoolFra + 10277, kPoolSpa + 10099, false },
    /* 13+31 */ { kPoolJpn + 9430, kPoolEng + 8603, kPoolZh + 7592, kPoolKor + 9272, kPoolRus + 14326, kPoolFra + 10314, kPoolSpa + 10134, false },
    /* 13+32 */ { kPoolJpn + 9458, kPoolEng + 8638, kPoolZh + 7623, kPoolKor + 9303, kPoolRus + 14360, kPoolFra + 10340, kPoolSpa + 10162, false },
    /* 13+33 */ { kPoolJpn + 9492, kPoolEng + 8672, kPoolZh + 7651, kPoolKor + 9349, kPoolRus + 14419, kPoolFra + 10392, kPoolSpa + 10201, false },
    /* 13+51 */ { kPoolJpn + 9523, kPoolEng + 8710, kPoolZh + 7679, kPoolKor + 9381, kPoolRus + 14464, kPoolFra + 10442, kPoolSpa + 10254, false },
    /* 14+14 */ { kPoolJpn + 9545, kPoolEng + 8747, kPoolZh + 7698, kPoolKor + 9405, kPoolRus + 14511, kPoolFra + 10478, kPoolSpa + 10290, true },
    /* 14+15 */ { kPoolJpn + 9564, kPoolEng + 8761, kPoolZh + 7717, kPoolKor + 9416, kPoolRus + 14525, kPoolFra + 10495, kPoolSpa + 10304, true },
    /* 14+16 */ { kPoolJpn + 9607, kPoolEng + 8798, kPoolZh + 7757, kPoolKor + 9457, kPoolRus + 14576, kPoolFra + 10540, kPoolSpa + 10346, false },
    /* 14+17 */ { kPoolJpn + 9641, kPoolEng + 8826, kPoolZh + 7791, kPoolKor + 9494, kPoolRus + 14622, kPoolFra + 10585, kPoolSpa + 10386, true },
    /* 14+18 */ { kPoolJpn + 9687, kPoolEng + 8846, kPoolZh + 7810, kPoolKor + 9524, kPoolRus + 14667, kPoolFra + 10617, kPoolSpa + 10425, true },
    /* 14+19 */ { kPoolJpn + 9712, kPoolEng + 8871, kPoolZh + 7829, kPoolKor + 9555, kPoolRus + 14709, kPoolFra + 10665, kPoolSpa + 10461, false },
    /* 14+20 */ { kPoolJpn + 9737, kPoolEng + 8898, kPoolZh + 7851, kPoolKor + 9582, kPoolRus + 14760, kPoolFra + 10699, kPoolSpa + 10502, true },
    /* 14+22 */ { kPoolJpn + 9762, kPoolEng + 8916, kPoolZh + 7873, kPoolKor + 9609, kPoolRus + 14800, kPoolFra + 10730, kPoolSpa + 10525, true },
    /* 14+23 */ { kPoolJpn + 9814, kPoolEng + 8940, kPoolZh + 7900, kPoolKor + 9646, kPoolRus + 14840, kPoolFra + 10762, kPoolSpa + 10561, true },
    /* 14+25 */ { kPoolJpn + 9857, kPoolEng + 8981, kPoolZh + 7931, kPoolKor + 9700, kPoolRus + 14914, kPoolFra + 10823, kPoolSpa + 10619, true },
    /* 14+27 */ { kPoolJpn + 9885, kPoolEng + 9008, kPoolZh + 7956, kPoolKor + 9727, kPoolRus + 14967, kPoolFra + 10855, kPoolSpa + 10642, false },
    /* 14+28 */ { kPoolJpn + 9925, kPoolEng + 9047, kPoolZh + 7990, kPoolKor + 9765, kPoolRus + 15020, kPoolFra + 10895, kPoolSpa + 10679, true },
    /* 14+29 */ { kPoolJpn + 9950, kPoolEng + 9071, kPoolZh + 8017, kPoolKor + 9790, kPoolRus + 15052, kPoolFra + 10918, kPoolSpa + 10713, false },
    /* 14+30 */ { kPoolJpn + 9975, kPoolEng + 9097, kPoolZh + 8039, kPoolKor + 9816, kPoolRus + 15089, kPoolFra + 10947, kPoolSpa + 10739, false },
    /* 14+31 */ { kPoolJpn + 9991, kPoolEng + 9117, kPoolZh + 8055, kPoolKor + 9846, kPoolRus + 15123, kPoolFra + 10975, kPoolSpa + 10765, false },
    /* 14+32 */ { kPoolJpn + 10025, kPoolEng + 9151, kPoolZh + 8074, kPoolKor + 9885, kPoolRus + 15166, kPoolFra + 11010, kPoolSpa + 10804, false },
    /* 14+33 */ { kPoolJpn + 10069, kPoolEng + 9181, kPoolZh + 8117, kPoolKor + 9929, kPoolRus + 15210, kPoolFra + 11063, kPoolSpa + 10835, false },
    /* 14+51 */ { kPoolJpn + 10094, kPoolEng + 9206, kPoolZh + 8133, kPoolKor + 9959, kPoolRus + 15249, kPoolFra + 11090, kPoolSpa + 10868, false },
    /* 15+15 */ { kPoolJpn + 10119, kPoolEng + 9239, kPoolZh + 8152, kPoolKor + 9990, kPoolRus + 15288, kPoolFra + 11118, kPoolSpa + 10899, true },
    /* 15+16 */ { kPoolJpn + 10129, kPoolEng + 9250, kPoolZh + 8162, kPoolKor + 10000, kPoolRus + 15309, kPoolFra + 11133, kPoolSpa + 10910, false },
    /* 15+17 */ { kPoolJpn + 10160, kPoolEng + 9281, kPoolZh + 8190, kPoolKor + 10041, kPoolRus + 15366, kPoolFra + 11182, kPoolSpa + 10953, true },
    /* 15+18 */ { kPoolJpn + 10191, kPoolEng + 9312, kPoolZh + 8218, kPoolKor + 10071, kPoolRus + 15422, kPoolFra + 11228, kPoolSpa + 10988, true },
    /* 15+19 */ { kPoolJpn + 10210, kPoolEng + 9332, kPoolZh + 8237, kPoolKor + 10091, kPoolRus + 15451, kPoolFra + 11248, kPoolSpa + 11006, false },
    /* 15+20 */ { kPoolJpn + 10232, kPoolEng + 9368, kPoolZh + 8259, kPoolKor + 10115, kPoolRus + 15514, kPoolFra + 11281, kPoolSpa + 11037, true },
    /* 15+22 */ { kPoolJpn + 10275, kPoolEng + 9405, kPoolZh + 8302, kPoolKor + 10149, kPoolRus + 15550, kPoolFra + 11324, kPoolSpa + 11073, true },
    /* 15+23 */ { kPoolJpn + 10327, kPoolEng + 9442, kPoolZh + 8360, kPoolKor + 10207, kPoolRus + 15621, kPoolFra + 11363, kPoolSpa + 11140, true },
    /* 15+25 */ { kPoolJpn + 10379, kPoolEng + 9468, kPoolZh + 8386, kPoolKor + 10237, kPoolRus + 15667, kPoolFra + 11402, kPoolSpa + 11175, true },
    /* 15+27 */ { kPoolJpn + 10419, kPoolEng + 9497, kPoolZh + 8417, kPoolKor + 10283, kPoolRus + 15714, kPoolFra + 11445, kPoolSpa + 11202, false },
    /* 15+28 */ { kPoolJpn + 10459, kPoolEng + 9532, kPoolZh + 8456, kPoolKor + 10324, kPoolRus + 15768, kPoolFra + 11499, kPoolSpa + 11245, true },
    /* 15+29 */ { kPoolJpn + 10484, kPoolEng + 9541, kPoolZh + 8463, kPoolKor + 10341, kPoolRus + 15790, kPoolFra + 11513, kPoolSpa + 11256, false },
    /* 15+30 */ { kPoolJpn + 10509, kPoolEng + 9577, kPoolZh + 8488, kPoolKor + 10374, kPoolRus + 15831, kPoolFra + 11546, kPoolSpa + 11288, false },
    /* 15+31 */ { kPoolJpn + 10534, kPoolEng + 9604, kPoolZh + 8513, kPoolKor + 10400, kPoolRus + 15871, kPoolFra + 11576, kPoolSpa + 11318, false },
    /* 15+32 */ { kPoolJpn + 10553, kPoolEng + 9638, kPoolZh + 8526, kPoolKor + 10427, kPoolRus + 15916, kPoolFra + 11606, kPoolSpa + 11352, false },
    /* 15+33 */ { kPoolJpn + 10599, kPoolEng + 9673, kPoolZh + 8563, kPoolKor + 10474, kPoolRus + 15995, kPoolFra + 11654, kPoolSpa + 11397, false },
    /* 15+51 */ { kPoolJpn + 10621, kPoolEng + 9699, kPoolZh + 8585, kPoolKor + 10507, kPoolRus + 16031, kPoolFra + 11685, kPoolSpa + 11422, false },
    /* 16+16 */ { kPoolJpn + 10646, kPoolEng + 9731, kPoolZh + 8613, kPoolKor + 10537, kPoolRus + 16079, kPoolFra + 11724, kPoolSpa + 11454, false },
    /* 16+17 */ { kPoolJpn + 10686, kPoolEng + 9769, kPoolZh + 8649, kPoolKor + 10586, kPoolRus + 16135, kPoolFra + 11778, kPoolSpa + 11509, false },
    /* 16+18 */ { kPoolJpn + 10729, kPoolEng + 9804, kPoolZh + 8680, kPoolKor + 10645, kPoolRus + 16185, kPoolFra + 11832, kPoolSpa + 11564, false },
    /* 16+19 */ { kPoolJpn + 10760, kPoolEng + 9842, kPoolZh + 8717, kPoolKor + 10689, kPoolRus + 16243, kPoolFra + 11877, kPoolSpa + 11606, false },
    /* 16+20 */ { kPoolJpn + 10797, kPoolEng + 9882, kPoolZh + 8753, kPoolKor + 10718, kPoolRus + 16322, kPoolFra + 11910, kPoolSpa + 11646, false },
    /* 16+22 */ { kPoolJpn + 10831, kPoolEng + 9916, kPoolZh + 8784, kPoolKor + 10752, kPoolRus + 16367, kPoolFra + 11944, kPoolSpa + 11688, false },
    /* 16+23 */ { kPoolJpn + 10868, kPoolEng + 9951, kPoolZh + 8818, kPoolKor + 10784, kPoolRus + 16457, kPoolFra + 11994, kPoolSpa + 11732, false },
    /* 16+25 */ { kPoolJpn + 10902, kPoolEng + 9986, kPoolZh + 8849, kPoolKor + 10824, kPoolRus + 16514, kPoolFra + 12035, kPoolSpa + 11775, false },
    /* 16+27 */ { kPoolJpn + 10936, kPoolEng + 10017, kPoolZh + 8877, kPoolKor + 10855, kPoolRus + 16566, kPoolFra + 12059, kPoolSpa + 11801, false },
    /* 16+28 */ { kPoolJpn + 10980, kPoolEng + 10053, kPoolZh + 8917, kPoolKor + 10903, kPoolRus + 16646, kPoolFra + 12107, kPoolSpa + 11849, false },
    /* 16+29 */ { kPoolJpn + 11014, kPoolEng + 10086, kPoolZh + 8947, kPoolKor + 10944, kPoolRus + 16698, kPoolFra + 12141, kPoolSpa + 11884, false },
    /* 16+30 */ { kPoolJpn + 11054, kPoolEng + 10122, kPoolZh + 8984, kPoolKor + 10976, kPoolRus + 16737, kPoolFra + 12179, kPoolSpa + 11932, false },
    /* 16+31 */ { kPoolJpn + 11091, kPoolEng + 10156, kPoolZh + 9015, kPoolKor + 11007, kPoolRus + 16785, kPoolFra + 12223, kPoolSpa + 11966, false },
    /* 16+32 */ { kPoolJpn + 11125, kPoolEng + 10194, kPoolZh + 9055, kPoolKor + 11045, kPoolRus + 16836, kPoolFra + 12287, kPoolSpa + 12028, false },
    /* 16+33 */ { kPoolJpn + 11164, kPoolEng + 10233, kPoolZh + 9099, kPoolKor + 11087, kPoolRus + 16893, kPoolFra + 12333, kPoolSpa + 12073, false },
    /* 16+51 */ { kPoolJpn + 11195, kPoolEng + 10265, kPoolZh + 9124, kPoolKor + 11124, kPoolRus + 16947, kPoolFra + 12374, kPoolSpa + 12120, false },
    /* 17+17 */ { kPoolJpn + 11232, kPoolEng + 10328, kPoolZh + 9164, kPoolKor + 11184, kPoolRus + 17028, kPoolFra + 12439, kPoolSpa + 12183, true },
    /* 17+18 */ { kPoolJpn + 11251, kPoolEng + 10352, kPoolZh + 9186, kPoolKor + 11208, kPoolRus + 17064, kPoolFra + 12469, kPoolSpa + 12204, true },
    /* 17+19 */ { kPoolJpn + 11273, kPoolEng + 10374, kPoolZh + 9202, kPoolKor + 11236, kPoolRus + 17101, kPoolFra + 12497, kPoolSpa + 12232, false },
    /* 17+20 */ { kPoolJpn + 11307, kPoolEng + 10397, kPoolZh + 9236, kPoolKor + 11265, kPoolRus + 17144, kPoolFra + 12525, kPoolSpa + 12259, true },
    /* 17+22 */ { kPoolJpn + 11323, kPoolEng + 10406, kPoolZh + 9255, kPoolKor + 11274, kPoolRus + 17157, kPoolFra + 12534, kPoolSpa + 12268, true },
    /* 17+23 */ { kPoolJpn + 11354, kPoolEng + 10434, kPoolZh + 9280, kPoolKor + 11302, kPoolRus + 17206, kPoolFra + 12572, kPoolSpa + 12297, true },
    /* 17+25 */ { kPoolJpn + 11382, kPoolEng + 10460, kPoolZh + 9305, kPoolKor + 11327, kPoolRus + 17253, kPoolFra + 12605, kPoolSpa + 12327, true },
    /* 17+27 */ { kPoolJpn + 11410, kPoolEng + 10476, kPoolZh + 9324, kPoolKor + 11350, kPoolRus + 17285, kPoolFra + 12635, kPoolSpa + 12346, false },
    /* 17+28 */ { kPoolJpn + 11450, kPoolEng + 10510, kPoolZh + 9360, kPoolKor + 11395, kPoolRus + 17371, kPoolFra + 12686, kPoolSpa + 12397, true },
    /* 17+29 */ { kPoolJpn + 11469, kPoolEng + 10532, kPoolZh + 9380, kPoolKor + 11410, kPoolRus + 17405, kPoolFra + 12721, kPoolSpa + 12439, false },
    /* 17+30 */ { kPoolJpn + 11488, kPoolEng + 10557, kPoolZh + 9399, kPoolKor + 11431, kPoolRus + 17448, kPoolFra + 12755, kPoolSpa + 12476, false },
    /* 17+31 */ { kPoolJpn + 11510, kPoolEng + 10584, kPoolZh + 9424, kPoolKor + 11464, kPoolRus + 17490, kPoolFra + 12785, kPoolSpa + 12508, false },
    /* 17+32 */ { kPoolJpn + 11538, kPoolEng + 10619, kPoolZh + 9449, kPoolKor + 11491, kPoolRus + 17568, kPoolFra + 12821, kPoolSpa + 12546, false },
    /* 17+33 */ { kPoolJpn + 11575, kPoolEng + 10656, kPoolZh + 9483, kPoolKor + 11537, kPoolRus + 17628, kPoolFra + 12874, kPoolSpa + 12601, false },
    /* 17+51 */ { kPoolJpn + 11603, kPoolEng + 10693, kPoolZh + 9511, kPoolKor + 11567, kPoolRus + 17687, kPoolFra + 12920, kPoolSpa + 12649, false },
    /* 18+18 */ { kPoolJpn + 11631, kPoolEng + 10734, kPoolZh + 9536, kPoolKor + 11599, kPoolRus + 17752, kPoolFra + 12957, kPoolSpa + 12685, true },
    /* 18+19 */ { kPoolJpn + 11644, kPoolEng + 10748, kPoolZh + 9549, kPoolKor + 11613, kPoolRus + 17780, kPoolFra + 12973, kPoolSpa + 12703, false },
    /* 18+20 */ { kPoolJpn + 11675, kPoolEng + 10776, kPoolZh + 9571, kPoolKor + 11651, kPoolRus + 17825, kPoolFra + 13001, kPoolSpa + 12735, true },
    /* 18+22 */ { kPoolJpn + 11712, kPoolEng + 10805, kPoolZh + 9599, kPoolKor + 11699, kPoolRus + 17879, kPoolFra + 13036, kPoolSpa + 12772, true },
    /* 18+23 */ { kPoolJpn + 11734, kPoolEng + 10825, kPoolZh + 9618, kPoolKor + 11719, kPoolRus + 17916, kPoolFra + 13058, kPoolSpa + 12799, true },
    /* 18+25 */ { kPoolJpn + 11756, kPoolEng + 10845, kPoolZh + 9640, kPoolKor + 11740, kPoolRus + 17958, kPoolFra + 13081, kPoolSpa + 12824, true },
    /* 18+27 */ { kPoolJpn + 11778, kPoolEng + 10871, kPoolZh + 9662, kPoolKor + 11763, kPoolRus + 17997, kPoolFra + 13110, kPoolSpa + 12855, false },
    /* 18+28 */ { kPoolJpn + 11824, kPoolEng + 10909, kPoolZh + 9699, kPoolKor + 11814, kPoolRus + 18076, kPoolFra + 13150, kPoolSpa + 12895, true },
    /* 18+29 */ { kPoolJpn + 11840, kPoolEng + 10930, kPoolZh + 9715, kPoolKor + 11831, kPoolRus + 18110, kPoolFra + 13173, kPoolSpa + 12918, false },
    /* 18+30 */ { kPoolJpn + 11865, kPoolEng + 10960, kPoolZh + 9740, kPoolKor + 11871, kPoolRus + 18154, kPoolFra + 13210, kPoolSpa + 12957, false },
    /* 18+31 */ { kPoolJpn + 11887, kPoolEng + 10990, kPoolZh + 9759, kPoolKor + 11898, kPoolRus + 18197, kPoolFra + 13242, kPoolSpa + 12996, false },
    /* 18+32 */ { kPoolJpn + 11909, kPoolEng + 11020, kPoolZh + 9781, kPoolKor + 11922, kPoolRus + 18229, kPoolFra + 13266, kPoolSpa + 13022, false },
    /* 18+33 */ { kPoolJpn + 11943, kPoolEng + 11053, kPoolZh + 9809, kPoolKor + 11959, kPoolRus + 18280, kPoolFra + 13307, kPoolSpa + 13068, false },
    /* 18+51 */ { kPoolJpn + 11962, kPoolEng + 11081, kPoolZh + 9831, kPoolKor + 11983, kPoolRus + 18312, kPoolFra + 13343, kPoolSpa + 13101, false },
    /* 19+19 */ { kPoolJpn + 11987, kPoolEng + 11115, kPoolZh + 9853, kPoolKor + 12013, kPoolRus + 18364, kPoolFra + 13376, kPoolSpa + 13136, false },
    /* 19+20 */ { kPoolJpn + 12012, kPoolEng + 11145, kPoolZh + 9875, kPoolKor + 12039, kPoolRus + 18419, kPoolFra + 13419, kPoolSpa + 13182, false },
    /* 19+22 */ { kPoolJpn + 12037, kPoolEng + 11169, kPoolZh + 9903, kPoolKor + 12070, kPoolRus + 18472, kPoolFra + 13450, kPoolSpa + 13210, false },
    /* 19+23 */ { kPoolJpn + 12053, kPoolEng + 11199, kPoolZh + 9919, kPoolKor + 12087, kPoolRus + 18520, kPoolFra + 13479, kPoolSpa + 13240, false },
    /* 19+25 */ { kPoolJpn + 12069, kPoolEng + 11221, kPoolZh + 9935, kPoolKor + 12110, kPoolRus + 18564, kPoolFra + 13518, kPoolSpa + 13281, false },
    /* 19+27 */ { kPoolJpn + 12094, kPoolEng + 11259, kPoolZh + 9957, kPoolKor + 12140, kPoolRus + 18616, kPoolFra + 13553, kPoolSpa + 13318, false },
    /* 19+28 */ { kPoolJpn + 12132, kPoolEng + 11291, kPoolZh + 9998, kPoolKor + 12186, kPoolRus + 18699, kPoolFra + 13595, kPoolSpa + 13362, false },
    /* 19+29 */ { kPoolJpn + 12148, kPoolEng + 11313, kPoolZh + 10014, kPoolKor + 12206, kPoolRus + 18741, kPoolFra + 13619, kPoolSpa + 13390, false },
    /* 19+30 */ { kPoolJpn + 12170, kPoolEng + 11347, kPoolZh + 10036, kPoolKor + 12230, kPoolRus + 18802, kPoolFra + 13658, kPoolSpa + 13436, false },
    /* 19+31 */ { kPoolJpn + 12198, kPoolEng + 11387, kPoolZh + 10064, kPoolKor + 12257, kPoolRus + 18892, kPoolFra + 13700, kPoolSpa + 13475, false },
    /* 19+32 */ { kPoolJpn + 12223, kPoolEng + 11422, kPoolZh + 10086, kPoolKor + 12288, kPoolRus + 18950, kPoolFra + 13752, kPoolSpa + 13516, false },
    /* 19+33 */ { kPoolJpn + 12263, kPoolEng + 11450, kPoolZh + 10125, kPoolKor + 12329, kPoolRus + 18998, kPoolFra + 13804, kPoolSpa + 13562, false },
    /* 19+51 */ { kPoolJpn + 12291, kPoolEng + 11483, kPoolZh + 10147, kPoolKor + 12360, kPoolRus + 19059, kPoolFra + 13840, kPoolSpa + 13594, false },
    /* 20+20 */ { kPoolJpn + 12322, kPoolEng + 11522, kPoolZh + 10181, kPoolKor + 12392, kPoolRus + 19113, kPoolFra + 13886, kPoolSpa + 13639, true },
    /* 20+22 */ { kPoolJpn + 12347, kPoolEng + 11540, kPoolZh + 10197, kPoolKor + 12408, kPoolRus + 19145, kPoolFra + 13905, kPoolSpa + 13654, true },
    /* 20+23 */ { kPoolJpn + 12363, kPoolEng + 11556, kPoolZh + 10213, kPoolKor + 12423, kPoolRus + 19184, kPoolFra + 13927, kPoolSpa + 13679, true },
    /* 20+25 */ { kPoolJpn + 12388, kPoolEng + 11579, kPoolZh + 10235, kPoolKor + 12463, kPoolRus + 19235, kPoolFra + 13957, kPoolSpa + 13707, true },
    /* 20+27 */ { kPoolJpn + 12428, kPoolEng + 11595, kPoolZh + 10251, kPoolKor + 12493, kPoolRus + 19274, kPoolFra + 13982, kPoolSpa + 13734, false },
    /* 20+28 */ { kPoolJpn + 12474, kPoolEng + 11630, kPoolZh + 10284, kPoolKor + 12534, kPoolRus + 19335, kPoolFra + 14019, kPoolSpa + 13774, true },
    /* 20+29 */ { kPoolJpn + 12493, kPoolEng + 11650, kPoolZh + 10303, kPoolKor + 12557, kPoolRus + 19368, kPoolFra + 14042, kPoolSpa + 13794, false },
    /* 20+30 */ { kPoolJpn + 12518, kPoolEng + 11683, kPoolZh + 10328, kPoolKor + 12590, kPoolRus + 19424, kPoolFra + 14075, kPoolSpa + 13836, false },
    /* 20+31 */ { kPoolJpn + 12540, kPoolEng + 11716, kPoolZh + 10344, kPoolKor + 12614, kPoolRus + 19465, kPoolFra + 14110, kPoolSpa + 13873, false },
    /* 20+32 */ { kPoolJpn + 12574, kPoolEng + 11761, kPoolZh + 10375, kPoolKor + 12654, kPoolRus + 19509, kPoolFra + 14147, kPoolSpa + 13918, false },
    /* 20+33 */ { kPoolJpn + 12617, kPoolEng + 11795, kPoolZh + 10412, kPoolKor + 12709, kPoolRus + 19557, kPoolFra + 14212, kPoolSpa + 13963, false },
    /* 20+51 */ { kPoolJpn + 12633, kPoolEng + 11813, kPoolZh + 10425, kPoolKor + 12726, kPoolRus + 19581, kPoolFra + 14236, kPoolSpa + 13987, false },
    /* 22+22 */ { kPoolJpn + 12649, kPoolEng + 11829, kPoolZh + 10438, kPoolKor + 12743, kPoolRus + 19613, kPoolFra + 14255, kPoolSpa + 14003, true },
    /* 22+23 */ { kPoolJpn + 12692, kPoolEng + 11852, kPoolZh + 10462, kPoolKor + 12772, kPoolRus + 19665, kPoolFra + 14293, kPoolSpa + 14031, true },
    /* 22+25 */ { kPoolJpn + 12726, kPoolEng + 11868, kPoolZh + 10483, kPoolKor + 12801, kPoolRus + 19693, kPoolFra + 14313, kPoolSpa + 14048, true },
    /* 22+27 */ { kPoolJpn + 12754, kPoolEng + 11892, kPoolZh + 10505, kPoolKor + 12829, kPoolRus + 19734, kPoolFra + 14346, kPoolSpa + 14075, false },
    /* 22+28 */ { kPoolJpn + 12791, kPoolEng + 11921, kPoolZh + 10539, kPoolKor + 12867, kPoolRus + 19795, kPoolFra + 14386, kPoolSpa + 14122, true },
    /* 22+29 */ { kPoolJpn + 12807, kPoolEng + 11940, kPoolZh + 10555, kPoolKor + 12887, kPoolRus + 19822, kPoolFra + 14408, kPoolSpa + 14143, false },
    /* 22+30 */ { kPoolJpn + 12832, kPoolEng + 11969, kPoolZh + 10580, kPoolKor + 12912, kPoolRus + 19870, kPoolFra + 14440, kPoolSpa + 14179, false },
    /* 22+31 */ { kPoolJpn + 12854, kPoolEng + 11996, kPoolZh + 10596, kPoolKor + 12940, kPoolRus + 19921, kPoolFra + 14473, kPoolSpa + 14206, false },
    /* 22+32 */ { kPoolJpn + 12879, kPoolEng + 12028, kPoolZh + 10621, kPoolKor + 12964, kPoolRus + 20007, kPoolFra + 14518, kPoolSpa + 14247, false },
    /* 22+33 */ { kPoolJpn + 12928, kPoolEng + 12071, kPoolZh + 10664, kPoolKor + 13024, kPoolRus + 20086, kPoolFra + 14563, kPoolSpa + 14292, false },
    /* 22+51 */ { kPoolJpn + 12944, kPoolEng + 12088, kPoolZh + 10680, kPoolKor + 13041, kPoolRus + 20115, kPoolFra + 14589, kPoolSpa + 14309, false },
    /* 23+23 */ { kPoolJpn + 12969, kPoolEng + 12126, kPoolZh + 10705, kPoolKor + 13072, kPoolRus + 20183, kPoolFra + 14629, kPoolSpa + 14346, true },
    /* 23+25 */ { kPoolJpn + 12982, kPoolEng + 12140, kPoolZh + 10718, kPoolKor + 13086, kPoolRus + 20209, kPoolFra + 14647, kPoolSpa + 14365, true },
    /* 23+27 */ { kPoolJpn + 13031, kPoolEng + 12170, kPoolZh + 10746, kPoolKor + 13126, kPoolRus + 20260, kPoolFra + 14684, kPoolSpa + 14401, false },
    /* 23+28 */ { kPoolJpn + 13060, kPoolEng + 12204, kPoolZh + 10772, kPoolKor + 13158, kPoolRus + 20305, kPoolFra + 14721, kPoolSpa + 14441, true },
    /* 23+29 */ { kPoolJpn + 13070, kPoolEng + 12216, kPoolZh + 10782, kPoolKor + 13175, kPoolRus + 20326, kPoolFra + 14737, kPoolSpa + 14456, false },
    /* 23+30 */ { kPoolJpn + 13101, kPoolEng + 12247, kPoolZh + 10810, kPoolKor + 13211, kPoolRus + 20380, kPoolFra + 14773, kPoolSpa + 14503, false },
    /* 23+31 */ { kPoolJpn + 13126, kPoolEng + 12278, kPoolZh + 10832, kPoolKor + 13242, kPoolRus + 20431, kPoolFra + 14810, kPoolSpa + 14540, false },
    /* 23+32 */ { kPoolJpn + 13148, kPoolEng + 12304, kPoolZh + 10854, kPoolKor + 13272, kPoolRus + 20471, kPoolFra + 14841, kPoolSpa + 14568, false },
    /* 23+33 */ { kPoolJpn + 13197, kPoolEng + 12351, kPoolZh + 10900, kPoolKor + 13323, kPoolRus + 20569, kPoolFra + 14909, kPoolSpa + 14628, false },
    /* 23+51 */ { kPoolJpn + 13216, kPoolEng + 12377, kPoolZh + 10916, kPoolKor + 13351, kPoolRus + 20608, kPoolFra + 14940, kPoolSpa + 14657, false },
    /* 25+25 */ { kPoolJpn + 13238, kPoolEng + 12405, kPoolZh + 10947, kPoolKor + 13377, kPoolRus + 20657, kPoolFra + 14971, kPoolSpa + 14688, true },
    /* 25+27 */ { kPoolJpn + 13275, kPoolEng + 12425, kPoolZh + 10969, kPoolKor + 13400, kPoolRus + 20700, kPoolFra + 14996, kPoolSpa + 14708, false },
    /* 25+28 */ { kPoolJpn + 13315, kPoolEng + 12457, kPoolZh + 11005, kPoolKor + 13441, kPoolRus + 20747, kPoolFra + 15032, kPoolSpa + 14744, true },
    /* 25+29 */ { kPoolJpn + 13361, kPoolEng + 12492, kPoolZh + 11042, kPoolKor + 13491, kPoolRus + 20799, kPoolFra + 15071, kPoolSpa + 14781, false },
    /* 25+30 */ { kPoolJpn + 13386, kPoolEng + 12514, kPoolZh + 11064, kPoolKor + 13518, kPoolRus + 20846, kPoolFra + 15103, kPoolSpa + 14814, false },
    /* 25+31 */ { kPoolJpn + 13411, kPoolEng + 12545, kPoolZh + 11092, kPoolKor + 13550, kPoolRus + 20877, kPoolFra + 15139, kPoolSpa + 14845, false },
    /* 25+32 */ { kPoolJpn + 13442, kPoolEng + 12580, kPoolZh + 11120, kPoolKor + 13584, kPoolRus + 20932, kPoolFra + 15184, kPoolSpa + 14892, false },
    /* 25+33 */ { kPoolJpn + 13482, kPoolEng + 12618, kPoolZh + 11157, kPoolKor + 13634, kPoolRus + 20998, kPoolFra + 15222, kPoolSpa + 14932, false },
    /* 25+51 */ { kPoolJpn + 13510, kPoolEng + 12642, kPoolZh + 11188, kPoolKor + 13662, kPoolRus + 21037, kPoolFra + 15254, kPoolSpa + 14958, false },
    /* 27+27 */ { kPoolJpn + 13535, kPoolEng + 12680, kPoolZh + 11213, kPoolKor + 13691, kPoolRus + 21107, kPoolFra + 15305, kPoolSpa + 15002, false },
    /* 27+28 */ { kPoolJpn + 13571, kPoolEng + 12711, kPoolZh + 11245, kPoolKor + 13726, kPoolRus + 21147, kPoolFra + 15338, kPoolSpa + 15035, false },
    /* 27+29 */ { kPoolJpn + 13605, kPoolEng + 12749, kPoolZh + 11276, kPoolKor + 13770, kPoolRus + 21199, kPoolFra + 15389, kPoolSpa + 15081, false },
    /* 27+30 */ { kPoolJpn + 13645, kPoolEng + 12793, kPoolZh + 11318, kPoolKor + 13825, kPoolRus + 21285, kPoolFra + 15438, kPoolSpa + 15132, false },
    /* 27+31 */ { kPoolJpn + 13683, kPoolEng + 12833, kPoolZh + 11353, kPoolKor + 13868, kPoolRus + 21373, kPoolFra + 15485, kPoolSpa + 15180, false },
    /* 27+32 */ { kPoolJpn + 13714, kPoolEng + 12872, kPoolZh + 11384, kPoolKor + 13899, kPoolRus + 21425, kPoolFra + 15518, kPoolSpa + 15218, false },
    /* 27+33 */ { kPoolJpn + 13760, kPoolEng + 12914, kPoolZh + 11424, kPoolKor + 13943, kPoolRus + 21522, kPoolFra + 15576, kPoolSpa + 15263, false },
    /* 27+51 */ { kPoolJpn + 13803, kPoolEng + 12953, kPoolZh + 11464, kPoolKor + 13986, kPoolRus + 21565, kPoolFra + 15609, kPoolSpa + 15300, false },
    /* 28+28 */ { kPoolJpn + 13843, kPoolEng + 13002, kPoolZh + 11504, kPoolKor + 14030, kPoolRus + 21673, kPoolFra + 15667, kPoolSpa + 15353, true },
    /* 28+29 */ { kPoolJpn + 13856, kPoolEng + 13021, kPoolZh + 11517, kPoolKor + 14044, kPoolRus + 21704, kPoolFra + 15692, kPoolSpa + 15379, false },
    /* 28+30 */ { kPoolJpn + 13878, kPoolEng + 13055, kPoolZh + 11539, kPoolKor + 14068, kPoolRus + 21761, kPoolFra + 15725, kPoolSpa + 15420, false },
    /* 28+31 */ { kPoolJpn + 13906, kPoolEng + 13090, kPoolZh + 11567, kPoolKor + 14103, kPoolRus + 21816, kPoolFra + 15762, kPoolSpa + 15455, false },
    /* 28+32 */ { kPoolJpn + 13928, kPoolEng + 13124, kPoolZh + 11589, kPoolKor + 14127, kPoolRus + 21871, kPoolFra + 15805, kPoolSpa + 15501, false },
    /* 28+33 */ { kPoolJpn + 13965, kPoolEng + 13172, kPoolZh + 11623, kPoolKor + 14171, kPoolRus + 21953, kPoolFra + 15859, kPoolSpa + 15556, false },
    /* 28+51 */ { kPoolJpn + 13987, kPoolEng + 13196, kPoolZh + 11642, kPoolKor + 14202, kPoolRus + 21985, kPoolFra + 15890, kPoolSpa + 15586, false },
    /* 29+29 */ { kPoolJpn + 14012, kPoolEng + 13230, kPoolZh + 11670, kPoolKor + 14233, kPoolRus + 22043, kPoolFra + 15932, kPoolSpa + 15630, false },
    /* 29+30 */ { kPoolJpn + 14037, kPoolEng + 13269, kPoolZh + 11692, kPoolKor + 14266, kPoolRus + 22114, kPoolFra + 15972, kPoolSpa + 15669, false },
    /* 29+31 */ { kPoolJpn + 14062, kPoolEng + 13304, kPoolZh + 11714, kPoolKor + 14293, kPoolRus + 22163, kPoolFra + 16021, kPoolSpa + 15710, false },
    /* 29+32 */ { kPoolJpn + 14084, kPoolEng + 13339, kPoolZh + 11739, kPoolKor + 14324, kPoolRus + 22197, kPoolFra + 16056, kPoolSpa + 15751, false },
    /* 29+33 */ { kPoolJpn + 14121, kPoolEng + 13375, kPoolZh + 11776, kPoolKor + 14364, kPoolRus + 22253, kPoolFra + 16123, kPoolSpa + 15807, false },
    /* 29+51 */ { kPoolJpn + 14137, kPoolEng + 13399, kPoolZh + 11792, kPoolKor + 14384, kPoolRus + 22280, kPoolFra + 16142, kPoolSpa + 15833, false },
    /* 30+30 */ { kPoolJpn + 14162, kPoolEng + 13434, kPoolZh + 11814, kPoolKor + 14414, kPoolRus + 22334, kPoolFra + 16199, kPoolSpa + 15866, false },
    /* 30+31 */ { kPoolJpn + 14187, kPoolEng + 13448, kPoolZh + 11833, kPoolKor + 14437, kPoolRus + 22362, kPoolFra + 16217, kPoolSpa + 15883, false },
    /* 30+32 */ { kPoolJpn + 14209, kPoolEng + 13483, kPoolZh + 11852, kPoolKor + 14480, kPoolRus + 22398, kPoolFra + 16253, kPoolSpa + 15915, false },
    /* 30+33 */ { kPoolJpn + 14249, kPoolEng + 13523, kPoolZh + 11889, kPoolKor + 14531, kPoolRus + 22453, kPoolFra + 16310, kPoolSpa + 15976, false },
    /* 30+51 */ { kPoolJpn + 14277, kPoolEng + 13559, kPoolZh + 11917, kPoolKor + 14565, kPoolRus + 22500, kPoolFra + 16346, kPoolSpa + 16015, false },
    /* 31+31 */ { kPoolJpn + 14299, kPoolEng + 13601, kPoolZh + 11942, kPoolKor + 14599, kPoolRus + 22541, kPoolFra + 16399, kPoolSpa + 16063, false },
    /* 31+32 */ { kPoolJpn + 14318, kPoolEng + 13635, kPoolZh + 11961, kPoolKor + 14619, kPoolRus + 22588, kPoolFra + 16439, kPoolSpa + 16098, false },
    /* 31+33 */ { kPoolJpn + 14361, kPoolEng + 13668, kPoolZh + 12001, kPoolKor + 14662, kPoolRus + 22635, kPoolFra + 16471, kPoolSpa + 16136, false },
    /* 31+51 */ { kPoolJpn + 14383, kPoolEng + 13703, kPoolZh + 12023, kPoolKor + 14686, kPoolRus + 22688, kPoolFra + 16520, kPoolSpa + 16189, false },
    /* 32+32 */ { kPoolJpn + 14405, kPoolEng + 13740, kPoolZh + 12042, kPoolKor + 14707, kPoolRus + 22731, kPoolFra + 16549, kPoolSpa + 16223, false },
    /* 32+33 */ { kPoolJpn + 14448, kPoolEng + 13777, kPoolZh + 12084, kPoolKor + 14755, kPoolRus + 22807, kPoolFra + 16587, kPoolSpa + 16262, false },
    /* 32+51 */ { kPoolJpn + 14488, kPoolEng + 13813, kPoolZh + 12121, kPoolKor + 14805, kPoolRus + 22893, kPoolFra + 16644, kPoolSpa + 16316, false },
    /* 33+33 */ { kPoolJpn + 14522, kPoolEng + 13848, kPoolZh + 12155, kPoolKor + 14852, kPoolRus + 22980, kPoolFra + 16712, kPoolSpa + 16372, false },
    /* 33+51 */ { kPoolJpn + 14541, kPoolEng + 13874, kPoolZh + 12174, kPoolKor + 14883, kPoolRus + 23016, kPoolFra + 16747, kPoolSpa + 16401, false },
    /* 51+51 */ { kPoolJpn + 14563, kPoolEng + 13903, kPoolZh + 12196, kPoolKor + 14907, kPoolRus + 23054, kPoolFra + 16787, kPoolSpa + 16436, false },
};
static_assert(sizeof(kNames) / sizeof(kNames[0]) == kTeamComboPairCount);
static_assert([] {
    unsigned classic = 0;
    for (const auto& name : kNames) {
        if (!*name.jpn || !*name.eng || !*name.zh || !*name.kor || !*name.rus || !*name.fra || !*name.spa) return false;
        if (name.classicMbac) ++classic;
    }
    return classic == 253;
}());

} // namespace team_names_detail

constexpr const TeamComboName* findTeamComboName(std::uint32_t cidA, std::uint32_t cidB) noexcept {
    const int first = teamSoloIndex(cidA);
    const int second = teamSoloIndex(cidB);
    if (first < 0 || second < 0) return nullptr;

    const auto a = static_cast<std::uint32_t>(first < second ? first : second);
    const auto b = static_cast<std::uint32_t>(first < second ? second : first);
    // Sum the lengths of the a preceding rows, then skip b - a entries in this row.
    const auto row = a * (2u * kTeamSoloCount + 1u - a) / 2u;
    return &team_names_detail::kNames[row + (b - a)];
}

// Check both orders against every position, including the diagonal.
static_assert([] {
    unsigned index = 0;
    for (std::size_t i = 0; i < fighters::kSoloRoster.size(); ++i) {
        const auto a = fighters::kSoloRoster[i];
        for (std::size_t j = i; j < fighters::kSoloRoster.size(); ++j) {
            const auto b = fighters::kSoloRoster[j];
            const auto* expected = &team_names_detail::kNames[index++];
            if (findTeamComboName(a, b) != expected || findTeamComboName(b, a) != expected) return false;
        }
    }
    return index == kTeamComboPairCount;
}());

constexpr std::string_view localizedTeamComboName(const TeamComboName& name, int lang) noexcept {
    switch (lang) {
        case 0: return name.jpn;
        case 1: return name.eng;
        case 2: return name.zh;
        case 3: return name.kor;
        case 4: return name.rus;
        case 5: return name.fra;
        case 6: return name.spa;
        default: return "";
    }
}

constexpr std::string_view localizedTeamComboName(std::uint32_t cidA, std::uint32_t cidB, int lang) noexcept {
    const auto* name = findTeamComboName(cidA, cidB);
    return name ? localizedTeamComboName(*name, lang) : "";
}

} // namespace team
