# フェーズ22 単位 7：陽炎（ヒートヘイズ）とダウンウォッシュ

F-35B のノズルとリフトファンの下の陽炎（屈折）と、ホバリング中の吹きおろし（水面のしぶき・霧・白い泡、甲板の砂ぼこり・蒸気）。
`UJetFxComponent`（`Source/MyProject/JetFx.h/.cpp`）が置き、`AJetShowcaseActor` の `Heat`・`HeightM`・`bOverWater` で動く。

## 作り直し方（エディタを閉じて）

```
D:\software\steamapps\common\Blender\blender.exe -b --factory-startup --python SourceArt\Tools\build_jet_fx.py
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" <プロジェクト>\WaveCrest.uproject -run=pythonscript -script=<プロジェクト>\SourceArt\Tools\phase22\p22_fx.py -unattended -nosplash -nop4
```

ログは `Saved/p22_fx.log`（`ERR` が出ていないこと）。何度流しても同じ結果になる（マテリアルは中のノードだけ作り直し、NS は無ければ複製してから値を入れ直す）。
既存の `NS_*`・`M_*` は読むだけで変えない。

| 作られるもの | 置き場所 |
|---|---|
| `SM_Jet_HazeCone`（陽炎の筒） | `SourceArt/Jet/FX/SM_Jet_HazeCone.fbx` → `/Game/CruiseShip/FX/SM_Jet_HazeCone` |
| `M_JetHeatHaze`（屈折のマテリアル） | `/Game/CruiseShip/FX/M_JetHeatHaze` |
| `NS_JetDownwashWater`・`NS_JetDownwashDeck` | `/Game/CruiseShip/FX/`（`NS_BowSpray` の複製） |

FBX をサブフォルダ `SourceArt/Jet/FX/` に置くのは、`p22_import_jet.py`（`SourceArt/Jet/*.fbx` を全部 `/Game/CruiseShip/Meshes/Jet/` に取り込む）に拾われないようにするため。

## 1. 陽炎の筒 `SM_Jet_HazeCone`（`build_jet_fx.py`）

- 両端の開いた筒。+X（Unreal と Blender で同じ）に 1 m、半径は x=0 で 0.5 m、x=1 m で 1.0 m。24 分割 × 長さ 10 段。法線は外向き、スムーズ。
- マテリアルのスロットは 1 つ（`Jet_HeatHaze`）。当たり判定なし。
- ゲームでは x=0 をノズルの出口に、+X を噴流の向きに合わせ、`(長さ/1 m, 幅, 幅)` で伸ばす。

## 2. 屈折のマテリアル `M_JetHeatHaze`（`p22_fx.py` の `build_haze_material`）

設定：Blend Mode = Translucent、Shading Model = Unlit、One Sided、**Refraction Method = 2D Offset**、Refraction Coverage Mode = Coverage Ignored。
Substrate が有効なとき、IOR の屈折は「F0 から IOR を出す」形になり、透明な面に IOR を直接与えられない。そこで画面のずらし量（2D Offset）を直接書く。
Front Material には **Substrate Unlit BSDF**（入力はつながない＝発光 0・透過 1）をつなぐ。見えるのは屈折だけ。

ノード（手で作るときはこの順に）：

