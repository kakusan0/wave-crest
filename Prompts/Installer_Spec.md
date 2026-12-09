# インストーラの仕様（案）

2026-12-06 夜。ユーザーの指示「インストーラの仕様を考えて」。**まだ案で、作っていない**。
**ユーザーが決めたこと：一般に公開する・無料で配る・itch.io で配る・コード署名する・exe は WaveCrest.exe・ユーザーごとに管理者なしで入れる**（12-06 夜）。そのため、同梱せず配布元から落とす・署名する・使っている物のライセンスを全部確かめる、を前提にする（下の 10 節）。

## 1. いまの配り方と問題

- `Packaged/Windows/` をフォルダごと渡す（約 780 MB）。中身は `MyProject.exe`・`MyProject/`・`Engine/`・`NOTICES.txt`・`取扱説明書.md`。
- **AI の乗員（フェーズ21）は、このパソコンにしかない物に頼っている**：

| 物 | いまの場所 | 大きさ | 取ってきた所・ライセンス（要確認） |
|---|---|---|---|
| llama-server（llama.cpp） | winget の入れ場所（PATH） | 約 0.3〜0.6 GB（CUDA 版） | GitHub の llama.cpp、MIT |
| Qwen3.5-4B Q4_K_M | `D:\models\Qwen3.5-4B\` | 2.6 GB | Hugging Face、Apache-2.0 の予定（モデルのページで確かめる） |
| whisper-server（whisper.cpp） | `D:\tools\whisper.cpp\bin\Release\` | 1.3 GB（要るのは server と DLL の一部だけ） | GitHub の whisper.cpp、MIT |
| Whisper large-v3-turbo q5_0 | `D:\models\whisper\` | 0.55 GB | Hugging Face、MIT |
| AivisSpeech Engine | `D:\tools\AivisSpeech-Engine\` | 1.1 GB | GitHub の AivisSpeech、LGPL-3.0（同梱するなら条件を確かめる） |
| 乗員の声 6 つ（.aivmx） | `D:\models\aivis\` | 1.5 GB | AivisHub、ACML 1.0（**再配布してよいか要確認**） |
| CUDA の DLL（cudart・cublas） | whisper.cpp と llama.cpp に同梱 | 約 0.5 GB | NVIDIA の再配布の条件 |

- 場所は `Config/DefaultGame.ini` の `[CrewAI]`・`[CrewVoice]` に **D: の絶対パスで書いてある**。ほかのパソコンでは見つからず、AI と声は動かない（ゲーム自体は動く）。
- サーバーはどれも `--host 127.0.0.1` で起動しているので、ファイアウォールの確認は出ない（このまま守る）。

## 2. 方針（推す案）

1. **2 つに分ける**：
   - **本体**：ゲームだけ（約 0.8 GB）。これだけで客船・潜水艦・キー操作は全部遊べる。
   - **AI 乗員パック**（任意、約 5〜6 GB）：LLM・音声認識・声。入れると Q の声の号令と乗員の声が使える。
2. **AI 乗員パックは、インストール中にそれぞれの配布元から落とす**（インストーラに同梱しない）。
   - 理由：大きさ（GitHub のリリースは 1 ファイル 2 GB まで）、再配布の条件（とくに声の ACML 1.0・AivisSpeech の LGPL・CUDA）を避けられる。
   - それぞれのファイルは版を固定し、SHA-256 で確かめる。落とす前に、ファイル名・配布元・大きさを画面に出して同意を取る。
   - ネットにつながらない人向けに「ファイルを置いたフォルダから入れる」も選べる。
3. **作る道具は Inno Setup 6**：無料、日本語の画面、部品の選択、`DownloadTemporaryFile` で落とせる、署名もできる。（WiX の MSI は企業向けで今回は重い。NSIS も可）
4. **管理者権限なし・ユーザーごと**に入れる（UAC の確認が出ない）。

## 3. 入れる場所

| 物 | 場所 | 備考 |
|---|---|---|
| 本体 | `%LOCALAPPDATA%\Programs\WAVE CREST\` | 変えられる。Program Files を選ぶときは管理者 |
| AI 乗員パック | `<本体>\CrewAI\`（既定）。別のドライブも選べる | 大きいので、空きの少ない C: を避けられるように |
| セーブ・設定 | `%LOCALAPPDATA%\MyProject\Saved\`（いまのまま） | アンインストールで消すかを聞く |
| 声のモデル | AivisSpeech が `%APPDATA%\AivisSpeech-Engine\Models\` に入れる（いまの仕組み：ゲームが `/aivm_models/install` で入れる） | アンインストールで一緒に消す |

AI 乗員パックの中：

```
CrewAI\
  llama\      llama-server.exe と DLL（CUDA 版か Vulkan／CPU 版）
  whisper\    whisper-server.exe と要る DLL だけ
  aivis\      AivisSpeech Engine（Windows-x64）
  models\     Qwen3.5-4B-Q4_K_M.gguf、ggml-large-v3-turbo-q5_0.bin、voices\*.aivmx
  manifest.json   版・SHA-256・配布元（アンインストールと更新に使う）
