# WAVE CREST — 豪華客船操船ゲーム

全長300mのオリジナル豪華客船「波頭（Wave Crest）」を操船し、港を出て3つのブイゲートを通過し、北東の港に着岸させるゲームです。
モデルは Blender、組み立てとゲームロジックは Unreal Engine 5.8 で作っています。ゲームロジックは Blueprint が中心で、航路計画（フェーズ10）だけ C++（`Source/MyProject`）です。C++ のビルドには Visual Studio 2022 以降の「C++ によるゲーム開発」が必要です。

## 遊び方

1. Unreal Editor で `Content/CruiseShip/Maps/L_Harbor` を開き、プレイ（Alt+P）します。
2. ゲーム画面を一度クリックしてから操作します。
3. タイトル画面で **Space**（または Enter）を押すと出港できます（それまでテレグラフは動きません）。
4. 緑のブイを左、赤のブイを右に見て（IALA-B 方式）3つのゲートを順に通過します。
5. 北東のターミナル前で、**速度 2ノット以下・向きのずれ 15度以内** で止まるとクリアです。
6. クリア画面で Space を押すと最初からやり直せます。

### 操作

| キー | 操作 |
|---|---|
| W / S | テレグラフを1段上げる／下げる（全速後進・半速後進・停止・微速・半速・全速）。2軸モードでは左舷の主機 |
| A / D | 舵（標準・リアル：押している間、舵角の号令が増減し、離してもそのまま／カジュアル：押している間だけ切れる） |
| X | 舵中央（舵角 0° の号令） |
| G | 2軸モードの切り替え（左右の主機を別々に操作） |
| I / K | 2軸モードで右舷の主機を1段上げる／下げる |
| R | 操船モードの切り替え（港にいる間だけ：カジュアル → 標準 → リアル） |
| M | 電子海図（航路計画）を開く／閉じる（港でも航海中でも） |
| 左クリック／ドラッグ | 海図：変針点を追加（線の上なら途中に挿入）／点をつかんで移動 |
| 右クリック | 海図：変針点を削除 |
| ホイール／矢印キー | 海図：拡大・縮小／移動 |
| [ ] ／ , . | 海図：選んだ点の予定速度／旋回半径を変える |
| U | 海図：自動提案（最短 → 燃料節約 → 揺れが少ない → 到着時刻に合わせる） |
| V | 海図：ハーバーラン（ゲートあり）↔ 自由航海（ゲートなし）の切り替え（出港前） |
| Z ／ O ／ L | 海図：保存先（航路1〜3）の切り替え／保存／読み込み |
| J | 海図：今の位置から航路を引き直す |
| N | 海面の航路ガイドの表示切り替え |
| 1 / 2 / 3 / 4 | 自動操船：針路保持／速度保持／航路追従／自動着岸（もう一度押すと解除） |
| 0 | 自動操船をすべて解除 |
| 7 / 8 / 9 | 自動操船：到着予定に合わせる／目標線の表示／早送り（×1・×2・×4・×8） |
| P | アシスト段階の切り替え（港にいる間だけ：すべて手動 → 針路・速度だけ → 航路まで → 着岸まで） |
| Q / E | バウスラスター（4ノット以下で効く） |
| C | カメラ切り替え（追従 → ブリッジ → 俯瞰） |
| B | 波面カメラ：海面すれすれで波に乗るカメラ（船首の斜め前 → 船尾の斜め後ろ → 船体のすぐ横 → 元のカメラ）。嵐の波の高さがよくわかる |
| H | タグボートを呼ぶ／離す（出港時は自動で岸壁から引き離し、入港時は着岸先の 900 m 手前で来て岸壁へ押す） |
| ← → | 真横に動く（船首・船尾スラスター。4 kn 以下） |
| マウス | ブリッジ視点で見回す |
| T | 時刻の切り替え（夕方 → 夜 → 昼） |
| Y | 天候の切り替え（港：快晴 → 曇り → 雨 → 霧 → 嵐 → 雪 → 天候変化、約4秒。航海中：天候変化を除く6種類、約40秒かけて変わる） |
| O | 世界地図を開く／閉じる（世界の航海の計画・早送り・再開） |
| Tab | 外洋の簡易 PPI レーダーの表示／非表示（外洋航行中のみ） |
| Space / Enter | 出港／やり直し |
| F1 | 操作ガイド（今使えるキーをキーの形で右上に表示。状況で中身が変わる）の表示／非表示 |
| Tab | PPI レーダーの表示／非表示（世界の航海の外洋でだけ。フェーズ17） |
| F | 機関室に入る／出る（港にいる間だけ） |
| ↑ / ↓ | 機関室：スロットを選ぶ |
| ← / → | 機関室：部品を選ぶ（選んだ部品がスロットにはまって見えます） |
| B | 機関室：購入して装着（持っている部品は装着だけ） |

### 機関室（エンジンの組み立て）

出港前とクリア後は、F で機関室に入れます。6つのスロットに部品をはめると、船の性能が変わります。

| スロット | 部品（最初の装備 → 上位） |
|---|---|
| 主機 | ディーゼル → LNG（燃費がよい）／ガスタービン（速い・燃費が悪い）／ハイブリッド電気推進（静か・燃費最良・電力を多く使う） |
| 過給機 | なし → シングル／ツイン（加速が上がり、燃費が下がる） |
| 推進器 | 固定ピッチ → 可変ピッチ（加速と後進がよい）／アジポッド（旋回 +40%、6 ノット以下でも回頭できる、電力 18MW） |
| 舵 | 標準舵 → 高揚力舵（アジポッドのときは使わない） |
| バウスラスター | 小 → 中 → 大（着岸が楽になる） |
| 発電機 | 20MW → 30MW → 45MW |