1. パラメータ：`Heat`（1.0。C++ が 0〜1 を入れる）、`Strength`（0.010）、`NoiseScale`（0.018 / cm）、`FlowSpeed`（2.5 / 秒）、`RefDistance`（1500 cm）。
2. 流れるノイズの位置：`LocalPosition × NoiseScale + Append(Time × FlowSpeed × −1, (0, 0))`（筒の +X＝噴流の向きへ流れる）。2 つ目は同じ位置に `(17.3, 5.1, 9.7)` を足す。
3. `Noise`（Gradient ALU、Levels 2、Output −1〜1、Turbulence なし）を 2 つ → `AppendVector` で 2D のずらし (x, y)。
4. 筒の長さ方向：`u = LocalPosition.x / 100`、`Saturate(u)`。`Saturate(u × 12)`（出口で 0 から立ち上がる）× `Power(1 − u, 1.5)`（先で消える）。
5. 縁：`Power(Abs(Dot(VertexNormalWS, CameraVectorWS)), 1.5)`（横から見た筒の縁で 0）。
6. 距離：`RefDistance / Max(PixelDepth, RefDistance)`（2D Offset は画面の単位なので、遠くの筒が近くと同じだけ曲げないように）。
7. 甲板・海面との交わり：`DepthFade`（Fade Distance 120、Opacity 1）。
8. 全部を掛ける：`(4)×(5)×(6)×(7)×Heat×Strength` → (3) に掛けて **Refraction** へ。

## 3. ダウンウォッシュの Niagara（`p22_fx.py` の `build_ns`）

`NS_BowSpray`（3 つのスプライトのエミッター Fountain / Spray / Mist、ワールド空間、CPU、ユーザーパラメータ `User.Intensity`・`User.Plunge`）を
`EditorAssetLibrary.duplicate_asset` で複製し、スタックの入力を NiagaraToolsets のツール（`unreal.ToolsetRegistry.execute_tool("NiagaraToolsets.NiagaraToolset_System", "SetStackInputData", json)`。
コマンドレットの Python でも動く）で書き換える。各エミッターで変えたもの：

| モジュール | 入力 | 値 |
|---|---|---|
| EmitterUpdate / SpawnRate | SpawnRate（HLSL） | `User.Intensity × n` |
| InitializeParticle | Lifetime Mode | **Direct Set**（落とし穴：Random の寿命が壊れたことがある） |
| InitializeParticle | Lifetime・Uniform Sprite Size Min/Max・Color | 下の表 |
| ShapeLocation | Shape Primitive / Ring Radius | **Ring / Disc**、半径（コンポーネントのスケールで広がる） |
| AddVelocity | Velocity Mode | **From Point**（輪の中心から外へ） |
| AddVelocity | Velocity Origin（HLSL） | `Engine.Owner.Position - float3(0, 0, lift)`（中心の少し下から押すので、外へ・少し上へ飛ぶ） |
| AddVelocity | Velocity Speed | 動的入力 RandomRangeFloat（最小・最大） |
| GravityForce / Drag | Gravity z・Drag | 下の表 |
| スプライトのレンダラー | Material・Alignment・影 | 下の表、影なし |
| ScaleSpriteSize（無ければ足す） | Uniform Curve Sprite Scale | 寿命の間に 1 → grow 倍 |

Niagara のユーザー定義の列挙（NewEnumerator0…）は Python から表示名を読めないので、0 から順に入れて `GetStackInputData` の `displayName` が合うまで試す（`setenum`）。

`NS_JetDownwashWater`（水面）：

| エミッター | 役目 | 1 秒の数 | 寿命 | 大きさ cm | 色（a） | 輪の半径 | 速さ cm/s | lift | 重力 | Drag | マテリアル |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Fountain | 外へ吹き飛ぶしぶきの輪 | 420 × I | 1.6 | 90〜260、×1.8 | 白（0.75） | 350 | 1300〜2300 | 220 | −980 | 0.5 | M_SprayParticle |
| Spray | 細かい水滴（速さの向き） | 520 × I | 1.1 | 12〜40 | 白（0.85） | 300 | 1800〜3000 | 180 | −980 | 0.3 | M_SprayParticle |
| Mist | 低く広がる霧 | 70 × I | 3.2 | 500〜1000、×2.6 | 白（0.22） | 450 | 700〜1200 | 60 | +40 | 0.9 | M_SprayParticle |

`NS_JetDownwashDeck`（甲板）：

