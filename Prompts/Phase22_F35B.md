# フェーズ22：F-35B を飛ばす（強襲揚陸艦から発艦・着艦、兵装つき）

## 0. 決まったこと（ユーザー、2026-12-13）

- 機体は **F-35B そのもの**（名前と形）。プロジェクトの決まり「実在の船・会社・ロゴは再現しない」の例外にする。
  - **メーカーのロゴ・実在の部隊章・国籍マークは付けない**。表示は「F-35B」と架空の番号だけ。
- 発着は**新しい架空の強襲揚陸艦**（全通甲板）。寸法はアメリカ級に近い 257 m × 32 m、形と艦名は架空（「LHA-01 オーシャンクレスト」）。
- 最初の版は飛行と兵装まで。コックピットの中とテクスチャはリアルに作る。
- 兵装はゲームの機能として、演習標的（標的船・無人の標的機・外洋の AI 船）にだけ使う。
- 音は後回しの決まりに合わせ、エンジン音 1 つと既存の発射音の流用だけ。

## 1. 調べたこと（Web、2026-12-13。ゲームの値に使う）

| 項目 | 値 | 出典 |
|---|---|---|
| 寸法 | 全長 15.6 m、翼幅 10.7 m、高さ 4.36 m、翼面積 42.7 m² | RAF、BAE |
| 重さ・燃料 | 空虚 14,650 kg、機内燃料 約 5,940 kg（13,100 lb） | Lockheed の製品カード |
| エンジン | F135-PW-600、A/B 約 178 kN（40,000 lbf）、垂直 180 kN（40,500 lbf）。垂直着陸では A/B を使わない | RAF、Lockheed、TWZ |
| リフトファン | 直径 50 インチ・2 段の二重反転、約 20,000 lbf。上の扉が開いて吸気、下のベーン箱で前後に向ける | Rolls-Royce、Wikipedia |
| 3BSM | 95° を 2.5 秒で回す、垂直時 約 18,000 lbf | Wikipedia |
| ロールポスト | 左右の翼に 1 つずつ、約 1,950 lbf。通常飛行では閉じる | Rolls-Royce |
| 縦の操縦（ホバー） | 総揚力を保ったまま、ノズルとファン吸気の面積の割合で機首を上下 | Wikipedia |
| 性能 | 最大 M1.6、上限 50,000 ft、最大 7 G、戦闘行動半径 450 nm 超 | Lockheed、RAF、BAE |
| 武装 | 機内の兵装庫 2 つに AIM-120 と GBU-32 を 1 発ずつ（計 2+2）。機関砲は内蔵なし、胴体中央の GAU-22/A ガンポッド（25 mm）。外の翼下に AIM-9X も | aerospaceweb、TWZ、NAVAIR |
| コックピット | 計器盤は約 20×8 インチの 1 枚ガラスのタッチ画面（電気的に 2 分割）。前面の HUD はなく、ヘルメットに表示（機体の 6 台の赤外線カメラで機体越しに見える）。スロットルは左で直線に滑る、サイドスティックは右。座席は Martin-Baker US16E。キャノピーは前ヒンジで、2 枚の透明部をつなぐ枠（ボウ）が 1 本ある | JPO、Code One、Hushkit、Martin-Baker |
| 塗装 | 灰色に灰色の濃淡。パネルの継ぎ目の周りと、レドーム・前縁（誘電体）の面は見え方が違う。光の角度で下地の銀色が透ける。艦上では排気と潮で変色（ステルス性は落ちない） | Air & Space Forces、TWZ、JPO |
| 揚陸艦（参考：アメリカ級） | 全長 844 ft（257 m）、幅 106 ft（32 m）、全通甲板、エレベーター 2 基、F-35B の熱に耐える甲板 | HII、Marine Corps Times |

### 出典の URL

- RAF「About the F-35B Lightning」：https://www.raf.mod.uk/aircraft/lightning/
- Lockheed Martin F-35B Product Card：https://www.f35.com/content/dam/lockheed-martin/aero/f35/documents/FG19-00608_002%20Product%20Card%20F-35B%20media.pdf
- Lockheed Martin F-35 Fast Facts：https://www.f35.com/content/dam/lockheed-martin/aero/f35/documents/FG21-00000_001%20F35FastFacts4_2021.pdf
- Lockheed Martin「F-35B Exceeds STOVL Thrust Requirement」（2009-04-23）：https://news.lockheedmartin.com/2009-04-23-Lockheed-Martin-F-35B-Exceeds-STOVL-Thrust-Requirement?asPDF=1
- TWZ「No, The F-35B Does Not Use Afterburner In Vertical Landing Mode」：https://www.twz.com/no-the-f-35b-does-not-use-afterburner-in-vertical-landing-mode
- Rolls-Royce「No runway, no problem」（LiftSystem）：https://www.rolls-royce.com/innovation/liftsystem.aspx
- Wikipedia「Rolls-Royce LiftSystem」：https://en.wikipedia.org/wiki/Rolls-Royce_LiftSystem
- Wikipedia「Pratt & Whitney F135」：https://www.wikipedia.org/wiki/F135
- aerospaceweb「F-35 JSF Weapon Carriage Capacity」：https://aerospaceweb.org/question/planes/q0163.shtml
- aerospaceweb「F-35 Data」：https://aerospaceweb.org/aircraft/fighter/f35/
- NAVAIR（ガンポッドの写真の記事）：https://www.navair.navy.mil/node/17256
- F-35 JPO（ヘルメット表示）：https://www.jsf.mil/hmds
- SLD「An Overview of The F-35 Cockpit」：https://sldinfo.com/whitepapers/an-overview-of-the-f-35-cockpit-what-5th-generation-aircraft-are-all-about/
- Military & Aerospace Electronics（パノラマ表示）：https://www.militaryaerospace.com/sensors/article/14276510/panoramic-display-f-35-cockpit-avionics
- Martin-Baker US16E データシート：https://martin-baker.com/wp-content/uploads/2023/11/MB-US16E-Seat-Data-Sheet-2023-QR.pdf
- AFMC「Hand-painting key to high-tech stealth」：https://www.afmc.af.mil/News/Article-Display/Article/2887608/hand-painting-key-to-high-tech-stealth/
- DVIDS「F-35 and the fight against corrosion」：https://www.dvidshub.net/news/497176/f-35-and-fight-against-corrosion
- Wikipedia「America-class amphibious assault ship」：https://en.wikipedia.org/wiki/America-class_amphibious_assault_ship
- US Navy「F-35 Lightning II testing begins on USS America」：https://www.navy.mil/Press-Office/News-Stories/Article/2258689/f-35-lightning-ii-testing-begins-on-uss-america/
- USMC「F-35B completes initial shipboard vertical landing aboard USS Wasp」：https://www.hqmc.marines.mil/News/Article/Article/553051/f-35b-completes-successful-initial-shipboard-vertical-landing-aboard-uss-wasp