- 船内で使う 10MW と部品の電力の合計が発電機の容量を超える組み合わせは組み立てられません。理由は画面の下に表示されます。
- 画面下のバーは、灰色が今の構成、水色が選んでいる部品に替えた場合です。数値がよくなる項目は緑、悪くなる項目は赤で表示されます。
- 推進器を替えると、船体の外側も可変ピッチプロペラやアジポッドに変わります（アジポッドのときは舵が消えます）。

### 燃料と報酬

- 出港すると燃料が満タンになり、速度の3乗に比例して減ります（全速で、ディーゼルなら約 10%/分、ガスタービン＋ツインターボなら約 17%/分）。
- 残りが 15% 以下になると出力が 50%（速度で約 79%）に、0% になると 10%（約 46%）に落ちます。
- 着岸すると、報酬 50,000 ＋ ★1つにつき 25,000 から燃料代（使った % × 300）を引いた額がもらえます。最初の所持金は 30,000 です。
- 所持金・持っている部品・構成は自動でセーブされます（`Saved/SaveGames/ShipLoadout.sav`）。このファイルを消すと最初からになります。

### 航路計画（電子海図）

M で海図を開くと、水深の色分け・等深線・ブイ・灯台・進入禁止の工事区域・通航分離帯（北東行きは右側のレーン）が描かれた海図に、今の航路が出ます。

- 最初は自動提案の航路（ハーバーランならゲート1〜3を通る航路）が入っています。左クリックで変針点を足し、ドラッグで動かし、右クリックで消せます。変針点は出発と到着を含めて8つまでです。
- 区間ごとに距離・針路・予定速度・所要時間が出ます。合計では距離、到着予定（出港から何分後か）、燃料の見込みが出ます。
- 航路を変えるたびに安全チェックをします。
  - **危険（赤）:** 浅瀬（喫水 8m＋余裕 2m より浅い所）、陸地、工事区域、150° を超える折り返し。直すまで出港できません。
  - **注意（黄）:** 旋回半径が船の性能より小さい、角が急で曲がりきれない、分離帯の逆走、分離帯の中央、嵐の予報。Space をもう一度押すと出港できます。
- 航海中は画面上部に、次の変針点までの距離と針路、航路からの横ずれが出ます。300m 以上外れると警告が出ます。自分で戻るか、M→J で今の位置から引き直してください。
- 着岸すると、到着予定との差・使った燃料・無視した注意の数から航路を評価して、報酬に反映します（予定との差が1分以内なら ×1.1、無視した注意1件ごとに −5%）。
- V で自由航海にすると、ゲートを通らずに北東ターミナルを目指せます。

### 自動操船（オートパイロット）

- 1 で針路、2 で速度、3 で海図の航路を自動でたどります。4 は自動着岸で、航路の最後の区間で岸壁に近づくと減速・平行・停止まで自動で行います。
- 舵・テレグラフ・スラスターを手で触ると、その部分の自動操船が外れます。いつでも手動に戻せます。
- 前方 2 分以内に浅瀬や陸地があると、警告と回避針路が出ます。
- 9 の早送りは、警告中・着岸中・海図を開いている間・4kn 以下では自動で等速に戻ります。
- 報酬は手動着岸で ×1.1、自動着岸を使うと ×0.8 です。
- 風が強い（35kn 超）と着岸の限界に近いと警告します。岸壁の線に乗れないときは自動着岸を中止して手動に戻します。

### 操船モード（リアルさ）

出港前に R で選べます（最初は「標準」、選んだモードはセーブされます）。

| モード | 止まるまでの距離（全速→全速後進） | 号令の復唱 | そのほか |
|---|---|---|---|
| カジュアル | 約 210m | なし（すぐ効く） | 舵は離すと戻る。岸壁の影響・潮流なし |
| 標準 | 約 460m（約 90 秒） | 約 1 秒 | 前進↔後進の切り替えに 8 秒。舵は号令を保持 |
| リアル | 約 940m（約 3 分） | 約 1.8 秒 | 前進↔後進の切り替えに 20 秒 |

- **号令と復唱**：テレグラフと舵は号令として出し、画面下に「号令：面舵 15° …（復唱待ち）」→「操舵手『面舵 15°、ヨーソロー』」と出てから実際に効きます。
- **ピボットポイント**：前進中は船首から約1/3の点を中心に回るので、舵を切ると船尾が外側へ振り出されます。後進中は船尾寄りが中心になります。
- **2軸**：G で左右の主機を別々に操作できます。片方を前進、もう片方を後進にすると、その場で向きを変えられます。
- **岸壁の影響**：岸壁の近くを速く走ると、船尾が壁に吸い寄せられ、船首は押し返されます。
- **潮流**：港の入口からゲート2までの間に、北向きの約 1.5 kn の流れがあります（画面下に「潮流あり」と出ます）。
- **乗客の快適度**：大きな横揺れ、速いままの急旋回、急な加減速で下がり、揺れがおさまると少しずつ戻ります。報酬は快適度に応じて 60%〜100% になります。嵐では波を正面から受けるほど揺れが小さくなります。
- 画面下の計器：回頭角速度（°/分）、舵角、左右の主機の回転、快適度、操船モード。

