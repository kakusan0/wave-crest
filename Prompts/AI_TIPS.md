# 作業のコツとはまり所（どの AI でも読めるように）

2026-11-28 作成。Claude Code のメモリ（`~/.claude/projects/C--UnrealProjects-MyProject/memory/`）に貯めていた内容を、Google Antigravity などのほかの AI でも読めるように、リポジトリに写したものです。手順の本体は `Prompts/HANDOFF.md` の 3 章（作業の手順）と 4 章（よくある落とし穴）にあります。ここは、その補足です。

## 1. ユーザーの方針

- フェーズの途中や区切りで、ユーザーに「次に進んでよいか」を毎回確かめない。作業を最後まで進めてから報告する（2026-11-22 のユーザーの指示）。
  - ただし、大きな方針の分かれ目、FFT の海やシェーダーの追加、港の見た目（段階 2）、音は、先に相談する。
  - ユーザーが「ここまで」と言って止めた段階を再開するときは、始めてよいかを確かめる。
- 既定のオブジェクトは隠さずに削除する。アセットは Blender で作る（Fab は使わない）。実在の船・会社・ブランドは再現しない。

## 2. ビルドと C++

- 大きなロジック（ループ・配列・数百ノード）は、Blueprint ではなく C++（`Source/MyProject`）で書く。
  - Blueprint のグラフを自動で大量に書くと、エディタが数分固まった。
- ビルドはエディタを閉じてから：
  ```
  "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" WaveCrestEditor Win64 Development "-Project=C:\UnrealProjects\MyProject\WaveCrest.uproject" -WaitMutex
  ```
  - Visual Studio Community 2026（MSVC 14.52）。「推奨より新しい」という警告は出るが、ビルドは通る。
  - `UnrealEditor -game` が残っていると DLL がつかまれて失敗する。CrashReportClientEditor も止める。
- UPROPERTY を足したら、パッケージ（BuildCookRun）の前に必ず WaveCrestEditor をビルドする。古いままクックすると、exe が読み込みで「Bad export index」で落ちる。
- 日本語を含む C++ は UTF-8（BOM 付き）で保存する。
- `MyProject.Build.cs` は `bUseUnity = false`。無名名前空間の定数がファイル間でぶつかるため。

## 3. アセットの編集（コマンドレット）

- 既存アセットの上書き・作り直しは、エディタを閉じて Python のコマンドレットで行う：
  ```
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=<file.py> -unattended -nosplash -nop4
  ```
  - 例：`SourceArt/Tools/phase13/p16_interior_import.py`（内装）、`SourceArt/Tools/phase19/p19_import_casino.py`（カジノ。FBX・テーマの MI・DataAsset・固定の家具を 1 本で作る）。
- `/Game/...` のパスは PowerShell から渡す。Git Bash から渡すと `C:/Program Files/Git/Game/...` に化ける（`MSYS_NO_PATHCONV=1` でも防げる）。
- 保存が「Error moving file ... .tmp」で失敗したら、`UnrealEditor`（-game を含む）が残っていてファイルをつかんでいる。止めてからやり直す。
- Python の bool プロパティ名は `b` が取れる（`bCoveCeiling` → `cove_ceiling`）。
- 内装のマテリアルは `M_Interior` のパラメータで作る。
  - 色：`ColorA`・`ColorB`
  - テクスチャ：`Tex`・`NormalTex`
  - 数値：`Roughness`・`Metallic`・`Emissive`・`NormalStrength`・`CavityAO`
  - テーマ（`DA_Theme_*`）の `SlotMaterials` に、メッシュのスロット名（`Int_*`、カジノは `Cas_*`）ごとに MI を入れる。テーマに無いスロットは、メッシュの既定のマテリアルのまま描かれる。

## 4. Blender

- MCP がなくても、ヘッドレスで動かせる：
  ```
  D:\software\steamapps\common\Blender\blender.exe -b --factory-startup --python <script> -- <args>
  ```
  - Blender 5.3、numpy が使える。
- 座標：Blender (x, y, z) m → Unreal (x, −y, z) × 100 cm。FBX は axis_forward −Z, axis_up Y, FBX_SCALE_NONE。
- 家具の原点は床面の中心。正面は Unreal の +Y（Blender の −y）、背中は壁側（`build_interior.py`・`build_casino.py`）。

## 5. 試験（ゲームのウィンドウだけを撮る）

