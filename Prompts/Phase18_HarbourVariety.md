# フェーズ18 設計案：港の見た目バリエーション（段階 2）

2026-11-28 作成。世界の航海（フェーズ 16・17）で寄港・到着する港がすべて同じ汎用港（`L_Harbor`）になっている課題を解消し、実在の港の地域（緯度・経度）や規模（`Rank`）に応じて **架空デザインの 5 種類の港** へ切り替える設計書。

> **約束の確認**：実在の港の建物・ランドマーク・ロゴは再現しない。アセットはすべて Blender スクリプトで生成し、Fab は使わない。

---

## 1. 方針の分かれ目（ユーザーに相談する 2 点）

### 論点 A：実装方式（`L_Harbor` 内組み替え vs 別レベル）

| 案 | 概要 | メリット | デメリット |
|---|---|---|---|
| **案 A（推奨）：`L_Harbor` 内で実行時に組み替え** | 1 つのレベル `L_Harbor` を維持し、C++ コンポーネント `UHarbourVarietyComponent` が港タイプに応じて地形・防波堤・ターミナル・街並み・装飾アクタを差し替える | ・外洋 ⇔ 入港がシームレス（ロード画面なし）<br>・FFT 海・雲・航跡・BP の状態が途切れない<br>・パッケージサイズ増が最小（メッシュ数 MB 程度） | ・水深格子や `L_Harbor` の基本レイアウトとの整合を C++ で管理する必要がある |
| **案 B：港タイプごとに別レベルを作成** | `L_Harbor_Hub` / `L_Harbor_Tropical` 等を 3〜5 個の `.umap` として用意し、入港時に `OpenLevel` で切り替える | ・レベルごとに独立して地形・ライティングを自由に組める | ・外洋 ⇔ 港のたびにロード画面が入る<br>・船の状態引き継ぎと 5 レベル分の `WaterBody` / `Weather` / `RoutePlanner` 保守が必要 |

### 論点 B：岸壁の向き・ゲートの並び（アプローチ）の変更範囲

| 案 | 概要 |
|---|---|
| **案 1（見た目＋アプローチも変える）** | 5 種類の景観（地形・防波堤・ターミナル・街並み）に加え、港タイプごとに **入港開始位置・3 ゲートの並び・着岸岸壁の向き（左舷／右舷着岸）** も C++ から同期して切り替える |
| **案 2（景観・地形・建物の 5 種類切替に集中）** | 既存のゲート判定・`BerthLocation`・電子海図をそのまま活かし、周囲の地形・防波堤・ターミナル・街並み・岸壁装飾を 5 種類に切り替える |

---

## 2. 港の 5 種類（架空デザイン・Blender 生成）

`Content/CruiseShip/World/Data/ports.csv` の `Lat`, `Lon`, `Rank` から決定論的に 5 種類へ振り分ける（同じ港は毎回同じタイプになる）。

| ID | 港タイプ | 割り当て基準（例） | 景観の特徴（すべて架空・ロゴなし） |
|---|---|---|---|
| 0 | **国際ハブ港（Metropolis）** | `Rank <= 3`（Natural Earth 最大規模：横浜・NY・バルセロナ・ドバイ等） | 大型モダンターミナル、高層ビル群のシルエット、ガントリークレーン、長い防波堤と赤白灯台 |
| 1 | **南国リゾート港（Tropical）** | `\|Lat\| < 25°`（ホノルル・ケアンズ・ベリーズ等） | 緑の火山丘と砂浜、ヤシの木シルエット、開放的な白いリゾート桟橋・パビリオン |
| 2 | **北欧フィヨルド港（Nordic / Fjord）** | `\|Lat\| >= 52°`（ベルゲン・レイキャビク・アラスカ等） | 切り立った急峻な岩壁と雪山頂、針葉樹林、切妻屋根のカラフルな港町 |
| 3 | **地中海・丘陵港（Mediterranean）** | `25° <= \|Lat\| < 52°` の中規模港（偶数ハッシュ） | 段丘状の丘陵、白壁とテラコッタ屋根の低層街並み、石造り防波堤とクラシック灯台 |
| 4 | **工業・海峡港（Industrial）** | `25° <= \|Lat\| < 52°` の中規模港（奇数ハッシュ） | 貯蔵タンク群・大型倉庫・荷役クレーン・重厚な防波堤 |

---

## 3. アーキテクチャ設計（案 A 採択時）

