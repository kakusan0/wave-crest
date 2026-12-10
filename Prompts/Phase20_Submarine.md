# フェーズ20：操船できる 2 隻目の船 ― 架空の原子力潜水艦（設計書・相談用）

2026-12-05 作成。1 章の相談事項は、同じ日にユーザーがすべて決めた。

## 0. ユーザーの指示（2026-12-05）

- 操船できる 2 隻目の船として、潜水艦を作る。
- 実在の原子力潜水艦をモチーフにした架空の艦。武装あり。
- 約束どおり、アセットは Blender で作る。実在の艦の形・艦名・艦番号・マークはそのまま使わない（「モチーフ」にとどめる）。

## 1. 決まったこと（2026-12-05、ユーザーの選択）

| 項目 | 決定 |
|---|---|
| 作り方 | **潜水艦専用の新しい船**（客船の Blueprint は流用しない。C++ の新しいポーン） |
| 武装 | **AI 船も狙える**（外洋の AI 船・港の標的。魚雷と垂直発射の弾） |
| 水中の見え方 | **足す**（カメラが水面より下に入ったら、水の色・霧・深さで暗くなる・光の筋。ポストプロセス） |
| 選ぶ場所 | **出港前の港でキー**（港のミッションでも、世界の航海でも使う） |

## 1.1 結果（2026-12-05）

- **20a（済み）**：
  - Blender `SourceArt/Tools/build_submarine.py` → `SourceArt/Submarine/SM_Sub_*.fbx` 9 個と `Submarine_sockets.json`（部品の取り付け位置）。
    - 艦体（全長 112.6 m）、セイルの潜舵、X 字の舵、ポンプジェット、回転翼、発射管の扉、垂直発射筒のハッチ、魚雷、ミサイル。
    - プレビュー：`SourceArt/Previews/submarine_*.png`。
  - 取り込み：`SourceArt/Tools/phase20/p20_import_submarine.py` → `/Game/CruiseShip/Meshes/Submarine/`。MI は `M_Interior` の子（艦体はタイルの模様で吸音タイル）。
- **20b（水上の操船。済み、エディタ版 -game で確認）**：
  - `SubmarineMath.h`：号令・速力・舵・回頭・波の傾き。
  - `ASubmarinePawn`・`USubmarineHudWidget`：浮き方（FFT の波）、動く部品、追従カメラ・セイルの上のカメラ、左下の計器。
  - `UShipKeyGuideComponent::ToggleVessel`（F2）：港で客船 ⇔ 潜水艦。潜水艦のあいだは、客船のキーの割り当て・HUD・レーダーを外す。歩くモード（V）も効かない。
  - 確認：F2 で乗り換え、前進全速で 11.5 kn まで加速、面舵 30° で回頭、セイルの上のカメラ、F2 で客船に戻る（`Saved/Shots/game/p20sub_*`）。最初の位置が岸壁に寄りすぎていたので、客船の船体の中央に出すよう直した（`p20sub2_*`）。
- 岸壁・陸・船との当たり判定（12-05 夜、`HullClearance`）：輪郭に向けた線で、近づく動きを止める。
- **20c（潜航。12-05 夜、エディタ版 -game で確認）**：R／F で深さの段（浮上・潜望鏡 18 m・40〜400 m）、Z で緊急浮上。潜舵の縦傾斜（最大 15°）× 速さとタンクで深さが変わる（`SubmarineMath.h`、単体テスト `SourceArt/Tools/phase20/tests/`）。海底の 2 m 上で止まる（港は浅いので、深く潜るのは外洋から。試験用 `Sub.IgnoreFloor 1`）。安全深度 300 m の警告、圧壊深度 450 m で止まる。潜望鏡深度ではセイルの上のカメラが潜望鏡になる。計器に深度・目標・縦傾斜・海底まで。水中では `M_PP_Underwater`。
- **20d（水中の見え方。12-05 深夜、exe で確認）**：
  - 真っ暗だった原因：レベルの露出が昼に固定（最小 EV 6.5）されていて、一様に暗い水中の画面を明るくできなかった（マテリアルは効いていた。真っ赤を出す試験で確かめた）。水中のカメラだけ自動露出の下限を −4 EV にし、深さに応じて −0.3〜−3 EV の補正を掛ける（`ASubmarinePawn::SetUnderwaterExposure`）。
  - 白い帯：水面を下から見た絵がそのまま出ていた。`M_PP_Underwater`（`p20_underwater_pp.py`、Custom HLSL）で、水面より上の画素を「スネルの窓（真上から約 48.6° の内側は空の明るさ）＋外側は深い水の全反射」に置き換える。距離は視線に沿った長さ（SceneDepth は視点の平面からの深さなので使わない）。ワールド座標の差はノード側で取る（倍精度の型を Custom に入れない）。無限大・NaN を防ぐ。
  - 深さ：C++ が `SurfaceZ`（カメラの上の水面）と `WaterLum`（日光 × exp(−深さ/60 m)）を毎フレーム渡す。物に当たる光も深さの分だけ赤から吸収される。見通しは 35 m（`FogCm`）。
  - 追従カメラ：潜ると腕を 170 m → 55 m、角度を −12° → −6° にして、水中から艦を追う（前は 40 m でもカメラが水面に残った）。
  - Water プラグインの水中ポストプロセス（FFT の海を知らない）は、潜水艦に乗っている間 `r.Water.EnableUnderwaterPostProcess 0`。
  - 魚雷・機雷・デコイは、走る深さへ一気に跳ばず、魚雷は 12° の坂で上がる（`ApproachZ`）。機首も上を向く。
  - 試験：exe に `-SubIgnoreFloor`（Shipping でも港で深く潜れる）。エディタ版 -game では、このポストプロセスが画面に出ない（原因不明）ので、水中の見た目は exe で確かめる。画像 `Saved/Shots/game/uwW_sheet.png`（40 m・150 m・潜望鏡・魚雷）。
  - **見上げと夜（12-06 午後、エディタ版 -game の外洋、水深 40 m。`Saved/Shots/game/up20dC_*`・`up20dN*_*`）**：
    - 見上げる手段として CVar `Sub.LookPitch <度>`（exe は `-SubLookPitch=<度>`、−999 で切る）を足した。セイルの上のカメラはその角度で見上げ、追従カメラは腕の角度になる（正の値＝艦の下から艦と水面を見上げる）。
    - 直したこと 1：スネルの窓が見えなかった。窓の明るさが絶対値で、曇りの昼は DisplayFloor に押さえられていた。また、水面までの道のりに横の見通しと同じ霧（35 m）をかけていた。窓は「水面の光（`SurfaceLum`）× 周りの水の明るさの `WindowScale`（6）倍」にし、水面までの霧は `WindowReach`（2.5）倍遠くまで届くようにした。窓の明るい円と縁、窓に重なる艦の影が見えるようになった（`up20dC_s1.png`・`up20dC_s2.png`）。
    - 直したこと 2：夜の水中が昼と同じ明るさに写った（自動露出が持ち上げる）。水面の光が弱いほど露出を下げる（300 lux 基準、`log2((lux+0.3)/300)/8 × Sub.NightEV`、既定 1.5 で最大 −1.5 EV。−3.8 EV では真っ黒だった）。
    - 直したこと 3（ユーザーの指示「暗闇の場合は潜水艦のシルエットがわからないので工夫して」）：映画の夜の水中撮影のように、艦の約 30 m 上に月明かりの色の弱い照明（`NightFill`、影なし、最大 30000 cd、色 (0.55, 0.75, 1)）を置き、水中のカメラで暗いときだけ点ける。艦体の背と肩が浮かぶ。強さは CVar `Sub.NightFill`（倍率、0 で切る）。暗いときは潜った追従カメラも 55 m → 35 m に寄る（`up20dN6_*`）。
    - 直したこと 4：水中に雨の筋が降っていた。艦のカメラが水中にある間は `NS_Rain`・`NS_Snow` を隠す（`HideWeatherUnderwater`、`up20dN7_*`）。
    - 気づいたこと：外洋で 12 kn を超えると曳航ソナーが使えないので、探知が 11 → 4 隻に減る（仕様どおり）。

