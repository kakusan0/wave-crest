# インストーラの仕様

2026-12-06 夜にユーザーの指示「インストーラの仕様を考えて」で案を作り、I-0〜I-d まで作った。**この文書は、いまの作り（1〜7 節）と経過の記録（8 節）に分けてある**（12-09 に整理）。

## 0. いまの状態（12-09）

| 段階 | 中身 | 状態 |
|---|---|---|
| I-0 | exe の名前を `WaveCrest.exe` に | できた（12-06） |
| I-a | 本体のインストーラ（Inno Setup） | できた（12-06） |
| I-b | パックの場所 `%CREWAI%`・パックが無いときの案内 | できた（12-06） |
| I-c | AI 乗員パックを配布元から落として入れる | できた（12-07）。本物の配布元でも通った |
| I-d | まっさらな Windows で通す | Windows Sandbox で「ゲームだけ」「すべて」「GPU なし」が通った（12-07〜09）。GPU が無いときの案内を足した。AMD・Intel の GPU と更新（上書き）はまだ |
| I-e | 署名・資料 | README と取扱説明書（ローカル版）は書いた。共有版の取扱説明書も済み（12-09）。署名は**しない**と決めた（12-09、9 節）。itch.io はまだ |

- 公開した版（GitHub の Releases、どれもプレリリース・署名なし）：v0.14.0（本体だけ）、v0.15.0（パックを選べる）、v0.15.1（ダウンロード時間の説明）、v0.15.2（GPU が無いときの案内。12-09）。
- 残っていることは 7 節。

## 1. 決まったこと（ユーザーが決めた）