### 天候

出港前に Y で天候を選べます（選んだ天候はセーブされます）。画面の左上に、今の天気・風向きと風速・視程・予報・報酬の倍率が出ます。

| 天候 | 見た目 | 操船への影響 | 報酬 |
|---|---|---|---|
| 快晴 | 青空、穏やかな海 | ほぼなし（練習向け） | ×1.0 |
| 曇り | 厚い雲、少し暗い | 風 14 kn、波が少し高い | ×1.1 |
| 雨 | 雨粒、海面の雨の波紋、窓の水滴とワイパー、濡れた甲板 | 風 22 kn、波が高く揺れる、視程 5 km | ×1.3 |
| 霧 | 濃い霧（視程 300 m）、灯りが明るく見える | 風はほぼなし | ×1.4 |
| 嵐 | 暗い空と積乱雲、大雨、雲の中で光る稲妻、高い波、船首と波頭のしぶき | 風 45 kn で横に流される、大きく揺れる、向かい波で最大15%減速 | ×1.8 |
| 雪 | 雪と白い空気、甲板や岸壁に雪が積もる | 風 12 kn、視程 3 km | ×1.4 |
| 天候変化 | 出港時は快晴、出港の90秒後から嵐に変わる | 予報にあと何秒で変わるかが出る | 最大 ×1.8 |

- 横風で流される量は、止まっているときがいちばん大きく（嵐の真横風で約 1.6 kn）、速く走るほど小さくなります。上位のバウスラスターなら押し返せます。
- 加速の高いエンジン構成ほど、向かい波での減速が小さくなります。
- 嵐の中の着岸は、許される速度と向きのずれが 1.5 倍に緩みます。
- 報酬は、航海中に出会ったいちばん厳しい天候の倍率で増えます。

### 評価（★1〜3）

- 着岸すれば ★1
- 岸壁への接触が0回なら +1
- 着岸位置のずれ 25m 以内かつ向きのずれ 5度以内なら +1

### 内装（フェーズ12）

船内の部屋を、部品の組み合わせで自動で組み立てます。部屋は `ARoomBuilder`（C++）をレベルに置き、部屋の種類・テーマ・シードを選んで作ります。

- **部屋の種類（8種）:** 内側客室・海側客室・バルコニー付き客室・スイート・メインダイニング・カフェ・バー・図書室・アトリウム（2層吹き抜け）
- **テーマ（6種）:** アールデコ・モダン・クラシック航海・和風・トロピカル・ラグジュアリー。床・壁・家具の素材と色、装飾の壁、ドアや柱の形、照明の色を変えます。
- シードを変えると家具の配置と装飾の壁が変わります。`bLockFurniture` で今の配置を固定できます（テーマは変えられます）。
- 確認用のレベルは `L_InteriorLab` です。詳しくは `Prompts/Phase12_Interior.md` を見てください。

## 調整できる値（BP_CruiseShip）

レベル上の船（または `Content/CruiseShip/Blueprints/BP_CruiseShip`）の詳細パネルで変更できます。

### Ship|Tuning（操船）

| 変数 | 既定値 | 意味 |
|---|---|---|
| MaxSpeedKnots | 22 | 全速時の最高速度（ノット） |
| TimeToMaxSpeed | 60 | 停止から最高速度までのおよその秒数（カジュアルの場合。標準・リアルは操船モードの Inertia 倍になる） |
| AsternPower | 0.6 | 後進の出力（前進に対する割合） |
| MaxRudderAngle | 35 | 舵角の最大（度） |
| RudderTurnRate | 6 | 舵が動く速さ（度/秒） |
| MaxYawRate | 1.6 | 全速・舵いっぱいでの旋回速度（度/秒） |
| YawInertia | 0.35 | 旋回の慣性（小さいほど遅れて反応・長く回り続ける） |
| ThrusterYawRate | 0.5 | バウスラスターの回頭速度（度/秒） |
| ThrusterMaxSpeedKnots | 4 | スラスターが効く上限速度（ノット） |
| ThrusterSideSpeed | 60 | スラスターで横に動く速さ（cm/秒） |
| RollAmplitude / PitchAmplitude | 0.5 / 0.25 | うねりによる横揺れ・縦揺れ（度） |
| SwellPeriod | 9 | うねりの周期（秒） |
| TurnHeelFactor | 0.8 | 旋回時の傾き |
| PropellerRevsPerSec / RadarDegPerSec | 2 / 72 | プロペラ・レーダーの回転の見た目 |

### Ship|Camera

| 変数 | 既定値 | 意味 |
|---|---|---|
| LookSensitivity | 0.6 | ブリッジ視点のマウス感度 |
| BridgeEyeLocation | (8700, 0, 4265) | ブリッジ視点の目の位置（cm、操舵輪の後ろ・床から1.65m） |

### Ship|Mission（ミッション）

| 変数 | 既定値 | 意味 |
|---|---|---|
| Gate1 / Gate2 / Gate3 | (80000,0) / (170000,40000) / (240000,110000) | ゲート中心（cm） |
| GateRadius | 15000 | ゲート通過とみなす半径（cm） |
| BerthLocation / BerthHeading | (300000,150000) / 0 | 着岸位置と向き |
| BerthRadius | 6000 | 着岸とみなす距離（cm） |
| DockMaxSpeed / DockMaxHeadingErr | 2.0 / 15 | 着岸条件の速度（ノット）と向きのずれ（度） |
| QuayA / QuayB | (x, 岸壁面のy, 半分の長さ) | 接触判定に使う岸壁の位置 |

