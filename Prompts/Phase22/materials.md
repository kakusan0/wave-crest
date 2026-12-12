# フェーズ22 単位 5：UE のマテリアル（F-35B と強襲揚陸艦）

作るスクリプト：`SourceArt/Tools/phase22/p22_materials.py`（エディタを閉じてコマンドレットで実行）。
置き場所：`/Game/CruiseShip/Meshes/Jet/`。メッシュは `MI_<slot>` を名前で参照しているので、MI の親を変えればメッシュの取り込み（`p22_import_jet.py`）はやり直さなくてよい。

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" <プロジェクト>\WaveCrest.uproject ^
  -run=pythonscript -script=<プロジェクト>\SourceArt\Tools\phase22\p22_materials.py -unattended -nosplash -nop4
```

ログ（`Saved/Logs/WaveCrest.log`）の `P22 instances made: 29 name mismatches: [] failed connections: 0` を見る。
**シェーダーのエラーはコマンドレットでは出ない**。`-game` のログ（`p22_show.ps1` なら `Saved/Logs/g_<Tag>.log`）の `Failed to compile Material` を必ず見る。

描画の前提：Lumen（GI・反射）、`r.RayTracing=True`、**Substrate 有効**、DX12 SM6。Substrate でも、ここでは従来のマテリアル出力（Base Color・Metallic …）を使う。エンジンが自動で Substrate の Slab に変換する。

## 0. 一覧

| マテリアル | 使う MI | 何 |
|---|---|---|
| `M_JetPBR` | 機体・操縦席・兵装・艦のほとんど | 不透明。Have Glass V、テープとパネルのマスク、細かい傷、熱の発光 |
| `M_JetCanopy`（新） | `MI_F35B_Glass` | Thin Translucent。正面は透明でわずかに琥珀、浅い角度で金色の金属反射 |
| `M_JetPcd`（新） | `MI_Cockpit_PcdGlass` | パノラマ画面。発光＋画素の格子＋つやのあるガラス |
| `M_JetNozzleLiner`（新） | `MI_F35B_NozzleLiner` | 3BSM ノズル内側のセラミック。熱で奥ほど黒体の色に光る |
| `M_JetGlass` | `MI_Ship_Glass` | 艦橋の窓（前のまま） |

C++ が使う名前（変えない）：`Heat`（ノズルの部品に `Jet.Heat` × 3 ＝ 0〜3）、`Wetness`、`EmissiveColor`。

## 1. M_JetPBR（Have Glass V の機体）

設定：Blend Mode = Opaque、Shading Model = Default Lit。

### 1.1 テクスチャ

| ノード | パラメータ（既定） | 理由 |
|---|---|---|
| TexCoord[0] × `UVScale`(1) | → `uv` | 機体のアトラス UV |
| TexCoord[0] × Append(`DetailScaleU`(32), `DetailScaleV`(32)) | → `uvd` | 細かいノーマル・傷を繰り返す UV |
| TextureSampleParameter2D `BaseTex`(T_F35B_Skin_BC, Color) / `NormalTex`(T_F35B_Skin_N, Normal) / `ORMTex`(T_F35B_Skin_ORM, Masks) | uv | 前と同じ |
| `DetailNormal`(T_Grain_N, Normal) | uvd | 前と同じ |
| **`MaskTex`**(既定 T_Grain_M, **Masks**) | uv | R＝テープ・継ぎ目、G＝パネルごとの乱数、B＝ふちの摩耗。`T_F35B_Skin_Mask` ができたら `MI_F35B_Skin` に入れ、`MaskAmount`=1 にする（スクリプトはテクスチャがあれば自動で入れる） |
| **`GrimeTex`**(T_Grain_M, Masks) | uvd | R＝擦り傷、G＝汚れ。操縦席のアルマイト・樹脂・ゴム用 |

既定のマスクは「どれかリニアのマスク」であればよい（`MaskAmount`=0 で効かない）。サンプラーを Masks にするので、sRGB のテクスチャ（エンジンの Black など）は入れられない。

### 1.2 マスクの値（あとの式で使う中間の値）

| 名前 | 式 | 範囲 |
|---|---|---|
| tape | MaskTex.R × `MaskAmount`(0) | 0〜1 |
| pan | (MaskTex.G − 0.5) × `MaskAmount` | −0.5〜0.5 |
| wear | MaskTex.B × `MaskAmount` | 0〜1 |
| scuff | GrimeTex.R × `ScuffAmount`(0) | 0〜1 |
| grime | (GrimeTex.G − 0.5) × `GrimeAmount`(0) | −0.5〜0.5 |
| **hg**（Have Glass） | Fresnel(Exponent ← `HaveGlassExp`(3)、BaseReflectFraction 0) × `HaveGlass`(0) | 正面 0 〜 浅い角度 1 |

### 1.3 Base Color

1. b = `Tint` × Lerp(1, BaseTex.RGB, `BaseTexAmount`(1))
2. tone = 1 + tape×`TapeTone`(0.05) + pan×`PanelToneVar`(0.08) + wear×`WearTone`(0.12) + scuff×`ScuffTone`(0.6)
3. b × tone
4. Lerp(b, b × `HGTint`(1.12, 1.03, 0.85), hg) … 浅い角度で金〜銅のごく弱い色味
5. × Lerp(1, 0.62, `Wetness`) … 濡れると暗く

### 1.4 Roughness

1. r = Lerp(`RoughBase`(0.5), ORM.G, `ORMAmount`(1)) + `RoughAdd`(0)
2. Lerp(r, `TapeRough`(0.36), tape) … テープはパネルより少しつやがある
3. ＋ pan×`PanelRoughVar`(0.12) ＋ wear×`WearRough`(0.08) ＋ scuff×`ScuffRough`(0.25) ＋ grime×`GrimeRough`(0.2)
4. − hg × `HGRoughDrop`(0.22) … 浅い角度ほどつやが出る
5. Clamp(0.03〜1) → Lerp(…, `WetRoughness`(0.14), Wetness)

### 1.5 Metallic・Specular・AO

- Metallic = Saturate( Lerp(`MetalBase`(0), ORM.B, ORMAmount) + tape×`TapeMetal`(0.05) + pan×`PanelMetalVar`(0.08) + hg×`HGMetal`(0.3) )
  - RAM 塗装は誘電体だが、Have Glass V は金属の顔料で浅い角度にわずかな金属光沢が出る。正面は ORM の値（ほぼ 0）のまま。
- Specular = Saturate(`SpecularBase`(0.5) + hg×`HGSpecular`(0.25))。布・ゴムは SpecularBase 0.35。
- AO = Lerp(1, ORM.R, ORMAmount × `AOStrength`(1))

### 1.6 Normal（前と同じ）

Lerp((0,0,1), NormalTex, `NormalAmount`) ＋ Append(DetailNormal.RG × `DetailStrength`(0.2) × Lerp(1, 0.4, Wetness), 0)

### 1.7 Emissive

`EmissiveColor`(**既定 黒**) × Power( Min(`Heat`(0), `HeatClamp`(100)), `HeatPow`(1) )

- 既定の色を黒にした：C++ はノズルの部品の全マテリアルに `Heat` を入れるので、同じ部品の外板（MI_F35B_Skin）が光らないように。
- ノズルの外側（MI_F35B_Nozzle）：色 (0.35, 0.1, 0.02)、HeatClamp 3、HeatPow 2 → Heat 3 で 9 × 色。昼はほとんど見えない鈍い赤（実機の外側の金属は赤くならない。赤熱するのは内側のライナー）。
- 艦の灯火（MI_Ship_Light）：HeatPow 1・Heat 6 のまま（明るさとして使う）。

## 2. M_JetCanopy（金色のフレームレス・キャノピー）

設定（Details）：
- Shading Model = **Thin Translucent**
- Blend Mode = **Translucent Colored Transmittance**（Substrate のときの Thin Translucent の Blend Mode。Substrate なしなら Translucent）
- Translucency → Lighting Mode = **Surface ForwardShading**（Python では `TLM_SURFACE_PER_PIXEL_LIGHTING`。ほかの値だと「ThinTranslucent materials must use Surface Per Pixel Lighting」でコンパイルに失敗し、既定のマテリアルになる）
- Two Sided = オン

ノード：

| ノード | 値 | 理由 |
|---|---|---|
| Fresnel(Exponent ← `GoldExp`(4), BaseReflectFraction 0.04) × `GoldStrength`(1) → Saturate = **k** | 正面 0、浅い角度 1 | 金の膜（ITO・金の蒸着）は浅い角度ほど強く反射する |
| Base Color ← `GoldColor`(1.0, 0.74, 0.32) | | 金属の反射色（金） |
| Metallic ← Lerp(`MetalFront`(0.05), `MetalEdge`(0.85), k) | | 正面はガラス、浅い角度で金属のような金色の映り込み |
| Roughness ← `CanopyRoughness`(0.035) | | 磨いたアクリル |
| Specular ← `CanopySpecular`(0.5) | | |
| Opacity ← Lerp(`OpacityFront`(0.06), `OpacityEdge`(0.65), k) | | Thin Translucent では「表面の反射がどれだけ乗るか」。正面は中がよく見える |
| **Thin Translucent Material** 出力ノードの Transmittance Color ← Lerp(`TransmitFront`(0.93, 0.86, 0.66), `TransmitEdge`(0.6, 0.45, 0.18), k) | | 通る光の色。正面は高い透過率でわずかに琥珀、浅い角度は暗い金 |
| （同ノードの Surface Coverage はつながない＝1） | | |

Material Editor で：右クリック → 「Thin Translucent Material」で出力ノードを足し、Transmittance Color につなぐ。

## 3. M_JetPcd（パノラマ・コクピット・ディスプレイ）

設定：Opaque、Default Lit。画面の絵は UV 0〜1。

| ノード | 値 | 理由 |
|---|---|---|
| TexCoord[0] → `ScreenTex`(/Engine/EngineResources/Black, Color) | | 画面の絵（別の単位が作る。無ければ暗い） |
| pic = ScreenTex.RGB × `ScreenTexAmount`(1) + `ScreenBase`(0.12) | | 絵が無くても少し光る（バックライト） |
| 格子：cell = Abs(Frac(UV × Append(`GridU`(1280), `GridV`(400))) − 0.5) × 2 | 画素の真ん中 0、ふち 1 | 実機の画面に近い画素数（20×8 インチ） |
| line = SmoothStep(`GridLine`(0.7), 1, Max(cell.R, cell.G)) | 画素のすき間 | ComponentMask で R・G を分ける |
| fade = Saturate((`GridFadeEnd`(160) − PixelDepth) / `GridFadeRange`(110)) | cm | 50 cm より近いと格子がはっきり、160 cm より遠いと消える（ちらつき防止） |
| gmask = 1 − line × `GridDarken`(0.55) × fade | | |
| **Emissive** = pic × `ScreenColor`(0.55, 1.0, 0.7) × `ScreenBrightness`(60) × gmask | | 露出に負けない明るさ。昼の明るい操縦席でも読める値にする |
| Base Color ← `GlassTint`(0.006, 0.007, 0.008) | | 消えた画面は黒いガラス |
| Roughness ← `PcdRoughness`(0.05)、Specular ← `PcdSpecular`(0.5)、Metallic 0 | | つやのあるカバーガラス：外光（キャノピー・空）を映す（Lumen の反射） |

## 4. M_JetNozzleLiner（3BSM ノズルのセラミック・ライナー）

設定：Opaque、Default Lit、Two Sided（筒の内側から見る）。

| ノード | 値 | 理由 |
|---|---|---|
| h = Saturate(`Heat`(0) / `HeatMax`(3)) | | C++ は 0〜3 を渡す。上限で飽和 |
| dep = Saturate((Dot(LocalPosition, `DepthAxis`(1,0,0)) − `DepthStart`(−60)) / `DepthLength`(80)) | cm | ノズルの部品は機体の軸のまま（+X＝前＝エンジンの奥）。出口（−60 cm）で 0、ピボットの 20 cm 先で 1 |
| depth = Lerp(1, dep, `DepthAmount`(1)) | | 0 にすると奥行きなしで一様に光る |
| nz = Noise(Position ← LocalPosition, Scale 0.04, Levels 3, 0〜1) | | すすと熱のむら |
| blot = Lerp(1, nz, `Mottle`(0.35)) | | |
| hd = h × depth × blot | | |
| T = Lerp(`TempCold`(650), `TempHot`(1450), hd) → **BlackBody**(Temp) | K | 650 K でかすかな暗い赤、1450 K で橙〜黄。BlackBody は T⁴ で明るくなる |
| **Emissive** = BlackBody × `GlowStrength`(400) × Saturate(hd × 4) | | Heat 0 では光らない |
| Base Color = Lerp(`CeramicColor`(0.62, 0.58, 0.52), `SootColor`(0.12, 0.10, 0.09), (1 − nz) × `Soot`(0.4)) × (1 − hd × 0.6) | | 白っぽいセラミックにすす。熱いと拡散反射が減る（発光が主） |
| Roughness ← `LinerRoughness`(0.7)、Metallic 0 | | セラミックはつや消し |

## 5. ほかの MI（M_JetPBR の値）

| MI | Tint | Rough / Metal | ほか | 狙い |
|---|---|---|---|---|
| MI_F35B_Skin | 1 | テクスチャ | HaveGlass 1（マスクがあれば MaskAmount 1） | ガンメタルの RAM、浅い角度でわずかな金属光沢 |
| MI_F35B_Tape | (0.27, 0.29, 0.31) | 0.34 / 0.15 | HaveGlass 1、DetailStrength 0.06 | テープは少しつやがあり平ら |
| MI_F35B_Nozzle | (0.09, 0.075, 0.065) | 0.42 / 0.85 | EmissiveColor (0.35,0.1,0.02)、HeatClamp 3、HeatPow 2 | 焼けた金属、鈍い熱 |
| MI_Cockpit_Metal | (0.03, 0.03, 0.033) | 0.48 / 0.55 | GrimeTex、ScuffAmount 0.6、ScuffTone 2.5、ScuffRough −0.25、DetailScale 24 | つや消しの黒いアルマイト。傷は明るく、つやがある（下の金属が見える） |
| MI_Cockpit_PcdBezel | (0.018, 0.018, 0.02) | 0.5 / 0.45 | 同上（ScuffTone 2.0） | 画面の枠 |
| MI_Cockpit_Plastic | (0.02, 0.02, 0.022) | 0.72 / 0 | ScuffAmount 0.35、ScuffRough −0.15（手で触ってつやが出る） | |
| MI_Cockpit_Seat | (0.05, 0.05, 0.042) | 0.9 / 0 | T_Weave_N、Specular 0.35、汚れ | 布 |
| MI_Cockpit_Harness | (0.09, 0.1, 0.075) | 0.88 / 0 | T_Weave_N 0.7・14、Specular 0.35 | 帯の布 |
| MI_Cockpit_Rubber | (0.015, …) | 0.88 / 0 | Specular 0.35、擦れてつや（ScuffRough −0.3） | ゴム |
| MI_Cockpit_Warning | (0.65, 0.5, 0.03) | 0.6 / 0 | ScuffTone −0.5（塗装のはがれは暗い） | 黄黒の縞 |
| MI_Cockpit_Handle | (0.6, 0.45, 0.03) | 0.55 / 0 | 傷 | |
| MI_F35B_Intake | (0.55, 0.55, 0.53) | 0.5 / 0 | 汚れ | |
| MI_F35B_Glass | — | — | 親を M_JetCanopy に | |
| MI_Cockpit_PcdGlass | — | — | 親を M_JetPcd に | |
| MI_F35B_NozzleLiner | — | — | 親を M_JetNozzleLiner に、Heat 0 | |

艦（MI_Ship_*）・兵装・標的機の値は前のまま。

## 6. 作り直しの注意

- 既存の `M_*` は `delete_all_material_expressions` でなく、**アセットを消して作り直す**（UE 5.8 ではこの関数が `!IsRooted()` のアサートで落ちた）。MI は `clear_all_material_instance_parameters` してから親と値を入れ直す。
- ノードの入力名はエンジンの名前を聞く（`MEL.get_material_expression_input_names`）：Power の指数、Noise の Position、Thin Translucent の `TransmittanceColor`・`SurfaceCoverage`。
- Multiply などは出力が 1 つで `R`・`G` の出力名がない。チャンネルは ComponentMask で分ける。

## 7. 確かめたこと

（下の「結果」に画像の名前を書く）