```

## 4. ゲーム側に要る変更（C++）

- **パスに置き換えの記号を使えるようにする**：`{Game}`（exe のフォルダ）、`{CrewAI}`（パックの場所）。例：`Model={CrewAI}/models/Qwen3.5-4B-Q4_K_M.gguf`。
- パックの場所は、インストーラが書く `<本体>\CrewAI.ini`（またはレジストリ `HKCU\Software\WAVE CREST\CrewAIDir`）から読む。無ければ `<本体>\CrewAI\`。開発中の D: のパスは `-CrewAIDir=` かエディタ用の設定に移す。
- パックが無いときは、AI と声を起動しない。Q を押したら「AI 乗員パックが入っていません（インストーラから追加できます）」と出す。キー操作はいつもどおり。
- サーバーの exe が見つからない・起動しない・GPU が足りないとき、理由を画面とログに出す（いまはログだけ）。

## 5. インストーラの画面の流れ

1. 言語（日本語・英語）→ 使用許諾（本体の `NOTICES.txt` と、ゲームの規約）
2. 入れる場所
3. 部品の選択：
   - 本体（必須）
   - AI 乗員パック：□ 副長の AI（LLM、2.9 GB）□ 声の号令（音声認識、0.8 GB）□ 乗員の声（声 6 つと AivisSpeech、2.6 GB）
   - □ デスクトップのショートカット
4. パソコンの確認（AI を選んだときだけ）：
   - GPU を調べる（NVIDIA なら CUDA 版、ほかは Vulkan 版の llama.cpp を選ぶ）。VRAM が 6 GB 未満なら「遅くなります」と出す（ゲーム＋LLM 約 3 GB＋whisper 約 1 GB）。
   - 空き容量。
5. 落とす物の一覧（ファイル名・配布元・大きさ・ライセンスへのリンク）→ 同意 → 落とす（途中から再開できる・SHA-256 を確かめる）
6. 前提の部品：Visual C++ 再頒布可能パッケージ（UE の `UEPrereqSetup_x64.exe`。パッケージに `-prereqs` を付けて同梱する）
7. 終わり：「マイクの使用を許可してください（Windows の設定 → プライバシー → マイク → デスクトップ アプリ）」の案内と、すぐ起動する／取扱説明書を開く

## 6. 更新とアンインストール

- **更新**：同じ `AppId` で上書き。版は `DefaultGame.ini` の `ProjectVersion`（いま 0.13.0）に合わせる。AI 乗員パックは `manifest.json` の版が同じなら落とし直さない。
- **アンインストール**：
  - 先にゲームと 3 つのサーバー（llama-server・whisper-server・AivisSpeech の run.exe）を止める。
  - 本体と AI 乗員パックを消す。AivisSpeech が入れた声 6 つも消す（`manifest.json` の名前のものだけ）。
  - 「セーブ（所持金・航海・母港）も消しますか」を聞く。既定は残す。
- 「設定 → アプリ」から、AI 乗員パックだけ足す・外すもできる（インストーラを変更モードで起動）。

## 7. 作り方（ビルドの流れ）

新しいスクリプト `SourceArt/Tools/installer/build_installer.ps1`：

1. `RunUAT BuildCookRun ... -prereqs -archive`（いまの手順に `-prereqs` を足す）
2. 署名（する場合）：exe と DLL、最後にインストーラ
3. `ISCC.exe SourceArt/Tools/installer/WaveCrest.iss` → `Packaged/Installer/WAVE_CREST_Setup_<版>.exe`
4. AI 乗員パックの落とす物の一覧（URL・SHA-256・大きさ）は `SourceArt/Tools/installer/crew_pack.json` に書き、`.iss` が読む。

## 8. 段階

0. **I-0**：exe の名前を `WaveCrest.exe` に変える（9 節の 5）
1. **I-a**：本体だけのインストーラ（Inno Setup・ショートカット・アンインストール・前提の部品）
2. **I-b**：ゲームのパスの置き換え（`{CrewAI}`）とパックが無いときの案内（C++）
3. **I-c**：AI 乗員パックを落として入れる（GPU の判定・SHA-256・再開）
4. **I-d**：まっさらな Windows（別のユーザーか仮想マシン）で、入れる → 遊ぶ → 更新 → 消す、を通す
5. **I-e**：署名・資料（README・取扱説明書に「入れ方」）

**I-0 の結果（12-06 夜、できた・未コミット）**：`WaveCrest.uproject`・`Source/WaveCrest.Target.cs`・`WaveCrestEditor.Target.cs`（モジュール `MyProject` とフォルダはそのまま）。`MyProject.cpp` の `FWaveCrestGameModule` が、パッケージ版の最初の起動で `%LOCALAPPDATA%\MyProject\Saved\SaveGames\*.sav` と `GameUserSettings.ini` を新しい場所に写す（新しい所にセーブが無いときだけ。古いのは残す）。アイコンは `SourceArt/Tools/installer/make_icon.py`（numpy で描く）→ `Build/Windows/Application.ico`、見本 `SourceArt/Previews/app_icon.png`。`DefaultGame.ini` に `CompanyName`・`CopyrightNotice`（「WAVE CREST Project」。後で変えられる）。スクリプト・資料の名前を 76 か所直した。確かめたこと（`i0_exetest.ps1`、`i0x_sheet.png`）：ビルド・パッケージ成功、`Packaged/Windows/WaveCrest.exe`、セーブ 2 つ（Route1・ShipLoadout）が写って前の天気のまま、港・F2・O が動く。気づいたこと：外側の `WaveCrest.exe`（UE の起動用 BootstrapPackagedGame）は、アイコンは新しいが、バージョン情報は Epic のまま（中の `WaveCrest-Win64-Shipping.exe` は「WAVE CREST」）。I-a でショートカットの先と署名の対象を決めるときに考える。

**I-a・I-b の結果（12-06 夜、できた・未コミット）**：
- Inno Setup 6.7.3 を winget で入れた（ユーザーの了承。`%LOCALAPPDATA%\Programs\Inno Setup 6\`）。台本 `SourceArt/Tools/installer/WaveCrest.iss`、作る `build_installer.ps1 [-Package]` → `Packaged/Installer/WAVE_CREST_Setup_<版>.exe`（約 375 MB）。ユーザーごと・管理者なし（`%LOCALAPPDATA%\Programs\WAVE CREST`）、日本語と英語、始める前の説明（`before_ja.txt`・`before_en.txt`：無料・架空・Open-Meteo に船の位置を送る・セーブの場所）、スタートメニュー（ゲーム・取扱説明書・アンインストール）とデスクトップ（任意）、VC++ ランタイムが無いときだけ入れる（UE の `vc_redist.x64.exe`、それだけ管理者の確認が出る）、アンインストールでセーブを消すか聞く（既定は残す）。署名は `/DSign` で（I-e）。
- I-b：`CrewPaths.h`。設定のパスに `%CREWAI%`（パック）と `%INSTALLDIR%`。`{…}` は UE の設定の読み込みで括弧が消えたので `%…%` にした。パックの場所は `-CrewAIDir=` → `<ゲーム>\CrewAIDir.txt` → エディタだけ `DefaultEditor.ini` の `[CrewAI] PackDir`（`D:\CrewAIPack`、`make_dev_pack.ps1` で D: の物へのジャンクション）→ `<ゲーム>\CrewAI`。パックが無いと副長が「AI 乗員パックなし（インストーラで追加できます）」。
- 確かめたこと：エディタ版で 3 つのサーバーが `D:/CrewAIPack` から起動・AI 準備よし（`g_i0b.log`）。`install_test.ps1`：静かに入れる 18 秒・30 ファイル 561 MB、スタートメニュー 3 つ、アンインストールの登録「WAVE CREST (WAVE CREST Project)」、入れたゲームが動く、Q でパックなしの案内、静かに消すとフォルダとスタートメニューが消えてセーブは残る（`inst_sheet.png`・`inst_wizard.png`）。
- GitHub の Releases：ユーザーの指示「コミット・プッシュ時にインストーラを合わせて GitHub の Releases に公開したい」。`publish_release.ps1 -NotesFile <ノート>`（タグ `v<ProjectVersion>`、プッシュ済みか・版がまだ無いかを確かめ、SHA-256 をノートに書く）。リポジトリは公開なので Releases も公開。最初の版のために ProjectVersion を 0.14.0 にした。

**I-c の結果（12-07 未明、できた・未コミット）**：
- `crew_pack.isi`：落とす物 11（llama.cpp b11193 の Vulkan 版・Qwen3.5-4B Q4_K_M・whisper.cpp b5907 の CUDA 12.4 版・whisper のモデル・AivisSpeech Engine 1.3.1・声 6）。版を固定し、全部 SHA-256 で確かめる。部品は「AI の副長（`crew\ai`）」「声の号令（`crew\ears`、NVIDIA が無いと外す・知らせる）」「乗員の声（`crew\voice`）」。ライセンスと声の作者は `{app}\CrewAI\licenses`（`ACML-1.0.md`・`VOICES.md`）。
- `DefaultGame.ini` のパスを、パックの中の形に合わせた（`whisper\Release\whisper-server.exe`・`aivis\Windows-x64\run.exe`）。
- **AivisSpeech の 7z は、`[Files]` の `extractarchive` では使えない**：4,198 ファイルの solid な 7z を、1 ファイルごとに頭から読み直す（1 ファイル 2.5 秒で増えていく → 何時間もかかる）。→ ふつうのファイルとして落とし、`AfterInstall: UnpackArchive`（`ExtractArchive` で 1 回で展開 → 7z を消す。進み具合を表示）。zip（llama・whisper）はそのままで速い。
- アンインストール：`{app}\CrewAI` を丸ごと消す（展開した物はアンインストールの記録に無い）→ 空になったインストール先も消す。AivisSpeech のデータ（`%APPDATA%\AivisSpeech-Engine`）は、入れる前に無かったときだけ丸ごと消す（印 `aivis_data_is_ours.txt`）。あったときは乗員の声 6 つ（`<uuid>.aivmx`）だけ消す。
- 試験のやり方：`make_dev_mirror.py`（D: の物を `D:\CrewAIMirror` にハードリンク・`crew_pack_dev.isi` を作る）→ `py -m http.server 8765 --bind 127.0.0.1 --directory D:/CrewAIMirror` → `build_installer.ps1 -Dev` → `/VERYSILENT /TYPE=full /DIR=…`。
- 確かめたこと：全部入れて 104 秒（ローカルから。本物は約 5.6 GB を落とす時間が足される）。入れたゲームで F2 → 3 つのサーバーが `<入れた所>\CrewAI\…` から起動、副長「AI の乗員：準備よし」、Q で声の号令が通る（`ic1_c.png`）。ゲームを普通に閉じると 3 つとも止まる（強制終了だと残る）。静かに消すと、フォルダ・登録・乗員の声 6 つが消え、セーブは残る。
- `check_pack.ps1`（12-07）：配布元に 1 バイトだけ聞いて（Range）大きさを比べる。11 個とも HTTP 206・大きさ一致（どこも Range に答えるので、途中で切れたときの再開もできるはず）。公開の前に回す。
- **I-e の資料（12-07）**：README に「入れ方（インストーラ）」と「インストーラの作り方と公開」、取扱説明書に「入れ方と消し方」。共有版の取扱説明書はまだ。署名はユーザーの申し込み待ち。
- v0.15.0 を GitHub の Releases に出した（プレリリース・署名なし・パックを選べる。main `90610ee`）。
- **本物の配布元から落とす試験（12-07 夜、ユーザーの了承）**：公開した `WAVE_CREST_Setup_0.15.0.exe` を `/TYPE=full` で `D:\WaveCrestRealTest` に。28 分（21:31〜21:59）で終了コード 0、11 個とも SHA-256 が通った。いちばん長いのは Hugging Face の Qwen（2.7 GB で約 17 分＝約 2.7 MB/s）、GitHub と AivisHub は速い。AivisSpeech の展開は約 1 分。パックは 6.69 GB。入れたゲームで F2 → 3 つのサーバーが `CrewAI` から起動、副長「準備よし」、Q が通る（`ic2_c.png`）。消すとフォルダ・登録・乗員の声 6 つが消え、セーブは残る。インストールの画面では 30 分近く待つので、種類「ゲームと AI の乗員」と部品「AI の乗員」の説明に「回線しだいで約 30 分」を足した（12-07、`icw_comp.png`）。
- まだ：途中で切れたときの再開、NVIDIA の無いパソコン（I-d で）。試験で D: に空・途中の `D:\WaveCrestInstallTest`・`D:\WaveCrestInstallTest2` が残った（消すのが止められた。手で消してよい）。

**I-d の結果（12-07 夜、Windows Sandbox。ユーザーが有効にした）**：`sandbox_test.ps1 -Tag sb1 -Type game`（中で `sandbox_inner.ps1`）。まっさらな Windows 11 Enterprise 10.0.26100 で v0.15.1 の「ゲームだけ」を静かに入れた：
- 272 秒・終了コード 0、30 ファイル 561 MB。VC++ ランタイムは無かった（0）→ インストーラが入れた（1）。Sandbox は管理者の確認が出ないので止まらなかった。本物のパソコンでは、ここで管理者の確認が 1 回出る。
- スタートメニュー 3 つ（ゲーム・取扱説明書・アンインストール）、デスクトップ、アンインストールの登録「WAVE CREST 0.15.1 (WAVE CREST Project)」。
- ゲームが 90 秒動き、クラッシュなし。港の画面・日本語の操作ガイドが正しく出た（`Saved/Shots/sandbox/sb1/game.png`。GPU は Sandbox に渡された RTX 3080）。
- 静かに消すと、フォルダ・スタートメニュー・登録が消え、セーブ（`%LOCALAPPDATA%\WaveCrest`）は残った。
- 直したこと：`.wsb` の GPU の項目は `<vGPU>`（`<VGpu>` では効かず既定のまま）。
- **sb2「すべて」（12-08 朝）**：`sandbox_test.ps1 -Tag sb2 -Type full -Gpu -TimeoutMin 75`。まっさらな Windows で v0.15.1 が本物の配布元から 11 個を落として 861 秒（約 14 分）・終了コード 0、4337 ファイル 7.4 GB、`CrewAI` に aivis・llama・models・whisper・licenses。VC++ も入った。ゲームで F2 の 60 秒後に llama-server・whisper-server・AivisSpeech の `run.exe` が 3 つとも `{app}\CrewAI` から起動、右下に「副長：AI の乗員：準備よし」（`sb2/crew.png`）。Q を押すと Sandbox にマイクが無いので「艦長、もう一度お願いします（聞き取れませんでした）」＝録音 → whisper → 副長の返事の流れは通る（`crew_q2.png`）。ゲームを閉じると 3 つとも止まり、消すとフォルダ・スタートメニュー・登録が消えてセーブは残る。クラッシュなし。`sandbox_inner.ps1` は CrewAI があるとこの乗員の確認をする。
- **GPU を渡さない Sandbox（12-08 朝、sb3〜sb5）**：Sandbox は GPU を「ホストの RTX 3080」か「無し（Microsoft Remote Display Adapter だけ）」しか選べず、AMD・Intel の GPU の形は作れない。
  - インストーラ：「すべて」（sb3）は 713 秒・5.6 GB。NVIDIA が無いので whisper（CUDA 版）は入れない＝設計どおり（`CrewAI` は aivis・llama・models・licenses）。VC++・スタートメニュー・登録・消すのも GPU ありと同じく通る。
  - ゲーム：GPU が無いと窓を出さずに 20 秒以内に終わる（起動役 `WaveCrest.exe` の終了コード 0、エラーの案内なし、ログもクラッシュ記録もなし。sb4）。`-warp`（CPU で描く）を付けると起動直後にクラッシュ（終了コード 3、クラッシュ記録 1。sb5）。→ GPU の無いパソコンでは遊べず、プレイヤーには「何も起きない」に見える。乗員（llama の CPU 動作など）はこの形では見られない。
  - 試験の道具で直したこと：前の Sandbox が閉じきる前に次を起動すると、中がログオフして試験が始まらない → `sandbox_test.ps1` が前の `vmmemWindowsSandbox` が消えるのを待つ・窓が消えたら／6 分たっても中の記録が無ければやめる。`-GameArgs`（値の前に空白を足して渡す。`-warp` のように `-` で始まると中の PowerShell がパラメータ名と取って起動しなかった）。中では 20 秒後の窓・起動役の終了コード・セーブのフォルダのファイル・Windows のエラー記録も出す。
- **GPU が無いときの案内（12-08〜09、ユーザーの指示「案内を出す」）**：新しいモジュール `Source/GpuCheck/`（`WaveCrest.uproject` に LoadingPhase `EarliestPossible`・`TargetAllowList` Game、`WaveCrest.Target.cs` の ExtraModuleNames）。描画の準備より前に DXGI で GPU を数え、ソフトウェア（Microsoft Basic Render Driver）以外で `D3D12CreateDevice`（機能レベル 11.0）が通るものが無ければ、Windows の窓で「WAVE CREST を動かせる GPU（DirectX 12 に対応したグラフィックス）が見つかりませんでした。・ドライバーを最新にしてから、もう一度起動してください。・GPU の無いパソコンや仮想マシンでは遊べません。」（日本語でない Windows は英語）を出して終わる。dxgi.dll・d3d12.dll は LoadLibrary で読む。`-nogpucheck`・`-warp`・`-nullrhi`・`-run=` では調べない。エディタには入らない。確認：このパソコン（RTX 3080）の exe では何も出ずにいつもどおり港の画面。GPU を渡さない Sandbox（sb6・sb7）で 20 秒以内に案内の窓が出て OK を待つ、クラッシュなし（`sb7/start_WaveCrest-Win64-Shipping.png`）。sb6 では最後の行が窓の幅からはみ出したので文を短くした。
- まだ：AMD・Intel の GPU のパソコン（実機が要る）。いまの `Packaged/Installer/WAVE_CREST_Setup_0.15.1.exe` は試験のために作り直したもの（GPU の案内入り。公開した 0.15.1 とは中身が違う）→ 次に公開するときは版を上げる。（Sandbox で `-Gpu` なし＝GPU を渡さない形で、声の号令が外れるか）、0.15.0 の上に 0.15.1 を入れる更新。

## 9. 決めてほしいこと（1 は決まった）

1. ~~誰に配るか~~ → **一般に公開**（12-06 夜）。
7. ~~無料か有料か~~ → **無料**（12-06 夜）。広告・有料の追加・寄付の受付は付けない（付けると Open-Meteo の無料 API の「商用でない」から外れるおそれ）。
8. ~~配る場所~~ → **itch.io**（12-06 夜。Steam は 1 本 100 ドルの登録料が無料のゲームでは戻らないので見送り）。itch.io で決まること：
   - アップロードは itch.io の公式の道具 butler（差分だけ送るので更新が軽い）。チャンネルは `windows-installer`（インストーラの exe）と `windows-zip`（フォルダごと・インストールしない版）の 2 つを出すと、itch の app からも手でも入れられる。
   - 1 ファイルの大きさの上限・ページの規則は、出す前に itch.io の説明で確かめる（本体は約 0.8 GB）。
   - AI 乗員パックは itch.io に上げない（配布元から落とす。2 節のまま）。
   - ページに：無料（「投げ銭」の設定は付けない＝Open-Meteo の非商用のため）、動く環境（Windows 10/11 x64、DirectX 12、AI は NVIDIA 推奨・VRAM 6 GB 以上）、ライセンスとプライバシーの説明、スクリーンショットと動画（`Movies/WaveCrest_Sailing.mp4`）。
2. **AI 乗員パック**：一般公開なので **配布元から落とす** に決めてよいか（同梱は声のモデルや CUDA の再配布の条件が満たせるか分からない）。
3. ~~入れる場所~~ → **ユーザーごと・管理者なし**（12-06 夜）。既定は `%LOCALAPPDATA%\Programs\WAVE CREST\`（Inno Setup の `PrivilegesRequired=lowest`）。Program Files への切り替えは出さない。
4. ~~コード署名~~ → **する**（12-06 夜）。署名の手段はこれから選ぶ（ユーザーが申し込む。本人確認と費用はユーザー）：
   - 認証局の OV のコード署名証明書：年に数万円。今は秘密鍵をハードウェア（USB のトークンかクラウドの HSM）に置く決まりなので、ビルドのパソコンでの署名の手順もそれに合わせる。
   - Microsoft のクラウドの署名サービス（Azure の Trusted Signing）：月額の安い料金。個人で使えるか・どの国で使えるかの条件を、申し込む前に確かめる。
   - どちらでも、署名した直後は SmartScreen の「評判」がまだ無いので、しばらく警告が出ることがある（ダウンロードが増えると消える）。EV 証明書でもすぐには消えない。
   - 署名する物：`MyProject.exe`（と `MyProject-Win64-Shipping.exe`）、インストーラの exe、アンインストーラ。タイムスタンプを付ける（証明書が切れても署名が有効のまま）。
   - 秘密鍵・パスワードはリポジトリに置かない。
5. ~~exe の名前~~ → **`WaveCrest.exe`**（12-06 夜）。やり方（段階 I-0、インストーラの前にやる）：
   - ターゲットの名前を変える：`Source/MyProject.Target.cs` → `WaveCrest.Target.cs`、`MyProjectEditor.Target.cs` → `WaveCrestEditor.Target.cs`。プロジェクトのファイルも `WaveCrest.uproject` に。exe とセーブのフォルダの名前は、ここから決まる。
   - C++ のモジュール `MyProject`（`Source/MyProject/`、`MYPROJECT_API`）とコンテンツのパスはそのまま（全部を変えると壊れやすく、得る物がない）。
   - セーブの場所が `%LOCALAPPDATA%\MyProject\` → `%LOCALAPPDATA%\WaveCrest\` に変わる。最初の起動で、新しい所にセーブが無く古い所にあれば写す（所持金・航海・母港・天気）。
   - 名前を使っている試験のスクリプト（`SourceArt/Tools` の約 32 本）、`HANDOFF.md` の手順、README・取扱説明書を直す。`Packaged/Windows/` も作り直す。
   - exe のアイコンと、バージョン情報（製品名「WAVE CREST 波頭」・版・著作権の表示）も付ける。
   - 変えた後、エディタ版・-game・Shipping のパッケージ・exe の試験が今までどおり通ることを確かめる。
6. **声のモデル（ACML 1.0）**：配る相手に合わせて、AivisHub の利用条件を確かめる（ユーザーが読む）。

## 10. 一般公開のときに確かめること（ライセンス）

12-06 夜に Web で調べた範囲。**最後はそれぞれの原文で確かめる**（ユーザーが読む）。

| 物 | 分かったこと | このゲームでの扱い |
|---|---|---|
| Unreal Engine 5.8 | Epic の EULA。売上が多いときに使用料がかかる | 「Unreal Engine を使っている」表示とロゴの規則を守る。`NOTICES.txt` を付ける |
| 天気：Open-Meteo の無料 API | **無料の API は商用でない使い方だけ**。1 日 1 万回まで。データは CC BY 4.0 で出典の表示が要る | 無料で配るなら今のまま（表示は地図の下にある）。有料・広告ありなら有料の契約にするか、天気を切る。全員のパソコンから直接呼ぶので、1 日の回数を超えないように呼ぶ間隔を見直す |
| 航路網：Eurostat SeaRoute | EUPL-1.2（地図の下に表示済み） | データを変えたなら、その分の公開の条件を確かめる |
| 地図・港：Natural Earth | パブリックドメイン | 表示は任意（今は表示している） |
| llama.cpp・whisper.cpp | MIT | ライセンス文を同梱（落とす場合も、パックの中に入る） |
| Qwen3.5-4B | 派生のページは Apache-2.0 と書くものが多いが、公式の LICENSE は読めていない | 公式のページ（huggingface.co/Qwen/Qwen3.5-4B）の LICENSE を確かめる |
| Whisper large-v3-turbo | MIT（OpenAI） | 同上 |
| AivisSpeech Engine | LGPL-3.0（VOICEVOX ENGINE から） | 変えずに別のプログラムとして起動しているので、同梱しても LGPL の条件（ライセンス文・入手先の表示）で配れるはず。落とすならなお問題が少ない |
| 乗員の声 6 つ（AivisHub） | **ACML 1.0 の原文が検索で見つからなかった** | 声ごとに AivisHub のページで、ゲームでの利用・再配布・クレジット表記を確かめる。だめな声は差し替える |
| CUDA の DLL | NVIDIA の再配布の条件 | llama.cpp・whisper.cpp の公式の配布物を落とすなら、こちらで配らない |
| 実在の港の名前・軍港 26 | 地名だけ | 今の約束どおり、実在の艦・会社・ロゴは出さない |

ほかに一般公開で要る物：
- ゲームの利用規約とプライバシーの説明（マイクの声はパソコンの中だけで処理し、送らない。天気のために位置（航海中の緯度経度）を Open-Meteo に送る、と書く）。
- 問い合わせ先・不具合の報告先。
- ウイルス対策ソフトの誤検知：署名していない exe や、子プロセス（サーバー 3 つ）を起動する作りは誤検知されやすい。署名と、各ベンダーへの申告を用意する。

参考：[Open-Meteo の規約](https://open-meteo.com/en/terms)、[AivisSpeech Engine](https://github.com/Aivis-Project/AivisSpeech-Engine)、[Qwen3.5-4B](https://huggingface.co/Qwen/Qwen3.5-4B)。