### 操船モードと Ship|Tuning の追加分（フェーズ9）

モードごとの数値は `Content/CruiseShip/Data/DA_Realism_<Casual|Standard|Real>` にあります（Inertia＝慣性の倍率、RpmTime＝主機が全速になる秒数、RevDelay＝逆転待ち、Brake＝前進中の後進の効きの低下、Repeat＝復唱の遅れ、HoldRudder＝舵の号令を保持、Pivot、ComfortW＝快適度の厳しさ、Bank、Current、TwinYaw）。

| 変数（BP_CruiseShip） | 既定値 | 意味 |
|---|---|---|
| PivotFwdCm / PivotAsternCm | 5000 / -7500 | ピボットポイントの位置（船の中央からの距離、cm） |
| OrderRudderRate | 15 | A/D を押している間に舵角の号令が変わる速さ（度/秒） |
| BankRange / BankSuctionCms / BankYawRate | 6000 / 120 / 0.4 | 岸壁の影響が届く距離・吸い寄せの強さ・船首を押し返す強さ |
| CurrentCenter / CurrentVel | (120000, 15000, 半径 25000) / (0, 80) | 潮流の場所と流れ（cm/秒） |
| ComfortRecover | 0.3 | 快適度が戻る速さ（%/秒） |

### Weather|Tuning（天候）

天候の見た目と強さは `Content/CruiseShip/Weather/DA_Weather_〇〇`（6つの DataAsset）を開いて直接書き換えられます。切り替えの速さなどは、レベル上の `BP_WeatherManager` で変更できます。

| 場所 | 変数 | 既定値 | 意味 |
|---|---|---|---|
| BP_WeatherManager | StartPlan | 0 | セーブがないときの最初の天候（0 快晴 〜 5 雪、6 天候変化） |
| BP_WeatherManager | BlendTime / PortBlendTime | 40 / 4 | 航海中・港での天候の切り替えにかかるおよその秒数 |
| BP_WeatherManager | ChangeAfter | 90 | 「天候変化」で、出港から嵐に変わり始めるまでの秒数 |
| BP_WeatherManager | LightningGapMin / Max | 4 / 12 | 雷の間隔（秒） |
| BP_WeatherManager | FlashLux | 8000 | 雷の光の強さ |
| BP_CruiseShip | WindDriftFactor | 0.035 | 風で流される強さ（風速に対する割合） |
| BP_CruiseShip | LowSpeedDriftKn | 8 | この速度で流され方が半分になる（ノット） |
| BP_CruiseShip | HeadSeaBeamShare | 0.3 | 横波・追い波でも残る減速の割合 |

DataAsset の主な項目：WindDir（風が吹いてくる方角、北=0°・東=90°）、WindKn（風速）、WaveSet（波 0 穏やか〜3 嵐）、WaveMul（揺れの倍率）、SpeedLoss（向かい波での減速）、FogDensity（霧）、Rain / Snow（降る量）、Wet / SnowCover（濡れ・積雪）、Lightning（雷）、RewardMul（報酬）、DockEase（着岸のゆるさ）。

### 部品の数値（CT_EngineParts）

部品ごとの数値は `Content/CruiseShip/Data/CT_EngineParts`（カーブテーブル）にあります。エディタで開いて直接書き換えるか、`SourceArt/Data/EngineParts.csv` を編集して再インポートしてください。部品の表示名は `ST_EngineParts`（ストリングテーブル）にあります。

| 列 | 意味 | 列 | 意味 |
|---|---|---|---|
| 0 | 最高速度（ノット。主機は基準値、ほかは加算） | 7 | 騒音（効果音の組み込み時に使う予定） |
| 1 | 加速の増減（0.25 = +25%） | 8 | 後進の出力（推進器のみ） |
| 2 | 旋回の増減 | 9 | 舵の動く速さ（度/秒） |
| 3 | 燃費（全速時の t/h、主機のみ） | 10 | スラスターの回頭速度（度/秒） |
| 4 | 燃費の増減 | 11 | スラスターの横移動（cm/秒） |
| 5 | 必要電力（MW） | 12 | 発電機の容量（MW） |
| 6 | 価格 | 13 | スラスターが効く上限速度（ノット） |

計算方法：最高速度 = 合計、0→最高速度の秒数 = 60 ÷ (1 + 加速の合計)、旋回 = 1.6°/秒 × (1 + 旋回の合計)、燃料消費（%/分）= 燃費 × (1 + 燃費の増減の合計) × 1.1 × 出力比³。

### 船内を歩く（V）

