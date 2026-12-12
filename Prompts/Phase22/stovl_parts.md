# フェーズ22 単位 2：STOVL の可動部と脚（作り方と手で再現する手順）

作るスクリプトは `SourceArt/Tools/f35b_stovl.py`（`build_f35b.py -- --only stovl` から呼ばれる）。出力は `SourceArt/Jet/SM_F35B_<部品>.fbx` と `Content/CruiseShip/Jet/Data/F35B_parts_stovl.json`。
座標は `f35b_common.py` と同じ（Blender の m、+x 機首・+y 左・+z 上、車輪の接地 z=−1.85）。JSON は Unreal の cm（y は右が +）。

## 1. 決まり（全部の部品に共通）

- **1 部品 1 メッシュ、原点＝ヒンジの線の上**（`pivot()`）。動きは `motion(名前, [pitch, yaw, roll], 組, parent)` で、組が 1 のときの相対回転だけを書く。`UJetStovlRigComponent` が「回転 × 組の重み」で回す（0 で作ったままの姿）。
  - Unreal の pitch＋ は部品の +x 端を上げる（Blender の y 軸まわり −角）。roll＋ は右（Unreal +y、Blender −y）を下げる＝左を上げる（Blender の x 軸まわり ＋角）。
- **位置は胴体の断面 `top_z`／`bot_z` から出す**。胴体の単位が形を少し変えても、`build_f35b.py -- --only stovl` で作り直せば合う。主翼の下面だけは `f35b_body.surface` の数字を `wing_bot()` に写してある（主翼の数字が変わったらここも直す）。
- 扉は **外板から 1.2 cm 外に出た面＋厚み 3.5 cm の立体**（内側の面は外板の 2.3 cm 内側＝閉じている間は胴体に隠れる）。閉じたときに扉の縁が段になって見える（RAM テープの継ぎ目のような段差）。
- 扉の縁（前後）は**のこぎり形（シェブロン）**。`chev()` で前縁・後縁を中央で k だけ張り出させる。
- **サポートループ**：どのパネルも縁から 2.5 cm の所にもう 1 本の辺の列（`spaced()`）。クワッドだけで作り、50° より角の立った辺と縁にはクリース（`crease_edge` = 1）を入れる。Subdivision Surface をかけても形が崩れない。
- 扉の内側には補強のリブ（`rib()`、高さ 3〜5 cm、厚み 1〜1.2 cm）。内側の面とリブは `Jet_Intake`（明るい灰色）、縁の壁は `Jet_Dark`、外側は `Jet_Skin`。
- 扉の下の「開いたときに見える穴」は、胴体に穴を開けずに、外板から 0.4 cm 外の暗い面（`Jet_Dark`）で表す（静止部品 `StovlWells`）。閉じた扉の厚みの中に入るので、閉じている間は見えない。胴体の単位が本物の穴を開けたら、`build_wells()` の該当する面を消す。

## 2. 部品の一覧

| 部品 | 形 | ピボット（ヒンジ） | 動き（組＝1 のとき） | 組 |
|---|---|---|---|---|
| FanDoor | リフトファン上部の扉。x −1.05（後端）〜 0.78（前縁の中央）、幅 ±0.62。内側にリブ 5 本、後端に蝶番 2 つと作動筒の受け | 後端の線（x −1.05、扉の厚みの中央） | pitch ＋75°（前が上がる） | FanDoor |
| StovlWells の上 | ファンの穴（暗い面）、ファン（羽根 22 枚・ハブ・外周のリング、50 インチ＝半径 0.52 m）、補助インテークの穴 2 つ | 静止（機体の原点） | なし | Static |
| AuxDoorL/R | 補助インテークの扉。x −1.85〜−1.33、y ±0.18〜0.48 | 後端（x −1.85） | pitch ＋35° | AuxInlet |
| FanLowL/R | リフトファン下部の扉。x −0.78〜0.58（前後とも中央が張り出す V）、y 0〜±0.53 | 外側の縁（y ±0.53） | roll L ＋80°／R −80°（内側の縁が下がる） | FanLow |
| FanVane0..4 | ベーン箱のルーバー。x −0.58・−0.34・−0.10・0.14・0.38 に弦 0.22 m、幅 ±0.48、レンズ形の断面 | 各ルーバーの弦の中央（外板の 2.5 cm 内側） | pitch ＋70°（閉じた箱＝水平 → ほぼ縦、下の縁が後ろ） | FanLow |
| NozzleA | 3BSM の 1 段目。x −7.0（エンジンのフランジ）〜 −7.36。前後に球の帯（軸受け）、内側にセラミックのライナー、奥にタービン面と尾部コーン（暗い） | x −7.0 の軸の上 | pitch ＋31.667° | Nozzle |
| NozzleB | 2 段目。−7.36〜−7.70、後ろに球の帯 | x −7.36（親 A から −36 cm：`NozzleB_onNozzleA`） | pitch ＋31.667°（A の上で） | Nozzle、parent NozzleA |
| NozzleC | 3 段目（出口）。−7.70〜−8.10、半径 0.535 → 0.48 にすぼまる。のこぎり形の出口の縁、14 枚のペタル | x −7.70（親 B から −34 cm：`NozzleC_onNozzleB`） | pitch ＋31.667°（B の上で） → 合計 95° 下 | Nozzle、parent NozzleB |
| NozzleExit | 目印（メッシュなし）。出口の中心。`NozzleExit_onNozzleC` = [−40, 0, 0]（C の上の位置。陽炎・ダウンウォッシュの起点に） | — | — | — |
| RollDoorL/R | 主翼下のロールポストの扉。x −1.8〜−1.4（のこぎり形）、y ±3.40〜3.72 | 外側の縁（y ±3.72） | roll L ＋70°／R −70° | RollPost |
| RollPostL/R | 翼の中のロールポストのノズル（暗い喉・リング・ベーン 5 枚）。扉の厚みの中に収まる | 静止 | なし | Static |
| BayDoorL/R | 兵装庫の扉。x −2.8〜−0.4（のこぎり形）、y ±0.52〜1.13、リブ 6 本 | 外側の縁（y ±1.13） | roll L ＋85°／R −85° | Bay |
| StovlWells の下 | ファン下部の穴、兵装庫の中（暗い面＋明るいレール 2 本）、脚の収納部 | 静止 | なし | Static |
| GearNose | 前脚：オレオ（白っぽい灰の筒＋クロームのピストン）、トルクリンク、ドラッグブレース、2 輪（半径 0.30）、着陸灯 | 胴体の中の付け根（x 4.60、z −0.22） | pitch ＋90°（前へ振り上げて格納） | Gear（1＝格納） |
| GearL/R | 主脚：1 輪（半径 0.38、幅 0.24）、輪は支柱の外側 | 付け根（x −1.30、y ±1.32、z −0.30） | pitch ＋90°（前へ格納） | Gear |
| GearDoorNL/NR | 前脚の扉。x 4.15〜5.35、y ±0.015〜0.30 | 外側の縁（y ±0.30） | roll NL −90°／NR ＋90°（**開いた姿で作り、組＝1 で閉じる**） | Gear |
| GearDoorL/R | 主脚の扉。x −1.55〜−0.05、y ±1.27〜1.86 | 外側の縁（y ±1.86） | roll L −90°／R ＋90°（同上） | Gear |