### 見つからなかったこと（ゲームの仮定）

- ホバーの制御則の中身：NASA の STOVL 研究に倣い、ホバーでは「操縦桿＝前後左右の速さ、W／S＝上下の速さ、A／D＝向きを変える速さ」にする。
- 艦上の短距離離陸の滑走距離・着艦手順の細部：艦の横でホバー → 甲板の上へ横に移る → 降りる、をゲームの仮定にする。
- 排気の熱の焼け色の写真：焼け色は控えめにし、潮と排気の汚れを主にする。

## 2. 段階

1. 22a 形（Blender）：`build_f35b.py`・`build_assault_ship.py` → `SourceArt/Jet/` → `phase22/p22_import_jet.py` → `/Game/CruiseShip/Meshes/Jet/`。
2. 22a' テクスチャ：`build_jet_textures.py` → `SourceArt/Textures/Jet/`、マテリアル `M_JetPBR`・`M_JetGlass`（`phase22/p22_jet_materials.py`）。
3. 22b 飛行：`JetMath.h`（単体テスト `phase22/tests/test_jet_math.cpp`）、`AJetPawn`、`AAssaultShipActor`、F4 で乗り換え。
4. 22b' コックピットの中：計器盤の画面（2 分割の 1 枚画面）、サイドスティック・スロットル・ペダル、ヘルメット表示。
5. 22c 兵装：機関砲（ガンポッド）、AIM-120、GBU-32。標的は演習標的だけ。

（結果は下の 3 節以降に書く）

## 3. 作り方の分け方（2026-12-13、/batch の追加要件のため）

形・質感・動き・効果・カメラを別々に直せるように、ファイルを分けた（並列の作業で同じファイルを触らない）。

| 何 | ファイル |
|---|---|
| 形（Blender） | `SourceArt/Tools/build_f35b.py`（`-- --only body,stovl,cockpit,stores`）が `f35b_body.py`・`f35b_stovl.py`・`f35b_cockpit.py`・`f35b_stores.py` を呼ぶ。共通は `f35b_common.py`（Part・座標・UV・マテリアルのスロット `SLOTS`） |
| 部品の位置と動き | 単位ごとに `Content/CruiseShip/Jet/Data/F35B_parts_<単位>.json`（ピボット cm・`Static`・`Motion`：開いたときの回転と組 FanDoor/FanLow/Nozzle/RollPost/AuxInlet/Gear/Bay/Canopy）。ゲームと一緒に入る（`DirectoriesToAlwaysStageAsUFS`） |
| UE への取り込み | `phase22/p22_textures.py` → `p22_materials.py`（M_*・MI_*）→ `p22_import_jet.py`（メッシュ。`P22_ONLY=Body,StabL` で絞る）。スロット名と MI の名前の決まりは `p22_slots.py`（`Jet_` → `MI_F35B_`） |
| ゲームで見る | `AJetShowcaseActor`（`JetShowcase.*`：JSON から組み立てる）、`UJetStovlRigComponent`（`JetStovlRig.*`：`STOVL_Blend` 0〜1・脚・扉・キャノピー）、`UJetFxComponent`（`JetFx.*`：陽炎・ダウンウォッシュ）、`UJetViewComponent`（`JetView.*`：カメラ・露出）、`AAssaultShipActor`（`AssaultShip.*`） |
| 試験 | `SourceArt/Tools/phase22/p22_show.ps1 -Tag <名前> -Steps "Jet.Show deck+Jet.View chase|Jet.Stovl 1"`（エディタ版 -game。起動したエディタだけ止める。`wincap2.ps1 -ProcessId`） |

コンソール：`Jet.Show deck|deckhover|hover|air`、`Jet.Stovl <0..1>`、`Jet.Gear <0..1>`（1 で上げる）、`Jet.Bay`、`Jet.Canopy`、`Jet.Heat <0..1>`、`Jet.View chase|hover|cockpit|deck`、`Jet.Hide`。
確認（12-13）：`base3_1.png`（揚陸艦の甲板の機体）、`base1_sheet.png`（ホバー・操縦席の視点）。

飛行の決まり（`JetMath.h`）の直し（12-13）：ノズルは後ろへ押せない（95° まで）ので、減速は機首上げで揚力の向きを最大 12° 後ろへ傾ける。推力が足りないときは前への押しを先に減らし、高さを守る。甲板の上の短距離離陸は全推力で前へ、揚力系は車輪の荷を軽くするだけ（230 m の甲板の先から海へ：最低 21.7 m、10 秒後に 35 m・96 kn）。