- 航海中でも港でも、V で操船席を離れて乗客として歩けます。もう一度 V で操船に戻ります。
- 航海中に歩き始めると、船は自動で航路追従と自動着岸に切り替わります（アシスト段階が低いときは針路・速度の保持）。操船に戻っても自動のままなので、0 で解除します。
- 操作は WASD で歩く、Shift で走る、マウスで見回す、E でドアです。
- デッキ7（海側客室・スイート・図書室・カフェバー・ダイニング・ロビー）の客室の窓から、本物の海が見えます。ドアからプールデッキ・船首・船尾の甲板に出られます。
- デッキ7 の船尾側（後ろの横通路の先）にカジノがあります（フェーズ19a：部屋と家具だけ。スロット 48 台・ブラックジャック・ルーレット・カリビアンスタッド・バカラの台・両替所・バー）。プールデッキへの出口はカジノの奥の壁にあります。遊べるようになるのはフェーズ19b 以降です（`Prompts/Phase19_Casino.md`）。
- 内装は、素材の凹凸とムラ、カーテン・廻り縁などの作り込み、食器・本・タオルなどの小物つきです。今いる部屋だけ照明が影を落とします（`Prompts/Phase12c_InteriorRealism.md`）。
- 詳しくは `Prompts/Phase12b_WalkMode.md` を見てください。

### リアルな質感と海（フェーズ13）

- **船体:** 外板の溶接線、喫水線の汚れと水垂れ、さび、煙突のすすを、近くでも遠くでも繰り返しが目立たない PBR マテリアル（`M_ShipPBR`）で描きます。雨で濡れ、雪が積もります。
- **マーキング:** 船名「WAVE CREST 波頭」、船籍港 AOSHIO（いずれも架空）、喫水標、球状船首の印、救命ボートの番号をデカールで描いています。
- **波:** 風速と吹送距離から JONSWAP スペクトルで波を作り（`UJonswapWaveGenerator`）、風浪とうねりを重ねます。天候の風が強いほど、波は高く、白波・海面の霧・吹き飛ぶしぶきが増えます（`SeaStateDirector`）。
- **揺れ:** 船の揺れは、画面に描いている波そのものを船体の下で読んで決めます（`WaveMotion`）。
  - 嵐の沖では横揺れ 3° 台、快晴ではほぼ揺れません。浅い所では波が弱まります。
  - 快適度も実際の横揺れで減ります。
- **航跡:** 船尾から V 字に開くケルビン波・プロペラの後ろの白い流れ・舷側の泡を海面に描き、時間とともに薄くなります。
- 詳しくは `Prompts/Phase13_Realism.md` を見てください。


### VFX：海・しぶき・空（フェーズ15）

- **海：** リアルタイムの FFT の海（GPU）を 3 枚重ねています（1000・180・32 m）。波頭が折れ込む所に泡が立ちます。
- **航跡：** 泡は船が実際に通った軌跡に沿って残るので、旋回すると弧を描きます。約 70 秒で薄くなります。
- **しぶき：**
  - 船首：水塊・細かい水滴・霧の 3 層です。船首が波頭に突っ込むと強く上がります。
  - 風：風速 28 kn 以上で、砕ける波頭から風下へ飛びます。
- **雨の波紋：** 雨の日は、近くの水面が雨粒で細かくざらつきます。
- **雲：** 天気ごとに変わります。快晴は積雲、雨・雪・嵐は空一面の雲で、嵐の中には積乱雲もあります。
- **夜：** 星空と月があり、露出は夜に合わせて暗めになります。曇り・霧の夜は星が見えません。
- **稲妻：** 嵐では、雲の中が一瞬光り、海面が照らされます。
- **空気：** 曇り・霧では空が灰色がかり、雨・霧・厚い曇りのときはボリューメトリックフォグが出ます。
- **fps の目安（Shipping、1600×900）：**
  - 曇りの港：約 170〜190
  - 嵐の上からのカメラ：約 140
- 詳しくは `Prompts/Phase15_VFX.md` を見てください。

### 世界の航海（フェーズ16・17）

実在の港どうしを、本物の距離で航海できます。天気は、その場所と日時の実際の予報です。

1. 港で **O** を押すと、世界地図が開きます。
2. 出発港・寄港地・到着港を順にクリックします（最大 7 港・6 区間。右クリック／**BackSpace** で末尾 1 港を戻し、**Shift＋右クリック**／**Delete** で全解除）。航路、距離、所要時間、区間ごとの予想燃料消費、経由する運河や海峡が出ます。**Enter**（または **Space**）でその航海に決めます。
3. 地図を閉じ、いつもどおり出港します。港から 2 km 離れると外洋に出ます（タグボートは外洋では非表示になり呼べません）。
4. 外洋で O を押し、**1〜4** で早送りを ×1・×10・×100・×1000 に切り替えます。
   - ×10 以上は航路に沿って自動で進み、3D の船も針路と巡航速力に滑らかに追従します。
   - 到着港まで 20 km になると、×1 に戻ります。
5. 寄港地・到着港では、3 つのゲートを通って北東ターミナルに着岸します。
   - **寄港地**：着岸すると区間評価と小計報酬が支給され、燃料が自動で満タン補給されて次の区間の出港待ちになります。
   - **最終到着港**：着岸すると「航海完了」となり、セーブデータが消去されます。