- **20f（潜水艦で世界の航海。12-06、エディタ版 -game と exe で確認）**。ユーザーが決めたこと：到着は「港に入るだけ」、燃料なし・報酬なし（区間の評価だけ）、AI 船を沈めても何も起きない（撃沈数だけ出す）。
  - `UShipVoyageComponent::SetVessel`（F2 で `UShipKeyGuideComponent` が設定）：`Mover()` が潜水艦を返し、出港の判定・外洋への移動・2 km ごとの戻し・入港の位置・速さと針路（`IntegrateLive`）を潜水艦で行う。客船の BP の値（燃料・MissionState・快適度）は触らない。
  - 燃料の計算と警告は飛ばす（天気の記録は取る。快適度は 100）。入港すると `ASubmarinePawn::SurfaceForHarbour`（すぐ浮上・減速）→ `FinishSubLeg`：区間の評価（報酬の部分は外す）→ 次の区間があれば `AdvanceToNextLeg`・保存して Leaving（港を 2 km 出ると次の外洋）、最後なら「航海完了（潜水艦）」。
  - 早送り（×10 以上）では `VoyageSkipSteer`：前進全速で航路の針路へ向く（深さはそのまま）。
  - 外洋へ・入港・2 km の戻しで艦を動かすとき、飛んでいる魚雷・ミサイル、沈んだ船の残骸、武装カメラも一緒に動かす（`ShiftWithBoat`）。追従カメラの遅れを 2 フレーム切る（2 km 飛ぶのを見せない）。
  - 港の演習標的は外洋では隠し、ソナーにも出さない（`SetHarbourShown`、`GatherTargets` が隠れた標的を飛ばす）。外洋の AI 船（`ShipTrafficComponent` は `Mover()` の位置と速さで並べる）はソナーに出て、狙える。計器に「撃沈 n 隻」（`UVoyageTrafficSubsystem::NumSunk`）。
  - キー：潜水艦でも **O** で世界地図（`IMC_Vessel` に O を足した。客船の O とは別の入力）。外洋では F2 で客船に戻れない（「港に着いてから」と出す）。
  - 試験用：起動引数 `-SubStart`（4 秒後に潜水艦に乗り換える）、コマンド `Voyage.Later <秒> <コマンド>`（-ExecCmds は最初のフレームで全部走るので、遅らせる）。例：`-SubStart -ExecCmds="Voyage.Plan Yokohama Busan Shanghai,Voyage.Later 20 Voyage.Depart,Voyage.Later 170 Voyage.Skip 37.4"`。
  - 確認（エディタ版 -game、`Saved/Shots/game/v20f_sheet.png`）：横浜で乗り換え → 外洋で 80 m まで潜る（ソナーにコンテナ船・タンカー）→ ×100 の早送りで航路の針路へ → 釜山に入港して浮上・「第 1/2 区間完了 ★★★ ETA ほぼ定刻」→ 次の区間で外洋 → 上海で「航海完了（潜水艦）：Yokohama → Shanghai 1160 海里」。exe で O の世界地図の開閉と F2（`m20f_sheet.png`）。
  - （下の「20f の確認の残り」で、自分で港を出ることと外洋で AI 船を沈めることを確かめた。）
- **20f の確認の残り（12-06 午後、エディタ版 -game、`Saved/Shots/game/d20f2_*`〜`d20f4_*`）**：
  - 自分で操船して港を出る：前進全速（14 kn）で真っすぐ 2 km 出ると外洋に切り替わる（港の中に障害物はない）。
  - 外洋で AI 船を沈めた：ミサイルでタンカー（約 10 km）、魚雷でタンカー（約 6 km 追う）。計器に「撃沈 2 隻」。2 km の戻しの最中に飛んでいた魚雷も、一緒に運ばれて外れない。
  - 見つけて直したこと：
    1. ソナーが見張りの目で見える AI 船しか拾わなかった（曇り・夜・視程 5 km では「探知なし」）。AI 船の 3D の器は、見えないときも位置だけは動かし（`AAIShipActor::IsTracked`）、ソナーと武器の目標にする。
    2. AI 船の器は毎フレーム近い順に並べ直されていたので、追い越しで順番が変わると、魚雷が狙う器の中身が別の船に替わった。船の番号で器を固定した（`UShipTrafficComponent`）。
    3. 命中の判定が「当たり判定のある部品」の範囲で測っていたので、当たり判定のない AI 船には当たらなかった。AI 船はメッシュの範囲で測る（`ASubWeaponActor::Touches`・`HitTarget`）。
    4. 港で撃った魚雷が、外洋に出て隠れた演習標的を追い続けた。目標が隠れたり 30 km の外に出たりしたら、追うのをやめて直進する。
    5. 2 km の戻しのとき、魚雷の泡の筋が戻しの分だけ長く引かれるのを防いだ。
  - 試験用に CVar `Sub.Trace <秒>`（位置・原点からの距離・針路・速さ・深さ・探知数・飛んでいる武器をログに出す）と、ログ `SubHit:`・`SubShift:` を足した。