| エミッター | 役目 | 1 秒の数 | 寿命 | 大きさ cm | 色（a） | 輪の半径 | 速さ cm/s | lift | 重力 | Drag | マテリアル |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Fountain | 甲板を這う砂ぼこり・すす | 160 × I | 1.2 | 20〜70、×2.0 | 灰茶（0.55） | 250 | 1200〜2200 | 40 | −400 | 0.8 | M_SmokeParticle |
| Spray | 使わない | 0 | — | — | — | — | — | — | — | — | — |
| Mist | 薄いほこりと蒸気 | 55 × I | 2.6 | 300〜700、×2.8 | 明るい灰（0.20） | 350 | 600〜1100 | 30 | +50 | 1.0 | M_SmokeParticle |

粒の数の目安（I = 1）：水面 約 420×1.6 + 520×1.1 + 70×3.2 ≈ 1,500、甲板 約 340。雨（約 3,300）より少ない。

## 4. C++ での置き方（`UJetFxComponent`）

- `Init` の後の最初の Tick で作る：
  - 陽炎の筒 2 本（`UStaticMeshComponent`、当たり判定・影なし、`CreateDynamicMaterialInstance`）。
    - ノズル：最後のノズルの部品（`NozzleB`）に付ける。位置 (−55, 0, 0)（出口）、回転 Yaw 180（筒の +X＝部品の −X＝噴流）。STOVL でノズルが 95° 下を向くと筒も下を向く。
    - リフトファン：機体に付ける。位置 (−10, 0, −100)、Pitch −90（真下）。
  - ダウンウォッシュ：`SpawnSystemAtLocation`（自動で消さない・最初は止めておく）で 2 つ。機体には付けない（輪は面の上に残る）。
- 毎 Tick（`TG_PostUpdateWork`：機体と STOVL の動きの後）：
  1. 下の面の高さ：水の上（`bOverWater`）は `UOceanFFTSubsystem::SurfaceZ`（FFT が動いていないときは `HeightM` から）。甲板は機体から下へ `LineTraceSingleByChannel`（ECC_Visibility、機体のアクタは無視。揚陸艦の船体は当たり判定がないので、当たらなければ `HeightM` から）。
  2. ファンの扉の開き = 扉の回転と Init のときの回転の角度 / 70°。
  3. 筒の長さ：ノズル 6 m + 9 m × Heat、ファン 4 m + 5 m × Heat。下を向いていれば面までの距離 + 0.8 m で切る（出口が面より下なら消す）。幅 1.1（ノズル）・1.3（ファン）。マテリアルの `Heat` = Heat × `NozzleHaze`（1.0）／Heat × 扉の開き × `FanHaze`（0.35。ファンの風は冷たいので弱く）。0 なら筒を隠す。
  4. ダウンウォッシュの強さ = Heat × (0.5 × ノズルの下向き + 0.5 × 扉の開き) × 高さの減り × 1.25（0〜1）。
     高さの減り = `(1 − (h − 4 m) / (45 m − 4 m))^1.3`（`DownwashFullM`・`DownwashMaxM`）。h は `HeightM`（無ければ面からの高さ）。
  5. 輪の中心：2 本の筒の出口の中点の真下、面の 20 cm 上。輪の大きさ（コンポーネントの XY スケール）= `0.7 + h / 15`（0.7〜3）。
     水の上なら Water、甲板なら Deck に `Intensity` を入れて動かす（0.02 未満で止める。飛んでいる粒は最後まで飛ぶ）。
  6. 白い泡（水の上、強さ 0.05 超、0.2 秒ごと）：`ASeaStateDirector::AddFoam` で半径 5.5 m × 輪の大きさの円を 10 本のカプセル（太さ 2 m × 輪の大きさ、強さ 0.12 × 強さ）と、中心に 1 つ。航跡のマップに描かれ、航跡と同じく薄れる。
  7. 2 秒ごとにログ `JetFx: heat … downwash … haze …`。

## 5. 確かめたこと

（下の「確認」に書く）