- **港**：約 250（客船が入れる世界の大きな港）。航路は航路網の最短経路で、北極航路と、大型客船の通れない運河（コリント・キール）は使いません。
- **区間評価と報酬**：距離・ETA との差・いちばん厳しかった天気・乗客の快適度を集計し、★1〜3 と航海倍率（`VoyageRewardMul`）を算出して、寄港地ごと・最終到着時に支給します。
- **外洋の燃料**：距離と速さの 3 乗則で消費します（18 kn 巡航・標準機関で満タン約 9,000 海里、機関室の省燃費部品が連動）。15% 以下で注意（速度上限 79%）、0% でも 46% の非常低速で航行を続けられ、寄港地に着岸すると自動で満タン補給されます。
- **外洋の他の船とレーダー**：世界の航路網上の約 300 隻に加え、自船航路の近隣を走る AI 船（大型コンテナ船・バルカー／タンカー・中型客船の 3 船種）を 30 km 圏内で最大 12 隻まで 3D 表示します。外洋航行中は左端の速度パネルの上に簡易 PPI レーダー（10/20/30 km リング・針路ベクトル・CPA/TCPA、濃霧でも探知）が表示され、**Tab** で表示を切り替えられます。世界地図（**O**）にも近隣の AI 船が出ます。
- **天気**：Open-Meteo の予報（7 日先まで）で、風・雨・雪・雲・霧・雷・波・うねりが変わります。太陽は本物の日時と位置で動きます。
  - インターネットにつながっていないときは、最後に取れた天気を使います。それも無いときは、Y で選んだ天気です。
  - 送るのは船の緯度・経度だけです。
- **セーブ**：外洋にいる間は、1 分ごとと終了時に、航海（寄港地・現在区間・残燃料・区間テレメトリを含む）を自動で保存します。次に起動したとき、世界地図に「保存した航海」が出て、**R** で再開できます。
- **港の見た目（フェーズ18）**：寄港地・到着港の規模や地域（緯度・経度）に応じて、国際ハブ港・南国リゾート港・北欧フィヨルド港・地中海丘陵港・工業海峡港の **5 種類の架空港** へ `L_Harbor` 内でシームレスに切り替わります（地形・ターミナル・街並み・防波堤に加え、3 ゲートの並びや右舷／左舷着岸・180° 逆向き進入などのアプローチも変化します）。
- **出典**：
  - 航路網：Eurostat SeaRoute（EUPL-1.2）
  - 地図と港：Natural Earth（パブリックドメイン）
  - 天気：Open-Meteo.com（CC BY 4.0、非商用の無料枠）
- 詳しくは `Prompts/Phase16_RealVoyage.md`・`Prompts/Phase17_VoyagePolish.md`・`Prompts/Phase18_HarbourVariety.md` を見てください。
## exe（Windows 版）の作り方