- **弾数を無制限に（12-06 午後、ユーザーの指示「弾は無制限にして。」）**：`bUnlimitedAmmo`（既定 true）。魚雷・ミサイル・デコイ・機雷を減らさない。発射管は撃つと 20 秒の再装填（`TubeReloadS`）、垂直発射筒は 12 基を順番に使う。計器は「発射管 n/4 装填  弾数：無制限」。
- **発射管の音（12-06 午後、ユーザーの指示「魚雷発射管に水が入ったり発射等で音を出すようにしたいリアルに作って」）**：
  - 実際の手順（Wikipedia「Torpedo tube」、米国特許 5,208,422）：装填 → 魚雷の周りの水のタンク（WRT）から注水し、ベントで空気を逃がす → 海水と均圧 → 前扉（外の扉、後扉と連動の安全装置）を開く → 圧縮空気で押す水の衝撃で魚雷を押し出す → 前扉を閉じて排水 → 次を装填。
  - ゲームでは約 4 秒に縮めた（`ASubmarinePawn::AdvanceTubeDrill`）：注水（1.8 秒）→ 均圧よし（0.6 秒）→ 前扉開放（1.9 秒、扉が開く）→ 発射 → 2 秒後に前扉が閉じ、閉じ終わり（約 3.1 秒後）に排水 → 再装填の 3 秒前に装填の音、終わると「n 番管 装填よし」。機雷も同じ手順。武装カメラ（G）のときは、最初から艦首の水中のカメラで扉を見る。
  - 音は録音や買ったものを使わず、numpy で合成した（`SourceArt/Tools/phase20/p20_sub_sounds.py` → `SourceArt/Audio/Submarine/*.wav`、48 kHz・モノラル）。取り込みは `p20_import_sounds.py`（コマンドレット）→ `/Game/CruiseShip/Audio/Sub/`（DirectoriesToAlwaysCook に追加）。
    - `SW_Sub_TubeFlood`：流れ込む水のごう音・管の共鳴・泡（ミンナート共鳴の短い音の列）・ベントの息。
    - `SW_Sub_TubeEqualize`：弁が切り替わるカチッ・残りの圧の短い息。
    - `SW_Sub_MuzzleDoor`：油圧モーターのうなり・扉がレールを擦る音・止まるときの重い金属音。
    - `SW_Sub_TubeFire`：空気の衝撃の低いドン・水が噴き出す音・泡・魚雷のポンプジェットが回り出して遠ざかる音。
    - `SW_Sub_TubeDrain`：扉が閉じる金属音・排水のゴボゴボ。`SW_Sub_TubeReload`：ラックのローラー・鎖・後扉の掛け金。
    - `SW_Sub_TorpedoRun`：走っている魚雷の音（2 秒のループ。魚雷に付いて動き、速さで音程が上がる）。
  - 再生は `SubWeapons::PlaySound`：発射管の前扉の位置から 3D で、30 m までは同じ大きさ、450 m で消え、遠いほど高音が落ちる。音源と聞く位置（カメラ）が水面の反対側にあるときは、こもらせて（500 Hz の低域通過）小さくする（`MuffleSound`）。
  - 確認（エディタ版 -game の港、`g_snd20.log`・`Saved/Shots/game/snd20_*`）：魚雷と機雷で、ログ `SubSound:` が手順どおりの間隔で出る。音そのものはユーザーに聞いてもらう（AI は聞けない）。合成した音の周波数の図で、各音の中身を確かめた。
  - exe（12-06 12:45 版、`p20_exetube.ps1`）でも、夜と昼に手順の表示（前扉開放 → 魚雷発射 → 装填よし、機雷）と、水中の見上げ・夜の照明を確かめた（`Saved/Shots/game/x20tN_*`・`x20tD_*`）。
- **爆発とミサイルの音（12-06 午後、ユーザーの指示「爆発やミサイル発射の音も作って」）**：同じ `p20_sub_sounds.py` で合成し、`p20_import_sounds.py` で取り込む（ループは `*Run`・`*Boost`・`*Cruise`・`*Loop`）。
  - `SW_Sub_VlsEject`（垂直発射筒のハッチの音・ガス発生器の蒸気としぶき。冷たい発射）→ `SW_Sub_MissileIgnite`（40 m で点火の破裂音と立ち上がる轟音）→ `SW_Sub_MissileBoost`（ブースターの轟音とパチパチ、ミサイルに付いて動くループ）→ 燃え尽きで `SW_Sub_MissileCruise`（小さなターボファンのうなり、近くでだけ聞こえる）。
  - `SW_Sub_ExplosionWater`（魚雷・機雷：低いドン・水のドームが割れる音・水柱・水が雨のように落ちる音）、`SW_Sub_ExplosionAir`（ミサイル：鋭い破裂・ドーン・転がる遠雷・破片が海に落ちる音）。海に落ちたミサイル・自爆した魚雷は小さめに鳴らす。
  - `SW_Sub_ShipBreak`（鋼の船体がきしむ・折れる・水が流れ込む）：真っ二つに折れたとき（爆発の 1.5 秒後）と、燃えた船が艦尾から沈み始めるとき。`SW_Sub_FireLoop`（火災のごう音とパチパチ）：火が消えると 3 秒で消える。
  - 遠くの音は音速で遅れて届く（`SubWeapons::PlaySoundFar`。カメラまでの距離 ÷ 343 m/s、カメラと音源が両方水中なら 1500 m/s、最大 20 秒）。聞こえる距離は音ごとに変える（発射管 450 m、ミサイル 1.5〜4 km、爆発 9〜10 km、遠いほど高音が落ちる）。
  - 確認（エディタ版 -game の港、`g_snd20b.log`）：魚雷で演習標的 1 → 「ExplosionWater in 4.1 s」（1.4 km 先）・「ShipBreak in 5.6 s」。ミサイルで標的 3 → VlsEject → 0.7 秒後 Ignite・Boost → 4.2 秒後 Cruise → 命中で「ExplosionAir in 8.3 s」（約 2.8 km 先）・FireLoop → 12 秒後に沈み始めて ShipBreak。
  - 気づいたこと：艦の追従カメラから 3 km 先の命中を見ると、音は約 9 秒遅れる（本物どおり）。撮影用カメラ（`-SubWatch=`）や武装カメラは目標の近くなので、遅れは小さい。