1. **純粋 C++ 計算層（Linux 単体テスト可能）**：`Source/MyProject/HarbourVarietyMath.h`
   - `EHarbourStyle`（`Metropolis`, `Tropical`, `Nordic`, `Mediterranean`, `Industrial`）
   - `ClassifyPortStyle(PortId, Lat, Lon, Rank)`：決定論的に港タイプを判定
   - `GetHarbourLayout(Style)`：スタイルごとの景観セット・（案 1 の場合は）入港開始位置・ゲート座標・岸壁向きを返す
2. **実行時コンポーネント（Zero-BP-Edit）**：`Source/MyProject/HarbourVarietyComponent.{h,cpp}`
   - `UShipKeyGuideComponent` が実行時に `BP_CruiseShip` へ自動装着
   - 現在の港（出港時は `Route.FromPort`、入港・寄港時は `Route.ToPort`）の `EHarbourStyle` に応じて、スタイル別の景観アクタ（`/Game/CruiseShip/Meshes/Harbours/<Style>/`）を生成・表示切替
   - `ShowHarbour(false)`（外洋に出たとき）はスタイル景観アクタも一緒に非表示、`ShowHarbour(true)`（入港時）に次の港のスタイルへ切り替えて再表示
3. **Blender アセット生成＆UE インポート**：
   - `SourceArt/Tools/build_harbour_styles.py`：5 種類の港の地形・ターミナル・街並み・装飾メッシュを `bmesh` で一括生成し `SourceArt/Harbours/` へ FBX 出力（既定オブジェクト削除・ロゴなし）
   - `SourceArt/Tools/phase18/p18_import_harbours.py`：UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Harbours/`（既存クック対象 `/Game/CruiseShip/Meshes` 配下）へ取り込み
4. **HUD / 世界地図表示**：
   - 入港バナーに港のタイプ表記（例：「南国リゾート港」「北欧フィヨルド港」）を表示

---

## 4. 決定事項と実装結果（2026-11-28）

- **決定事項（ユーザーの選択）**：
  - 実装方式：**案 A（`L_Harbor` 内で実行時に港を組み替え、ロードなし）**
  - 変化の範囲：**案 1（5 種類の景観＋港ごとの入港アプローチ・ゲート・岸壁向き）**
- **実装したファイル**：
  - `Source/MyProject/HarbourVarietyMath.h`：UE 非依存の純粋 C++（5 種類の港分類 `ClassifyPortStyle`、5 種のレイアウト `GetHarbourLayout`、ゲートブイ配置 `ComputeGateBuoyPositions`、岸壁側整合チェック `IsQuayOnDeclaredSide`）。
  - `Source/MyProject/HarbourSceneryActor.{h,cpp}`：`AActor` 継承（`ShowHarbour(false)` 非対象）の動的港景観アクタ。5 パーツ（Land/Quay/Terminal/Props/Breakwater、未取り込み時は既存 `Port/` へフォールバック）＋ 3 対のゲートブイを配置。
  - `Source/MyProject/HarbourVarietyComponent.{h,cpp}`：実行時に自動装着（Zero-BP-Edit）。入港時に目的港のスタイルへ切り替え、既存の `L_Harbor` 港 B 景観・ブイを非表示（`SM_Seabed` と港 A は維持）にし、`BP_CruiseShip` の `Gate1..3`・`BerthLocation`・`BerthHeading`・`DestinationLocation`・`QuayB`・`ARoutePlanner::SuggestHarbor`・`UShipVoyageComponent::ArrivalStart/ArrivalYaw` を同期更新。`Harbour.Style <0..4|名前|Default>` コンソールコマンドも追加。
  - `Source/MyProject/ShipVoyageComponent.{h,cpp}`・`ShipKeyGuideComponent.cpp`：自動装着、外洋出港時の非表示、入港時の自動適用＆入港案内への港タイプ表記追加。
  - `SourceArt/Tools/build_harbour_styles.py`：Blender 5.3 で 5 種類 × 5 パーツ ＝ 25 個の架空港 FBX を `SourceArt/Harbours/` へ生成（既定オブジェクト削除・ロゴなし）。
  - `SourceArt/Tools/phase18/p18_import_harbours.py`・`p18_build_and_import.ps1`：UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Harbours` へ取り込み（`*_Quay` のみコリジョン有効）＆ワンショットビルドスクリプト。
  - `SourceArt/Tools/phase18/tests/run_all.py`：Linux 単体・静的契約・モック検証スイート。
- **未確認（Windows 実機が必要）**：
  - `p18_build_and_import.ps1` での Blender FBX 生成・UE 5.8 ビルド・インポート・パッケージ
  - `-game` での `Harbour.Style 0..4` 切替と各港アプローチ（左舷着岸・右舷着岸・180° 逆向き進入・タグボート）の実機確認

