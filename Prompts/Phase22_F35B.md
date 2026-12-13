# フェーズ22：F-35B の飛行・発着艦とリング演習

## v0.35.1 の変更（2026-12-13）

後続の[衝突後の帰船と画質別 FPS の測定記録](Phase22/verification_0351.md)で、標準港 A・B と5種類の港の全14件で F4 帰船を確認した。影描画の変更後に VSM キュー超過は再現しなくなったが、RTX 3080 の昼間の操縦席で平均 FPS は5段階とも低下した。

- Blender で `SourceArt/Tools/phase22/p22_obstacles.py` を実行し、標準港と5種類の港、母艦の FBX から `Content/CruiseShip/Jet/Data/Obstacles.json` を生成する。形状を変えたら再生成する。各部の凸包を UE ローカル座標のメートルで保存する。標準港の斜面は下向きに厚みを付けた。
- `JetObstacles.cpp` は機体各部の球を前フレームから現在位置まで動かし、最初の接触位置で飛行を終了する。母艦は前後それぞれの艦の座標系に変換し、艦橋とマストを判定する。港は表示中の陸地、岸壁、防波堤、ターミナル、灯台が対象。装飾小物、他船、海図だけの地形は対象外。凸包と球の近似なので細い隙間や角では見た目と差がある。甲板と海面の接地ルールは従来どおり。
- 機体の影を落とす部品は胴体・操縦席・座席・上部扉・脚・水平尾翼・ノズルの計12点に絞った。Body、Cockpit、FanDoor、StovlWells は Nanite を有効化し、親材質 M_JetPBR にも使用フラグを設定。全体の影品質や警告表示は変更していない。診断時のみ環境変数 `P22_VSM_DIAG=1` でページ重複を記録できる。
- `p22_jet.ps1 -Cockpit` は港で陸地・艦橋・翼端の接触とレーン・上空の通過を直接検査し、昼夜の操縦席、浮上、着艦、帰船を試す。変更前 `g_diag351_20261213_144235.log` で VSM キュー超過を再現。Nanite 単独、影を落とす部品の削減単独では残った。併用後の `g_combo351_20261213_144656.log` は超過なし。これは警告件数の比較で、FPS は計測していない。

- 最終試験は `g_final351_20261213_145013.log`（land=1 bridge=1 wing=1 clear=1、浮上、着艦、帰船）、`g_sea351_20261213_144756.log`（7.7 m/s の移動甲板で着艦・帰船、再搭乗・離陸、リング250点、巡航と STOVL の切替）。両方とも VSM キュー超過は0件。接触は判定関数への模擬経路入力で検査した。画像は `Saved/Shots/game/final351_night.png`、`final351_day.png`、`sea351_land.png`。

## v0.35.0 の範囲（2026-12-13）