- **ソナーとデコイの音（12-06 夕方、ユーザーの指示「デコイやソナーのピンの音も作って」）**：同じ `p20_sub_sounds.py`・`p20_import_sounds.py`。
  - `SW_Sub_SonarPing`：1.8 kHz・0.6 秒のパルスと、海の残響（約 3 秒で消える）、送波器が艦体を叩く低い音。P を押すと、アクティブの 20 秒間、5 秒おきに打つ（4 回。`ASubmarinePawn::SendPing`）。
  - `SW_Sub_SonarEcho`：目標からの反響。短く、にじんで、こもったパルス。探知した目標の近い順 4 つから、往復の時間（距離 × 2 ÷ 1500 m/s、最大 20 秒）だけ遅れて返る。遠いほど小さく、音程を ±3% ずらす（相手の動きのドップラー）。
  - ピンと反響は「発令所で聞く音」として、水面でこもらせない（`PlaySound` の `bInBoat`）。艦首のソナーの位置から鳴る。
  - `SW_Sub_DecoyLaunch`（発射機の空気のドンと泡）、`SW_Sub_DecoyLoop`（潜水艦の音をまねる雑音：羽根の回転で脈打つ広い帯域の音・機械の低い音・泡。デコイに付いて動き、60 秒の終わりの 2 秒で消える）。
  - 確認（エディタ版 -game の港、`g_snd20c.log`）：P → ピン、演習標的 1・2・3（1.2・1.9・2.7 km）の反響が 1.6・2.6・3.6 秒後。5 秒おきに 4 回。3 → DecoyLaunch・DecoyLoop。
  - 気づいたこと：この試験中、送っていない 1 と 2 のキーが押されたままのように入り、ミサイルが 98 発・魚雷が 4 本出た（ゲームの窓が前に出て、ほかの入力を受けたとみられる）。落ちずに動いた。
  - まだ：艦内の音（機関・号令）。
- **20h 母港と軍港（12-06 夕方、ユーザーの指示「潜水艦の母港を設定し、そこから他の潜水艦が停泊可能な軍港までのルートを世界地図で設定したい」）**。ユーザーが決めたこと：軍港は実在の地名だけ（部隊・旗・記章は出さない）、母港は世界地図で H で選んで保存（最初は横須賀）、航海はいま停泊している港から、軍港に着くと今の港の見た目＋停泊中の潜水艦（架空、この艦の複製）、潜水艦の地図には軍港も民間の港も出す。
  - データ：`SourceArt/Tools/phase20/p20_naval_ports.py` が `Content/CruiseShip/World/Data/ports.csv` に 8 列目 `kind`（`naval`／`both`／空）と軍港 26 か所（id 250〜275）を足す。航路網の主成分のいちばん近い節点につなぐ（120 km まで。佐世保・ヴィリュチンスク・ガーデン島・タルカワノは遠すぎて外した）。同じ名前の民間の港は `both`（Visakhapatnam）。やり直すと軍港の行を作り直す。つなぐ距離が長い港（呉 80 km・舞鶴 101 km・楡林 117 km）は、航路の最後の直線が陸をまたぐことがある。
  - `FVoyagePort::bNaval`・`bCivil`。`UVoyageSubsystem::SubHomePort`・`SubAtPort`・`SetSubHome`・`SetSubAtPort`、セーブは `USubHomeSaveGame`（スロット `SubHome`、港の名前で保存）。
  - 世界地図 `UWorldMapWidget::SetSubMode`（潜水艦のとき `ShipKeyGuideComponent::ToggleWorldMap` が呼ぶ）：軍港は紫の点（暗い縁）、「母港」「現在地」の印、題は「世界の航海（潜水艦）」と「母港：X 現在地：Y」の行、燃料の行は出さない。新しい航海では 1 港目が現在地に決まり、右クリック・BackSpace で外れない（Del でやり直し）。H：カーソルの下の軍港（なければ最後に選んだ軍港）を母港にする。まだ航海していなくて母港にいるときは、潜水艦も移る。客船の地図には `naval` の港は出ない。
  - 入港：`FinishSubLeg` が `SetSubAtPort` と `UpdateMooredSubs`。F2 で潜水艦を出したときは `SubReady`（「母港 X に停泊中」と停泊中の潜水艦）。
  - 停泊中の潜水艦 `ASubmarinePawn::SetMooredBoats`：見えている部品のメッシュと材質を写した複製を、岸壁（`QuayB`）に沿って泊め場の前後（全長＋25 m）に 3 隻（1 隻は横に並べて 2 列目）。艦体だけ当たり判定あり（艦体の当たり判定と追従カメラが当たる）。外洋に出る（`SetHarbourShown(false)`）と消す。
  - 確認（エディタ版 -game、`Saved/Shots/game/home20a_*`・`home20b_*`・`home20_sheet.png`、ログ `SubMoored:`・`Sub home port:`）：横須賀で乗り換え → 岸壁に 3 隻 → O で潜水艦の地図（`Voyage.Plan Yokosuka Kure` の航路、H で母港を呉に）→ `Voyage.Depart`・`Voyage.Skip 999` で呉に入港 → 呉の港の岸壁に 3 隻・地図に「現在地 Kure」。
  - まだ：本物のマウスで地図をクリックする操作（ユーザーに）。呉に着いた絵は夜で、試験中に入った余計なキーで武装カメラになり、停泊中の艦は写っていない（ログでだけ確認）。航海の保存（`Voyage.sav`）は客船と潜水艦で共通のまま。