- 出力先：`Packaged/Windows/MyProject.exe`（フォルダごと配布。約 740MB）。起動すると港（L_Harbor）から始まり、1920×1080 のウィンドウで開きます。
- 作り直すときは、エディタを閉じて PowerShell で次を実行します（約 1〜15 分。ログは `Saved/package_log.txt`）。

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=C:\UnrealProjects\MyProject\MyProject.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive "-archivedirectory=C:\UnrealProjects\MyProject\Packaged" -utf8output -unattended -nocompileeditor
```

- 設定は `Config/DefaultGame.ini` と `DefaultEngine.ini` にあります。
  - 起動マップと、exe に入れるマップ（L_Harbor・L_InteriorLab）
  - 常に入れるフォルダ（Materials/Decals・Weather）
- MCP 関連のプラグインはエディタ専用で、exe には入りません。
- C++ に UPROPERTY を足したら、先にエディタ（MyProjectEditor）をビルドしてからパッケージを作ってください。古いエディタでデータを変換すると、exe の起動時に「Bad export index」で落ちます（`-nocompileeditor` を付けると、エディタのビルドが省かれます）。
- `-walkfps` を付けて起動すると、歩くモードの説明の行に fps を表示します。
- セーブデータは、遊ぶ PC の `%LOCALAPPDATA%\MyProject\Saved\SaveGames` に保存されます。
- 新しいマップや、C++ からパスで読むアセットを足したら、`DefaultGame.ini` の MapsToCook / DirectoriesToAlwaysCook にも追加してください。

## フォルダ構成

| 場所 | 内容 |
|---|---|
| `Content/CruiseShip/Maps/L_Harbor` | メインのレベル |
| `Content/CruiseShip/Blueprints/BP_CruiseShip` | 船（操船・カメラ・ミッション・演出・機関室・燃料） |
| `Content/CruiseShip/Blueprints/SG_ShipLoadout` | セーブデータ（所持金・持っている部品・構成） |
| `Source/MyProject` | C++：航路計画 `ARoutePlanner`（レベルの RoutePlanner）、`FRouteWaypoint`、`URouteSaveGame`（`Saved/SaveGames/Route1〜3.sav`） |
| `Content/CruiseShip/UI/WBP_Chart`, `T_Chart` | 電子海図の画面と海図の画像 |
| `Content/CruiseShip/Data` | CT_EngineParts（部品の数値）、ST_EngineParts（部品の表示名）、PDA_Realism と DA_Realism_〇〇（操船モード） |
| `Content/CruiseShip/Weather` | BP_WeatherManager（天候の切り替え）、PDA_Weather と DA_Weather_〇〇（天候の設定）、WW_〇〇（波のプリセット） |
| `Content/CruiseShip/UI/WBP_ShipHUD` | 計器表示とミッション表示（燃料・報酬を含む） |
| `Content/CruiseShip/UI/WBP_EngineWorkshop` | 機関室の画面 |
| `Content/CruiseShip/Input` | 入力（IA_* と IMC_Ship） |
| `Content/CruiseShip/Meshes`（`Port/`・`Engine/`・`Weather/` を含む） | 船・操舵室・港・機関室と部品・窓の水滴面とワイパーのメッシュ |
| `Content/CruiseShip/Materials` | M_ShipBase（共通・濡れと積雪に対応）、M_ShipGlass（夜に光る窓）、M_RainGlass（窓の水滴）、MI_Clouds（雲）、MPC_World（Night・Wet・SnowCover・Fog・Rain）、MI_* |
| `Content/CruiseShip/FX` | NS_BowSpray（船首のしぶき・3 層）、NS_Wake（航跡）、NS_FunnelSmoke（煙）、NS_Rain（雨）、NS_Snow（雪） |
| `Content/CruiseShip/Skills` | AI 向けのプロジェクト規約スキル |
| `SourceArt/CruiseShip.blend` | Blender の元データ（船・操舵室・港） |
| `SourceArt/*.fbx`, `SourceArt/Port/*.fbx`, `SourceArt/Engine/*.fbx` | 書き出した FBX |
| `SourceArt/Data` | 部品の数値（EngineParts.csv）と表示名（EnginePartNames.csv） |
| `SourceArt/Tools/build_engine_room.py` | 機関室と部品を作る Blender スクリプト |
| `SourceArt/Tools/phase7` | フェーズ7で Blueprint と画面を組み立てたスクリプト |
| `SourceArt/Tools/build_weather_props.py`, `SourceArt/Weather/*.fbx` | 窓の水滴面とワイパーを作る Blender スクリプトと書き出した FBX |
| `SourceArt/Tools/phase8` | フェーズ8で天候の仕組みを組み立てたスクリプト |
| `SourceArt/Tools/phase9` | フェーズ9で運動モデルと操船モードを組み立てたスクリプト（`sim9.py` は停止距離の計算） |
| `SourceArt/Tools/chartgen.py` | 水深の関数から水深の格子・海図の画像・提案航路を作る（`SourceArt/Data`）。`build_seabed.py`（海底メッシュ）、`build_route_guides.py`（海面のガイド）も同じ水深を使う |
| `SourceArt/Tools/phase10` | フェーズ10の設定・配線スクリプト（RoutePlanner の配置と、水深データ・提案航路の流し込み） |
| `Content/CruiseShip/Maps/L_InteriorLab` | 内装の確認用レベル（部屋のテーマ・配置・種類を並べたもの） |
| `Content/CruiseShip/Interior` | 内装：`Modules`（部品）、`Furniture`（家具）、`Materials`（M_Interior・M_InteriorGlass・模様のテクスチャ）、`Themes`（DA_Theme_〇〇 とテーマごとの MI）、`Data`（DA_RoomType_〇〇・DA_FurnitureSet_〇〇・DA_InteriorKit） |
| `Source/MyProject/RoomBuilder.*`, `InteriorTypes.h` | C++：部屋の組み立て `ARoomBuilder` と内装のデータの型 |
| `SourceArt/Tools/build_interior.py`, `SourceArt/Interior` | 内装の部品・家具・模様のテクスチャを作る Blender スクリプトと、その書き出し（`Interior.blend`・FBX・PNG） |
| `SourceArt/Tools/phase12` | フェーズ12の取り込み・設定・配置スクリプト |
| `SourceArt/Audio/*.wav` | 合成した効果音（汽笛・エンジン・波） |
| `SourceArt/Tools` | MCP 操作用スクリプト、効果音の合成スクリプト |
| `Source/MyProject/JonswapWaveGenerator.*`, `ShipWaveMotionComponent.*`, `SeaStateDirector.*`, `ShipMarkingsComponent.*` | C++：JONSWAP の波の生成器、波に合わせた揺れ、風に合わせた海の見た目、船体のマーキング |
| `Content/CruiseShip/Materials`（フェーズ13） | M_ShipPBR と MI_Ship_*（船体）、`Textures/`（T_HullPlateB・T_DeckTeak・T_PaintedMetal など）、`Water/`（M_WaterWhitecap・MI_WaterOceanBase）、MI_Water_Ocean、`Decals/`（M_ShipDecal・MI_Decal_*・T_Decal_*） |
| `SourceArt/Tools/build_pbr.py`, `build_decals.py`, `SourceArt/Textures` | 船の PBR テクスチャとデカールを焼く Blender スクリプトと、その出力 |
| `SourceArt/Tools/phase13` | フェーズ13の取り込み・設定・撮影スクリプト |
| `Source/MyProject/ShipWalkComponent.*`, `ShipWalker.*` | C++：船内を歩くモード（デッキ7の部屋の配置・ドア・乗客） |
| `Source/MyProject/OceanFFTSubsystem.*`, `Source/OceanFFTShaders`, `Shaders/OceanFFT.usf` | C++：FFT の海（フェーズ15）。`Folding()` で波頭の折れ込みを CPU で読める |
| `Content/CruiseShip/Ocean` | FFT の海の RT（RT_OceanDisp・RT_OceanNorm）、航跡のマップ（RT_WakeA・RT_WakeB・M_WakeUpdate） |
| `Content/CruiseShip/Materials/M_CloudsWeather` | 天気ごとの雲（MI_Clouds の親）。Cloud_GlobalCoverage・Cloud_GlobalDensity・StormClouds・Cloud_Detail・LightningFlash・LightningPos |
| `Content/CruiseShip/Sky` | 夜空（T_NightStars・M_NightStars） |
| `Content/CruiseShip/FX`（フェーズ15） | M_SprayParticle（しぶき）、T_SprayFlipbook、T_RainRipple_N、NS_StormSpray（風のしぶき） |
| `SourceArt/Tools/build_vfx_textures.py`, `SourceArt/Textures/VFX` | しぶき・雨の波紋・星空のテクスチャを作る Blender スクリプトと、その出力（星は `-- --stars`） |
| `SourceArt/Tools/phase13/p22_*`〜`p27_*`, `SourceArt/Tools/session_tools/p24_*`, `p27_*` | フェーズ15の雲・航跡・しぶき・夜・寿命修正のスクリプト |
| `Source/MyProject/VoyageSubsystem.*`, `VoyageWeatherSubsystem.*`, `ShipVoyageComponent.*`, `WorldMapWidget.*`, `VoyageMath.h` | C++：世界の航海（航路・寄港地・評価・外洋燃料・早送り・セーブ）、実際の天気（Open-Meteo）、3D の船とのつなぎ込み、世界地図の画面（フェーズ16・17） |
| `Source/MyProject/VoyageTrafficSubsystem.*`, `VoyageTrafficMath.h`, `AIShipActor.*`, `ShipTrafficComponent.*`, `RadarWidget.*` | C++：外洋の AI 船（世界 300 隻＋航路近隣船・3D 表示）と簡易 PPI レーダー HUD（フェーズ17） |
| `Content/CruiseShip/World` | 世界地図（T_WorldMap）と、`Data/`（航路網・港の CSV と出典。パッケージには UFS で入る） |
| `Content/CruiseShip/Meshes/Traffic` | 外洋 AI 船の 3 船種（`SM_AI_Container`・`SM_AI_Tanker`・`SM_AI_Cruise`）とマテリアル |
| `SourceArt/Tools/phase16`, `SourceArt/Data/World` | 航路網・港・世界地図を作る Blender スクリプト（build_world.py）と、元データ・出典（SOURCES.md） |
| `SourceArt/Tools/build_traffic_ships.py`, `SourceArt/Traffic`, `SourceArt/Tools/phase17` | 外洋 AI 船 3 船種を作る Blender スクリプト・FBX、UE 取り込み・ビルド補助スクリプト、単体／E2E テスト一式（フェーズ17） |
| `Source/MyProject/HarbourVarietyMath.h`, `HarbourSceneryActor.*`, `HarbourVarietyComponent.*` | C++：港の見た目 5 種類の分類・動的景観切替・アプローチ同期（フェーズ18） |
| `SourceArt/Tools/build_harbour_styles.py`, `SourceArt/Tools/phase18` | 5 種類の架空港（25 FBX）を作る Blender スクリプト、UE 取り込み・一括ビルドスクリプト、単体検証（フェーズ18） |
| `Prompts/CruiseShipGame_Prompt.md` | 制作プロンプト（フェーズ1〜13） |

## 既知の制限

- 岸壁との接触は船の中心からの距離で判定しており、船体が岸壁や陸地を物理的に止めることはありません。
- 止まるまでの距離は、リアルでも船の長さの約3倍（約 940m）です。今のミッション（約 3.6km）で着岸できるよう、実船の上限側より短めにしています。
- フェーズ9のうち、浅い水域での沈み込み、係留索、AIS、VHF と水先人、港内の AI 船、潮の満ち引き、運航スケジュール、トラブルはまだ入っていません（外洋の AI 船と簡易 PPI レーダーはフェーズ17で追加済み）。
- 航路の天気チェックは海域全体の天候で判定しています（場所ごとの予報はありません）。自動提案の経路は事前に計算したもので、目的地は北東ターミナルの1か所です。
- 水深の格子や提案航路を作り直したら、`SourceArt/Tools/phase10/setup10.py` で RoutePlanner に流し込み直してください（`Saved/ChartData` にコピーしてから）。
- 自動操船：港には他の船はありません。外洋の AI の船（フェーズ17）は避けません（衝突回避は浅瀬・陸地のみ。入出港のタグボートは `Prompts/Phase14_HarbourTugs.md`）。自動操船は最初から使え、機関室の部品として買う要素はありません。強い横風では着岸が★1 程度になります。
- 内装：家具の配置は PCG ではなく C++（シードで変わり、固定もできる）。部屋ごとのサブレベル分け、外から見た窓のインテリアマッピング、劇場・ショップ・スパ・プール・乗組員エリア、改装はまだです。船に組み込んだのはデッキ7の一部だけです（船内を歩くモード）。
- 海：航跡の泡は軌跡に沿って残りますが、計算で描く V 字のケルビン波は直進が前提なので、旋回中は短くなります。このマップは水深 14m 以上なので、コースティクスは見えません。詳しくは `Prompts/Phase13_Realism.md`。
- 効果音は WAV を用意済みですが、Unreal への取り込みと再生の組み込みはまだです。部品の構成に合わせてエンジン音を変える処理、霧笛（H キーの予定）・雷鳴・風や雨の環境音も、効果音を組み込むときに追加します。
- 窓の水滴はワイパーで拭き取られる表現まではしていません。
- 夕方（最初の時刻）は太陽が低いため、嵐でも海面の照り返しが残ります。
- エディタが背面にあると、エディタの設定「バックグラウンドで CPU 使用率を抑える」により PIE が数 fps まで落ちます。速さを測るときはエディタを前面にしてください。
- 機関室で舵のスロットを選ぶと、アジポッドの架台がカメラの手前に重なることがあります。マウスで視点を回すと見えます。
