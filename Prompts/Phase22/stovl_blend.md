# フェーズ22 単位 6：STOVL_Blend の連動（2026-12-13）

ユーザーの追加要件「STOVL モード移行時の連動シーケンス（リフトファンドア開放 → 3BSM ノズル下方 90 度屈曲 → ロールポスト開放 → 補助インテーク開放）を、0.0〜1.0 の単一フロート変数（`STOVL_Blend`）で制御する」を、AnimBP なしで作った（ユーザーの決定：分けたスタティックメッシュ＋C++）。

| 何 | ファイル |
|---|---|
| 計算（エンジンなし） | `Source/MyProject/JetStovlMath.h` |
| 部品を動かす | `Source/MyProject/JetStovlRig.h/.cpp`（`UJetStovlRigComponent`） |
| 単体テスト | `SourceArt/Tools/phase22/tests/test_jet_stovl.cpp`（`run_unit_tests.bat` に入っている） |

## 1. 連動の表（`STOVL_Blend` 0 → 1）

各組は `STOVL_Blend` の決まった区間の中で 0 → 1 に動く。区間の中は ease-in-out（smoothstep `3t² − 2t³`：両端で速さ 0、真ん中で平均の 1.5 倍）。区間は重なるので、前の動きが終わりきる前に次が動き始める。

| 順 | 組（JSON の `group`） | 何が動く | 区間 | 0.2 | 0.4 | 0.6 | 0.8 |
|---|---|---|---|---|---|---|---|
| ① | `FanDoor` | リフトファン上部ドア（今は 70° 開く） | 0.00〜0.35 | 0.61 | 1 | 1 | 1 |
| ② | `FanLow` | ファン下部の扉・ベーン箱のルーバー | 0.10〜0.40 | 0.26 | 1 | 1 | 1 |
| ③ | `Nozzle` | 3BSM 0° → 90°（3 段が親子で連なる） | 0.25〜0.75 | 0° | 19° | 71° | 90° |
| ④ | `RollPost` | ロールポストの扉（左右） | 0.55〜0.85 | 0 | 0 | 0.07 | 0.93 |
| ⑤ | `AuxInlet` | 補助インテークの扉（左右） | 0.75〜1.00 | 0 | 0 | 0 | 0.10 |

- **1 → 0（通常飛行へ戻す）** は同じ曲線を逆にたどる。重みは `STOVL_Blend` だけの関数なので、補助インテーク → ロールポスト → ノズル → 下部扉 → 上部ドア の逆順に自然になる。
- **3BSM の最後の 5°（90 → 95°）**：`NozzleExtra`（0〜1）。飛行の決まり（`JetMath.h`）の「減速のときにノズルを 95° まで」に使う。ノズルが下りていない（`STOVL_Blend` の区間が 0）ときは効かない。ノズルの角度は `GetNozzleDeg()` で読める。
- **ノズルの各段**：JSON の `NozzleA`・`NozzleB`（別の単位が `NozzleC` を足しても同じ）は、それぞれ自分の `rot` × ノズルの重みを取る。親子で連なるので、合計の曲がりは JSON の設計の合計（今は 47.5 + 47.5 = 95°）× 重み。重みは `(90 × ease + 5 × ease × NozzleExtra) / 95`。
- 部品の名前には頼らず、**組の名前だけで動かす**（`FanVane*` などが増えても、`group` が `FanLow` ならこの表どおり）。知らない組の名前は、前と同じく `STOVL_Blend` に比例して動く。

区間を文字で描く（`[` で動き始め、`)` で終わり）：

```
STOVL_Blend 0.0       0.25      0.5       0.75      1.0
FanDoor     [=========)
FanLow         [========)
Nozzle               [=============)
RollPost                      [========)
AuxInlet                             [=======)
```

## 2. 脚・兵装庫・キャノピー

| 組 | 重み |
|---|---|
| `Gear`（1＝格納） | `GearDoor` の組が**無い**とき：`GearUp` を ease しただけ。**有る**とき：脚は 0.20〜0.80 |
| `GearDoor`（1＝開） | 0.00〜0.25 で開く → 0.75〜1.00 で閉じる（`GearUp` 0 と 1 の両端で閉じている）。脚は扉が開ききってから動き、動き終わってから扉が閉じる |
| `Bay`・`Canopy` | `BayOpen`・`CanopyOpen` を ease しただけ |

## 3. 時間で動かす（`SetStovlTarget`）

- `SetStovlTarget(Target, FullSeconds = 9)`：`STOVL_Blend` を一定の速さで `Target` へ近づける。`FullSeconds` は 0 → 1 の全部にかかる秒数（途中からなら残りの割合だけ）。`TickComponent` が進め、着いたらログ `JetStovl: reached 1.00 in 9.0 s (nozzle 90 deg)`。
- 速さは一定でも、各組は区間の中で ease されるので、部品はなめらかに動き始めて止まる。
- **直接入れる操作との両立**：`STOVL_Blend` を直接書いたら（コンソール `Jet.Stovl`・`Jet.Show`・ブループリント）、次の Tick でその値を新しい出発点かつ目標にして、時間の動きを止める（`SyncDirectWrite`）。`SetStovlBlendNow(v)` も同じ。
- コンソール：`Jet.StovlTo <0..1> [秒]`（ワールドの `UJetStovlRigComponent` を持つアクタ全部。ショーケースも、後の機体のポーンも）、`Jet.NozzleExtra <0..1>`。

