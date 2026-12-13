# WAVE CREST を Codex で引き継ぐ

自動読み込みの入口は [AGENTS.md](AGENTS.md)。このファイルは Windows の共有作業ツリーで使う補足。作業の優先順位は [最新の依頼](Prompts/NEXT_AI_PROMPT.md) と [引き継ぎ書の第1章・第2章](Prompts/HANDOFF.md) で確認する。過去の配信番号を現在の設定値として扱わない。

## 作業前

プロジェクト直下の PowerShell で次を実行する。

```powershell
git status --short --branch
git log -1 --oneline
git worktree list
Select-String -Path Config/DefaultGame.ini -Pattern '^ProjectVersion='
Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Select-Object ProcessId,CommandLine
```

- ほかのセッションの変更と生成済みの FBX・uasset を先に把握する。共有ツリーを切り替えたり、変更をまとめて退避・復元したりしない。再生成の対象を限定する。
- 端末のユーザー設定や過去のセッションログはコミットしない。別の AI の進捗通知は、対象ブランチの差分と実行ログで確認する。

## Phase 22 の確認

エディタを使っていないことを確認してから実行する。自分が起動したプロセスだけを終了する。

```powershell
& .\SourceArt\Tools\run_unit_tests.bat
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' WaveCrestEditor Win64 Development "-Project=$PWD\WaveCrest.uproject" -WaitMutex
powershell -File SourceArt/Tools/phase22/p22_show.ps1 -Tag cockpitDay -Steps "Jet.Show deck+Jet.View cockpit|Jet.View chase"
powershell -File SourceArt/Tools/phase22/p22_jet.ps1 -Tag helmetCheck -Cockpit
powershell -File SourceArt/Tools/phase22/p22_jet.ps1 -Tag flightCheck
powershell -File SourceArt/Tools/phase22/p22_jet.ps1 -Tag seaCheck -Sea
powershell -File SourceArt/Tools/phase22/p22_jet.ps1 -Tag fullReturn -Sea -Circuit
```

各コマンドの終了コードを確認する。`p22_show.ps1` は展示機の外観用。`p22_jet.ps1` はゲーム窓にキーを送りプレイヤーの乗り換えを試す。撮影は `wincap2.ps1 -ProcessId` に限定する。画像は `Saved/Shots/game`、ログは `Saved/Logs`。画面とログの両方を確認し、未確認の条件を明記する。

`-Cockpit` は昼夜の表示切替、`-Circuit` は巡航後の帰還を含めた試験。帰りはエディタ限定のテスト入力を使う。`JetCircuit: PASS` と着艦後の帰船をログで確認する。通常のプレイや Shipping 版で自動操縦が使えることを意味しない。

## 配布版の確認

パッケージ完了後に `powershell -File SourceArt/Tools/phase22/p22_shipping.ps1 -Tag ship035` を実行する。起動したランチャーの子プロセスを判別し、42秒後の応答とゲーム窓を確認する。`Saved/Shots/game` で甲板・計器・リング・帰船の4枚を目視する。終了コードだけではキーが反映されたかまでは判断できない。

## 作業後

変更したパスに対して `git diff --check` を実行し、新規ファイルも確認する。結果と次の作業は共通の引き継ぎ書とフェーズ設計書に記録する。操作を変えた場合は [取扱説明書](Docs/WAVE_CREST_取扱説明書.md) も更新する。ゲーム本体の配信条件と除外ファイルは [AGENTS.md](AGENTS.md) を参照する。