- UE の `-game` で F1 を押すと線画になったり F4 で塗装が白くなったりしたときは、ログの `Set new viewmode` を確認する。プロジェクトの `Config/DefaultInput.ini` で F1～F4 の既定の表示切替を除外した。エンジン側のファイルは変更しない。

- 画面全体は撮らない（ユーザーのほかのアプリが写る）。本物のマウスも動かさない。
  - `SourceArt/Tools/session_tools/wincap2.ps1` で、ゲームのウィンドウにキーを送り（PostMessage）、PrintWindow で撮る。エディタ版は `-Proc UnrealEditor`。
- エディタ版の `-game` で試すとき：
  - F1 を押さない（ワイヤーフレームになる）。
  - コンソールコマンドは `-ExecCmds="A,B,C"` で渡す（Shipping の exe ではコンソールが使えない）。
  - `-ExecCmds` はコンマでコマンドを区切る。値にコンマを含む CVar は壊れる。
    - 歩くモードを始める位置を指定する開発用の CVar `Walk.Start` は、`x:y:yaw`（船の座標の cm と度）で書く。例：`-ExecCmds="Walk.Start -2900:-400:0"`。そのあと V で歩くモードに入る。
- 試験スクリプトの出力を `Select-Object -First N` に流すと、スクリプトが途中で打ち切られる。最後の `Stop-Process` が走らず、ゲームが残ってアセットをつかむ。`Out-Null` に流し、終わったら `Get-Process UnrealEditor` で確かめる。
- `powershell -File x.ps1 -Param -900:...` のように、`-` で始まる値は引数名と取り違えられる。既定値をスクリプトの中に書く。
- 自動着岸（`4`）のあいだは早送りが効かない（MissionState 1 で DockStage 0 のときだけ早送りが効く）。`Voyage.Skip 37.4` から着岸まで、実時間で 7〜8 分かかる。
- 燃料は `Voyage.Fuel <％>` で設定できる。`Voyage.Skip` は燃料を減らさないので、燃料を減らす試験は ×10 以上の早送りで行う。
- fps の目安：エディタ版の -game や PIE は遅い（歩くモードで 20〜40 fps）。Shipping の exe では 55〜117 fps。fps の判断は `WaveCrest.exe -walkfps` で行う。
- 同じプロジェクトで、別の AI のセッションが同時にビルドやゲームを使うことがある。始める前に、`Get-CimInstance Win32_Process` のコマンドライン（`-log=g_<tag>.log`）で、ほかの UnrealEditor が動いていないかを確かめる。

## 6. Unreal MCP（エディタを開いているとき）

- 補助スクリプトは `SourceArt/Tools/session_tools/`（`ue.sh`、`uelib.py`、`runlib.sh`、`nsdump.py`）。詳しくは HANDOFF.md 3 章。
  - Claude Code では `.mcp.json` で unreal-mcp につながる。Antigravity で使うなら、Antigravity 側の MCP 設定に同じサーバーを登録する。
- MCP の import_file は、既存のパスを上書きできない。上書きは 3 章のコマンドレットで行う。
- PIE 中に MCP で船のコンポーネントのプロパティを書くと、BP_CruiseShip のコンストラクションスクリプトが走り直す。Wx（天候）などが None になり、ログがエラーで埋まる。試験の副作用で、ゲームのバグではない。見た目や HUD は exe で判断する。
- レベルに置いた BP のインスタンスは、テンプレートを直しても古い値のまま。インスタンスに構造体を書くと最初の値（X）しか入らない。レベルの BP に必ず届けたい値は、C++ の既定値に置く。
- 生成した Blueprint のノードは、同じ名前だと最初に見つかったものになる。必要なら `declaring_class` を指定して手で作る。
- エディタが裏にあると PIE は約 3 fps に落ちる（EditorPerformanceSettings.bThrottleCPUWhenNotForeground）。
- PIE の開始時に「メッセージ ログ」の窓が前に出て、キーを取られる。

## 7. 海と天気

- 水深は、ランドスケープか WaterTerrain コンポーネントを持つアクタからしか読まれない。海底・岸壁・陸にはそれを付けてある。TargetWaveMaskDepth は 1500。
- 水のマテリアルを直したあとは、ShaderCompileWorker が終わるまで海が消える。待ってから撮る。
- 外洋では船を時々 2 km 戻す（`UVoyageSubsystem::ShiftOrigin`）。ワールドの位置を使う新しい仕組みを足したら、一緒にずらす。