- まだ：20g（資料の仕上げ。README・取扱説明書のローカル版は 20f まで書いた。共有版はまだ）。
- **ディテールの作り込み（済み）**：翼形のセイル・マスト 5 本・艦橋の窓、浸水口の列、喫水の目盛り、曳航ソナーの管、救難ハッチ、係船金具、防食の亜鉛板、舵の先端の板。垂直発射筒を艦体の太い部分（x 28〜39.5 m）に移した。
- **20e（武装）**：1.2 節の装備をコードにした（`SubWeapons.*`・`SubmarinePawn.*`・`UVoyageTrafficSubsystem::SinkShip`）。エディタ版 -game の港で、魚雷・ミサイルの命中、デコイ、機雷、ソナーを確かめた（12-05、`Saved/Shots/game/p20wpn_*`）。

## 1.2 装備（2026-12-05、Web で調べて決めた。ユーザーの指示「原子力潜水艦に配備可能な装備を確認し実装」）

調べたこと（出典は 2 章の続き）：
- 攻撃型原潜は、魚雷発射管（4〜8 門、艦によって 50 本前後の兵装を積む）と、垂直発射筒（12 基の例。巡航ミサイル）を持つ。発射管からは対艦ミサイルや機雷も撃てる艦が多い。無人潜水機（UUV）を出し入れする計画も進んでいる。
- 533 mm の重魚雷は、有線誘導とアクティブ／パッシブの音響ホーミング。射程は低速で約 50 km、最大速力は 50〜55 kn が多い。
- 魚雷を防ぐ装備は、発射式のデコイ（海水電池で 6〜45 分動く）と曳航式のデコイ、艦首と側面のソナー、曳航ソナー。
- 潜望鏡に代わって、艦内を貫かない光学マストが使われる。

ゲームに入れる装備（名前・形は架空）：

| 装備 | 数 | ゲームでの動き | キー |
|---|---|---|---|
| 重魚雷 | 発射管 4 門、予備を含め 20 本 | 水深 8 m を 50 kn。200 m 走ったら選んだ目標へ向かう（最大 6°/秒で回る）。当たると水柱が上がり、目標は沈む。撃った管は 20 秒で再装填。最大 20 km 走ると自沈 | 1 |
| 巡航ミサイル | 垂直発射筒 12 | ハッチが開き、真上に 60 m 上がってから目標へ向きを変え、海面すれすれ（15 m）を 240 m/s で飛ぶ。補充は港で | 2 |
| デコイ（発射式） | 8 | 泡を出して 60 秒漂う。いまは敵の魚雷がないので、見た目と表示だけ | 3 |
| 機雷（発射管から敷設） | 魚雷と同じ予備から | 水深 15 m に沈み、20 秒後から作動。80 m 以内に船が来ると爆発 | 4 |
| ソナー | ― | 艦首と側面のソナー（パッシブ）は 15 km・方位だけ。12 kn 以下では曳航ソナーで 30 km。P でアクティブ・ソナー（20 秒間、距離も出る） | P |
| 目標の選択 | ― | 聞こえている目標を、近い順に切り替える | Tab |
| 光学マスト | ― | セイルの上のカメラ（C）。潜望鏡深度のカメラは 20c で | C |

- 標的：外洋の AI 船（当たると沈み、その海域から消える。`UVoyageTrafficSubsystem::SinkShip`）と、港で潜水艦に乗り換えたときに湾内に浮かべる演習用の標的船 3 隻（架空、オレンジ色）。
- 弾は、潜水艦に乗り換えた（港にいる）ときに満タンになる。
- 入れなかったもの：無人潜水機（UUV）、曳航式デコイ（曳航ソナーの管の見た目だけ）、敵の魚雷。

## 1.3 映画向けの見た目（2026-12-05、ユーザーの指示「映画のシーンを撮りたいのでリアルにしたい」→「潜水艦と武装の見た目から」）

決まったこと：シェーダーは「艦体のマテリアル」と「炎・煙の粒のマテリアル」の両方を作る。順番は 水中爆発の水柱 → ミサイルの発射 → 命中した船の炎上と沈没 → 艦体と魚雷の航跡。

作ったもの：
- **テクスチャ**（`SourceArt/Tools/build_sub_textures.py`、numpy）：吸音タイルの法線とマスク（`T_SubTile_N`・`T_SubTile_M`。継ぎ目・はがれたタイル 3 枚・タイルごとのむら）、汚れ（`T_SubGrime`。縦の塩の筋・塗装の色あせ・点々）、煙と炎のフリップブック（`T_SmokeFlipbook`・`T_FireFlipbook`、4×4）。
- **マテリアル**（`SourceArt/Tools/phase20/p20_look_materials.py`、コマンドレット）：
  - `M_SubHull` → `MI_SubHull_Top`・`MI_SubHull_Low`：タイルの継ぎ目、喫水線の濡れ（高さ 60 cm、つやが上がって暗くなる）、塩の筋、色あせ。
  - `M_SmokeParticle`（光を受ける半透明、粒ごとにコマを選ぶ）、`M_FireParticle`（加算・発光、12 Hz でコマが変わる）。
- **Niagara**（`SourceArt/Tools/session_tools/p20_sub_fx.py`、エディタを開いて MCP。`NS_BowSpray` を複製して値を変える）：`NS_SubWaterColumn`（水柱）、`NS_SubFireball`（火の玉）、`NS_SubShipFire`（船の火災と黒煙）、`NS_SubMissileTrail`（ブースターの炎と煙の筋）、`NS_SubLaunchSteam`（垂直発射の水と蒸気）。置き場所は `/Game/CruiseShip/FX`（DirectoriesToAlwaysCook に追加）。
- **C++**：
  - `SubWeapons.*`：水柱は船の竜骨の線上の最寄りの点から上げる。泡のまだら（`FoamPatch`、0・2・4.5・8 秒に広がる）。火の玉とオレンジの閃光（`ASubFlashActor`）。ミサイルは冷たい発射（蒸気だけ）で、海面から 40 m でブースターに点火（煙がセイルの上のカメラを包まないように）。魚雷は泡の筋を引く。
  - 魚雷・機雷の命中：標的は持ち上がってから **2 つに折れて** V 字に沈む（80 秒）。ミサイルの命中：火の玉 → 火災（炎 2 か所と揺れる光）→ 12 秒浮いて傾き、沈む。沈むと火が消える。
  - `ASeaStateDirector::AddFoam`：航跡の泡のマップに、ほかの物も泡を描ける（1 フレーム 48 個まで）。潜水艦の航跡・船首の波、魚雷の筋、水柱のまわりの泡に使う。
  - `SubmarinePawn.*`：船首のしぶき（`NS_BowSpray`）と航跡の泡。