公開済み。GitHub main のゲーム本体は `9253e85`、[itch.io](https://k-akihiro.itch.io/wave-crest) の windows はビルド #2693718。2026-12-13 に配信完了を確認した。

今回の演習は K で始める架空のリング通過ゲーム。実在兵装の操作や発射は実装していない。下記の当初計画と公開対象を区別する。

- 22b' は [操縦席](Phase22/cockpit.md) と [照明](Phase22/lighting.md) を参照。ペダルを独立させて全39パーツになった。スティック・スロットル・ペダルは入力に連動。H でヘルメット表示を切り替える。
- リングは機体が開始時にいた位置を基準に固定する。3枚の通過面との交点を前フレームから補間して判定する。中心から半径の40%以内は100点、リング内は50点、外は0点。二重採点防止と一フレームで複数通過する場合も単体テスト済み。
- 港の通し試験は `g_circuitPort_20261213_103224.log`。短距離離陸、巡航、STOVL 復帰後に同じ母艦に帰還し、指定地点との距離 4.73 m で接地、F4 で帰船。復路は `WITH_EDITOR` かつ `-JetCircuitTest` のときだけ入力を代行し、機体位置の直接変更はしない。
- 外洋の通し試験は `g_circuitSea_20261213_103828.log`。3つのリングの累計点は 50 → 100 → 100。巡航後に同じ移動甲板へ帰還し、ホバリングから指定位置との距離 0.86 m で着艦、帰船した。`Saved/Shots/game/circuitSea_rings.png` と `circuitSea_touchdown.png` を参照。
- 画面の右上で F1 ガイドと飛行状況を切り替える。飛行中は客船の航路バナーを隠す。海面と甲板の接地のみで、陸や艦橋への衝突判定は未対応。
- 配布版の確認は `Saved/Logs/p22Package.txt`（Cook 0 error / 0 warning、BUILD SUCCESSFUL）、`p22Shipping.txt`（42秒後の応答）、`p22PostPackCheck.txt`（all downloads OK）。`Saved/Shots/game/ship035_deck.png`、`ship035_cockpit.png`、`ship035_rings.png`、`ship035_ship.png` で乗り換え、計器、リング、客船への復帰を確認。港・外洋の飛行通し試験はエディタ版で実施。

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
2. 22a' テクスチャ：`build_jet_textures.py` → `SourceArt/Textures/Jet/`、マテリアル `M_JetPBR`・`M_JetGlass`（`phase22/p22_materials.py`）。
3. 22b 飛行：`JetMath.h`（単体テスト `phase22/tests/test_jet_math.cpp`）、`AJetPawn`、`AAssaultShipActor`、F4 で乗り換え。
4. 22b' コックピットの中：計器盤の画面（2 分割の 1 枚画面）、サイドスティック・スロットル・ペダル、ヘルメット表示。
5. 22c 兵装：機関砲（ガンポッド）、AIM-120、GBU-32。標的は演習標的だけ。

### 22b 操縦用の機体（2026-12-13、ローカル）

- `ShipKeyGuideComponent` で F4 の乗り換えと F1 のガイドを追加。`AJetPawn` は展示機と同じパーツを使用し、`JetMath` の位置と姿勢をゲーム座標に変換する。客船の入力を外し、戻ったら復元する。外洋での座標移動時は母艦と機体も追従させる。
- 甲板は長方形の平面として判定する。港では静止、外洋では母艦が移動する。甲板外の地面判定は海面だけ。F4 での帰船は甲板での停止時か飛行終了後に限る。
- 単体テストに静止・移動の両条件で浮上、ホバリング、着艦後の相対位置を追加。`Saved/Logs/p22unit.txt` で全件合格。`p22build.txt` で WaveCrestEditor ビルド成功。
- `p22_jet.ps1` でゲーム窓に実際のキーを送る。`flightA` で F1/F4 と UE の表示切替が競合したため、プロジェクトの `DefaultInput.ini` で解除。`g_flightB_20261213_101153.log` と `flightB_bank.png` で通常表示と旋回中の計器を確認。
- `-Tag seaC -Sea` は `g_seaC_20261213_101406.log` に母艦速度 7.7 m/s、浮上、着艦（高さ 21.85 m）、帰船、再搭乗、短距離離陸を記録。`seaC_land.png` に VSM の Non-Nanite Marking Job Queue overflow 警告あり。着艦は浮上した場所への降下で確認した。巡航からの帰還は別途確認が必要。
- 夜の `lightAB_1.png` ～ `lightAB_3.png` は甲板灯の通常・消灯・25% の比較。消灯すると暖色の照り返しが減る一方、甲板線が暗くなるため既定値は維持した。
- 港の `g_portD_20261213_101631.log` は浮上、着艦、帰船、再搭乗、短距離離陸、巡航への切替、STOVL への切替を記録した。`portD_cruise.png` は切替途中のため、後続のスクリプトは切替完了を待って撮影する。甲板の演出は海底へのトレースより機体から渡した甲板高を優先し、ログで surface 2000 を確認した。

- 外洋の再試験は `g_seaE_20261213_101836.log`。移動甲板の浮上・着艦後に一度客船へ戻り、再搭乗して短距離離陸。切替待ちを入れた `seaE_cruise.png` で CRUISE・GEAR UP と上部ドアの閉鎖を確認し、STOVL への再切替も実行した。着艦時の VSM 警告は再現。

### 甲板上での外装・内装の見直し（2026-12-13）

- Blender の `f35b_body.py` で主翼上面の付け根に断面を追加し、尾部の左右の張り出しを先端側で細くした。Body のみ再出力・再インポート。作業前のローカル版は `Saved/DesignBackup_20261213_091626` に退避した。
- `JetView` が機体ごとに塗装の光沢を抑え、キャノピーの外から見える金色を残しながら、操縦席では反射と着色を弱める。正面の甲板線と空を見通せるようにした。
- 計器盤は 1000 × 400 の描画先を操縦席で約 10 Hz 更新する。白い数値、青緑の見出し、緑の水平線を使う。機体のワールド座標と回転から高さ・方位・姿勢を表示する。甲板上で表示される 22 m はワールド原点からの高さ。下端のラベルは画面デザインで、操作は未実装。
- `run_unit_tests.bat` は全件成功。WaveCrestEditor の `-game` で `Jet.Show deck` を実行し、37 パーツ（可動 25）を読み込んだ。画像は `Saved/Shots/game` 内。初期比較は `designA_1.png`、昼の操縦席・後方・前方は `designC_1.png` ～ `designC_3.png`。夜の初回は `designNight_1.png` と `designNight_2.png`。飛行中やパッケージ版の表示は未検証。

- 夜の補助灯を弱めて再ビルドし、`designNightB_1.png` と `designNightB_2.png` を撮影。数値と甲板線は読める。補助灯の変更だけでは計器盤周囲の明るさに大きな差が出ず、甲板灯の影響は切り分けが必要。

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