- **一般に公開・無料**（12-06 夜）。広告・有料の追加・寄付の受付は付けない（Open-Meteo の無料 API は「商用でない」使い方だけのため）。
- **配る場所は itch.io**（Steam は 1 本 100 ドルの登録料が無料のゲームでは戻らないので見送り）。GitHub の Releases にも出す（下）。
- **ユーザーごと・管理者なし**で入れる（`PrivilegesRequired=lowest`、`%LOCALAPPDATA%\Programs\WAVE CREST\`）。Program Files への切り替えは出さない。
- **コード署名はしない**（12-09 にユーザーが決めた。理由は 9 節）。SmartScreen の「詳細情報 → 実行」を README・取扱説明書・配布ページに書く。
- **exe は `WaveCrest.exe`**。
- **AI 乗員パックは同梱せず、インストール中にそれぞれの配布元から落とす**（大きさ：GitHub のリリースは 1 ファイル 2 GB まで。再配布の条件：声の ACML 1.0・AivisSpeech の LGPL・CUDA を避けられる）。
- **コミット・プッシュのときは、インストーラを GitHub の Releases にも出す**（12-06、「コミット・プッシュ時にインストーラを合わせて GitHub の Releases に公開したい」）。版を上げて出す。
- **ビルドと公開はこのパソコンで行う**（GitHub のランナーは使わない：UE が無くディスクも足りない、公開リポジトリでセルフホストは危ない）。
- **まっさらな Windows の試験は Windows Sandbox で**（12-07。有効にするのはユーザー：管理者の PowerShell で `Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All` → 再起動。済み）。
- **GPU が無いパソコンでは、起動時に案内を出して終わる**（12-08、「案内を出す」）。

## 2. 入る物と場所

| 物 | 場所 | 備考 |
|---|---|---|
| 本体（約 0.4 GB の exe、入れると 561 MB・30 ファイル） | `%LOCALAPPDATA%\Programs\WAVE CREST\` | 変えられる |
| AI 乗員パック（落とす量 約 5.9 GB、入れると 5.6〜7.4 GB） | `<本体>\CrewAI\` | 下の表 |
| セーブ・設定 | `%LOCALAPPDATA%\WaveCrest\Saved\` | 古い `%LOCALAPPDATA%\MyProject\` から最初の起動で写す（I-0） |
| 乗員の声 6 つ（`<uuid>.aivmx`） | `%APPDATA%\AivisSpeech-Engine\Models\` | ゲームがエンジンの `/aivm_models/install` で入れる |
| スタートメニュー | `WAVE CREST`（ゲーム・取扱説明書・アンインストール） | デスクトップは任意 |
| アンインストールの登録 | `HKCU\...\Uninstall\{8E3C2B71-5A4D-4F6B-9C1E-7D2A0B9F4E13}_is1` | `AppId` は変えない（更新とアンインストールがこれでつながる） |

AI 乗員パック（`crew_pack.isi`、11 個。版を固定し、全部 SHA-256 で確かめる）：

| 部品（インストーラの選択） | 中身 | 場所 |
|---|---|---|
| AI の副長 `crew\ai` | llama.cpp b11193 の Vulkan 版（zip）、Qwen3.5-4B Q4_K_M（2.7 GB） | `CrewAI\llama\`、`CrewAI\models\qwen\` |
| 声の号令 `crew\ears` | whisper.cpp b5907 の CUDA 12.4 版（zip）、Whisper large-v3-turbo q5_0 | `CrewAI\whisper\Release\`、`CrewAI\models\` |
| 乗員の声 `crew\voice` | AivisSpeech Engine 1.3.1（7z）、声 6 つ（AivisHub） | `CrewAI\aivis\Windows-x64\`、`CrewAI\models\` |
| ライセンス | `ACML-1.0.md`・`VOICES.md`（声の作者） | `CrewAI\licenses\` |

- 「声の号令」は NVIDIA の GPU が要る（whisper.cpp の Windows x64 の配布物は CUDA 版だけ）。NVIDIA が無いと選べず、そのことを知らせる。
- サーバーはどれも `--host 127.0.0.1` で起動するので、ファイアウォールの確認は出ない（このまま守る）。

## 3. インストーラの作り

台本 `SourceArt/Tools/installer/WaveCrest.iss`（Inno Setup 6.7.3、`%LOCALAPPDATA%\Programs\Inno Setup 6\`）。

- 言語：日本語・英語。始める前の説明 `before_ja.txt`・`before_en.txt`（無料・架空・Open-Meteo に船の位置を送る・セーブの場所）。
- 種類：「ゲームだけ」`game`・「ゲームと AI の乗員」`full`（説明に「約 5.9 GB をダウンロード。回線しだいで約 30 分」）・カスタム。
- 前提の部品：VC++ ランタイムが無いときだけ UE の `vc_redist.x64.exe` を入れる（それだけ管理者の確認が 1 回出る）。
- パックの落とし方：`[Files]` の `external download`（大きさと SHA-256）。zip（llama・whisper）は `extractarchive` で展開。**AivisSpeech の 7z だけはふつうのファイルとして落とし、`AfterInstall: UnpackArchive`（`ExtractArchive` で 1 回で展開 → 7z を消す。進み具合を表示）**（10 節の落とし穴）。
- アンインストール：
  - `{app}\CrewAI` を丸ごと消す（展開した物はアンインストールの記録に無いため）→ 空になった `{app}` も消す。
  - AivisSpeech のデータ（`%APPDATA%\AivisSpeech-Engine`）は、入れる前に無かったときだけ丸ごと消す（印 `aivis_data_is_ours.txt`）。あったときは乗員の声 6 つだけ消す。
  - セーブを消すか聞く（既定は残す）。
- 署名：しない（9 節）。あとで署名するときは `/DSign` で `SignTool=wavecrest`・`SignedUninstaller=yes`。
- 更新：同じ `AppId` で上書き。版は `Config/DefaultGame.ini` の `ProjectVersion`。

## 4. ゲーム側の作り

- **パスの置き換え**（`CrewPaths.h`）：設定のパスに `%CREWAI%`（パック）・`%INSTALLDIR%`。パックの場所は `-CrewAIDir=` → `<ゲーム>\CrewAIDir.txt` → エディタだけ `DefaultEditor.ini` の `[CrewAI] PackDir`（`D:\CrewAIPack`、`make_dev_pack.ps1` で D: の物へのジャンクション）→ `<ゲーム>\CrewAI`。
- パックが無いと、AI と声を起動せず、副長が「AI 乗員パックなし（インストーラで追加できます）」。キー操作はいつもどおり。
- サーバー 3 つ（llama-server・whisper-server・AivisSpeech の `run.exe`）は潜水艦に乗ると起動し、ゲームを普通に閉じると止まる（強制終了だと残る）。
- **GPU の確認**（`Source/GpuCheck/`、12-08〜09）：
  - `WaveCrest.uproject` に LoadingPhase `EarliestPossible`・`TargetAllowList` Game、`WaveCrest.Target.cs` の ExtraModuleNames。エディタには入らない。
  - 描画の準備より前に DXGI で GPU を数え、ソフトウェア（Microsoft Basic Render Driver）以外で `D3D12CreateDevice`（機能レベル 11.0）が通るものが無ければ、Windows の窓で案内を出して終わる。dxgi.dll・d3d12.dll は LoadLibrary で読む。
  - 文：「WAVE CREST を動かせる GPU（DirectX 12 に対応したグラフィックス）が見つかりませんでした。・ドライバーを最新にしてから、もう一度起動してください。・GPU の無いパソコンや仮想マシンでは遊べません。」日本語でない Windows は英語。見つかった GPU があれば名前を添える。
  - `-nogpucheck`・`-warp`・`-nullrhi`・`-run=` では調べない。
- exe の名前とセーブ（I-0）：プロジェクト `WaveCrest.uproject`、ターゲット `WaveCrest`・`WaveCrestEditor`（C++ のモジュール `MyProject` とフォルダはそのまま）。`MyProject.cpp` の `FWaveCrestGameModule` が、最初の起動で古い場所の `*.sav` と `GameUserSettings.ini` を写す（新しい所に無いときだけ。古いのは残す）。アイコン `Build/Windows/Application.ico`（`make_icon.py`）。`DefaultGame.ini` に `CompanyName`・`CopyrightNotice`（「WAVE CREST Project」）。

## 5. 作り方と公開

スクリプトは `SourceArt/Tools/installer/`。

1. 版を上げる：`Config/DefaultGame.ini` の `ProjectVersion`（タグは `v<版>`。1 つの版は 1 回だけ出す）。
2. `build_installer.ps1 -Package`：Shipping のパッケージ（RunUAT BuildCookRun）→ 取扱説明書を写す → `ISCC` → `Packaged/Installer/WAVE_CREST_Setup_<版>.exe`（約 375 MB）。`-Package` を付けないと今の `Packaged/Windows` を使う。
3. `check_pack.ps1`：配布元 11 か所に 1 バイトだけ聞いて（Range）、大きさが `crew_pack.isi` と同じか確かめる。どこか違えば終了コード 1。公開の前に回す。
4. コミットしてプッシュ。
5. `publish_release.ps1 -NotesFile <ノート> -Prerelease`：プッシュ済みか・版がまだ無いかを確かめ、SHA-256 をノートに書いて GitHub の Releases（kakusan0/wave-crest、公開）に出す。

## 6. 試験のやり方

| 試験 | やり方 | 見ること |
|---|---|---|
| このパソコンに入れる | `install_test.ps1` | 静かに入れる・スタートメニュー・登録・入れたゲームが動く・Q でパックなしの案内・消す |
| パックをローカルから | `make_dev_mirror.py`（D: の物を `D:\CrewAIMirror` にハードリンク、`crew_pack_dev.isi` を作る）→ `py -m http.server 8765 --bind 127.0.0.1 --directory D:/CrewAIMirror` → `build_installer.ps1 -Dev` → `/VERYSILENT /TYPE=full /DIR=…` | 全部入れて約 100 秒で、パックの流れを試せる |
| まっさらな Windows | `sandbox_test.ps1 [-Tag sb1] [-Type game\|full] [-Gpu] [-GameArgs "-warp"] [-TimeoutMin 20]`（中で `sandbox_inner.ps1`） | 下 |

`sandbox_inner.ps1` が Sandbox の中で行うこと（結果は `Saved/Shots/sandbox/<Tag>/`）：
1. 一番新しい `WAVE_CREST_Setup_*.exe`（`_dev` 以外）を `/VERYSILENT /TYPE=<種類>` で入れる。Windows の版・GPU・VC++ ランタイムの前後を記録。
2. ファイル数・大きさ・スタートメニュー・デスクトップ・登録・`CrewAI` の中身。
3. ゲームを起動し、20 秒後に出ている窓を記録して撮る（`start_*.png`）・起動役の終了コード → 90 秒後に動いていれば撮る（`game.png`）。
4. パックがあれば F2 → 60 秒後にサーバー 3 つの場所を記録・撮る（`crew.png`）→ Q（`crew_q.png`・`crew_q2.png`）。
5. クラッシュ記録・セーブのフォルダのファイル・Windows のエラー記録・ゲームのログを写す → 閉じる → サーバーが止まったか → 静かに消して残り物を記録。

注意：
- uninstall の試験をこのパソコンで行うと、乗員の声 6 つ（`%APPDATA%\AivisSpeech-Engine\Models`）が消える。試験の後に退避から戻す（Models は 14 ファイル）。Sandbox の中なら関係ない。
- Sandbox は GPU を「ホストの RTX 3080 を渡す（`-Gpu`）」か「渡さない」しか選べない。AMD・Intel の GPU は実機が要る。
- Sandbox にマイクは無い（Q は「聞き取れませんでした」になる）。

## 7. 残っていること

- AMD・Intel の GPU のパソコン（実機）：ゲームが動くか、llama の Vulkan 版が動くか、「声の号令」が外れるか。
- 更新：前の版の上に入れる（セーブが残るか、パックを落とし直さないか）。
- 途中で切れたときの再開（配布元はどこも Range に答えるので、できるはず）。
- itch.io：ページの文・カバー・スクリーンショットは `Docs/itch/`（12-09）、アップロードは `publish_itch.ps1 -Target <user>/wave-crest [-DryRun]`。アカウント・butler の導入と `butler login`・ページの作成と公開はユーザー（`Docs/itch/page.md` の「出すまでの手順」）。12-09：`k-akihiro/wave-crest` に v0.15.2 を上げた（ビルド #2650966）。アカウントのメールの確認が済むまでは「invalid game」→「verify your email」で止まった。署名はしない。
- 試験で D: に空・途中の `D:\WaveCrestInstallTest`・`D:\WaveCrestInstallTest2` が残っている（消すのが止められた。手で消してよい）。

## 8. 経過の記録

### I-0（12-06 夜）
- ビルド・パッケージ成功、`Packaged/Windows/WaveCrest.exe`、セーブ 2 つ（Route1・ShipLoadout）が写って前の天気のまま、港・F2・O が動く（`i0_exetest.ps1`、`i0x_sheet.png`）。スクリプト・資料の名前を 76 か所直した。
- 外側の `WaveCrest.exe`（UE の起動用 BootstrapPackagedGame）は、アイコンは新しいがバージョン情報は Epic のまま（中の `WaveCrest-Win64-Shipping.exe` は「WAVE CREST」）。

### I-a・I-b（12-06 夜）
- Inno Setup 6.7.3 を winget で入れた（ユーザーの了承）。
- `{…}` は UE の設定の読み込みで括弧が消えたので、置き換えの記号を `%…%` にした。
- エディタ版で 3 つのサーバーが `D:/CrewAIPack` から起動・AI 準備よし（`g_i0b.log`）。`install_test.ps1`：静かに入れる 18 秒・30 ファイル 561 MB、スタートメニュー 3 つ、登録、入れたゲームが動く、Q でパックなしの案内、消すとフォルダとスタートメニューが消えてセーブは残る（`inst_sheet.png`・`inst_wizard.png`）。
- v0.14.0 を GitHub の Releases に（本体だけ）。

### I-c（12-07）
- ローカルの複製から全部入れて 104 秒。入れたゲームで F2 → 3 つのサーバーが `<入れた所>\CrewAI\…` から起動、副長「AI の乗員：準備よし」、Q で声の号令が通る（`ic1_c.png`）。静かに消すと、フォルダ・登録・乗員の声 6 つが消え、セーブは残る。
- `check_pack.ps1`：11 個とも HTTP 206・大きさ一致。
- v0.15.0 を出した（main `90610ee`）。
- **本物の配布元（12-07 夜、ユーザーの了承）**：v0.15.0 を `/TYPE=full` で 28 分・終了コード 0、11 個とも SHA-256 一致。いちばん長いのは Hugging Face の Qwen（2.7 GB で約 17 分＝約 2.7 MB/s）。AivisSpeech の展開は約 1 分。パック 6.69 GB。副長「準備よし」、Q が通る（`ic2_c.png`）。消すときれいに消える。→ 種類と部品の説明に「回線しだいで約 30 分」を足して v0.15.1（main `7ec7589`）。
- README に「入れ方（インストーラ）」と「インストーラの作り方と公開」、取扱説明書に「入れ方と消し方」（I-e の資料）。

### I-d（12-07 夜〜12-09、Windows Sandbox、Windows 11 Enterprise 10.0.26100）
- **sb1「ゲームだけ」（v0.15.1、GPU あり）**：272 秒・終了コード 0、30 ファイル 561 MB。VC++ ランタイムは無かった → 入った（Sandbox は管理者の確認が出ないので止まらない。本物のパソコンでは 1 回出る）。スタートメニュー 3 つ・デスクトップ・登録「WAVE CREST 0.15.1 (WAVE CREST Project)」。ゲームが 90 秒動き、クラッシュなし、港と日本語の操作ガイド（`sb1/game.png`）。消すとフォルダ・スタートメニュー・登録が消え、セーブは残る。
- **sb2「すべて」（12-08 朝、GPU あり）**：本物の配布元から 861 秒（約 14 分）・終了コード 0、4337 ファイル 7.4 GB。F2 の 60 秒後にサーバー 3 つが `{app}\CrewAI` から起動、「副長：AI の乗員：準備よし」（`sb2/crew.png`）。Q は「艦長、もう一度お願いします（聞き取れませんでした）」＝録音 → whisper → 副長の返事の流れは通る（`crew_q2.png`）。閉じると 3 つとも止まり、消すときれいに消える。
- **sb3〜sb5（GPU を渡さない）**：
  - sb3「すべて」：713 秒・5.6 GB。NVIDIA が無いので whisper は入れない（設計どおり）。ほかは GPU ありと同じく通る。
  - ゲームは窓を出さずに 20 秒以内に終わった（起動役の終了コード 0、案内なし、ログもクラッシュ記録もなし。sb4）。`-warp` では起動直後にクラッシュ（終了コード 3、sb5）。乗員はこの形では見られない。
- **GPU が無いときの案内（sb6・sb7、12-08〜09）**：GPU なしの Sandbox で 20 秒以内に案内の窓が出て OK を待つ、クラッシュなし（`sb7/start_WaveCrest-Win64-Shipping.png`）。sb6 では最後の行が窓の幅からはみ出したので文を短くした。このパソコン（RTX 3080）では何も出ずにいつもどおり港の画面。main `5326d0f`、v0.15.2。

## 9. 署名（しないと決めた）

**12-09 の決定：署名しないで出す。** 調べた結果（12-09）：
- Microsoft の Azure Artifact Signing（旧 Trusted Signing）は、個人はアメリカとカナダだけ。日本は組織だけ。
- SignPath Foundation（OSS 向け無料）は、全部の部品が OSI のライセンス（Unreal Engine が合わない）で、CI の自動ビルドを署名する決まり（このパソコンでビルドするので合わない）。
- Certum の Open Source Code Signing（クラウドの SimplySign、€49 前後・最長 459 日）は使えそうだが、リポジトリに OSS のライセンスが要り、エンジンが OSS でない点の扱いは Certum に聞く必要がある。
- 個人の証明書では、発行元に本名が出る。
- あとで署名するときの候補は、Certum の OSS 向けか、個人の OV。下はそのときの覚え書き。


- 認証局の OV のコード署名証明書：年に数万円。秘密鍵をハードウェア（USB のトークンかクラウドの HSM）に置く決まりなので、ビルドのパソコンでの署名の手順もそれに合わせる。
- Microsoft のクラウドの署名サービス（Azure の Trusted Signing）：月額の安い料金。個人で使えるか・どの国で使えるかを、申し込む前に確かめる。
- どちらでも、署名した直後は SmartScreen の「評判」がまだ無いので、しばらく警告が出ることがある（ダウンロードが増えると消える。EV でもすぐには消えない）。
- 署名する物：`WaveCrest.exe`・`WaveCrest-Win64-Shipping.exe`、インストーラ、アンインストーラ。タイムスタンプを付ける。
- 秘密鍵・パスワードはリポジトリに置かない。

itch.io で決まること：
- アップロードは公式の道具 butler（差分だけ送る）。チャンネルは `windows-installer`（インストーラ）と `windows-zip`（フォルダごと）。
- 1 ファイルの大きさの上限・ページの規則は、出す前に itch.io の説明で確かめる。
- AI 乗員パックは itch.io に上げない（配布元から落とす）。
- ページ：無料（「投げ銭」は付けない）、動く環境（Windows 10/11 x64、DirectX 12 の GPU、AI は NVIDIA 推奨・VRAM 6 GB 以上）、ライセンスとプライバシー、スクリーンショットと動画（`Movies/WaveCrest_Sailing.mp4`）。

## 10. 落とし穴

- **solid な 7z を `[Files]` の `extractarchive` で展開しない**：4,198 ファイルの AivisSpeech を 1 ファイルごとに頭から読み直し（1 ファイル 2.5 秒で増えていく）、何時間もかかる。落としてから `ExtractArchive` で 1 回で展開する。
- UE の設定のパスに `{…}` を書くと括弧が消える → `%…%`。
- `.wsb` の GPU の項目は `<vGPU>`（`<VGpu>` は効かず既定のまま）。
- 前の Sandbox が閉じきる前に次を起動すると、中がログオフして試験が始まらない → `sandbox_test.ps1` は前の `vmmemWindowsSandbox` が消えるのを待つ。窓が消えたら／6 分たっても中の記録が無ければやめる。
- Sandbox の LogonCommand で `-GameArgs -warp` のように `-` で始まる値を渡すと、中の PowerShell がパラメータ名と取ってスクリプトが起動しない → 値の前に空白を足して渡す。
- UE の `FString::Printf` の書式は定数でないといけない（`bJa ? A : B` を書式に渡すとコンパイルエラー）。
- このパソコンの D: のフォルダが「消すのを止められた」ことがある（`D:\WaveCrestInstallTest*`）。試験は新しいフォルダ名で行う。

## 11. ライセンス（一般公開のときに確かめること）

12-06 夜に Web で調べた範囲。**最後はそれぞれの原文で確かめる**（ユーザーが読む）。

| 物 | 分かったこと | このゲームでの扱い |
|---|---|---|
| Unreal Engine 5.8 | Epic の EULA。売上が多いときに使用料がかかる | 「Unreal Engine を使っている」表示とロゴの規則を守る。`NOTICES.txt` を付ける |
| 天気：Open-Meteo の無料 API | **無料の API は商用でない使い方だけ**。1 日 1 万回まで。データは CC BY 4.0 で出典の表示が要る | 無料で配るので今のまま（表示は地図の下）。回数の枠は IP ごと（1 分 600・1 時間 5,000・1 日 1 万）で、遊ぶ人それぞれのパソコンから呼ぶので人数が増えても関係ない。1 回の取得は最大 40 地点 × 2 つの API（約 90 回分）。12-09 に見直した：区間が変わってから 3 秒は待つ（世界地図で港を続けてクリックしても 1 回だけ）、取得のあいだは最低 60 秒あける、そのほかは 1 時間ごと。24 時間遊び続けても 1 日 約 2,200 回分 |
| 航路網：Eurostat SeaRoute | EUPL-1.2（地図の下に表示済み） | データを変えたなら、その分の公開の条件を確かめる |
| 地図・港：Natural Earth | パブリックドメイン | 表示は任意（今は表示している） |
| llama.cpp・whisper.cpp | MIT | 配布元から落とすので、ライセンス文はパックの中に入る |
| Qwen3.5-4B | 派生のページは Apache-2.0 と書くものが多いが、公式の LICENSE は読めていない | 公式のページ（huggingface.co/Qwen/Qwen3.5-4B）の LICENSE を確かめる |
| Whisper large-v3-turbo | MIT（OpenAI） | 同上 |
| AivisSpeech Engine | LGPL-3.0（VOICEVOX ENGINE から） | 変えずに別のプログラムとして起動し、配布元から落とすので問題は少ない |
| 乗員の声 6 つ（AivisHub） | ACML 1.0（原文は `licenses/ACML-1.0.md`）。**12-09 に確かめた**：AivisHub の API で 6 つとも `license_type` が ACML 1.0、独自の条項（`license_text`）なし、説明文にも追加の決まりなし | 使える：営利・非営利とも可、クレジットは任意、配るときはライセンス文を添える（インストーラが `CrewAI\licenses` に入れる。モデルは配布元から落とすので再配布もしない）。禁止は「本人・公式と誤解させる」「実在の人・団体への攻撃」など。ゲームの戦闘は架空の船が相手なので当たらない。`VOICES.md` に「非公式の利用」の一文を足した。AI の副長が自由に文を作る点は、ACML の「開発元がなるべく禁止事項が起きないよう努めれば可」の特例で、副長の返事は号令の JSON と短い決まった報告に絞っている |
| CUDA の DLL | NVIDIA の再配布の条件 | llama.cpp・whisper.cpp の公式の配布物を落とすので、こちらで配らない |
| 実在の港の名前・軍港 26 | 地名だけ | 実在の艦・会社・ロゴは出さない |

ほかに一般公開で要る物：
- ゲームの利用規約とプライバシーの説明（マイクの声はパソコンの中だけで処理し、送らない。天気のために位置（航海中の緯度経度）を Open-Meteo に送る、と書く）。いまは `before_ja.txt`・`before_en.txt` に要点。
- 問い合わせ先・不具合の報告先。
- ウイルス対策ソフトの誤検知：署名していない exe や、子プロセス（サーバー 3 つ）を起動する作りは誤検知されやすい。署名と、各ベンダーへの申告を用意する。

参考：[Open-Meteo の規約](https://open-meteo.com/en/terms)、[AivisSpeech Engine](https://github.com/Aivis-Project/AivisSpeech-Engine)、[Qwen3.5-4B](https://huggingface.co/Qwen/Qwen3.5-4B)。