### 時間の根拠

- 3BSM は 95° を 2.5 秒で回せる（約 38°/秒。`Phase22_F35B.md` 1 節、Wikipedia「Rolls-Royce LiftSystem」）。これは**上限**。
- 変換の全体（扉が開き、ドライブシャフトのクラッチがつながり、ノズルが下りる）にかかる時間の公式の値は、この作業では調べていない（1 節の調べた表にも無い）。依頼の目安「全体で約 8〜10 秒」の真ん中をとって **ゲームの仮定で 9 秒**（`JetStovlMath::DefaultConversionS`）。実機の値が分かったら、この定数だけ直す。
- 9 秒のとき、ノズルの区間は 0.5 × 9 ＝ 4.5 秒で 90°、最も速い所で 90 × 1.5 / 4.5 ＝ **30°/秒**。実機の上限（38°/秒）を超えない（単体テストで確かめている）。
- 脚の既定 6 秒（`DefaultGearS`）もゲームの仮定（今は脚を時間で動かす関数は作っていない。`GearUp` を直接入れる）。

## 4. UE で AnimBP なしに同じことを作る手順

1. **部品を分けたスタティックメッシュにする**（Blender の `f35b_*.py`）。動く部品はそれぞれのピボット（ヒンジ）を原点にして書き出す。JSON（`Content/CruiseShip/Jet/Data/F35B_parts_<単位>.json`）に、ピボットの位置（cm）と `Motion`：`{"<部品>": {"rot": [pitch, yaw, roll], "group": "<組>", "parent": "<親の部品>"}}` を書く。`rot` は組が 1 のときの相対回転（度）。
2. **組み立てる**（`AJetShowcaseActor::BuildAirframe`）：JSON を全部読み、部品ごとに `UStaticMeshComponent` を作り、`parent` があればその部品に、無ければ機体に付ける（親子で連なるノズルは段ごとに曲がりが積み重なる）。`FJetPartMotion { Part, Full=rot, Group, Parent, Base=休みの回転, Comp }` を作り、`UJetStovlRigComponent::AddPart` に渡す。
3. **`AddPart`** は組の名前を `JetStovlMath::EGroup` に 1 回だけ直して覚える（毎フレームの文字列比較なし）。`GearDoor` の組があれば脚の順番を有効にする。
4. **`Apply()`**（毎 Tick）：組ごとの重みを 1 回計算し（`JetStovlMath::GroupWeight`）、部品ごとに `SetRelativeRotation(Base + Full × 重み)`。
5. **動かす側**は `STOVL_Blend`（直接）か `SetStovlTarget`（時間で）だけを触る。AnimBP の「ブレンド値 → 各ボーンの回転」と同じ考え方を、区間と ease の表（`JetStovlMath.h` の定数）で書いている。区間を変えるときは定数と、この表と、単体テストを一緒に直す。

## 5. 確かめたこと

- 単体テスト `test_jet_stovl`：端（0・1）、区間の境界、0.2/0.4/0.6/0.8 の時点の順番、単調、逆向き、ノズルの段の合計、一定の速さで着く・行き過ぎない、ノズルの速さが実機の上限以下、脚の扉の順番、組の名前。
- エディタ版 -game（2026-12-13）：
  - `blend3`（`Jet.Show hover`＋`Jet.View chase`、`Jet.Stovl 0・0.2・0.4・0.7・1`、`blend3_sheet.png`）：0 で全部閉じる → 0.2 でファン上部ドアが半分ほど開き、ノズルはまっすぐ → 0.4 でドアが開ききり、ノズルが少し下がり始める → 0.7 でノズルがほぼ下 → 1 でノズルが真下。
  - `blend2`（`Jet.View hover` の横から、0〜1 を 0.2 ずつ＋`Jet.StovlTo`、`blend2_crop.png`）：ノズルは 0・0.2 でまっすぐ、0.4 で少し、0.6・0.8 で大きく、1 で真下。補助インテークの扉は 1 で初めてはっきり見える（0.8 では 0.10）。`Jet.StovlTo 0 9`・`Jet.StovlTo 1 9` がログ `JetStovl: 1.00 -> 0.00 (full conversion 9.0 s)` を出して動き、続く `Jet.Stovl 0` の直接入力で止まって入れ替わった。
  - ログに `Assertion` なし。
  - 横からの低い視点ではファン上部ドアが見えないので、ドアの順番は上からの `chase` の視点で確かめた。最初の 1 回（`blend1`）は、ゲームの窓にキーと視点が入らず、客船の始めの画面のままだった（撮り直しで直った）。
