# WAVE CREST / 波頭 — UE 5.8 ＋ Blender の客船ゲーム（AI エージェント向けのルール）

このファイルは、Google Antigravity などの AI エージェントが自動で読み込むワークスペースのルールです。Claude Code では、同じ内容が `CLAUDE.md` から読み込まれます。

## 最初に読むもの（この順に）

1. `Prompts/NEXT_AI_PROMPT.md`：引き継ぎの指示。冒頭の「いちばん新しい状況」がいまの作業。
2. `Prompts/HANDOFF.md`：引き継ぎ書。この順に読む。
   - 0 章：ユーザーとの約束
   - 3 章：ビルド・パッケージ・撮影の手順
   - 4 章：落とし穴
   - 1 章：次にやること
   - 2 章：いまの状態
3. `Prompts/AI_TIPS.md`：ビルド・コマンドレット・MCP・試験のはまり所。
4. 取りかかるフェーズの設計書。いまはカジノの `Prompts/Phase19_Casino.md`（次は 19f バカラ）。潜水艦は `Prompts/Phase20_Submarine.md`、AI の乗員は `Prompts/Phase21_SubAICrew.md`。
5. `README.md`：遊び方とフォルダ構成。

## ユーザーとの約束（必ず守る）

- 返事は日本語で書く。
- フェーズは確認なしで最後まで進める。ただし、大きな方針の分かれ目は聞く。ユーザーが止めた段階を再開するときは、始めてよいかを確かめる。
- アセットは Blender で作る（Fab は使わない）。実在の船・会社・ロゴ・ブランドは再現しない。
- 既定のオブジェクトは隠さずに削除する。音（サウンド）は、ユーザーが言うまで手を付けない。
- 海の FFT やシェーダーを足すとき、港の見た目（段階 2）に入るときは、事前に相談する。
- テストで画面を撮るときは、ゲームのウィンドウだけを撮る（`SourceArt/Tools/session_tools/wincap2.ps1`）。画面全体は撮らない。本物のマウスは動かさない。
- 外部サービスに個人情報を送らない。ファイルをダウンロードする前に、ファイル名・入手先・大きさを示して許可を取る。
- 作業が一区切りしてテストが完了したら、自分が変えたファイルだけコミット・プッシュする（リポジトリ：GitHub の非公開リポジトリ `kakusan0/wave-crest`、Git LFS。`dev/`・`SourceArt/Tools/installer/crew_pack_dev.isi`・`tests/` の exe と obj は入れない）。**ゲーム本体（コード・アセット・設定・同梱スクリプト等）を変更してコミット・プッシュするときは、合わせて `ProjectVersion` を上げ、パッケージ・動作確認を行い、itch.io ポータブル版（`windows` チャンネル）へ新バージョンとして配信する**（ドキュメントのみの更新は除く）。
- 作業の区切りごとに、`Prompts/HANDOFF.md` の「1. 次にやること」と「2. 現在の状態」を更新する。確かめていないことを「できた」と書かない。
- **各作業の後、ユーザーに確認を求めるとき（承認・判断・実機で試してもらう等）は、その前に資料をまとめる**：`Prompts/HANDOFF.md` の「1. 次にやること」「2. 現在の状態」、関係するフェーズの設計書（`Prompts/Phase*.md`）、操作が変わったときは取扱説明書（`Docs/WAVE_CREST_取扱説明書.md`）を更新し、やったこと・確かめたこと（画像やログの名前）・まだのこと・ユーザーに頼むことを書いてから聞く。

## 環境

- Windows 11。プロジェクトは `C:\UnrealProjects\MyProject`（`WaveCrest.uproject`）。
- Unreal Engine 5.8：`C:\Program Files\Epic Games\UE_5.8`。
- Blender 5.3：`D:\software\steamapps\common\Blender\blender.exe`。
- C++ のモジュールは `Source/MyProject`。日本語を含むファイルは UTF-8（BOM 付き）で保存する。
- Unreal のパス（`/Game/...`）をコマンドに渡すときは、Git Bash ではなく PowerShell を使う。
- ルールの単体テスト（カジノ・潜水艦・乗員）：`SourceArt\Tools\run_unit_tests.bat`（最後に `ALL UNIT TESTS PASSED`）。ルールは `CasinoMath.h`・`SubmarineMath.h`・`CrewMath.h` に、ゲームの部分と分けて書く。

## 公開の手順（ゲーム本体を変更してコミット・プッシュするときに毎回実施）

1. `Config/DefaultGame.ini` の `ProjectVersion` を上げる。
2. `powershell -File SourceArt\Tools\installer\build_installer.ps1 -Package`（パッケージとインストーラ、30 分ほど）。
3. `Packaged\Windows\WaveCrest.exe` を起動して 40 秒動くことを確かめる。`SourceArt\Tools\installer\check_pack.ps1` が `all downloads OK`。あわせて Windows Sandbox でクリーン環境の一連動作を確認する（`powershell -File SourceArt\Tools\installer\sandbox_test.ps1 -Type portable -Gpu -MapCrewPack`：ポータブル版配置・`Install_CrewAI.bat`／`%PUBLIC%\WaveCrest\CrewAIDir.txt` 認識・起動・`F2` 潜水艦・AI 乗員サーバー起動・`Q` 押下・終了後プロセス残留なし）。
4. 自分が変えたファイルだけコミットしてプッシュする。`dev/`・`SourceArt/Tools/installer/crew_pack_dev.isi`・`tests/` の exe と obj は入れない。
5. `SourceArt\Tools\installer\publish_itch.ps1 -Target k-akihiro/wave-crest`（itch.io へポータブル版 `windows` チャンネル一本を公開・自動差分更新対応。GitHub Releases は使わない）。
6. `Prompts/HANDOFF.md` に公開の記録（コミット・ビルドの番号）を書いて、コミット・プッシュ。

## 取扱説明書

- 取扱説明書はリポジトリ内の Markdown（`Docs/WAVE_CREST_取扱説明書.md`）を正本とする（`build_installer.ps1` が `Packaged/Windows/取扱説明書.md` へコピーする。共有版 Claude Docs は更新しない方針）。
