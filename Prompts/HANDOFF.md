# 引き継ぎ書（別のセッションで作業を続けるために）

最終更新：2026-12-03（`main` に、港の見た目 5 種類（フェーズ18）・残りの VFX（段階 3）と、ブランチ `phase17-verify-docs`（フェーズ17 の確認と修正・カジノ（フェーズ19a）・ほかの AI 向けの資料）をマージした。次は Windows 実機での港の見た目・VFX・カジノの確認）。WAVE CREST / 波頭（UE 5.8 ＋ Blender の客船ゲーム）。

この文書だけで、新しいセッションが作業を続けられるように書いています。各フェーズの詳しい設計は `Prompts/Phase*.md` にあります。

---

リポジトリ：GitHub の非公開リポジトリ `kakusan0/wave-crest`（main ＝ `e4ebe88`、フェーズ17 まで。Git LFS）。**次にやることの一覧は `Prompts/NEXT_AI_PROMPT.md` の「最新の状況」**。コミットとプッシュはユーザーに言われたときだけ。

## 0. ユーザーとの約束（必ず守る）

- 返事は日本語で書く。
- フェーズは確認なしで最後まで進める。ただし大きな方針の分かれ目は聞く。
- アセットは Blender で作る（Fab は使わない）。実在の船・会社・ロゴは再現しない。
- 既定のオブジェクトは隠さずに削除する。音（サウンド）は後回し。
- 海の FFT やシェーダーを足すときは事前に相談する（FFT の海は相談済みで、ユーザーが選んだ）。
- テストで画面を撮るときは、ゲームのウィンドウだけを撮る。画面全体は撮らない（ユーザーの他のアプリが写る）。

## 1. 次にやること

### Windows 実機での確認・ビルド（フェーズ17 残り ＋ フェーズ18 港の見た目 ＋ 段階 3 VFX）

1. **ワンショットで Blender 生成・C++ ビルド・UE 取り込み・（必要なら）パッケージ**：
   ```powershell
   powershell -File SourceArt/Tools/phase18/p18_build_and_import.ps1 -Package
   ```
   - 生成される FBX：`SourceArt/Harbours/SM_Harbour_<Style>_<Part>.fbx`（5 種類 × 5 パーツ ＝ 25 個）→ `/Game/CruiseShip/Meshes/Harbours/`（`*_Quay` のみコリジョン有効）。
2. **エディタ版 `-game` での実機確認**：
   - **段階 2（フェーズ 18：港の見た目 5 種類）**：`Harbour.Style 0`〜`4`（`Metropolis` / `Tropical` / `Nordic` / `Mediterranean` / `Industrial`）および実際の航海入港で、5 種類の景観・3 ゲートブイ・左舷／右舷着岸・180° 逆向き進入・タグボート・自動操船（`3`・`4`）を確認。
   - **段階 3（残りの VFX）**：
     - 嵐の波面カメラで、船首 5 点計測による `NS_BowSpray` 水塊の出方を撮影・確認（必要なら `BowSprayImmersionCm` 等を調整）。
     - `T` キーの夕方 → 夜遷移で、地平線上のオレンジが残らないこと（`bFadeSunBelowHorizon`・`TwilightEndDeg = 6°`）を確認。
   - **フェーズ 17 の残り確認**：燃料 15%／0% 警告と 46% 非常低速、最終港「航海完了」とセーブ消去、`Voyage.Skip` 到着飛び越し修正の動作。
3. **パッケージ版 `MyProject.exe` での確認**：世界地図のマウス操作（連続クリック最大 7 港、右クリック／BackSpace 戻し、ホイール・ドラッグ・Enter）と外洋→入港の通し確認。
4. **カジノ（フェーズ19a）の確認**：エディタ版 -game を `-ExecCmds="Walk.Start -900:0:180"` で起動し V。客室から歩いて入る道は、`Walk.Start` なしで V → 廊下を船尾へ。マージ後のジャンプ（航行中に Space）もここで確かめる。
5. 共有版の取扱説明書（`claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA`）へフェーズ 17・18・19a の変更を反映（ローカルの `README.md`・`Docs/WAVE_CREST_取扱説明書.md` は反映済み）。

### マージした記録：2026-11-28 午後のフェーズ17 の確認とカジノ（ブランチ `phase17-verify-docs`、2026-12-03 に main へマージ）

`main`（`e4ebe88`）から切ったブランチ。NEXT_AI_PROMPT.md の「次にやること」1〜6 を進めた。2 つのセッションで分担した（このセッション：燃料・exe・資料。別のセッション：航海完了の表示・着岸後の舵・船内のジャンプ・カジノの設計書）。

**このブランチで残っていたこと**（上の「Windows 実機での確認・ビルド」に足す）：
- exe の世界地図のマウス操作と、Tab でレーダーを消す操作は、ユーザーに実際のマウスとキーボードで試してもらう（AI は本物のマウスを動かさない約束）。
- カジノ（**フェーズ19**。マージのとき、`main` の「フェーズ18＝港の見た目」と番号がぶつかったので 18 → 19 に直した）：設計と決まったことは `Prompts/Phase19_Casino.md`（0.1 節：決まったこと、0.2 節：19a の結果）。
  - **19a（部屋と家具）はできた**：7 甲板の船尾側（x −32〜−8 m）、24 m × 28 m。スロット 48 台、ブラックジャック・ルーレット（ローターは別メッシュ）・カリビアンスタッド・バカラ、両替所、バー。
    - 作り方：Blender `SourceArt/Tools/build_casino.py` → `SourceArt/Casino/`。取り込みは `SourceArt/Tools/phase19/p19_import_casino.py`（エディタを閉じてコマンドレット）→ `/Game/CruiseShip/Interior/Casino/`、テーマ `DA_Theme_Casino`（照明 700 cd）、部屋 `DA_RoomType_ShipCasino`。
    - C++：`URoomTypeData::Fixed`（`FRoomFixedFurniture`、決めた位置の家具）。後ろの横通路の西の壁を外してカジノの扉につなぎ、プールデッキへの出口をカジノの奥の壁（x −31 m）に移した。開発用 CVar `Walk.Start x:y:yaw`。
    - 画像：`Saved/Shots/game/p18c_sheet.png`・`p18d_0.png`（撮ったときの名前のまま）。歩くモードで 26〜37 fps（エディタ版）。
    - 未確認：客室から歩いて入る道、プールデッキとの行き来、隣の客室との壁の 10 cm の重なり、ラシャが目の高さで暗い、exe での見た目、港の見た目（フェーズ18）との組み合わせ。
  - **次は 19b（スロットとチップ）**。始める前にユーザーに確かめる（2026-11-28 にユーザーは「今はここまで」と言った）。

