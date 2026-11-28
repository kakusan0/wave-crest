# フェーズ17 設計案：世界の航海の仕上げ（寄港地・評価報酬・外洋燃料・早送り3D追従・外洋AI船とレーダー）

2026-11-27 作成。フェーズ 16（`Prompts/Phase16_RealVoyage.md`）の 13〜14 章で残っていた 5 項目を仕上げるフェーズ。作業ブランチは `phase17-voyage-polish`（コミット・プッシュはユーザー指示まで行わない）。

---

## 1. いまのゲーム（フェーズ16）との違い

| 項目 | フェーズ16 まで | フェーズ17（今回） |
|---|---|---|
| 寄港地 | 出発港 → 到着港の 2 港（1 区間）のみ | 出発＋寄港最大 5 港＋到着の **最大 7 港（6 区間）**。世界地図で連続クリックして組む。寄港地では入港・着岸して小計報酬を受け取り、自動で満タン補給して次区間へ再出港 |
| 評価と報酬 | 港ゲーム用の固定ロジック（★1〜3・`VoyageRewardMul` は外洋の距離や天候を反映しない） | **距離・ETA との差・いちばん厳しかった天気・乗客の快適度** を区間ごとに集計し、`ARoutePlanner::FinishVoyage()` 経由で既存 BP の報酬計算（★1〜3・`VoyageRewardMul`）と二重計上なく連携。**寄港地ごとに小計を支給** |
| 外洋の燃料 | 外洋では減らず出港時の値を保持 | **距離と速さの 3 乗則**（機関室アップグレード `FuelUsePerMin` 連動、18 kn 巡航で満タン約 9,000 海里＝8,000〜10,000 海里相当）で消費。寄港地着岸で **自動満タン補給**。0% でも既存 BP の **46% 非常低速** で航行継続可能 |
| 早送り中の 3D の船 | ×10 以上でも 3D の船は ×1 のまま向きや速さが航路とずれる | ×10 以上（Skip モード）の間、3D の船を自動で航路の針路 `HeadingDeg` へ滑らかに向け、一定巡航速力で進行（`ShipAutopilotComponent` との干渉を回避） |
| 外洋の他の船 | 外洋に他船はいない | 世界の航路網全体で **約 300 隻** を軽量シミュレーションし、自船周囲 **30 km 圏内に最大 10〜12 隻** を 3D 表示。架空・ロゴなしの **3 船種** を Blender スクリプトで生成。表示切替できる **簡易 PPI レーダー HUD** を新設し、世界地図（`O`）にも近隣の他船を表示 |

---

## 2. 決まったこと（2026-11-27、ユーザーの回答）

1. **全体範囲**：5 項目すべて進める（①寄港地、②評価と報酬、③外洋の燃料、④早送り中の 3D の船、⑤外洋の AI 船とレーダー）。
2. **外洋の燃料（案 A）**：距離と速さの 3 乗則・機関室アップグレード連動で消費。巡航 18 kn で満タン約 8,000〜10,000 海里相当（既定 9,000 海里）。寄港地に着岸すると自動で満タン補給。0% でも非常低速 46% で航行可。
3. **外洋の AI 船・数と密度（案 C：にぎやか）**：世界の航路網全体で約 300 隻を軽量シミュレーション、自船の周囲 30 km 圏内に最大 10〜12 隻を 3D 表示。
4. **外洋の AI 船・見た目とレーダー（案 A）**：架空デザイン・ロゴなしの 3 船種を Blender スクリプトで生成（①大型コンテナ船 約 220 m、②バルカー／タンカー 約 180 m、③中型客船 約 170 m）＋ 表示切替できる簡易 PPI レーダー HUD を C++ で新設＆世界地図 `O` にも近隣の他船を表示。
5. **寄港地と報酬支給のタイミング（案 B）**：出発＋寄港最大 5 港＋到着の計 7 港まで。**寄港地ごとに小計を支給**する方式。

---

## 3. アーキテクチャ方針