- **撮影用のカメラ**：CVar `Sub.Watch <m>`、または起動の引数 `-SubWatch=<m>`（Shipping の exe 用）。魚雷はすぐ、ミサイルは 5 秒後に、標的の近く（その距離）に置いたカメラへ切り替わる。C で艦に戻る。

確かめたこと（exe、昼、`-SubWatch=350`、`Saved/Shots/game/p20xf_*`〜`p20xi_*`）：
- 炎上した船の黒煙の柱・炎・火の玉、ミサイルの煙の筋、魚雷の命中のあとの泡のまだら、潜水艦の航跡と船首のしぶき、標的が折れて沈む、はよく見える。
- ミサイルの発射でセイルの上のカメラが暗くなる件は、点火を 15 → 40 m に上げて直った（`p20xh_c1`）。
- 太陽の方を向くと水柱が灰色に見えた件（`p20xi_b11`）：光を受ける半透明の粒は、太陽と反対の側が暗い。BaseColor は 1 で頭打ちなので、粒の色を上げても変わらなかった。`SourceArt/Tools/phase20/p20_scatter.py`（コマンドレット）で、`M_SprayParticle` と `M_SmokeParticle` に「透過光」＝ Emissive ＝ BaseColor × 太陽の照度（`SkyAtmosphereLightIlluminance`、光源 0）× `ScatterFill`（しぶき 0.10、煙 0.06）を足した。時刻に合わせて自然に変わる。水柱は白い柱に、ミサイルの煙の筋は明るい灰色になった。火災の黒煙は黒いまま（`p20xj_col.png`・`p20xj_sheet.png`）。`M_SprayParticle` は客船の船首のしぶきや風のしぶきにも使っているので、そちらも少し明るくなる。夜の見え方はまだ確かめていない。

残り：
- 艦体の `Wetness`（濡れ具合）は 12-10 から実行時に動く（`UpdateHullWetness`：潜ると 1、浮上後 2 分で乾く、雨で 0.65）。甲板を洗う水も 12-10 午後に足した（`UpdateDeckWash`：浮上で 10 秒間、甲板とセイルから水が流れ落ちる。浅い所を走ると甲板の上に白い水）。撮影用に `Sub.Wet <0〜1>`。
- 映画の画面では、水面の水色の航路のガイドが目立つ。撮影用に消す切り替えがあるとよい。

## 1.4 武装が飛ぶところ・距離・ガイドライン（2026-12-05 夕方、ユーザーの指示「武装が飛翔するところがわかりにくい」「もっと web 検索を」「発射口が水中なら扉を開くところから追尾し、発射時に魚雷の近くにカメラ、的に近づくと水中から出す」「ターゲットまでの距離がわかりにくい」「ガイドラインがほしい」）

調べたこと（Web）：
- 巡航ミサイルの垂直発射は「冷たい発射」：ガスで筒から押し出し、筒を出てからブースター（固体ロケット、約 10 秒）に点火。尾翼と主翼が開き、空気取り入れ口が出て、ブースターを捨ててターボファンで亜音速の巡航（ほとんど煙を出さない）。対艦ミサイルの終末は海面すれすれ（50 m 以下、2 m のことも）か、ポップアップ。
- 重魚雷は深く（公称 365 m 以上）・速く（40〜55 kn）走り、本物は上からほぼ見えない。熱機関の魚雷は気泡を出し、電池式は航跡がほぼない。
- ゲーム（Silent Hunter）には魚雷を追うカメラがある。映画では追う機体・ヘリ・望遠のカメラで撮るのが定番。
- 出典：Tomahawk（Wikipedia・designation-systems.net・L3Harris）、cold launch の解説（laserdefenselab.com）、Sea skimming（Wikipedia）、The War Zone「Modern Submarine Torpedo Attacks Are Nothing Like What You See In The Movies」、Mk 48（Wikipedia・navy.mil）、Silent Hunter 4 のレビュー（gamesradar）、beforesandafters.com（映画のミサイル発射の撮り方）。

作ったもの：
- **ミサイルのブースターの燃え尽き**：点火から 4 秒（ゲームの短い射程に合わせて短縮）で煙の筋を止め、ブースター分離の小さな煙、以降はターボファンの巡航（煙なし、弱い光だけ）。`ASubWeaponActor::BoosterBurnout`。
- **武装カメラ（G）**：入にすると、撃った魚雷・ミサイルを追う。もう一度 G で切。撮影モード（`-SubWatch=`）では自動。
  - ミサイル：発射を 2.5 秒見せてから、追う機体の視点（後ろ 28 m・上 5 m・横 4 m）。撮影モードは着弾 2 秒前に標的側のカメラへ切り替え。
  - 魚雷（発射管が水中のとき）：①艦首の横の水中から、発射管の前扉がゆっくり開くのを見る（2.2 秒、「注水・前扉開放」）→ ②発射、魚雷の後ろ 9 m・横 3 m の水中を並走 → ③着弾 7 秒前から 2.5 秒かけてカメラが水面の上（7 m）に出て、そのまま命中を見る。命中の後 4 秒で艦に戻る。
- **水中の見え方** `M_PP_Underwater`（`SourceArt/Tools/phase20/p20_underwater_pp.py`）：距離で赤→緑の順に吸収、霧（22 m）、上を向くと明るい青緑。明るさは太陽と月の照度×高さ（C++ の `WaterLightLux`）。武装カメラが水中のときだけ掛ける。これは 20d（水中の見え方）の先取りで、潜航のときにも使える。
- **距離の表示**：画面の上の中央に「魚雷 → 演習標的 1　残り 955 m　着弾まで 37 秒／50 kn　深度 8 m　走った距離 0.3 km」（ミサイルは km/h と高度）。標的の上に名前と距離の印。撃つ前はソナーの推定距離（「約 2.0 km（推定）」、P のアクティブ・ソナー中は正確な距離）。
- **ガイドライン（N で表示・非表示、撮影のときは消す）**：撃つ前は艦首から選んだ目標へ水色の破線、武装が走っているあいだは武装から目標へ橙の破線。カメラからの距離に合わせて太さを変え、遠くでも見える。`M_GuideLine`（`p20_guide_line.py`、露出に左右されない明るさ）。
- 確認（exe、昼、`p20gm_*`・`p20uv_*`・`p20uw_*`・`p20wc_*`）：水中の魚雷・浮上・命中、ミサイルを追う視点（翼とブースターの炎が見える）、距離の表示、ガイドライン。