## 3. 3BSM（3 ベアリング・スイベル・ノズル）の作り方

- 実機は斜めの 3 つの軸受けが逆向きに回って 95° 下を向く。ゲームの `JetStovlRig` は「相対回転を直線で混ぜる」だけなので、**3 つの段をそれぞれ横の軸（pitch）で 31.667° ずつ**曲げ、親子（A → B → C）で連ねて合計 95° にした。
- 段のつなぎ目は**球の帯**：各つなぎ目の中心を球の中心にして、半径＝その軸受けの半径、赤道から 36° までの球面を前の段（A は前にも）に付ける（`zone()`）。つなぎ目の中心のまわりに回す限り、球面は同じ所にとどまるので、曲げても外側に隙間が開かない（36° ＞ 31.667°）。まっすぐのときは球の帯は次の段の筒の中に隠れる。
- 内側のライナー（`Jet_NozzleLiner`、3.5 cm 内側）にも同じ球の帯を付け、帯の縁は外板とライナーを輪でふさぐ。
- 曲げたときの出口（ホバー）：機体の原点から x −7.42 m、z −0.89 m、ほぼ真下（5° 前）。地面（z −1.85）から約 1 m 上。
- 手で作るとき：(1) 段 A のピボットを x −7.0 に、B を −7.36、C を −7.70 に置く。(2) B を A の子に、C を B の子にし、子の相対位置を −36 cm・−34 cm にする。(3) 3 つとも pitch 31.667° を同じ STOVL_Blend で掛ける。

## 4. UE での親子のつなぎ方

- `AJetShowcaseActor::BuildAirframe` が JSON を読み、`Motion` に `parent` のある部品を親の部品の上に付ける。相対位置は `<子>_on<親>` のキー（`NozzleB_onNozzleA`・`NozzleC_onNozzleB`）。キーが無ければ「ピボットの差」。
- 静止の部品（`Static`：`StovlWells`・`RollPostL/R`）は機体の原点に付く。
- 扉が「開いた姿で作られている」部品（脚の扉）は、作るときに `Part.finish(rot_back=…)` で開いた角度に回してから書き出す。ゲームの回転は「閉じる向き」だけ書く。
- 取り込み：`P22_ONLY=FanDoor,FanVane0,FanVane1,FanVane2,FanVane3,FanVane4,FanLowL,FanLowR,AuxDoorL,AuxDoorR,NozzleA,NozzleB,NozzleC,RollDoorL,RollDoorR,RollPostL,RollPostR,BayDoorL,BayDoorR,GearNose,GearL,GearR,GearDoorNL,GearDoorNR,GearDoorL,GearDoorR,StovlWells` で `phase22/p22_import_jet.py`。
- 順番の連動（ファンドア → ノズル → ロールポスト → 補助インテーク）は別の単位（`JetStovlRig` の組の重み）が作る。この単位は組の名前だけを決める：FanDoor・FanLow・Nozzle・RollPost・AuxInlet・Gear・Bay。

## 5. 確かめ方

- Blender：`blender -b --factory-startup --python SourceArt/Tools/build_f35b.py -- --only stovl`。
- 形と動き：全部の JSON の動きを当てて並べる Blender のプレビュー（Workbench）で、ホバー（STOVL 1・脚下げ・兵装庫開）と巡航（STOVL 0・脚上げ）を見る。扉はヒンジで開き、格納した脚と閉じた扉の中の物は外に出ない。
- ゲーム：`p22_show.ps1 -Tag stv2 -Steps "Jet.Show deck+Jet.View chase|Jet.Stovl 1|Jet.Show hover+Jet.View hover+Jet.Stovl 1|Jet.Gear 1|Jet.Bay 1+Jet.Gear 0|Jet.Stovl 0"`。

## 6. まだのこと

- 胴体に本当の穴は開けていない（暗い面で表す）。胴体の単位が穴を開けるなら `StovlWells` を合わせて減らす。
- 主脚は前へ 90° 振るだけ（実機の、輪をひねりながら格納する動きはしない）。
- 3BSM は横の軸だけで曲げる（実機の斜めの軸受けの回り方はしない）。