- **BP 無編集（Zero-BP-Edit）の維持**：新機能はすべて既存の C++ モジュール `Source/MyProject/` に実装し、`UShipKeyGuideComponent` が実行時に `BP_CruiseShip` へコンポーネントを装着する。BP のプロパティ（`Fuel`, `FuelUsePerMin`, `Comfort`, `VoyageRewardMul`, `MissionState`, `Rewarded`, `RewardDue`, `InWorkshop`, `NextGate`, `OrderL/R`, `RudderInput`, `CurrentSpeed` など）は UE リフレクション経由で読み書きする。
- **UE 非依存の純粋 C++ 計算層の分離（Linux VM 単体テスト可能）**：
  - `Source/MyProject/VoyageMath.h`（`namespace VoyageMath`）：最大寄港数・区間評価と報酬倍率（`EvaluateLeg`）・外洋燃料消費（`ComputeOpenSeaFuelBurnPct`, `EstimateLegFuelPct`）・早送り針路追従（`ComputeSkipYawDeg`, `ShortestAngleDeltaDeg`）。
  - `Source/MyProject/VoyageTrafficMath.h`（`namespace VoyageTrafficMath`）：300 隻の航路網シミュレーション、自船 `(Lon, Lat)` 基準の局所接平面 `(dNorth, dEast)` 投影、CPA/TCPA 計算、視程・太陽高度による見張り視認距離。
- **サブシステム・コンポーネント構成**：
  - `UVoyageSubsystem`：最大 7 港（6 区間）の行程管理、区間テレメトリ、外洋燃料のセーブ永続化、航路網グラフの読取専用 API（`UVoyageTrafficSubsystem` が参照）。
  - `UVoyageWeatherSubsystem`：区間切替を識別する `FString RouteKey` で天候キャッシュを再取得。
  - `UVoyageTrafficSubsystem`：航路網上の約 300 隻を進行させ、自船周囲 30 km 圏内の最大 12 隻を返す。
  - `UShipVoyageComponent` + `UShipHarbourComponent`：寄港地での入港・着岸・小計報酬受領・自動満タン補給・次区間への再出港（`EVoyageStage::PortCall`、`ResetForNextLeg()`）、外洋燃料消費、早送り 3D 船追従。
  - `ARoutePlanner::FinishVoyage()`：`BP_CruiseShip::GrantReward()` から同期呼び出しされる既存フックを使い、区間評価の報酬倍率を二重計上なく流し込む。
  - `UShipTrafficComponent` + `AAIShipActor` + `URadarWidget`：外洋の 3D AI 船プール（自船 `(Lon, Lat)` 基準で配置するため 2 km 原点シフトに不変、かつ `ShowHarbour(false)` の非表示対象外）と切替式 PPI レーダー HUD。