残り：
- 魚雷の気泡（`NS_SubBubbles`）：12-10 に直した。`M_BubbleParticle` を Masked にし（水中の霧が泡の距離でかかる）、Masked で使えない DepthFade を外した（`p20_bubble_masked.py`）。
- 前扉が開く場面は暗く、扉が見分けにくい（水中の明るさ `LumScale` を上げるか、艦首にライト）。
- 命中の瞬間、浮上したカメラが水柱に近すぎて画面が白くなることがあった（`p20uv_b9`）→ 12-10 に、命中後は 250 m 後ろ・60 m 上へ下がるようにした（`film20b_sheet.png`）。前扉の場面は `NightFill` で照らす。
- 夜（`p20nt2_*`）：透過光は太陽の高さで消えるようにした（夜の水柱は月明かりの灰色）。雪（`p20st_*`）：水柱・泡・黒煙は自然。嵐の昼は暗くて判断しにくい（`p20ws_*`）。

## 2. 調べたこと（Web、2026-12-05）

- 大きさと性能の目安（米国バージニア級の公表値）：
  - 全長 約 115 m、幅 約 10.4 m
  - 水中排水量 約 7,800 t
  - 水中速力 25 kn 以上
  - 試験深度 約 240 m（800 ft 超）
  - 乗員 約 135〜140 人
- 形：
  - 1950 年代から、水中での抵抗が小さい「涙滴形（葉巻形）」の船体が主流。
  - 新しい艦は、十字ではなく **X 字の艦尾舵**（小さな舵で大きな操縦力、推進器との干渉が少なく静か）と、**ポンプジェット推進器**（静かで高速向き）を使う。
  - 艦橋（セイル）は低く、前縁を傾けたものが新しい。
- 浮き沈み：
  - 主バラストタンクに注水して潜り、圧縮空気で排水して浮く。
  - トリムタンクで前後の釣り合いを取る。
  - 深さは潜舵・横舵（ハイドロプレーン）で艦の縦の傾き（ピッチ）を作って変える。
  - 水上では造波抵抗が大きく、水中のほうが速い（水上 12 kn 程度・水中 20 kn 超の例がある）。
  - 潜望鏡深度では、自分が作る波で深さを保ちにくい。
- 装備の配置：
  - 艦首に大きな球形・円筒形のソナー。魚雷発射管は、その上か横に置く。
  - 垂直発射筒（VLS）を前部に 12 基ほど並べる例がある。
  - 側面に平たいソナー（フランクアレイ）。
  - 艦尾から曳航ソナーを引く。

