# 引き継ぎ書（別のセッションで作業を続けるために）

最終更新：2026-11-28（フェーズ17 を `main` `d1ff6f0` にプッシュ済み。続けて段階 2「フェーズ18：港の見た目 5 種類」と段階 3「残りの VFX：船首 5 点突っ込み・夕方→夜の太陽フェード」を C++・Blender／UE スクリプト・Linux テストまで実装完了。次は Windows 実機でのビルド・取り込み・確認）。WAVE CREST / 波頭（UE 5.8 ＋ Blender の客船ゲーム）。

この文書だけで、新しいセッションが作業を続けられるように書いています。各フェーズの詳しい設計は `Prompts/Phase*.md` にあります。

---

リポジトリ：GitHub の非公開リポジトリ `kakusan0/wave-crest`（main、Git LFS）。コミットとプッシュはユーザーに言われたときだけ。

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
4. 共有版の取扱説明書（`claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA`）へフェーズ 17・18 の変更を反映（ローカルの `README.md`・`Docs/WAVE_CREST_取扱説明書.md` は反映済み）。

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
| exe | `Packaged/Windows/MyProject.exe`。2026-11-28 版（`e4ebe88` 時点。フェーズ18・段階 3・`Voyage.Skip` 修正分は再パッケージ待ち） | — |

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
- メモリ：`~/.claude/projects/C--UnrealProjects-MyProject/memory/`（ビルドや MCP のコツ）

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