- **アセット生成パイプライン（Blender + UE 5.8 コマンドレット）**：
  - `SourceArt/Tools/build_traffic_ships.py`：Blender `bmesh` で架空・ロゴなしの 3 船種を生成し FBX 出力（喫水線・船体中央原点、船首 `+X`）。Fab は使わない。
  - `SourceArt/Tools/phase17/p17_import_traffic_ships.py`：UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Traffic/`（既存のクック対象 `/Game/CruiseShip/Meshes` 配下）へ取り込む。

---

## 4. 各機能の詳細設計

### 4.1 寄港地（最大 7 港マルチレグ航海）
- **行程データ（`UVoyageSubsystem`）**：
  - `ItineraryPorts`（2〜7 港の ID 列）、`Legs`（`FVoyageRoute` の配列、長さ `ItineraryPorts.Num() - 1`）、`CurrentLeg`（現在区間 0 始まり）。
  - `PlanItinerary` / `SetItinerary` / `HasNextLeg` / `AdvanceToNextLeg` / `TotalItineraryKm` / `ItineraryRemainingKm` を追加。既存の `SetVoyage(From, To)` は 2 港の `SetItinerary({From, To})` ラッパーとして後方互換を維持。
  - `UVoyageSaveGame` に `ItineraryPorts`, `CurrentLeg`, `SavedFuelPct` と区間テレメトリを追加。旧 2 港セーブのロード時は `FromPort`/`ToPort` から復元する後方互換を維持。
- **天候キャッシュ（`UVoyageWeatherSubsystem`）**：
  - `RouteKey` を `int32` から `FString`（`CurrentLeg:FromPort:ToPort:ItineraryPorts.Num()`）へ変更し、往復や同一区間の再航海でも確実に再取得する。航海中でないときはリセットする。
- **世界地図（`UWorldMapWidget`）**：
  - 左クリックで出発 → 寄港地（最大 5 港）→ 到着の順に最大 7 港まで追加（連続同一港は無視、周回 A→B→A は許可、到達不能な港はロールバックして通知）。
  - 右クリック / `BackSpace` で末尾 1 港を戻し、`Shift+右クリック` / `Delete` で全解除。
  - 完了区間（白）・現在区間（朱色＋航行済み白）・予定区間（薄橙）を描き分け、各選択港に `[1]`〜`[7]` の番号バッジを表示。
  - `Enter` / `Space` で `SetItinerary` を確定。既存の `R`・`1〜4`・`O`/`Esc`・`Home`・ホイール拡大・ドラッグ移動は維持。
- **寄港地での入港・着岸・再出港（`UShipVoyageComponent` / `UShipHarbourComponent`）**：
  - `UShipHarbourComponent::ResetForNextLeg()` で `bArrivalDone`, `bDepartureDone`, `DockedTimer`, `LastMission` とタグボートの位置・状態を次区間の出港用に初期化。
  - `UShipVoyageComponent` に `EVoyageStage::PortCall` を追加。中間寄港地で `MissionState == 2`（着岸）になったら `PortCall` へ遷移し、BP の `GrantReward()` 完了（`Rewarded == true`）を待ってから、燃料を 100% へ自動補給、`V->AdvanceToNextLeg()` と `V->SaveVoyage()` を実行する。
  - 一定時間（`PortCallPauseSec`、機関室 `InWorkshop` 中は一時停止）経過後、船を `BeginPlay` 時に記録した出港位置 `DepartStartLoc` へ直接テレポート（航跡テクセル丸めによる岸壁めり込みを防止）し、BP 状態と `Harbour->ResetForNextLeg()` を初期化して `Leaving` へ戻す。最終到着港では `Arrived`・セーブ消去・`Done`。

### 4.2 航海の評価と報酬（寄港地ごとの小計支給）
- **4 要素の集計**：区間ごとに距離 `DistanceKm`、予定所要時間 `PlannedHours` vs 実所要時間 `ActualHours`、最厳天候（最大風速 `MaxWindKn`・最大波高 `MaxWaveM`・嵐 `bHadStorm`・霧 `bHadFog`）、乗客快適度の時間加重平均 `AvgComfort` を記録。
- **二重計上の防止**：既存 `BP_CruiseShip::GrantReward()` はすでに `(Comfort * 0.004 + 0.6)` と `Fuel` を乗算している。そのため `VoyageMath::EvaluateLeg()` が返す `CombinedRewardMul` には `DistanceMul × EtaMul × WeatherMul` のみを入れ、`ComfortScore` は ★ 評価と結果テキスト表示に用いる。
- **支給タイミング（案 B）**：各寄港地および最終到着港の着岸時に `BP_CruiseShip::GrantReward()` → `ARoutePlanner::FinishVoyage()` が同期実行され、区間ごとの小計報酬が支給される。

### 4.3 外洋の燃料消費・自動補給・非常低速
- **3 乗則（案 A）**：時間あたり消費は速力の 3 乗に比例（距離あたりでは 2 乗に比例）。基準巡航 18 kn・標準機関（`EngineFuelFactor = 1.0`）で満タン 100% ＝ `9,000 nm`（8,000〜10,000 海里の範囲）。低速時のホテル負荷下限（0.15）を設ける。
- **機関室連動**：BP の `FuelUsePerMin` の比率を `EngineFuelFactor` に反映し、機関室アップグレードの省燃費効果が外洋でも効く。
- **自動補給と非常低速**：寄港地・到着港に着岸すると自動で 100% へ補給。外洋で 0% になっても航行不能にはせず、既存 BP の 46% 非常低速をそのまま活かす。世界地図には区間ごとの予想燃料消費を表示する。

### 4.4 早送り中（×10 以上）の 3D 船自動追従
- `Warp >= SkipThreshold`（×10 以上）の間、`VoyageMath::ComputeSkipYawDeg()` で 3D の船のヨーを航路針路 `V->HeadingDeg` へ滑らかに追従させ、一定の巡航速力で進行させる。
- Skip モード中は `UShipAutopilotComponent` との操舵干渉を抑止し、×1 に戻ったときに自然な向き・速さで操作を引き継げるようにする。

### 4.5 外洋の AI 船（300 隻・3D 表示・簡易 PPI レーダー）
- **広域シミュレーション（案 C）**：`UVoyageSubsystem` の読取専用航路網 API（`GetSeaNodeCount`, `GetSeaEdgeCount`, `GetSeaEdgeEndpoints`, `GetSeaEdgePolyline`）を用いて、世界全体で約 300 隻の AI 船を航路エッジ上で進行させる。
- **近隣 3D 表示（30 km 圏内・最大 10〜12 隻）**：自船 `(Lon, Lat)` からの局所接平面 `(RelEastKm, RelNorthKm)` に配置し、FFT の波高に追従させる。自船基準で更新するため 2 km 原点シフトに強く、`AAIShipActor` は `AStaticMeshActor` ではないため `ShowHarbour(false)` の影響を受けない。視程と太陽高度から見張り視認範囲を計算する。
- **3 船種 Blender アセット（案 A）**：実在の船・会社・ロゴは再現せず、架空デザインの 3 船種を `SourceArt/Tools/build_traffic_ships.py` で生成する。
  - `/Game/CruiseShip/Meshes/Traffic/SM_AI_Container.SM_AI_Container`（大型コンテナ船 約 220 m）
  - `/Game/CruiseShip/Meshes/Traffic/SM_AI_Tanker.SM_AI_Tanker`（バルカー／タンカー 約 180 m）
  - `/Game/CruiseShip/Meshes/Traffic/SM_AI_Cruise.SM_AI_Cruise`（中型客船 約 170 m）
- **簡易 PPI レーダー HUD ＆ 世界地図表示**：C++ `NativePaint` の切替式 PPI レーダー（方位・距離リング・針路ベクトル・CPA/TCPA 表示）を新設し、世界地図（`O`）にも近隣 AI 船のブリップを表示する。

---

## 5. 作業の分け方（17a〜17e）

| 段階 | 対応マイルストーン | 主な内容 | 主な対象ファイル |
|---|---|---|---|
| **17a** | M1 | ブランチ作成、設計書、`VoyageMath.h`、寄港地マルチレグ基盤、航路網読取 API、天候キー対応、世界地図マルチクリック、寄港地入出港フロー | `Prompts/Phase17_VoyagePolish.md`, `VoyageMath.h`, `VoyageSubsystem.*`, `VoyageWeatherSubsystem.*`, `WorldMapWidget.*`, `ShipVoyageComponent.*`, `ShipHarbourComponent.*` |
| **17b** | M2 | 航海評価と小計報酬連携、外洋 3 乗則燃料＆世界地図予想消費、早送り中 3D 船追従 | `RoutePlanner.*`, `ShipVoyageComponent.*`, `ShipAutopilotComponent.*`, `WorldMapWidget.*` |
| **17c** | M3 | 外洋 AI 船 300 隻・3D 表示・簡易 PPI レーダー HUD、Blender 3 船種生成＆UE インポートスクリプト | `VoyageTrafficMath.h`, `VoyageTrafficSubsystem.*`, `AIShipActor.*`, `ShipTrafficComponent.*`, `RadarWidget.*`, `ShipKeyGuideComponent.*`, `build_traffic_ships.py`, `p17_import_traffic_ships.py` |
| **17d** | M4 | 世界地図への近隣 AI 船描画統合 | `WorldMapWidget.*` |
| **17e** | E2E / M4 | E2E テストスイート（Tiers 1〜4）＋敵対的検証（Tier 5）、設計書結果追記・`Prompts/HANDOFF.md` 更新 | `SourceArt/Tools/phase17/tests/*`, `Prompts/Phase17_VoyagePolish.md`, `Prompts/HANDOFF.md` |

---

## 6. 検証方針（Linux VM と Windows 実機の切り分け）

- **Linux VM で確認できること**：
  - `VoyageMath.h`・`VoyageTrafficMath.h` の `g++ -std=c++20 -Wall -Wextra -Werror` 単体コンパイルと全エッジケース単体テスト
  - C++ ファイルの UTF-8 BOM（日本語を含む全ファイル）および CRLF 改行チェック
  - ヘッダ／実装間のシグネチャ・マクロ・リフレクション名・後方互換性の静的整合性チェック
  - Blender / UE Python スクリプトの構文チェック（Blender が入っていればヘッドレス実行）
- **Linux VM では未確認（Windows 実機の UE 5.8 で確認が必要）**：
  - UE 5.8（MSVC / UnrealBuildTool）での実ビルド・リンク
  - UE 5.8 コマンドレットによる FBX インポート・クック
  - エディタ PIE およびパッケージ版 exe での実機動作（寄港地着岸〜再出港、BP 報酬支給、外洋燃料と非常低速、早送り 3D 追従、AI 船 3D 表示・PPI レーダー）

---

## 7. 17a の結果（2026-11-27）

- **実装内容**：
  - ブランチ `phase17-voyage-polish` を作成（未コミット）。
  - `Source/MyProject/VoyageMath.h`：UE 非依存の純粋 C++ 計算ライブラリを新設（`EvaluateLeg`, `ComputeOpenSeaFuelBurnPct`, `EstimateLegFuelPct`, `ComputeSkipYawDeg`, `ShortestAngleDeltaDeg`）。
  - `Source/MyProject/VoyageSubsystem.{h,cpp}`：最大 7 港マルチレグ行程 API、区間テレメトリ＆`SavedFuelPct`、旧 2 港セーブ互換のセーブ／ロード拡張、航路網グラフの読取専用 API、`Voyage.SelfTest` のマルチレグ＆グラフ確認を追加。
  - `Source/MyProject/VoyageWeatherSubsystem.{h,cpp}`：`RouteKey` を `FString` 化し、区間切替・再航海時に天候キャッシュを確実に再取得するよう修正。
  - `Source/MyProject/WorldMapWidget.{h,cpp}`：最大 7 港の連続クリック選択、右クリック／`BackSpace` での 1 港戻し、`Shift+右クリック`／`Delete` での全解除、区間状態別の描画、番号付き寄港マーカー、合計距離・所要時間表示を実装。
  - `Source/MyProject/ShipHarbourComponent.{h,cpp}`：`ResetForNextLeg()` を追加。
  - `Source/MyProject/ShipVoyageComponent.{h,cpp}`：`EVoyageStage::PortCall`、`ShipBool`/`SetShipBool`、`ResetShipForDeparture()` を追加し、中間寄港地での小計報酬待ち→満タン補給→次区間進行→セーブ→再出港のフローを実装。
- **確認状況**：
  - Linux VM：`VoyageMath.h` の `g++ -std=c++20 -Wall -Wextra -Werror` 単体テスト、UTF-8 BOM・CRLF チェック、C++ 静的整合性チェックを実施（詳細は各マイルストーン引き継ぎ記録を参照）。
  - Windows UE 5.8 ビルド・PIE／exe 実機動作確認：**未確認**（Linux VM 環境のため）。

## 8. 17b〜17e の結果（2026-11-27）

### 8.1 17b（M2：評価・報酬、外洋燃料、早送り中 3D 船）
- **`Source/MyProject/ShipVoyageComponent.{h,cpp}`**：
  - 外洋での区間テレメトリ集計（最大風速 `LegMaxWindKn`・最大波高 `LegMaxWaveM`・嵐 `bLegHadStorm`・霧 `bLegHadFog`・時間加重の乗客快適度 `LegComfortSum` / `LegComfortWeight`）を実装。
  - `EvaluateCurrentLeg()` を追加し、`VoyageMath::EvaluateLeg()` で距離・ETA 差・最厳天候・快適度から `CombinedRewardMul`（BP 側の快適度・燃料項と二重計上なし）と ★ 評価・結果文字列を算出。
  - 外洋燃料消費（`UpdateOpenSeaTelemetryAndFuel`）：距離と速さの 3 乗則（`VoyageMath::ComputeOpenSeaFuelBurnPct`）＋機関室 `FuelUsePerMin` 連動、15%／0% での警告通知、`SavedFuelPct` への永続化を実装。寄港地着岸時（`PortCall`）に自動で 100% 補給。
  - 早送り中（`Warp >= SkipThreshold`）の 3D 船追従（`UpdateSkipSteering`）：`VoyageMath::ComputeSkipYawDeg` で航路針路 `HeadingDeg` へ滑らかに追従し、燃料上限（0% で 46%、15% 以下で 79%）を尊重した一定巡航速力で進行。
- **`Source/MyProject/RoutePlanner.cpp`**：`FinishVoyage()` に `UShipVoyageComponent`（`EVoyageStage::Arriving`）のフックを追加。null 安全なリフレクションで `VoyageRewardMul` を設定し、`RouteBonus = 1.f`・`ResultText = Summary` として寄港地ごとの小計支給を連携。
- **`Source/MyProject/ShipAutopilotComponent.cpp`**：外洋 Skip モード中は舵を解放し自動操船・タイムワープ処理を抑止して干渉を防止。
- **`Source/MyProject/WorldMapWidget.cpp`**：航路プレビューと外洋パネルに `VoyageMath::EstimateLegFuelPct` による予想燃料消費・残燃料・寄港補給推奨を表示。

### 8.2 17c（M3：外洋 AI 船 300 隻・3D 表示・簡易 PPI レーダー＆Blender／UE スクリプト）
- **`Source/MyProject/VoyageTrafficMath.h`**：UE 非依存の純粋 C++ 交通計算層（`kTargetGlobalShips = 300`、`kSpawnRadiusKm = 30.0`、`kMaxVisible3DShips = 12`、接平面投影、日付変更線折り返し、CPA/TCPA、霧・夜間の見張り視認距離 `ComputeLookoutRangeKm`）。
- **`Source/MyProject/VoyageTrafficSubsystem.{h,cpp}`**：`UVoyageSubsystem` の航路網 API から主要海峡を重み付けして 300 隻を進行させ、`GetNearbyShips()` で自船 30 km 圏内の最寄り最大 12 隻を返す。
- **`Source/MyProject/AIShipActor.{h,cpp}`**・**`Source/MyProject/ShipTrafficComponent.{h,cpp}`**：`AActor` 継承（`ShowHarbour(false)` 非対象）の最大 12 隻プールを自船位置基準で配置（2 km 原点シフトに不変）、`UOceanFFTSubsystem::SurfaceZ` で波乗りさせ、見張り視程（霧・夜間）に応じて 3D 表示を切替。
- **`Source/MyProject/RadarWidget.{h,cpp}`**・**`Source/MyProject/ShipKeyGuideComponent.{h,cpp}`**：`Tab` キーで表示切替できる Slate `NativePaint` の PPI レーダー HUD（10/20/30 km リング、自船針路、他船ブリップ・針路ベクトル、CPA/TCPA 表示。視程 0 m の濃霧でも探知）を追加し、`UShipTrafficComponent` と `URadarWidget` を実行時に自動装着。
- **`SourceArt/Tools/build_traffic_ships.py`**：架空・ロゴなしの 3 船種（`SM_AI_Container` 約 220 m、`SM_AI_Tanker` 約 180 m、`SM_AI_Cruise` 約 170 m、船首 `+X`、喫水線 `z=0`、既定オブジェクト削除）の Blender `bmesh` 生成＆FBX 書き出しスクリプト。
- **`SourceArt/Tools/phase17/p17_import_traffic_ships.py`**：UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Traffic` へ取り込み・保存する Python スクリプト。

### 8.3 17d〜17e（M4：世界地図 AI 船表示・E2E 検証・資料更新）
- **`Source/MyProject/WorldMapWidget.cpp`**：外洋航行中、`UVoyageTrafficSubsystem::GetNearbyShips()` の近隣 AI 船と針路ベクトルを世界地図上にも描画（濃霧でも表示、null 安全）。
- **検証状況**：
  - Linux VM：`SourceArt/Tools/phase17/tests/run_all.py`（Tiers 1〜4 全 120 テスト：純 C++ `g++ -std=c++20 -Wall -Wextra -Werror` 単体テスト、静的契約検査、UTF-8 BOM／CRLF 検査、Blender／UE スクリプトモック実行、実世界シナリオ）を実行して確認。
  - **未確認（Windows 実機が必要）**：Blender 5.3 での FBX 実生成、UE 5.8 コマンドレットでのインポート、MSVC/UE 5.8 ビルド・パッケージ、`-game` および `MyProject.exe` での実機動作確認。