**確かめたこと**：
1. **最後の港での「航海完了」**（エディタ版 -game。`-ExecCmds="Voyage.Plan Yokohama Busan,Voyage.Depart,Voyage.Skip 37.4"` → `3`・`4`・`9` を 3 回（×8））
   - 着岸（自動着岸で約 7 分）→ MISSION CLEAR、報酬 ¥100,342〜100,345、上の行に「★★★ ETA ほぼ定刻 … 航海倍率 ×1.78」。`Saved/SaveGames/Voyage.sav` が消え、ShipLoadout.sav（所持金）が更新される。
   - ログに `Voyage complete: 航海完了：Yokohama → Busan 681 海里・1.6 日`。
   - 直したこと（別のセッション）：Done のあいだ、上の行に「航海完了：…」を出し続ける（前は 30 秒のお知らせだけで、上の行は「残り 7 海里 … 早送り ×1」のままだった）。お知らせには「O：世界地図で次の航海」を添える（`ShipVoyageComponent` の `DoneText`）。
   - 画像：`Saved/Shots/game/p17done3_*.png`（直す前）、`p17done5_d1〜d3.png`（直した後）。
2. **着岸後に船が回り続ける件**（別のセッションが直した）
   - 原因：舵角保持の方式（RHold）のとき、`ReleaseRudder` が `OrderRudder` を中央に戻していなかった（着岸後も舵が左 33〜34°）。
   - 修正：`ShipAutopilotComponent.cpp` の `ReleaseRudder` を直し、着岸完了（DockStage 4）に入った最初の 1 回にも呼ぶ。確認：RUDDER 0° MIDSHIPS、針路は 2 分間 358° のまま。
3. **船内でジャンプすると後ろへ下がる件**（ユーザーの報告）
   - 原因：船は位置を直接動かすので足場の速度が 0。ジャンプの間、人が取り残される（17 kn で約 5.8 m）。
   - このブランチでも直した（空中の間と着地直後 1 Tick、船の移動分を運ぶ。17.4 kn で ±10 cm）。ただし `main` にも別の AI の修正（`475a464`・`7bea5c2`・`f929eaa`：着地のフレームまで運ぶ・外洋の 2 km の瞬間移動・Tick の順番を CharacterMovement に付ける）が入っていたので、**マージでは main の実装を残した**。マージ後のジャンプは実機で確かめ直す。
4. **燃料の警告と非常低速**（エディタ版 -game。開発用コマンド `Voyage.Fuel <％>` を足した）
   - `Voyage.Fuel 15.3` → 世界地図で ×1000 → 15% をまたいだ所で「注意：燃料残り 15% 以下（速度上限 79%）。寄港地に着岸すると満タン補給されます」。速度は 17.4 kn（22 kn の 79%）で頭打ち。左上の FUEL が赤。
   - `Voyage.Fuel 0.3` → ×1000 → 0% で「警告：燃料が 0% になりました。非常低速（46%）で航行します。最寄りの寄港地で補給してください」。速度は 10.1 kn（46%）。×1 に戻しても 10.1 kn のまま（BP の非常低速）。
   - 画像：`Saved/Shots/game/p17fuelA_*`（15%）、`p17fuelB_*`（0%）、`p17fuel14_*`。警告は `LogTemp: Voyage fuel: low/empty warning` としてログにも出す。
   - 注意：`Voyage.Skip` は燃料を減らさない（×1 の間は実際の速さで計算するため）。燃料を減らす試験は ×10 以上の早送りで行う。
