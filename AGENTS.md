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
4. 取りかかるフェーズの設計書。いまは潜水艦の `Prompts/Phase20_Submarine.md`（カジノは `Prompts/Phase19_Casino.md`）。
5. `README.md`：遊び方とフォルダ構成。

## ユーザーとの約束（必ず守る）

- 返事は日本語で書く。
- フェーズは確認なしで最後まで進める。ただし、大きな方針の分かれ目は聞く。ユーザーが止めた段階を再開するときは、始めてよいかを確かめる。
- アセットは Blender で作る（Fab は使わない）。実在の船・会社・ロゴ・ブランドは再現しない。
- 既定のオブジェクトは隠さずに削除する。音（サウンド）は、ユーザーが言うまで手を付けない。
- 海の FFT やシェーダーを足すとき、港の見た目（段階 2）に入るときは、事前に相談する。
- テストで画面を撮るときは、ゲームのウィンドウだけを撮る（`SourceArt/Tools/session_tools/wincap2.ps1`）。画面全体は撮らない。本物のマウスは動かさない。
- 外部サービスに個人情報を送らない。ファイルをダウンロードする前に、ファイル名・入手先・大きさを示して許可を取る。
- コミットとプッシュは、ユーザーに言われたときだけ（リポジトリ：GitHub の非公開リポジトリ `kakusan0/wave-crest`、Git LFS）。
- 作業の区切りごとに、`Prompts/HANDOFF.md` の「1. 次にやること」と「2. 現在の状態」を更新する。確かめていないことを「できた」と書かない。

## 環境

- Windows 11。プロジェクトは `C:\UnrealProjects\MyProject`（`MyProject.uproject`）。
- Unreal Engine 5.8：`C:\Program Files\Epic Games\UE_5.8`。
- Blender 5.3：`D:\software\steamapps\common\Blender\blender.exe`。
- C++ のモジュールは `Source/MyProject`。日本語を含むファイルは UTF-8（BOM 付き）で保存する。
- Unreal のパス（`/Game/...`）をコマンドに渡すときは、Git Bash ではなく PowerShell を使う。