出典：
- [NAVSEA：現代の潜水艦の形](https://www.navsea.navy.mil/Media/News/Article/1820740/shape-mission-and-power-plant-drives-the-creation-of-modern-submarines/)
- [Wikipedia：Virginia-class submarine](https://en.wikipedia.com/wiki/Virginia_Payload_Module)
- [GlobalSecurity：SSN-774 の諸元](https://www.globalsecurity.org/military/systems/ship/ssn-774-specs.htm)
- [IEEE Spectrum：ポンプジェットと静粛性](https://spectrum.ieee.org/submarine-stealth)
- [TWZ：ドレッドノート級の低いセイル](https://www.twz.com/sea/our-best-look-yet-at-britains-new-dreadnought-class-ballistic-missile-submarine-design)
- [HowStuffWorks：潜水艦の浮き沈み](https://science.howstuffworks.com/transport/engines-equipment/submarine1.htm)
- [Wikipedia：潜舵（Diving plane）](https://www.wikipedia.org/wiki/Bow_plane)
- [Virginia Tech：潜水艦の設計報告（配置の例）](https://archive.aoe.vt.edu/brown/VTShipDesign/2007SSLOIFinalReport.pdf)
- [TWZ：側面のソナー](https://www.twz.com/41452/bulges-on-ballistic-missile-submarine-uss-tennessee-after-refit-point-to-new-flank-sonar-array)
- [MARIN の研究（水上での造波抵抗）](https://journals.ed.ac.uk/MARINE2021/article/download/6847/9044)
- [US Navy：攻撃型原潜のファクトファイル](https://www.navy.mil/Resources/Fact-Files/Display-FactFiles/Article/2169558/attack-submarine-ssn/)
- [US Navy：巡航ミサイル原潜（SSGN）](https://www.navy.mil/Resources/Fact-Files/Display-FactFiles/Article/2169558/guided-missile-submarines-ssgn/)
- [Wikipedia：Cruise-missile submarine](https://Www.wikipedia.org/wiki/SSGN)
- [Army Recognition：SSN(X) と無人潜水機](https://www.armyrecognition.com/news/navy-news/2026/us-navy-plans-ssn-x-nuclear-attack-submarine-as-underwater-drone-mothership-to-extend-seabed-warfare)
- [TWZ：潜水艦の魚雷対策（デコイ）](https://www.twz.com/33467/the-shadowy-world-of-submarine-and-ship-launched-torpedo-countermeasures-an-explainer)
- [Covert Shores：533 mm 重魚雷のガイド](https://www.hisutton.com/Guide-to-heavyweight-533mm-torpedoes.html)
- [Wikipedia：89 式魚雷](https://en.wikipedia.org/wiki/Type_89_torpedo)
- [Naval Group：F21](https://naval-group.com/en/produits/f21r)

## 3. 架空の艦（案）

| 項目 | 案 |
|---|---|
| 艦名 | 架空の「アビス級原子力潜水艦」1 番艦 **SSN-01「アビス」**（実在の艦名・艦番号と重ならないものにする） |
| 大きさ | 全長 112 m、幅 10.8 m、水中排水量 約 8,000 t |
| 速さ | 水中 最大 28 kn、水上 最大 14 kn（造波抵抗で遅い） |
| 深さ | 潜望鏡深度 18 m、試験深度 490 m、圧壊深度 730 m（ゲームでは 490 m を超えると警告、730 m より深くは潜らない。12-06 夜に Web の推定値で直した。前は 300 m・450 m） |

**潜れる深さ（12-06 夜、ユーザーの指示「原子力潜水艦が潜航可能な水深を web 検索し反映」）**：本当の値は秘密で、公開されているのは推定だけ。
- 言葉：試験深度＝平時にふつう潜ってよい最も深い所（公試で試す）。圧壊深度＝水圧で艦体がつぶれる深さ（設計深度とほぼ同じか少し深い）。米海軍は試験深度を設計深度の 2/3、英海軍は 4/7、独海軍は 1/2 とされる。
- 推定の例：Seawolf 級は試験深度 約 490 m（1,600 ft）・圧壊深度 約 730 m（2,400 ft）。Virginia 級は米海軍の公表で「800 ft（約 240 m）より深い」。Los Angeles 級は公表 200 m（650 ft）、本では 290 m など。チタンの Alfa 級は 900〜1,200 m とも言われる。
- ゲームの架空の艦は、Seawolf 級の推定（2/3 の比とも合う）に合わせて、試験深度 490 m・圧壊深度 730 m にした（`SubmarineMath.h` の `TestDepthM`・`CrushDepthM`）。R／F の段は 浮上・18・40・80・150・250・350・490 m。490 m より深くは号令（「深さ 600」など）でだけ行け、潜舵員が「試験深度を超えた」と言う。
- 出典：[Submarine depth ratings（Wikipedia）](https://en.wikipedia.org/wiki/Submarine_depth_ratings)、[Los Angeles-class submarine（Wikipedia）](https://en.wikipedia.org/wiki/Los_Angeles-class_submarine)、[How Deep Can Military Submarines Go?（Marine Insight）](https://www.marineinsight.com/how-deep-can-military-submarines-go/)、[Submarines: Crack Of Doom（StrategyPage）](https://www.strategypage.com/htmw/htsub/articles/20090729.aspx)
| 推進 | 原子炉＋蒸気タービン、ポンプジェット 1 基。燃料は事実上無限（外洋の燃料の計算から外す） |
| 形 | 涙滴形の船体、前縁を傾けた低いセイル（潜望鏡・アンテナ付き）、X 字の艦尾舵、セイルの横の潜舵、艦首の下のソナードーム |
| 武装 | 艦首の魚雷発射管 4 門、前部の垂直発射筒 12 基（ハッチの見た目）。弾は架空の名前・形にする |
| 色 | 艦体は黒に近い無反射塗装、水線の上下で少し色を変える。白い文字や国籍マークは付けない |

- Blender：`SourceArt/Tools/build_submarine.py` で生成する。
  - 船体は回転体の断面から作る。
  - セイル・舵・ハッチ・ソナーの窓は、別の部品として足す。
  - ハッチや発射管の扉は、別のメッシュにして開け閉めできるようにする。

## 4. 作り方（決定：潜水艦専用の新しい船）

- **`ASubmarinePawn`**（C++、新規）：潜水艦そのもの。
  - 部品：艦体（`SM_Sub_Hull`）、セイル、X 字の舵 4 枚（動く）、潜舵 2 枚（動く）、ポンプジェット、魚雷発射管の扉 4、垂直発射筒のハッチ 12。
  - 動き（`SubmarineMath.h`、エンジンに依存しない純粋な計算。単体テストを付ける）：
    - 前後：速力の号令（後進全速〜前進全速の 7 段）と、水上・水中で違う最大速力・抵抗。
    - 回頭：X 字の舵。速さが無いと効かない。
    - 深さ：バラスト（浮力）と潜舵（ピッチ）。目標深度を決めると、ピッチを付けて潜る・浮く。浮上・潜望鏡深度（18 m）・深い所の 3 つの状態。
    - 波：水上と潜望鏡深度では FFT の波で揺れる（`UOceanFFTSubsystem::SurfaceZ`）。深くなるほど揺れなくなる。
  - 燃料：原子力なので減らない。
- **`USubmarineHudWidget`**（C++ の UMG）：速力・針路・深度計・目標深度・ピッチ・舵角・ソナー（周りの船の方位）・武装の状態。
- **カメラ**：追従（艦の後ろ上）・セイルの上・潜望鏡（潜望鏡深度でだけ。水面すれすれの視界）・船上カメラと同じフリールック。
- **水中の見え方**：カメラの位置が水面（FFT の高さ）より下になったら、ポストプロセスのマテリアル `M_Underwater` を効かせる（色・霧・深さによる暗さ・光の筋）。水面を下から見たときの見え方も確かめる。
- **武装**：
  - 魚雷：艦首から発射し、決めた方位へ走って、近づいた船に当たる（誘導は簡単なもの）。当たると水柱と爆発の VFX、標的は沈む。
  - 垂直発射の弾：浮上中か潜望鏡深度で発射。上へ上がってから目標へ向かう。
  - 標的：外洋の AI 船（`UVoyageTrafficSubsystem` の船）と、港の演習用の標的。弾の数・再装填の時間を決める。
  - 架空の弾の名前と形。実在の兵器名は使わない。
- **船の選択**：出港前の港で、キー（案：`F2`）で客船 ⇔ 潜水艦を切り替える。
  - 潜水艦を選ぶと、客船を隠して潜水艦に持ち替える（Possess）。
  - 港のミッション（3 つのゲート → 岸壁）と、世界の航海（外洋・入港）を潜水艦でも遊べるようにする。どちらも、`ShipVoyageComponent`・`ShipHarbourComponent` などに潜水艦用の入口を足す。

## 5. 作る順番

1. **20a**：Blender で艦を作る（`build_submarine.py`、プレビュー画像まで）。取り込み。
2. **20b**：`ASubmarinePawn` と港での水上の操船、船の選択（F2）、HUD、カメラ。
3. **20c**：潜航（深さ・浮力・ピッチ・潜望鏡深度）と、深度計。
4. **20d**：水中の見え方（`M_Underwater`）。
5. **20e**：武装（魚雷・垂直発射・当たり判定・水柱・標的が沈む）。
6. **20f**：世界の航海と入港に、潜水艦をつなぐ。
7. **20g**：資料（README・取扱説明書・HANDOFF）。
8. **20h**：潜水艦の母港と軍港（実在の地名の軍港・H で母港・停泊中の潜水艦）。