5. **exe で外洋**（16:18 に Shipping を作り直した。全員の修正入り）
   - 手順：エディタ版 -game で `-ExecCmds="Voyage.Plan Yokohama Busan Shanghai,Voyage.Depart,Voyage.Skip 12,Voyage.Save"` → `Saved/SaveGames/Voyage.sav` を `%LOCALAPPDATA%\MyProject\Saved\SaveGames\` にコピー（元は無かった）→ exe の世界地図（O）に「保存した航海」が出る → R で再開 → O で閉じると外洋。
   - 確認：`[1/2] Yokohama → Busan 残り 465 海里`、雨の外洋、レーダー「30 km 11 隻」、W で全速 18 kn まで加速（快適度 100%）、世界地図の早送り、B の波面カメラ（船体の横）、V で船内（ラウンジ）を歩く・Space。歩くモードで 55〜60 fps（1920×1080）。
   - 画像：`Saved/Shots/game/p17exe_*.png`（一覧 `p17exe_sheetA.png`・`p17exe_sheetB.png`）。試験の後、exe 側の Voyage.sav は消して元に戻した。
   - **確かめられなかったこと**：Tab でレーダーを消す操作（PostMessage で送った Tab では切り替わらなかった。Slate のフォーカス移動に取られた可能性。実際のキーボードで試してもらう）。exe での着岸・航海完了（エディタ版でだけ確認）。
   - 気づいたこと：歩くモード（V）のときも、左下にレーダーが出たまま。
6. **資料**：README（「世界の航海の仕上げ（フェーズ17）」の節・Tab キー・フォルダ構成・既知の制限）、取扱説明書のローカル版（`Docs/` と `Packaged/Windows/取扱説明書.md`）と共有版（https://claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA ）に、寄港地・区間の評価・外洋の燃料・早送り・AI の船・レーダー（Tab）・外洋のタグボートを書いた。

**残っている問題・気づいたこと**：
- RATING 1/3（港のミッションの BP の評価。岸壁への接触 1 回などで決まる）と ★★★（航海の区間の評価）は別のもので、見た目が食い違う。手は付けていない。
- `-walkfps` で起動すると、fps の数字が上の行（「航海完了」など）に重なる（試験のときだけ）。
- 燃料 14% の試験の終わりに、W を押した後、自動操船「速度保持 0.0 kn」が入って半速後進になっていた。原因は調べていない（キー送りの影響かもしれない）。
- 前の「残っている問題」1〜3（下の節）はそのまま。

**変更したファイル（2026-12-03 に main へマージ済み）**：`Source/MyProject/VoyageSubsystem.h/.cpp`（`PendingFuelPct`・`Voyage.Fuel`）、`ShipVoyageComponent.h/.cpp`（燃料の開発用の適用・警告のログ・`DoneText`）、`ShipAutopilotComponent.cpp`、`ShipWalkComponent.*`、`README.md`、`Docs/WAVE_CREST_取扱説明書.md`、`Prompts/HANDOFF.md`、`Prompts/NEXT_AI_PROMPT.md`、`Prompts/Phase19_Casino.md`（新規、元は Phase18_Casino.md）。19a で、`InteriorTypes.h`・`RoomBuilder.cpp`・`ShipWalkComponent.cpp`、新規の `SourceArt/Tools/build_casino.py`・`SourceArt/Tools/phase19/`・`SourceArt/Casino/`・`Content/CruiseShip/Interior/Casino/`・`Content/CruiseShip/Interior/Themes/Casino/`・`DA_Theme_Casino`・`DA_RoomType_ShipCasino`。

### 2026-11-28 の Windows 実機確認の結果（フェーズ17）

- **済み**：
  - Blender の FBX（`SourceArt/Traffic/`）→ コマンドレットで `/Game/CruiseShip/Meshes/Traffic` に取り込み（3 船種＋マテリアル 12 個）。
  - C++ ビルド：最初は失敗。全ファイルがコミットされて Unity ビルドに入り、既存ファイルの無名名前空間の定数（`G`・`KnToMs`・`DataDir` など）がぶつかった。`MyProject.Build.cs` に `bUseUnity = false` を入れて成功。
  - Shipping パッケージ成功、exe 起動（港で 133 fps）。新しい世界地図（7 港の連続クリック案内）が出る。
  - エディタ版 -game：`Voyage.Plan Yokohama Busan Shanghai` → 外洋で `[1/2]` 表示、地図の番号 [1]〜[3]、区間の予想燃料。`Voyage.Skip 37.4`（到着の 15 km 手前）→ 入港 → `3`（航路追従）`4`（自動着岸）`9`（×8）で Busan に着岸 → 「区間 1/2 ★★★ … 航海倍率 ×1.78」→ 小計報酬・満タン補給 → 「航海 [2/2] Busan → Shanghai」で出港待ち、まで確認（`Saved/Shots/game/p17port3_*.png`）。
- **直したこと（同日、ユーザーの了承済み）**：
  1. **AI 船が来ない** → `UVoyageTrafficSubsystem` に「自船の航路の上の 11 隻」を足した（世界の 300 隻はそのまま）。航路の前後 ±28 km に置き、同航船（自船より遅い・右側 1.2〜4 km）と反航船（左側）。30 km より後ろに離れた船は前方 14〜28 km に出し直す。港の前後 6 km には出さない。航路の上なので陸に乗らない。確認：レーダー「30 km 11 隻」、昼の外洋で 3D の船が水平線に見える（`Saved/Shots/game/p17day_*`）。
  2. **レーダー** → 左端の速度パネルの上に移した。外洋（Stage OpenSea）でだけ描く（港・入港中は出ない）。
  3. **外洋のタグボート** → `UShipHarbourComponent::SetAtSea`。外洋では家（HomePos）で隠し、H でも呼べない。入港すると家に現れ、着岸の手伝いに来る。
  4. **早送りに入ると快適度が 12% に落ちる**（0 → 18 kn を一気に変えていた）→ `SkipAccelKnPerSec`（0.3 kn/秒）で徐々に上げる。快適度 91〜94% を保つ。
- **残っている問題**：
  1. `Voyage.Skip` で到着点を飛び越すと、船が港のスタート画面のまま止まる（Stage Off で State Arrived を拾わない）。コンソールの試験でだけ起きる。
  2. 区間評価の天気が「最大風 0 kn・波 0 m」になることがある：コンソールの Skip で天気を取る前に区間が進んだため（試験の都合）。
  3. AI 船は航路のすぐ横を走るので、自分で航路を大きく外れて操船すると、まわりに船がいなくなる。
- **未確認**（→ 燃料と航海完了は午後に確認済み。上の節）：燃料 15%／0% の警告と 46% 非常低速、最終港の「航海完了」、exe の世界地図のマウス操作（ユーザーに頼む）。
- 未コミット：`MyProject.Build.cs`、`wincap2.ps1`（Tab・Back・Delete キーを追加）、C++ の修正（`VoyageTrafficSubsystem.*`・`RadarWidget.*`・`ShipHarbourComponent.*`・`ShipVoyageComponent.*`・`ShipKeyGuideComponent.cpp`）、`SourceArt/Traffic/*.fbx`（LFS）、`Content/CruiseShip/Meshes/Traffic/`。

### 前の AI の書いた手順（参考）

フェーズ17（段階 1：世界の航海の仕上げ）の設計書・C++ 実装・Blender／UE スクリプト・Linux 単体／E2E テスト一式はブランチ `phase17-voyage-polish` 上で完了した（コミット・プッシュはユーザー指示待ち）。

**Windows 実機での未確認事項（1〜3 は 2026-11-28 に済み）**：
1. Blender で AI 船 3 船種の FBX を生成：`blender.exe -b --factory-startup --python SourceArt/Tools/build_traffic_ships.py`
2. UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Traffic` へ取り込み：`UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=SourceArt/Tools/phase17/p17_import_traffic_ships.py -unattended -nosplash -nop4`
3. UE 5.8（`Build.bat MyProjectEditor Win64 Development`）で C++ ビルドとリンクを確認。
4. エディタ版の `-game` およびパッケージ版 `MyProject.exe` で以下を通し確認（すべて未確認）：
   - 世界地図（`O`）のマウス操作（連続クリック最大 7 港、右クリック／BackSpace 戻し、ホイール・ドラッグ・Enter）と予想燃料表示・近隣 AI 船表示
   - 寄港地への入港 → 着岸 → 小計報酬支給（★・`VoyageRewardMul`）→ 自動満タン補給 → 次区間再出港 → 最終到着「航海完了」
   - 外洋の燃料消費（3 乗則・機関室連動・15%/0% 警告と 46% 非常低速）、早送り（×10 以上）中の 3D 船自動追従、外洋 AI 船 3D 表示・`Tab` の PPI レーダー HUD
5. 上記の実機確認後、`README.md`・`Docs/WAVE_CREST_取扱説明書.md`（共有版含む）へフェーズ 17 の操作を追記し、段階 2（港の見た目）へ進む前にユーザーへ相談する。

## 2. 現在の状態（できているもの）

| 分野 | 状態 | 主なファイル |
|---|---|---|
| FFT の海 | 動いている。3 枚の海（1000・180・32 m、256²）。CPU で長い波も計算し、船の揺れ・波面カメラ・タグに使う | `Source/OceanFFTShaders/*`, `Shaders/OceanFFT.usf`, `Source/MyProject/OceanFFTSubsystem.*`, `Prompts/Phase15_VFX.md` |
| 水のマテリアル | FFT の変位・法線・泡を `M_WaterWhitecap` に配線済み。細かい層は遠くで消す | `SourceArt/Tools/phase13/p20_water_fft.py`, `p20_water_fix.py`, `p20_water_params.py`, `p21_water_wpo_fade.py` |
| 航跡（軌跡に沿う） | 船を中心に 8 km 四方・1024² の泡のマップを 2 枚、交互に描く。描くたびに、前のマップを船の移動分（テクセル単位）ずらし、少し広げて薄くし（寿命は WakeLifeS＝70 秒）、船尾に泡の帯（半径 25 m）を足す。船が 2 km 以上飛んだら消す。計算の V 字は、旋回中は短くする | `SourceArt/Tools/phase13/p23_wake_rt.py`（RT・`M_WakeUpdate`・水への配線）、`SeaStateDirector.cpp`（UpdateWakeTrail） |
| 雲（天気ごと） | 完成（2D の形テクスチャはミップ 3 で読む。侵食は Cloud_Detail＝0.3）。`M_CloudsWeather`（Volume、Used with Volumetric Cloud）を `MI_Clouds` の親にした。雲の層は 1.2〜12.2 km。快晴は積雲、曇りは雲が増え、雨・雪・嵐は一面の雲。積乱雲（〜11.5 km と金床）は StormClouds が 0.4 を超えたときだけ出る。多重散乱と Conservative Density（空の場所を飛ばす）を使うので、雲の負荷はほぼ 0（-game で雲なし 134 fps に対し 121〜125 fps） | `SourceArt/Tools/phase13/p22_clouds.py`（作り直して差し替える）、`p22_revert.py`（エンジンの雲に戻す）、`p22_dumpweather.py`（DA_Weather_* の値を出す） |
| 船の細部 | `SM_CruiseShip_Detail`（約 13 万面、コリジョンなし）。中身はバルコニー 781、舷窓 620、手すり、デッキチェア 360、レドーム、アンテナ、排気管、錨。実行時に ShipBody へ付く | `SourceArt/Tools/build_ship_detail.py`, `phase13/p21_ship_detail_import.py`, `ShipKeyGuideComponent.cpp`（AttachShipDetail） |
| タグボート・横移動 | 完成（`Prompts/Phase14_HarbourTugs.md`）。H でタグ、←→ で横移動。外洋では非表示・呼出し不可 | `ShipHarbourComponent.*`, `SourceArt/Tools/build_tug.py` |
| 波面カメラ | B キーで、船首の斜め前 → 船尾の斜め後ろ → 船体のすぐ横 → 元のカメラ | `ShipWaveCamComponent.*` |
| 内装 | 完成（`Prompts/Phase12c_InteriorRealism.md`） | `SourceArt/Tools/build_interior.py` |
| 動画 | `Movies/WaveCrest_Sailing.mp4`（1080p）と `_720p.mp4` | `SourceArt/Tools/session_tools/rec.ps1` |
| 残りの VFX（段階 3） | **`main` プッシュ済み（Windows 実機未確認）**。船首 5 点での突っ込み量計測（`ShipWaveMotionComponent`）、地平線下の太陽フェード（`SeaStateDirector`）。嵐の船首水塊の撮影・微調整は Windows 実機待ち | `Source/MyProject/ShipWaveMotionComponent.*`, `Source/MyProject/SeaStateDirector.*` |
| 世界の航海（フェーズ16） | 完成。O で世界地図、実在の約 250 港、航路網の最短経路、×1000 までの早送り、Open-Meteo の実際の天気、外洋への切り替えと入港、自動セーブと R での再開 | `Source/MyProject/VoyageSubsystem.*`, `VoyageWeatherSubsystem.*`, `ShipVoyageComponent.*`, `WorldMapWidget.*`, `SourceArt/Tools/phase16/`, `Content/CruiseShip/World/` |
| 世界の航海の仕上げ（フェーズ17） | **`main` プッシュ済み（`d1ff6f0`）**。最大 7 港寄港地、区間評価と寄港地ごとの小計報酬、外洋 3 乗則燃料＆自動補給、早送り 3D 追従、外洋 AI 船（世界 300 隻＋航路近隣 11 隻・30 km 圏内最大 12 隻 3D 表示・3 船種）・`Tab` PPI レーダー HUD・世界地図 AI 船表示・`Voyage.Skip` 到着飛び越し修正・README／取扱説明書更新済み | `Prompts/Phase17_VoyagePolish.md`, `Source/MyProject/VoyageMath.h`, `VoyageTrafficMath.h`, `VoyageTrafficSubsystem.*`, `AIShipActor.*`, `ShipTrafficComponent.*`, `RadarWidget.*`, `RoutePlanner.cpp`, `ShipAutopilotComponent.cpp`, `SourceArt/Tools/build_traffic_ships.py`, `SourceArt/Tools/phase17/` |
| 港の見た目（フェーズ18・段階 2） | **`main` プッシュ済み（Windows ビルド／取り込み未確認）**。`L_Harbor` 内で実行時に 5 種類の架空港（国際ハブ・南国リゾート・北欧フィヨルド・地中海丘陵・工業海峡）へ動的切替、港ごとのアプローチ（3 ゲート・左舷／右舷着岸・180° 逆向き進入）を同期、README／取扱説明書更新済み | `Prompts/Phase18_HarbourVariety.md`, `Source/MyProject/HarbourVarietyMath.h`, `HarbourSceneryActor.*`, `HarbourVarietyComponent.*`, `SourceArt/Tools/build_harbour_styles.py`, `SourceArt/Tools/phase18/` |
| 船内のカジノ（フェーズ19a） | **見た目だけ（遊べない）。2026-11-28 にエディタ版 -game で確認、2026-12-03 に main へマージ**。7 甲板の船尾側（24 m × 28 m）。スロット 48 台・ブラックジャック・ルーレット（回るローターは別メッシュ）・カリビアンスタッド・バカラ・両替所・バー。`URoomTypeData::Fixed` で決めた位置に置く。次は 19b（スロットとチップ） | `Prompts/Phase19_Casino.md`, `SourceArt/Tools/build_casino.py`, `SourceArt/Tools/phase19/p19_import_casino.py`, `Content/CruiseShip/Interior/Casino/`, `InteriorTypes.h`, `RoomBuilder.cpp`, `ShipWalkComponent.cpp` |
| exe | `Packaged/Windows/MyProject.exe`。最後のパッケージは 2026-11-28 19:57（main の港の見た目・VFX の作業のあと）。カジノとマージ後の修正（航海完了の表示・着岸後の舵）は入っていないので、作り直しが要る | — |

実行時に船へ付くコンポーネント（BP を変えずに `ShipKeyGuideComponent` が付ける）：

- `ShipWaveCamComponent`（B）
- `ShipHarbourComponent`（H・←→）
- `ShipVoyageComponent`（世界の航海：港 → 外洋 → 入港・寄港。O の世界地図は `ShipKeyGuideComponent` が開く）
- `ShipTrafficComponent`（外洋 AI 船 3D プール。`Tab` の PPI レーダー `URadarWidget` も `ShipKeyGuideComponent` が生成・切替）
- 細部のメッシュ（ShipDetail）

GameInstance のサブシステム（レベルを変えても残る）：`UVoyageSubsystem`（航路・寄港地・位置・早送り・セーブ）、`UVoyageWeatherSubsystem`（Open-Meteo）、`UVoyageTrafficSubsystem`（外洋 AI 船 300 隻シミュレーション）。

## 3. 作業の手順（ここが一番大事）

### ビルドとパッケージ

1. エディタを閉じる。
   - `powershell (Get-Process UnrealEditor).CloseMainWindow()`
   - 残ったら Stop-Process。CrashReportClientEditor も止める（DLL をつかんでビルドが失敗する）。
2. エディタのモジュールをビルドする：
   ```
   "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" MyProjectEditor Win64 Development "-Project=C:\UnrealProjects\MyProject\MyProject.uproject" -WaitMutex
   ```
3. パッケージする（UPROPERTY を足したら、先に 2. をやる）：
   ```
   RunUAT.bat BuildCookRun -project=...\MyProject.uproject -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory=C:\UnrealProjects\MyProject\Packaged -utf8output -unattended
   ```
   - ゲームの exe を動かしたままだと失敗する。
4. エディタを起動するときは PowerShell の Start-Process を使う。
   - Git Bash だと `/Game/...` の引数が `C:/Program Files/Git/Game/...` に化ける。

### アセットの編集（エディタを閉じたまま。いちばん確実）

- Unreal Python のコマンドレット：
  ```
  UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<file.py> -unattended -nosplash -nop4
  ```
- 例はすべて `SourceArt/Tools/phase13/p16_*.py`〜`p22_*.py`。
  - 既存アセットの上書きインポート（MCP では上書きできない）
  - マテリアルのノード作成・配線（MaterialEditingLibrary）
  - MI のパラメータ
  - マップ上のアクタの値を変えて保存
- マテリアルのエラーは、コマンドレットのログより、パッケージのログ（`Failed to compile Material`）や起動ログの方に出る。

### MCP（エディタを開いているとき）

- 補助スクリプト一式は `SourceArt/Tools/session_tools/`。パスはこのフォルダに書き換え済み。
  - `sh ue.sh call <toolset> <tool> '<json>'`
  - `sh runlib.sh x.py`（`run()` を ProgrammaticToolset で実行。dsllib.py が先頭に付く）
  - `pietest.py start/stop`、`p13pie.py watch/shot`、`p15w.py`（歩行テスト）
  - Python から MCP を呼ぶ：`from uelib import call`、`call(toolset, tool, args)`。結果は returnValue で、失敗すると例外になる。
    - 実行：`MSYS_NO_PATHCONV=1 uv run --no-project -q python x.py`
    - `MSYS_NO_PATHCONV=1` を付けないと、Git Bash が `/Game/...` を `C:/Program Files/Git/Game/...` に変えてしまう。
  - Niagara：
    - ツールセットは `NiagaraToolsets.NiagaraToolset_System`。
    - 中身を見る：`nsdump.py <system> <emitter>...`
    - 保存：`editor_toolset.toolsets.asset.AssetTools` の `save_assets`
    - 新しいエミッタは `AddEmitter` で追加する。テンプレートは `/Niagara/DefaultAssets/Templates/Emitters/Fountain.Fountain`。
- 注意：
  - PIE 中に MCP で船のプロパティを書くと、BP のコンストラクションスクリプトが走り直して Wx が None になる（テストの副作用で、ゲームのバグではない）。
  - メッセージログの窓が前に出ると PIE の画面を隠す。そのため確認は exe でやる。

### exe でのテスト（フォーカスを奪わない・画面全体を撮らない）

- `powershell -File SourceArt/Tools/session_tools/wincap2.ps1 -Out x.png -Keys "F1,B,W:1500"`
  - ゲームのウィンドウにキーを送り、PrintWindow で撮る。`:ms` は押し続ける時間。
- キーを続けて送ると 2 つ目が落ちる。0.5 秒以上あける。
- 動画：`rec.ps1 -Dir <dir> -Plan "1:Space;4:3;24:B;END:70"` で約 40 fps の JPEG を撮り、ffmpeg（choco 版）で MP4 にする。
- `MyProject.exe -walkfps` で起動すると、fps を表示する（歩行中は下の行、航海中は上のお知らせ行）。
- 天気は港で Y を押して切り替える。順番は 快晴 → 曇り → 雨 → 霧 → 嵐 → 雪 → 変わる天気。
- 時刻は T で 夕方 → 夜 → 昼。ゲームを終えても天気と時刻は保存される。

### パッケージせずに見た目を試す（エディタの -game）

- `powershell -File SourceArt/Tools/session_tools/gametest.ps1 -Tag v1 -Shots "T,T|Y|Y" [-Exec "r.VolumetricCloud 0"]`
  - エディタ版を `-game -walkfps` で起動し、75 秒待つ。
  - `|` で区切ったキーの組ごとに、送ってから 10 秒後にゲームのウィンドウだけを撮る。
  - 撮った画像は `Saved/Shots/game/<Tag>_<n>.png`。
  - 終わったらゲームを止める。止め方が強制終了なので、天気は保存されないことがある。
- アセットをコマンドレットで変えたら、そのまま試せる。パッケージ（数分）が要らないので、見た目の調整はこちらでやる。
- **F1 は押さない**（エディタ版ではワイヤーフレーム表示になる）。最初の Y は効かないことがある。
- `-Exec` で CVar を渡して切り分けに使う（例：`r.Fog 0,r.VolumetricFog 0` で嵐の雲の形を見る）。
- `wincap2.ps1 -Proc UnrealEditor` でエディタ版も撮れる。最小化されていたら、フォーカスを奪わずに元に戻してから撮る。
- 一覧画像にまとめる：`ffmpeg -start_number 1 -i v1_%d.png -vf "scale=800:450,tile=2x3" -frames:v 1 sheet.png`

### Blender

- 起動：`D:\software\steamapps\common\Blender\blender.exe -b <blend> --python <script> -- args`（Blender 5.3）。
- 座標：Blender (x, y, z) m → Unreal (x, −y, z) × 100 cm。
- FBX の書き出しは、どのスクリプトも同じ設定（axis_forward −Z, axis_up Y, FBX_SCALE_NONE）。
- 船の元データは `SourceArt/CruiseShip.blend`。手作業で作ったもので、生成スクリプトはない。細部は `build_ship_detail.py` が、レイキャストで船体の上に置く。

## 4. よくある落とし穴

- 日本語を含む C++ ファイルは UTF-8 BOM 付きで保存する（Python で `utf-8-sig`）。BOM が無いと、日本語の文字列が化ける。
- RDG でレンダーターゲットのアセットに UAV で直接書くとクラッシュする。自前のテクスチャに書いてから AddCopyTexturePass で写す。
- テクスチャサンプルの ComponentMask でアルファを使うときは、出力を "RGBA" にする（"" は RGB しかない）。
- ボリュームテクスチャのサンプラーは Color 型にする（LinearColor だとコンパイルエラー）。
- Water プラグインの `GetWaveAttenuationFactor` と `OnWavesDataUpdated` は protected。減衰の式は `1 − exp(−水深/(TargetWaveMaskDepth/2))` で、自分で計算している。
- 天候アセット WW_* の HeightScale（嵐は ×2.6）は、昔のゲルストナー波用のかさ上げ。FFT では 0.7〜1.15 に抑えている。
- 実行時にパス文字列で読み込むアセットは、DefaultGame.ini の DirectoriesToAlwaysCook に入れる（Tug・Meshes・Ocean など）。
- 自作の雲マテリアルには、使用フラグ `used_with_volumetric_cloud` が必須。
  - 無いと雲のシェーダーが作られない。その場合、最初のフレームで `GetMaterialDomain() == MD_Volume` の assert が出て落ちる。
  - コマンドレットでのコンパイルは通ってしまうので、気づきにくい。
- 雲のマテリアルについて：
  - 雲のシェーダーはテクスチャのミップ 0 を強制する。細かいノイズは遠くでチラつくので、MipLevel を指定し、ノイズの大きさも km 単位にする。
  - Extinction が強すぎると、1 ステップで光がほぼ遮られる。その結果、雲が点々（市松）に見える。いまは CloudDensity × 4。
  - VolumetricAdvancedMaterialOutput の Conservative Density をつなぐと、空の場所を飛ばせて雲の負荷がほぼ無くなる。多重散乱も、このノードで有効にする。

- Niagara の InitializeParticle の Lifetime を Random（Min／Max）にすると、実行時に寿命が壊れることがあった（−5 万〜＋1 万秒）。寿命は Direct Set にする。粒の数がおかしいときは `fx.Niagara.Debug.Hud Enabled=1 OverviewEnabled=1 OverviewMode=0` で確かめる。
- エディタ版の `-game` では F1 がワイヤーフレーム表示になる。撮影のときに F1 を送らない（exe では操作ガイドの開閉）。
- Shipping の exe ではコンソールコマンド（`Voyage.*` など）が使えない。航海の動きは、エディタ版の `-game` の `-ExecCmds` で試す。
- 世界の航海の外洋では、船を時々戻す（2 km）。そのとき `UVoyageSubsystem::ShiftOrigin` で FFT・雲・航跡の基準点を一緒にずらす。ワールドの位置を使う新しい仕組みを足したら、これも一緒にずらすこと。
- 外洋では、レベルの StaticMeshActor をすべて隠す（港の陸・岸壁など）。新しい静的な物をレベルに置くと、外洋で消える。

## 5. 関連する資料

- 全体のプロンプト：`Prompts/CruiseShipGame_Prompt.md`
- フェーズの設計：
  - Phase7_EngineParts
  - Phase8_Weather
  - Phase9_Realism
  - Phase10_Route
  - Phase11_Autopilot
  - Phase12 / 12b / 12c
  - Phase13_Realism
  - Phase14_HarbourTugs
  - Phase15_VFX
  - Phase16_RealVoyage（世界の航海）
- 次の作業計画（別の AI への引き継ぎプロンプト）：`Prompts/NEXT_AI_PROMPT.md`
- 取扱説明書：`Docs/WAVE_CREST_取扱説明書.md`（共有版：https://claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA ）
- 作業のコツ：`Prompts/AI_TIPS.md`（Claude のメモリ `~/.claude/projects/C--UnrealProjects-MyProject/memory/` の内容を、どの AI でも読めるように写したもの）
- ほかの AI 向けのルール：リポジトリ直下の `AGENTS.md`（Google Antigravity などが自動で読み込む）

## 6. 終わった作業の記録（フェーズ15 の VFX、2026-11-27）

細かい値や原因の記録。フェーズ16 の記録は `Prompts/Phase16_RealVoyage.md` の 8〜14 章。


1. **しぶき・航跡**（ほぼ完了）。設計は `Prompts/Phase15_VFX.md` の 2 章。
   - **済み（2026-11-27）：**
     - 航跡が実際の軌跡に沿って曲がる。船を中心にした泡のマップ（`RT_WakeA` と `RT_WakeB`、8 km 四方）を `M_WakeUpdate` で毎フレーム描き、水のマテリアルが `Wake Map` として読む。
     - 計算で描く V 字・中央の流れ（直進が前提）は、回頭の速さに合わせて短くした（向きが 20° 変わるまでの長さ、150〜900 m）。
     - 嵐の海面の角ばった白い多角形を消した。原因は、頂点の高さで出す昔の白波（Whitecap Amount）。FFT が動いているときは 0 にした。
     - 船首のしぶきを 3 層にした（`NS_BowSpray`）。作り直しは `session_tools/p24_bowspray.py`（エディタを開いて MCP で実行）。
       - Fountain：水塊。User.Plunge × 260 ＋ Intensity × 12
       - Spray：細かい水滴。速さの向きに伸ばす。Intensity × 300 ＋ Plunge × 900
       - Mist：大きく薄い霧。Intensity × 3 ＋ Plunge × 60
       - `ShipWaveMotionComponent` が `User.Plunge` を渡す。船首が波頭に突っ込むと、すぐ上がって約 1 秒で下がる。突っ込んでいく途中は強め。
     - しぶき用のマテリアル `M_SprayParticle` を作った（`phase13/p24_spray_mat.py`、割り当ては `session_tools/p24_spray_assign.py`）。
       - 光を受ける半透明で、ライティングは Surface Per Pixel。Volumetric にすると、カメラから遠い粒が暗くて見えない。
       - 粒ごとの 3D ノイズで縁をちぎり、水面の近くでは DepthFade で消す。
       - 作り直すときはアセットを消さずに、中のノードだけ作り直す。消すと Niagara からの参照が外れる。
     - 風のしぶき（`NS_StormSpray`）を作り直した（`session_tools/p24_stormspray.py`）。
       - Spray：3〜9 m の泡の幕
       - Fountain：細かい筋
       - `ASeaStateDirector` の 8 つのパッチは、生まれ直すとき、候補 6 か所のうち FFT の折れ込み（`UOceanFFTSubsystem::Folding` ＝ 1 − ヤコビアン）が一番大きい所を選ぶ。強さは「折れ込み × 3 ＋ 0.35」。
     - 確認：
       - 嵐の夕方、波面カメラで風のしぶきが見えた。
       - 凪の船首のしぶきは小さく、遠くからはほとんど見えない（大型船としては自然）。
     - VFX のテクスチャを Blender（numpy）で作った：`SourceArt/Tools/build_vfx_textures.py` → `SourceArt/Textures/VFX/`
       - `T_SprayFlipbook`：4×4 コマ。0〜7 は泡の塊（縁がちぎれ、筋がある）、8〜15 は水滴と短い筋。`M_SprayParticle` が粒ごとにランダムに 1 コマ選ぶ。
       - `T_RainRipple_N`：雨の波紋の法線フリップブック。16 コマ ＝ 1 秒で、1 コマが 2 m 四方。1 枚に約 90 個の輪（〜25 cm）。
     - 取り込みと配線は `phase13/p25_vfx_textures.py`。
       - `M_SprayParticle` を作り直す。
       - `M_WaterWhitecap` の Normal に「波紋 × Rain Ripples × カメラから 60 m 以内」を足す。
     - `ASeaStateDirector` が天候マネージャーの `CRain` を読んで、`Rain Ripples` に `CRain × RainRipples（3）` を渡す。雨で 1.8。
       - 近くの水面が細かくざらつく。一つずつの輪は、波面カメラでもほぼ見えない。現実の雨の海に近い。
   - **残り：**
     - 嵐で船首が突っ込んだときの水塊は、まだはっきり撮れていない。
     - 船首の 5 点で測る突っ込み量は未実装。いまは船首の 1 点だけ。
     - テスト中に、ゲームが徒歩モードやワイヤーフレームで始まることがあった。ゲームのウィンドウが前に出て、ほかのキー入力が入ったためとみられる。撮り直せば直る。
2. **空と光の仕上げ**（ほぼ完了）（`Phase15_VFX.md` の 3 章）
   - **済み（2026-11-27）：** `ASeaStateDirector::UpdateSky`（C++）が毎フレーム、天候マネージャーの CCloud・CFog・CRain・CFogCol と、太陽の高さを読む。
     - 夜：Night は 0〜1。太陽が地平線の上 2° で 0、下 10° で 1 になる。
       - 月：実行時に 2 つ目の指向性ライトを出す。大気の光源 1 番なので、円盤と月明かりの空も描かれる。
         - 太陽の反対側、高さ 35°。明るさは MoonLux（0.8 lux）× Night × 晴れ具合。
         - 主光源の優先度は、太陽 1・月 0。こうしないと「複数の指向性ライト」の警告が毎フレーム出る。
       - 星：カメラのまわりに 50 km の球を出し、`M_NightStars` を貼る。
         - マスク付きの不透明（星の画素だけ）なので、雲が星の手前に重なる。加算の半透明だと、星が雲の上に出てしまう。
         - 星のテクスチャは `build_vfx_textures.py --stars` で作る（4096×2048 の正距円筒図法、約 9000 個と天の川）。
         - アセット・マテリアルは `phase13/p26_night.py`。置き場所は `/Game/CruiseShip/Sky`（DirectoriesToAlwaysCook に追加済み）。
       - 露出：夜は PPV の下限を 6.5 → −2 EV に下げ、露出補正を −1.5 する。
       - 霧の色：BP の霧の色は時刻で変わらない。そのままだと、夜に露出を下げたとき霧が光って見える。夜は ×0.03 にする。
     - 大気：曇り・霧で Mie 散乱を最大 ×(1＋5×もや)、Rayleigh を最大 ×0.5 にする（灰色っぽく霞む）。
     - ボリューメトリックフォグ：雨・霧・厚い曇りのときだけ点ける。Extinction は ×1〜2.5。fps への影響はほぼなし（約 120 fps）。
     - 雲のざらつきを直した：原因は、雲の形を決める 2D テクスチャ（T_CloudPattern と T_CloudMask）。雲のシェーダーはミップ 0 で読むので、細かい模様がそのまま出ていた。ミップ 3 で読むようにした（`p22_clouds.py` の COV_MIP）。
       - 侵食の強さは `Cloud_Detail` パラメータにした。MI_Clouds の値は 0.3。値を変えるのは `p26_cloud_param.py`（環境変数 `CLOUD_PARAM=名前=値`）。
     - 稲妻（済み）：BP の閃光（`Flash`：落雷で 1 になり、毎秒 4 ずつ減る）が立ち上がったとき、カメラから 3〜14 km・高さ 2〜6 km の点を選ぶ。そこを中心に、雲（`M_CloudsWeather`）の `LightningFlash`・`LightningPos` を約 0.7 秒、3 回瞬かせる（幅 1.6 km の光、雲の濃さに比例）。
       - BP は閃光のたびに、太陽に FlashLux、空の光に ＋2 を足す。夜は露出が上がっているので、これで画面全体が真っ白になっていた。
       - C++ が BP より後で太陽と空の光を設定し直し、夜は閃光を ×0.12 にしている。
   - **残り：**
     - 曇り・雨・嵐の夜はかなり暗い（船の明かりだけが見える）。暗すぎるという意見が出たら、MoonLux か NightExposureBias で調整する。
     - 夕方から夜になりかけのころは、地平線の上がオレンジのまま残る。BP の太陽の動きによるもの。
3. **嵐で fps が下がる件**（済み・2026-11-27）
   - 原因：雨（`NS_Rain` の Fall）の粒の寿命が壊れていた。InitializeParticle の Random（0.9〜1.3）が、実行時には −5 万〜＋1 万秒になっていた。
     - 寿命がマイナスの粒はすぐ消えるので、追従カメラでは雨がほとんど見えなかった（約 30 個）。
     - 寿命が数百〜数万秒の粒は消えずに落ち続け、上からのカメラでは 15 万個（CPU で約 10 ms）にたまっていた。
   - 修正：Fall の寿命を Direct Set（雨 1.1 秒・雪 5 秒）にした（`session_tools/p27_fix_lifetime.py`）。
     - 雨は約 3300 個で一定になった。嵐の上からのカメラは、エディタ版で 63〜70 → 113 fps、Shipping の exe で約 40 → 144 fps になった。雨の筋も見えるようになった。
   - 調べ方：`fx.Niagara.Debug.Hud Enabled=1 OverviewEnabled=1 OverviewMode=0` でシステムごとの粒の数を出す。
     - 粒の年齢や寿命は、C++ で `GetSystemInstanceController()->GetSystemInstance_Unsafe()->GetEmitters()` から `GetParticleData()` を読んで調べた（調査用のコードは消してある）。
     - ほかのエミッタ（船首・風のしぶき、航跡、煙）の寿命は正常だった。
4. **VFX の資料を更新**（済み・2026-11-27）：Phase15_VFX.md（2.1・3.1・3.2・5.1 を追加）、README（「VFX：海・しぶき・空」とフォルダ構成）、取扱説明書（ローカル版と共有版の両方。「空と海の見え方」を追加）。
5. **世界の航海（フェーズ16）**（済み・2026-11-27）。設計と結果は `Prompts/Phase16_RealVoyage.md`（8 章：決まったこと、9〜13 章：16a〜16e の結果、14 章：16f）。
   - 遊び方は README の「世界の航海（フェーズ16）」と、取扱説明書の同名の章（ローカル版・共有版）。
