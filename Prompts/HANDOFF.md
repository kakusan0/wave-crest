# 引き継ぎ書（別のセッションで作業を続けるために）

最終更新：2026-12-11（v0.27.0 公開済み：前回の場所から始める・世界地図の J で港へ移動）。2026-12-11（v0.26.0 公開済み：潜水艦の早送り・世界地図の拡大と現在地）。2026-12-11（v0.25.0 公開済み：護衛艦の探知をリアルに〔20j〕）。2026-12-11（v0.24.2 公開済み：潜水艦のガイドラインが地点に撃った武器でも指定地点へ）。2026-12-11（v0.24.1 公開済み：戦術の層のシナリオを 23・41 手に、指示文の調整、C++ 込みの採点）。2026-12-11（v0.24.0 公開済み：AI に本当に判断させる〔艦長の方針・副長の提案と許可・2 層の AI 艦長・何手も続くシナリオの試験〕）。2026-12-11（v0.23.3 公開済み：AI 乗員 4 層ハーネス整備〔音声誤変換防止・深海域移動＆自動潜航タスク・音声モード切替・状態 JSON 拡充・20 ケース LLM 自動評価ハーネス〕）。2026-12-11（v0.23.2 公開済み：AI 艦長／AI 副長の目的地優先修正＋`install_crew_pack.ps1` 権限付与修正）。2026-12-11（v0.23.1 公開済み：潜水艦モダンマルチカード CIC HUD＋itch.io サンドボックス対応 `%PUBLIC%\WaveCrest`）。2026-12-10（v0.23.0 公開済み：マイクで地名伝達・ポータブル版 AI 乗員パック永続探索＆Install_CrewAI.bat 同梱）。2026-12-10（v0.22.1 公開済み：ソースコード全体の最適化＋itch.io ポータブル版チャンネル追加）。2026-12-10（v0.22.0 公開済み：カジノ 19d〜19g 完成・昼の嵐・潜水艦 20i 護衛艦＆AI 艦長 ASW 連携＆リアル船体損傷 8 パターン・既知不具合修正）。2026-12-10（v0.21.0：カジノ 19f バカラ公開済み）。2026-12-11 朝（v0.20.0：カジノ 19e ブラックジャック。下の「12-11 朝」）。2026-12-11 未明（v0.19.0：カジノ 19d ルーレット。下の「12-11 未明」）。2026-12-10 深夜（v0.18.0：カジノ 19c の人。下の「12-10 深夜」）。2026-12-10 夜（v0.17.0：カジノ 19b スロットとチップ。下の「12-10 夜」）。2026-12-10 夕方（v0.16.3：浮上のときの追従カメラ。下の「12-10 夕方」）。2026-12-10 午後（v0.16.2：浮上で甲板から水が流れ落ちる・浅い所を走ると甲板の上に白い水、濡れた艦体の絵を撮った、`Sub.Wet`。下の「12-10 午後」）。2026-12-10 昼（v0.16.1：映画向けの見た目の残り（魚雷の泡が水中で見える・前扉の場面を照らす・命中で白くならない・艦体の濡れ）、NEXT_AI_PROMPT の最新の状況。下の「12-10」）。2026-12-10（v0.16.0：21f の 2 つのモードと任せる仕事（K・哨戒／追尾／回避／帰港）、乗員の声の ACML 1.0 を確かめた、Open-Meteo の呼び出しを間引き、カジノに戻ると落ちる件・港のタグボート、撮影用 F3。下の「12-09 夜」）。2026-12-09（itch.io に v0.15.2 のインストーラを上げた（`k-akihiro/wave-crest:windows-installer`、ビルド #2650966。ページ https://k-akihiro.itch.io/wave-crest はユーザーが文を貼って公開済み（12-09）。スクリーンショット 5 枚はまだ載っていない（カバーだけ）。小さい JPG `Docs/itch/shot*.jpg` を作った）。butler は `C:utler`、ログイン済み。その前に itch.io の準備：`Docs/itch/`（ページの文・カバー・スクリーンショット）と `publish_itch.ps1`。その前に 署名はしないで出すとユーザーが決めた（`Installer_Spec.md` 9 節）。その前に 共有版の取扱説明書をローカル版にそろえた（入れ方と消し方・潜水艦・世界の航海と寄港地・L とホイール押し・カジノ・GPU が無いときの案内。未コミットはローカル版の 3 か所の直しだけ）。その前に v0.15.2 を公開（GPU が無いときの案内、main `ac933fc`、GitHub の Releases にプレリリース）。仕様書 `Installer_Spec.md` を整理。発表用スライド `Docs/WAVE_CREST_作り方.pptx`（20 枚、未コミット。作り直しは scratchpad の pptxgenjs）。その前に インストーラ I-d：Windows Sandbox で「ゲームだけ」と「すべて」が通った。GPU が無いと起動時に案内を出す。未コミット。その前に インストーラ I-c：AI 乗員パックを落として入れる、v0.15.0 を公開。その後 check_pack と入れ方の資料は未コミット。その前に インストーラの仕様と I-0：exe を WaveCrest.exe に。その前に 潜水艦の自由航行・方位と距離で地点に撃つ・世界地図のホイール・深い所のシルエット。未コミット。その前に フェーズ21e 声で号令（Q とマイク）と乗員の声ができた。未コミット。その前に声のモデルを入れて試した。その前に 21c ローカルの AI を副長にした。未コミット。その前に 21a・21b、20h 潜水艦の母港と軍港（コミット済み）。その前にソナーのピン・反響・デコイの音。12-06 夕方に main へコミット・プッシュ。フェーズ21 は main `0d75707`。exe は 12-06 21:04 版。その前に爆発とミサイルの音を main `2c5f900` へコミット・プッシュ。その前に発射管の音・弾数無制限・20d の見上げと夜を main `1de6940` へコミット・プッシュ）。WAVE CREST / 波頭（UE 5.8 ＋ Blender の客船ゲーム）。

この文書だけで、新しいセッションが作業を続けられるように書いています。各フェーズの詳しい設計は `Prompts/Phase*.md` にあります。

---

リポジトリ：GitHub の非公開リポジトリ `kakusan0/wave-crest`（Git LFS）。**次にやることの一覧は `Prompts/NEXT_AI_PROMPT.md` の「いちばん新しい状況」**。作業が一区切りしてテストが完了したらコミット・プッシュし、ゲーム本体（コード・アセット・設定・同梱スクリプト等）に変更がある場合は合わせて `ProjectVersion` を上げてパッケージ・検証し、itch.io ポータブル版（`windows`）へ新バージョンとして配信する。

## 0. ユーザーとの約束（必ず守る）

- 返事は日本語で書く。
- フェーズは確認なしで最後まで進める。ただし大きな方針の分かれ目は聞く。
- アセットは Blender で作る（Fab は使わない）。実在の船・会社・ロゴは再現しない。
- 既定のオブジェクトは隠さずに削除する。音（サウンド）は後回し。
- 海の FFT やシェーダーを足すときは事前に相談する（FFT の海は相談済みで、ユーザーが選んだ）。
- テストで画面を撮るときは、ゲームのウィンドウだけを撮る。画面全体は撮らない（ユーザーの他のアプリが写る）。
- 作業が一区切りしてテストが完了したらコミット・プッシュする。ゲーム本体（コード・アセット・設定・同梱スクリプト等）を変更してコミット・プッシュするときは、合わせて `ProjectVersion` を上げてパッケージ・動作確認し、itch.io ポータブル版（`windows` チャンネル）へ新バージョンとして配信する（ドキュメントのみの更新は除く）。
- **各作業の後、ユーザーに確認を求めるとき（承認・判断・実機で試してもらう等）は、その前に資料をまとめる**：`Prompts/HANDOFF.md` の「1. 次にやること」「2. 現在の状態」、関係するフェーズの設計書（`Prompts/Phase*.md`）、操作が変わったときは取扱説明書（`Docs/WAVE_CREST_取扱説明書.md`）を更新し、やったこと・確かめたこと（画像やログの名前）・まだのこと・ユーザーに頼むことを書いてから聞く。

## 1. 次にやること

### いちばん新しい状況（2026-12-06、main `ab5c5d9`。20f までプッシュ済み）

**次にやること**（12-06 午前に整理。上から順に。`dev/null/` は LFS のフックが間違った場所に作ったもので、コミットしない）：
1. ~~20f の確認の残り~~（12-06 午後に済み。下の「12-06 午後」）。
2. ~~20d の確認の残り~~（12-06 午後にエディタ版と exe（12:45 版）で済み。発射管の音の聞こえ方はユーザーに）。
3. ~~**映画向けの見た目の残り**~~（`Phase20_Submarine.md` 1.3・1.4 節）：~~魚雷の気泡が水中で見えない~~、~~前扉の場面が暗い~~、~~命中で浮上カメラが白くなる~~、~~艦体の Wetness を実行時に動かす~~（12-10）、~~甲板を洗う水~~（12-10 午後）、~~透過光を足した後の夜と嵐~~（夜は 12-05、嵐の昼は 12-10 に露出順応で修正・確認済み）。~~撮影用にガイドを消す切り替え~~（12-09 夜に F3）。
4. ~~**20g：資料の仕上げ**~~：共有版の取扱説明書（12-09）、`Prompts/NEXT_AI_PROMPT.md` の「最新の状況」（12-10）。
5. **ユーザーに頼むこと**（本物のマウス・キーボード）：潜水艦の世界地図で軍港をクリックして航海を決める・H で母港、発射管の音を聞いてもらう（潜水艦で 1・4）、exe の世界地図のマウス操作（客船と潜水艦で航海を決める）、Tab でレーダーを消す、船上カメラ（L）とホイール押しの見回し、潜水艦のセイルの上で見上げる。
6. **ユーザーに次の順番を聞くこと**：客船・港・海の見た目（映画の別の場面）、潜水艦の続きの案（敵の魚雷・駆逐艦・沈めたときの警報など。20f では「何も起きない」に決めた）、既知の細かい不具合（カジノ 19a〜19g はすべて実装済み）。
7. ~~**気づいている問題**~~（12-10 に整理・修正済み）：~~カジノからプールデッキに出て E で戻ると暗い救命艇の場所に出る~~（12-09 夜）。~~RATING と ★ の評価の食い違い~~（`航海評価 ★` と明記して港の着岸評価と区別）。~~徒歩モード（V）で左下にレーダーが残る件~~（`RadarWidget` で徒歩中は非表示に修正・確認）。~~燃料 14% 試験後の半速後進~~（停止中に V で自動航行「速度保持 0.0 kn」が入った仕様によるものと確認）。~~起動直後に `ShipOrbit: start` が 3 回出た件~~（起動 2 秒未満は中ボタン開始を無視するガード追加）。~~港のタグボートが潜水艦の前をふさぐ~~（12-09 夜）。~~水中ポストプロセスの不安定さ~~（`UpdateBoatUnderwater` で `PostProcessBlendWeight = 1.f` を毎フレーム保証）。
8. **ユーザーに頼むこと（21f）**：本物の K キーで艦長モード、声で「S3 をつけろ」「この海域を哨戒しろ」など（AI の読み取り）。

**12-11（Claude）：v0.27.0 前回の場所から始める・世界地図で港へ移動（ユーザーの指示「起動時に場所の保存と各寄港地へ世界地図でクリックして飛ぶ仕組みを考えて」→ 案 2 を先に。コミット・プッシュ・公開済み）**
- 起動すると前回の場所から：客船／潜水艦、港（見た目も）、外洋の航海の続き（自動で再開）、潜水艦の自由航行の地点。保存はスロット `Location`（1 分ごと・終了・F2・移動・到着）。`-SubStart`・`-NoRestore` では戻さない。
- 世界地図の J（2 回で決定）：港へ移動、潜水艦は海の上へも。巡航 18 kt の時間だけ時計が進む（以後も戻らない）。戦闘中の潜水艦・軍港への客船は断る。開発用 `Voyage.Jump <港>|<緯度> <経度>`。
- 見た目を変えた港を出るとき、港の航路を逆向きに・元の港の水深や分離帯で「危険」にしない（前は寄港地の出港でも出られなかったはず）。
- 詳しくは `Phase16_RealVoyage.md` 16 節。確認：`p27_location.ps1`（A〜E、`loc27bA/B/CD_sheet.png`・`loc27dE_0jumped.png`）。
- **公開（v0.27.0）**：main `1076ee5`、itch.io ポータブル版（`windows`、ビルド `#2672547`、67.34 MiB 差分パッチ）。exe の 42 秒起動、`check_pack.ps1` all downloads OK。
- まだ：本物のマウスで地図の J（港の上・海の上）、exe で終了 → 起動の往復（試験はエディタ版で強制終了、保存は 1 分ごとと移動時の分）。次の候補：潜水艦の音と聴音で敵艦を見分ける（案 1）。

**12-11（Claude）：v0.26.0 潜水艦の早送り・世界地図の拡大と現在地（ユーザーの指示「普通の船にあった早送り機能が潜水艦でも欲しい」「世界地図をもっとスクロールアップしたときに鮮明にして現在地と方位を反映させて」。コミット・プッシュ・公開済み）**
- 潜水艦の 9：×1/×2/×4/×8（自由航行・港でも）。敵魚雷・捜索中の護衛艦・試験深度超え・緊急浮上・世界地図の早送りで自動的に等速、収まると戻る。隠れた客船の自動操船が倍率を ×1 に戻していたのを止めた。`-walkfps` の fps は実時間で。詳しくは `Phase20_Submarine.md` 7 節。
- 世界地図：最大 80 倍。2 倍を超えると Natural Earth 1:50m の陸地を図形で描く（`land_50m.bin`、`build_land_vec.py`）＋緯度経度の線。現在地（港でも）に緑の輪・矢印・針路の点線・「現在地 緯度 経度 針路」。詳しくは `Phase16_RealVoyage.md` 15 節。
- 確認：`p20_warp.ps1`（`warp20b`）、`p26_mapzoom.ps1`（`map26a`・`map26b_1z5.png`・`map26b_3z15.png`）。
- **公開（v0.26.0）**：main `git log` の v0.26.0、itch.io ポータブル版（`windows`、ビルド `#2672390`、67.52 MiB 差分パッチ）。exe の 42 秒起動、`check_pack.ps1` all downloads OK。
- まだ（ユーザーに相談中）：1:10m の地図（ダウンロードが要る）、潜水艦の音と聴音で敵艦を見分ける。

**12-11（Claude）：v0.25.0 護衛艦の探知をリアルに（20j。ユーザーの報告「敵艦に見つかる頻度が高い」→「リアル志向で進めて」。コミット・プッシュ・公開済み）**
- 前は：外洋に出ると前方 4.5・8 km に護衛艦、離れると 8.5 km 前方に出し直し、決まった距離で必ず探知。
- いまは：哨戒が 3〜8 分後・その後 6〜15 分おきに 16〜26 km 先を 1〜2 隻で通る。探知は毎秒の確率（ソナー方程式：速さ・キャビテーション・距離・海の荒れと雨・護衛艦の速さ・変温層）。浮上中のレーダー・自分のピン・発射直後は見つかりやすい。探知した護衛艦はスプリント・アンド・ドリフトとピン（艦は 2.5 倍遠くから聞く）、60 秒聞こえないとダタムを 8 分捜索して去る。計器に「変温層 n m」、AI 艦長は探知していない護衛艦から微速で層の下へ。詳しくは `Phase20_Submarine.md` の 6 節（出典つき）。
- 確認：単体テスト全通過、エディタ版 -game `p20_detect.ps1`（quiet：層の下 8 kn で 4 km → −15 dB 探知なし／loud：40 m 全速で 8 km → すぐ探知・ピン・5.5 km で魚雷／sea：変温層 75 m、`Sub.Patrol` で 21 km に 2 隻、`det20s_2end.png`）。
- **公開（v0.25.0）**：main `3ea015c`、itch.io ポータブル版（`windows`、ビルド `#2672081`、66.78 MiB 差分パッチ）。exe の 42 秒起動、`check_pack.ps1` all downloads OK。
- まだ：長い外洋航海での出会いの頻度と難しさはユーザーに遊んでもらって調整（`SubmarineMath.h` の 64 dB・`UpdateEscortPatrols` の間隔）。

**12-11（Claude）：v0.24.2 潜水艦のガイドラインの終点を直した（ユーザーの報告「目的地までのガイドラインが間違っている」→ 潜水艦の線・終点が違う。コミット・プッシュ・公開済み）**
- 原因：方位・距離で撃った武器（`SetAimPoint`）は目標の船が無いので、`UpdateGuideLine` が武器を捨て、艦首から選択中の探知目標（S1 など）へ線を引いていた。目標の印・上の表示も同じ（表示は「（直進）」）。
- 直し方（`SubWeapons.h` の `GetAimPoint`・`IsGoingToPoint`、`SubmarinePawn.cpp` の `UpdateGuideLine`・`UpdateTargetMarker`）：船を捉えるまでは、線は武器から指定地点へ、印は指定地点の上（「指定地点 魚雷から n km」）、表示は「魚雷 → 指定地点　残り n km　到達まで n 秒」。
- 確認：エディタ版 -game（`SourceArt/Tools/session_tools/p24_aimline.ps1 -Tag aim24b -Order "方位 330、距離 2 キロに魚雷発射"`、`aim24b_2running.png`）で、オレンジの線が北西の指定地点へ（前は北の S1 へ）。
- **公開（v0.24.2）**：main `d580260`、itch.io ポータブル版（`windows`、ビルド `#2671865`、60.12 MiB 差分パッチ）。exe の 42 秒起動、`check_pack.ps1` all downloads OK。

**12-11（Claude）：v0.24.1 シナリオを増やした（ユーザーの指示「ハーネスのシナリオを増やして」。コミット・プッシュ・公開済み）**
- `eval_crew_scenarios.ps1` に 13〜23（魚雷 2 本・目的地の近くで護衛艦・方針の変更・浸水中の魚雷・撃沈より生存・隠密の追尾・副長の提案 2 種・浮上中の護衛艦・商船が多い・追尾中の見回り）。計 23 シナリオ 41 手。指示文を直して、3 回でモデルだけ 93%・ゲームの C++ を通すと 99%、p50 約 0.42 秒、指示文は最大 2,455 トークン（コンテキスト 4096）。詳しくは `Phase21_SubAICrew.md` 10.12 節の最後。
- 確認：単体テスト・号令のハーネス 24/24・ビルド・-game（`tac24d`）。Windows Sandbox の手順はユーザーの指示で AGENTS.md から外した（`288ca22`）。
- **公開（v0.24.1）**：main `5bcca10`、itch.io ポータブル版（`windows`、ビルド `#2671502`、33.24 MiB 差分パッチ・94.05% 削減）。exe の 42 秒起動、`check_pack.ps1` all downloads OK。

**12-11（Claude、別のセッションからの依頼）：v0.24.0 AI に本当に判断させる（コミット・プッシュ・公開済み）**
- **① シナリオの試験**：`SourceArt/Tools/phase21/eval_crew_scenarios.ps1`（UE なし）。12 シナリオ 24 手を、艦長の方針・これまでの判断・出来事・艦の状態で順に Qwen3.5-4B に流し、手ごとに「すべきこと／してはいけないこと」（許可なく撃たない・回避後に目的地へ戻る 等）を採点。最初 71% → 戦術の指示文（`TacticalSystemPrompt`・`TacticalSchema`）を直して **24/24 を 3 回、p50 約 0.5 秒**。号令の試験 `eval_crew_harness.ps1` も 24 件に（方針・許可・却下）。
- **③ 副長の提案**（副長モード）：護衛艦・深い水域・外洋で射程内の船・被弾で AI が 1 つの案（確かめた命令の並び）を出し 20 秒待つ。「よし、やれ／許可／実行」で実行、「待て／却下」で取りやめ、キーや別の号令で取り下げ。敵魚雷はすぐに決まった案。右上に「提案の返事待ち」。
- **④ 2 層の AI 艦長**：艦長モード＋声の方針（`ECmd::Intent`、例「見つからないよう隠密で釜山へ」）＋AI 準備よしなら、出来事と 30 秒ごとに AI が決める。反射の層（魚雷のデコイ・直角回避、490 m まで、浸水中は深くしない、許可なく撃たない）が常に優先。撃つ案はプレイヤーへの提案。AI が無い・失敗したとき・任務なしのときは決まりの艦長。開発用 `Crew.Intent`・`Crew.Event`。詳しくは `Phase21_SubAICrew.md` 10.12 節。
- 確認：`run_unit_tests.bat` 全通過、`WaveCrestEditor` ビルド成功、`-game`（`p24_tactical.ps1 -Tag tac24c`）で提案 →「よしやれ」で実行（1800 m を 490 m に抑える）・X キーで取り下げ・方針 → 艦長モードで護衛艦 S4 を回避（AI 1.0〜1.5 秒）。
- **公開（v0.24.0）**：main `0899040` をプッシュ、itch.io ポータブル版（`windows`、ビルド `#2671091`、66.86 MiB 差分パッチ・88.03% 削減）。`Packaged\Windows\WaveCrest.exe` 42 秒起動確認、`check_pack.ps1` all downloads OK。
- まだ：本物のマイクでの方針・許可、外洋での長い隠密航海はユーザーに。

**12-11（Antigravity）：AI 乗員 4 層ハーネス整備（音声誤変換防止・沖へ移動＆自動潜航・音声モード切替・LLM 実機評価ハーネス、コミット・プッシュ済み）**
- **1. 入力ハーネス（`CrewMath.h`）**：`FixByReading` の `Allowed(N)` 上限を `1.0` に引き締め＋右境界チェック＋近音通常語ガード（変更・進行・成功・方向・非常・通常・高速・可能・水域・海域・沖 等）＋号令名詞（護衛艦・駆逐艦・哨戒・追尾・回避）追加＋`AddsOrderWord` での `潜行` 同値扱いにより、「潜行可能な水域まで行って」→「潜望鏡おな…」「変更→潜航」「方向→報告」「非常→浮上」等の誤変換および文節漢字の全ひらがな化を解消。また `ParseQuick` で「深さ 150 まで潜航しろ」の明示深度が `潜航` の既定 40 m で上書きされる問題も修正。
- **2. 観測ハーネス（`SubmarineCrew.cpp` `CrewStateJson`）**：`hull_pct`・`hull_damaged`・`flooding`・`in_port`・`free_sail`・`remaining_km`・`enemy_torp_m` を追加し、4B モデルでも算術なしで損傷有無・港内浅水深・敵魚雷距離を即答可能に改善。
- **3. 行動ハーネス（`CrewMath.h`・`SubmarinePawn.h`・`SubmarineCrew.cpp`）**：
  - `ETask::DiveWhenDeep`（`dive_when_deep`）：浅い港内等で「潜行可能な水域まで行って、潜行して」「沖に出て深さ 150 まで潜れ」と命じると、`ChooseOpenWaterHeading()` で開けた沖の方位へ前進全速で自動航行し、可潜深度に達した時点で自動的に指定深度（省略時 40 m）へ潜航。
  - `ECmd::Mode`（`mode: captain / xo`）：音声号令で「指揮を任せる、艦長モードにしろ」「手動に戻す」の切替に対応。
  - 同じ目的地へ再度 `voyage` が返った場合も航路をリセットせずそのまま `GoToPort` を継続するよう改善。
- **4. 自動評価ハーネス（`test_crew_math.cpp` ＋ `SourceArt/Tools/phase21/eval_crew_harness.ps1`）**：`run_unit_tests.bat` 全通過に加え、`SubmarineCrew.cpp` からプロンプトと JSON Schema を直接抽出して実機 `llama-server.exe`（Qwen3.5-4B）に 20 パターンの自然な号令・質問を流す自動採点ハーネスを新設し、**20/20 全件 PASS**（約 300〜530 ms/件）。`-game`（`g_divedeep5.log`）でも港内からの沖移動開始→水深到達時の自動潜航発動→音声での艦長モード切替まで確認。取扱説明書 `Docs/WAVE_CREST_取扱説明書.md` 反映済み。
- **公開（v0.23.3）**：main `5390390` をプッシュ、itch.io ポータブル版（`windows`、ビルド `#2670459`、66.48 MiB 差分パッチ・88.09% 削減）を公開。`Packaged\Windows\WaveCrest.exe` 42 秒起動確認済み、`check_pack.ps1` 11 個すべて OK。

**12-11（Antigravity）：AI 艦長／AI 副長が目的地（地点目標）設定時に目標追尾より目的地航行を優先するよう修正（コミット・プッシュ済み）**
- 原因：`CrewMath::CaptainChoice` と `ASubmarinePawn::UpdateCaptain` が `UVoyageSubsystem` の目的地設定（`EVoyageState::Planned`／`AtSea` かつ `!bFreeSail`）を見ておらず、目的地設定済みのまま `K`（艦長モード）へ移行すると周囲のソナー探知に対して即座に `ETask::Follow`（追尾）を開始してしまう矛盾があった。また `CrewStateJson()` にも `destination_port` が渡されていなかった。
- 修正：
  - `CrewMath::CaptainChoice` に `bHasDestination` を追加し、優先順位を **① 生存回避（敵魚雷・護衛艦・至近接近船） → ② 艦長の目的地航行（`GoToPort`） → ③ 目的地未設定時の追尾／哨戒** に整理（`test_crew_math.cpp` 追加、`run_unit_tests.bat` 全通過）。
  - `SubmarineCrew.cpp`：`UpdateCaptain` で目的地設定有無を判定して `GoToPort` を選択・維持し（回避完了後も自動で目的地航行へ復帰）、「目的地 ＜港名＞ へ航行する。前進全速」と復唱。あわせて `CrewStateJson()` に `destination_port` を追加し、`CrewSystemPrompt` にも目的地設定時は `go_to_port` を最優先するルールを明記。
- 確認：`run_unit_tests.bat` 全通過、`WaveCrestEditor` ビルド成功、`-game`（`g_capdest1.log`）で横須賀港に探知目標 S1〜S3 がある状態で `Voyage.Plan Yokosuka Busan` → `Crew.Mode captain` により追尾せず `目的地 Busan へ航行する。前進全速` が選ばれ維持されることを確認。
- **公開（v0.23.2）**：`install_crew_pack.ps1` の `Everyone:(OI)(CI)RX` 付与修正（`b9670a6`）と AI 目的地優先修正（`a925f62`）を含め、`ProjectVersion=0.23.2`（`af2da8c`）をプッシュ、itch.io ポータブル版（`windows`、ビルド `#2669020`、66.46 MiB 差分パッチ・88.10% 削減）を公開。`Packaged\Windows\WaveCrest.exe` 42 秒起動確認済み、`check_pack.ps1` 11 個すべて OK。

**12-11（Antigravity）：潜水艦 HUD のモダンマルチカード CIC UI 化（コミット・プッシュ済み）**
- `SubmarinePawn.h/.cpp`（`USubmarineHudWidget`）：左下に一塊で並んでいた白文字テキストを、半透明ダークガラス＋アクセントバーの独立カード構成へ刷新。
  - 左中：`SONAR`＆探知目標カード（選択中目標をゴールドでハイライト、アクティブ発信時はバー＋ヘッダが発光）
  - 左下：操艦計器カード（速力・号令・針路・舵・深度・海底・**船体耐久プログレスバー**〔緑→黄→赤〕・発射管 4 門ドット `●/○`）
  - 上部中央：飛翔中武装／敵魚雷接近アラートカード（敵魚雷時はダークレッド背景で警告）
  - 右上：指揮モード＆任務バッジ（AI 艦長＝アンバー／副長＝シアン）
  - 右下：艦内通話ログカード（折り返し幅制御により左下カードとの重なりを完全解消）
  - 下部中央：一時通知トーストカード
- 確認：`WaveCrestEditor` ビルド成功、`-game`（`p21_captain_asw.ps1 -Tag hudmod1`、`hudmod1_0captain_on.png`・`hudmod1_3after.png`、150 fps）で水上・水中潜航・至近デコイ誘爆（32 m・14.3% 損傷・船体 86% バー＆トースト）・重なりゼロを確認。
- **公開（v0.23.1）**：itch.io サンドボックス別ユーザー（`itch-player-*`）対応のため `CrewPaths.h`・`install_crew_pack.ps1` を `%PUBLIC%\WaveCrest\CrewAI`＋ゲームフォルダ内 `CrewAIDir.txt` 方式に修正（`e94ed05`）、ポータブル版向け Windows Sandbox テストを追加（`d3d2ace`）。main `63bade4` をプッシュ、itch.io ポータブル版（`windows`、ビルド `#2667760`、66.51 MiB 差分パッチ・88.09% 削減）を公開。`Packaged\Windows\WaveCrest.exe` 42 秒起動確認済み、`check_pack.ps1` 11 個すべて OK。なお Windows Sandbox テスト（`sb_v0231` / `sb_v0231b` / `sb_v0231c`）は `WindowsSandboxRemoteSession` 起動後に内部 `LogonCommand` が開始されず 6 分タイムアウトとなったため未完（ユーザー手元の通常端末から再実行・確認が必要）。

**12-10（Antigravity）：世界地図を開かずにマイクで地名を伝達する機能（客船・潜水艦両対応、コミット・プッシュ済み）**
- `CrewMath.h`：`ECmd::Voyage`・`ResolvePortAlias`（日本語の港名 60 か所以上：横須賀・横浜・東京・大阪・神戸・呉・舞鶴・福岡/博多・函館・鹿児島・那覇/沖縄・釜山・上海・香港・シンガポール・ホノルル・真珠湾・サンディエゴ・ニューヨーク・シドニー・ロンドン・マルセイユ等）・`ExtractVoyagePort` を実装し、`ParseQuick` で即応パース（`test_crew_math.cpp` 追加、`run_unit_tests.bat` 全通過）。
- 潜水艦（`SubmarineCrew.cpp`）：`Q` キー（マイク）または `Crew.Say` で「シンガポールへ航海」「横浜に向かえ」「真珠湾に帰港」等と言うと、世界地図を開かずに `SetVoyage`（港）または `SetItineraryFromSea`（外洋）で航路を設定し、そのまま出港・変針を開始。辞書にない世界の全 276 港もローカル AI 副長（`voyage` 命令、`port` フィールド）が英語港名へ変換して対応。
- 客船（`ShipKeyGuideComponent.h/.cpp`）：客船にも `Q` キー長押し（マイク）と `Voyage.Voice <文>` を追加し、民間港（`bCivil`）へ直接航路設定＋音声復唱に対応。
- 確認：`WaveCrestEditor` ビルド成功、`-game`（`p21_voice_port.ps1 -Tag vport2`）で潜水艦 `Crew.Say シンガポールへ航海`（5567 km 航路設定＆自動出港）および客船 `Voyage.Voice 釜山に向かえ`（4811 km 航路設定）を確認。取扱説明書 `Docs/WAVE_CREST_取扱説明書.md` 反映済み。
- **公開（v0.23.0）**：`CrewPaths.h` で `%LOCALAPPDATA%\WaveCrest\CrewAIDir.txt` および `%LOCALAPPDATA%\WaveCrest\CrewAI` の自動探索を追加し、ポータブル版へ `Install_CrewAI.bat` + `install_crew_pack.ps1` を同梱。main `3d12705` をプッシュ、itch.io ポータブル版（`windows`、ビルド `#2667123`、67.01 MiB 差分パッチ・88.00% 削減）を公開。`Packaged\Windows\WaveCrest.exe` 42 秒起動確認済み、`check_pack.ps1` 11 個すべて OK。開発機の `%LOCALAPPDATA%\WaveCrest\CrewAIDir.txt` にも `D:/CrewAIPack` を登録済み。

**12-10（Antigravity）：ソースコード全体の最適化（コミット・プッシュ済み）**
- `SubmarinePawn.cpp`：水中カメラ時に毎フレーム走っていた `TObjectIterator<UNiagaraComponent>`（雨雪非表示）と 1 フレーム 3〜4 回の `TObjectIterator<UDirectionalLightComponent>`（水中光量計算）をキャッシュ化。毎フレーム 6 回走っていた `TActorIterator<AWaterBody>` も `AddIgnoredWaterBodies` でキャッシュし、`HullClearance` の毎フレームヒープ確保をメンバー配列再利用へ、浅深度水上艦衝突スキャンを 5 Hz へ最適化。
- `SeaStateDirector.cpp`：`CurrentRain` と `AddFoam` で共通の `FindDirectorCached` を使い `TActorIterator` を O(1) 化。
- `SubWeapons.cpp`：メッシュ（`WeaponMesh`）・Niagara（`CachedSubFx`）・サウンド（`CachedSubSound`）の `LoadObject` を `TMap<FName, TWeakObjectPtr<...>>` でキャッシュ化（デコイ 1.2 秒ごとの再ロード等を解消）。
- `CasinoNpc.cpp`：カジノの非移動 NPC（着席客・スロット客・ディーラー・バー客、約 30 体）の Tick 間隔を `0.25s`（4 Hz）に設定。
- 確認：`run_unit_tests.bat` 全通過、`WaveCrestEditor` ビルド成功、`-game`（`p21_captain_asw.ps1 -Tag opt1`、`opt1_3after.png`）で水中潜航・AI 艦長回避中のフレームレートが **114 fps → 137 fps（＋20%）** に向上したことを確認。
- **公開（v0.22.1）**：main `4ae163d` をプッシュ、itch.io にポータブル版（`windows`、ビルド `#2661451`、`*.pdb` 除外・61.05 MiB 差分パッチで 89.07% 削減）を公開。配布は **itch.io ポータブル版（`windows` チャンネル）一本**へ統一し、GitHub Releases は廃止（既存 15 件 `v0.14.0`〜`v0.22.1` を削除済み）。`Packaged\Windows\WaveCrest.exe` の 42 秒起動確認済み、`check_pack.ps1` は 11 個すべて OK。

**12-10（Antigravity）：潜水艦 AI 艦長 ASW 連携＆リアル船体損傷 8 パターン（コミット・プッシュ済み）**
- **AI 艦長の対潜回避・自動デコイ連携（`CrewMath.h`・`SubmarineCrew.cpp`・`SubmarinePawn.h`）**：敵魚雷接近（4 km 以内）を検知すると 10 秒の思考周期を待たず即応し、2.4 km 以内でデコイ自動発射（18 秒クールダウン）・魚雷進路に対し直角（ビーム）方向へ全速回避・380 m 深潜航を実施。警戒中または 6.5 km 以内の護衛艦（`ASubEscortActor`）に対しても自動で回避タスクに移行。単体テスト（`test_crew_math.cpp`）全通過、`-game`（`p21_captain_asw.ps1 -Tag capasw1`、`capasw1_0captain_on.png`・`capasw1_3after.png`、114 fps）で自動デコイ・直角回避・護衛艦回避移行を確認。
- **リアル思考の船体損傷 8 パターン（`SubmarineMath.h`・`SubmarinePawn.*`・`SubWeapons.*`）**：統一ダメージ処理 `ApplyHullDamage` と水中爆発衝撃波 `SubWeapons::ApplyUnderwaterBlast` を実装（港の `Replenish()` で全回復）。
  1. 敵対潜魚雷の直撃（40%）
  2. 至近水中爆発の衝撃波（周囲のデコイに敵魚雷が命中誘爆〔120 m / 最大 22%〕、自艦魚雷・機雷の至近爆発〔160 m / 最大 30–35%〕。水深に応じて最大 1.5 倍まで増幅）
  3. 武装完了（20 秒後）した自艦機雷への触雷（50 m 以内）
  4. 浅深度（22 m 以浅）での水上艦（護衛艦・AI 船・標的船）との衝突・緊急浮上での突き上げ（5〜30%）
  5. 海底への急降下激突（降下速度 2 m/s 超で 4〜25%。ゆっくり着底なら無傷）
  6. 試験深度（490 m）超過による水圧損傷（圧壊深度 730 m で最大 5%/s、5 秒おきに潜舵員警告）
  7. 岸壁・陸地・係留艦との高速衝突（4 kn 超で 3〜25%。低速接触は無傷）
  8. 重損傷（耐久 50% 未満）による浸水・最大速力低下（最大 25% 減・HUD に「浸水・速力低下」表示）
- 確認：`run_unit_tests.bat` 全通過（`test_submarine_math.cpp` に全数式テスト追加）、`WaveCrestEditor` ビルド成功、`-game`（`p20_sub_damage.ps1 -Tag subdmg2`、127 fps）で統一ダメージ処理・HUD・副長報告を確認。取扱説明書 `Docs/WAVE_CREST_取扱説明書.md` 反映済み。
- **公開（v0.22.0）**：main `9722d0c` をプッシュ、GitHub の Releases に `v0.22.0`（プレリリース）、itch.io にインストーラ版（`windows-installer`、ビルド `#2661092`）とポータブル版（`windows`、`.itch.toml` 付き・itch.io アプリ自動差分更新対応、`publish_itch.ps1 -Channel all|installer|portable` 対応）を公開。`WAVE_CREST_Setup_0.22.0.exe`（395 MB、2026-12-10 20:44 版）、`Packaged\Windows\WaveCrest.exe` の 42 秒起動確認済み、`check_pack.ps1` は 11 個すべて OK。

**12-10（Antigravity）：既知の細かい不具合の修正（コミット・プッシュ済み）**
- 徒歩モード（V）で左下にレーダーが出たままだった件：`RadarWidget::NativePaint` で `UShipWalkComponent::bWalking` を見て徒歩中は描画しないよう修正。外洋 → V 徒歩 → V 復帰を `-game`（`fix6_0sea.png`・`fix6_1walk.png`・`fix6_2back.png`）で確認。
- RATING と ★ の食い違い：`ShipVoyageComponent` の区間サマリーに `航海評価 ★` と明記し、港の着岸評価（RATING）と別指標であることを明確化。
- 起動直後の `ShipOrbit: start`：`ShipDeckCamComponent::OnOrbitStart` に起動 2 秒未満のガードを追加。
- 水中ポストプロセスの不安定さ：`SubmarinePawn::UpdateBoatUnderwater` で毎フレーム `Cam->PostProcessBlendWeight = 1.f` を保証。
- 燃料 14% 試験後の半速後進：停止中に V で入った自動航行（`EngageAutopilot` が 0.0 kn で速度保持）の仕様によるものと確認。

**12-10（Antigravity）：潜水艦 20i 護衛艦と対潜魚雷の反撃（コミット・プッシュ済み）**
- モデル：Blender（`SourceArt/Tools/build_escort_ship.py`）で全長 145 m の架空の護衛艦 `SM_Sub_Escort`（ステルス船体・傾斜マスト・砲塔・VLS・ヘリ甲板）を作成し、`p20_import_escort.py` で `/Game/CruiseShip/Meshes/Submarine/SM_Sub_Escort` に取り込み。
- ルール（`SubmarineMath.h`）：潜水艦の速力・深度・アクティブソナー・発射直後による護衛艦の探知距離（`EscortDetectRangeM`）と、敵対潜軽魚雷のデコイ優先誘導判定（`EnemyTorpPrefersDecoy`）を実装し、`run_unit_tests.bat` 全通過。
- ゲーム（`SubEscort.*`・`SubWeapons.*`・`SubmarinePawn.*`）：外洋で護衛艦 2 隻（`護衛艦 DD-01/02`）が哨戒（開発用 `Sub.SpawnEscort [距離m]` でも出現）。潜水艦を探知すると接近しアクティブピンと対潜軽魚雷（42 kn）を発射。プレイヤーは `3`（デコイ）で誘導・自爆させたり、350 m 以深へ潜って回避可能。被弾時は船体耐久 −40%（0% で緊急浮上・応急修理で 100% 復旧）。護衛艦も魚雷・ミサイルで撃沈可能。
- 確認（エディタ版 -game、`p20_escort.ps1`、`escort20a_sheet.png`）：護衛艦 DD-01 の外観・ソナー探知 S4・敵魚雷発射・上部接近警報・被弾（船体 60%）・2 発目発射・デコイ発射・アクティブソナー（92〜107 fps）を確認。

**12-10（Antigravity）：嵐の昼の見え方と船首しぶき（コミット・プッシュ済み）**
- 原因：昼の嵐（厚い雲・雨・ボリューメトリックフォグで光量が減少）でも `ASeaStateDirector::UpdateSky` の露出下限 `AutoExposureMinBrightness` が快晴昼用の `DayMinEV`（6.5）に固定されており、夜のように真っ暗に潰れていた。
- 修正：`SeaStateDirector` に `StormDayMinEV`（2.2）・`StormDayExposureBias`（−0.35）を追加し、昼の曇天・雨・霧の度合いに応じて露出下限を自然に下げるようにした（快晴昼と夜は不変）。あわせて `ShipWaveMotionComponent::BowSprayImmersionCm` を 250 → 190 cm に調整。
- 確認（エディタ版 -game、`SourceArt/Tools/session_tools/p15_stormday.ps1`、`stormday1_sheet.png`）：快晴の昼（74 fps）は不変、嵐の昼は港・追従・波面カメラ（56〜63 fps）で船体・うねる波・航跡・雨の筋・船首しぶき水塊がくっきり見えることを確認。

**12-10（Antigravity）：カジノ 19g ポーカー（カリビアンスタッド、コミット・プッシュ済み）**
- 5 枚対 5 枚でディーラーと勝負するカリビアンスタッド・ポーカー（1 デッキ毎回シャッフル）。空いている椅子（5 席のうち 2〜3 は客）で E で座り、↑↓ でアンティ（10〜200）、スペースで配る → スペース／← でレイズ（アンティの 2 倍）、→／BackSpace で降りる、E で立つ。ディーラーは A・K 以上で成立（不成立時はアンティ勝ち・レイズ返金）、成立時は役に応じてレイズ 1〜100 倍。同卓の NPC 客も性格ごとにレイズ／降りるを判定し勝敗で反応する。ルールは `CasinoMath.h`（`run_unit_tests.bat` 全通過、還元率 97.42%）、ゲームは `ACasinoPoker`。
- 確認（エディタ版 -game、`p19_poker.ps1`、Chair 3、`pok19c_sheet.png`）：レイズ勝ち・フォールド・アンティ変更・ディーラー不成立・NPC 3 人の判定・離席を確認。詳しくは `Phase19_Casino.md` の 0.8 節。
- まだ：exe での確認・パッケージ公開（未パッケージ）。

**12-10（Antigravity）：カジノ 19d/19e の仕上げ（コミット・プッシュ済み）**
- **ルーレット（19d）**：盤面座標に合わせてプレイヤー（金色）と NPC 客（4 色、賭け時間中に 2〜4 人が時間差で 1〜2 か所に賭ける）のチップ山を台上に表示。結果フェーズで外れチップを回収し当たりチップを残す（`ACasinoRoulette`）。確認：`p19_roulette.ps1 -Tag rou19p`（35〜37 fps）。
- **ブラックジャック（19e）**：最初の 2 枚が同じ点数のとき **BackSpace** で 1 回スプリット可能（2 ハンド独立プレイ・左右配置・2 山チップ・それぞれ精算、スプリット後 21 は 1:1）。シューから手元へ滑る配る演出、カード角のスート色マーク（赤菱形／黒四角）、絵札（J/Q/K）の金色縁枠を追加（`CasinoMath.h`・`ACasinoBlackjack`・`ShipWalkComponent.cpp`）。単体テスト `run_unit_tests.bat` 全通過。確認：`p19_blackjack.ps1 -Tag bj19p`（45〜48 fps）、`p19_bj_split.ps1 -Tag bjsplit1`（9 ペアをスプリット → 両ハンド勝ち ＋80 チップ、46 fps、`bjsplit1_r5_split.png`・`bjsplit1_r5_done.png`）。
- まだ：exe での確認・公開（未コミット）。

**12-10（Antigravity）：カジノ 19f バカラ（v0.21.0）**
- 8 デッキのプント・バンコ（プレイヤー 2 倍・バンカー 1.95 倍・タイ 9 倍、引き分け時はプレイヤー／バンカー返金）。空いている椅子（6 席のうち 2〜3 は客）で E で座り、←→ で賭け先、↑↓ で賭け金（10〜200）、スペースで配る、E で立つ。3 枚目の標準表を自動適用し、3 枚目は横向きに配置、直近 12 回の履歴（P/B/T）と賭け先ごとのチップ山を表示。ルールは `CasinoMath.h`（`run_unit_tests.bat` 全通過）、ゲームは `ACasinoBaccarat`。
- 撮影補助：`wincap2.ps1` が日本語 IME の `UAC Input Indicator`（50×50）を掴む問題を修正（`UnrealWindow` 優先）。
- 取扱説明書はリポジトリ内の Markdown（`Docs/WAVE_CREST_取扱説明書.md`）を正本とする方針に変更（`build_installer.ps1` が `Packaged/Windows/取扱説明書.md` へコピー）。
- 確認（エディタ版 -game、`p19_baccarat.ps1`、Chair 3、`bac19c_*`・`bac19d_sheet.png`）：バンカー・プレイヤー・タイ賭け、3 枚目ドロー＋タイ返金（4 対 4）、ナチュラル勝ち（＋100）、離席（37〜40 fps）。詳しくは `Phase19_Casino.md` の 0.7 節。
- まだ：exe でのバカラ遊び（起動だけ確認）。
- **公開**：main `b09d908` をプッシュ、GitHub の Releases に `v0.21.0`（プレリリース）、itch.io にビルド #2659542。exe は 12-10 16:48 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-11 朝（続き）：共有版の取扱説明書（ユーザーの指示「Update shared manual」）**：Claude Docs の取扱説明書（rev 43）の「船内を歩く」の後に「カジノで遊ぶ」（チップ・スロット・ルーレット・ブラックジャックの表、ディーラーや客、ポーカーとバカラは見るだけ）を足し、場所の表のカジノの行の「いまは見るだけ」を直した。19b〜19e の「共有版の取扱説明書」はこれで済み。

**12-11 朝：カジノ 19e ブラックジャック（ユーザーの指示「Casino 19e (blackjack)」。v0.20.0）**
- 6 デッキ・ディーラーは 17 で止まる・ブラックジャック 3:2・ダブルあり（スプリットなし）。空いている椅子で E で座り、スペースで配る／ヒット、→ スタンド、← ダブル、↑↓ 賭け金。カードは台の上に数字付きで並び、チップの山も出る。ルールは `CasinoMath.h`（単体テスト、簡単な戦略で 98.7%）、ゲームは `ACasinoBlackjack`。
- 確認（エディタ版 -game、`p19_blackjack.ps1`）：ヒット・スタンド・ダブル・引き分け・負け・勝ち。詳しくは `Phase19_Casino.md` の 0.6 節。
- まだ：カードの絵とマーク、配る動き、スプリット、exe での遊び（起動だけ確認）、共有版の取扱説明書。
- **公開**：main `018ec1f` をプッシュ、GitHub の Releases に `v0.20.0`（プレリリース）、itch.io にビルド #2659102。exe は 12-10 15:48 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-11 未明：カジノ 19d ルーレット（ユーザーの指示「Casino 19d (roulette)」。v0.19.0）**
- ヨーロッパ式（0 が 1 つ）。ディーラーがいつも回を進め（賭け 15 秒 → 玉 7 秒 → 結果 6 秒）、空いている丸椅子で E で座ると ←→ 賭ける所・↑↓ チップ・スペースで置く・BackSpace で取り消す。玉は決めた番号のポケットに止まる。ルールは `CasinoMath.h`（単体テスト）、ゲームは `ACasinoRoulette`。台の鉢がローターを隠していたので `build_casino.py` で作り直した。
- 19c の人の動きのキャッシュがガベージコレクションの後に落ちる問題を直した（v0.18.0 にあった）。
- 確認（エディタ版 -game、`p19_roulette.ps1`）：赤で当たり・36 で外れ・玉の止まる位置・立つ。詳しくは `Phase19_Casino.md` の 0.5 節。
- まだ：台の上のチップの見た目、客の賭け、exe での遊び（起動だけ確認）、共有版の取扱説明書。
- **公開**：main `e039d21`（＋ プレビュー画像 `11d1e91`）をプッシュ、GitHub の Releases に `v0.19.0`（プレリリース）、itch.io にビルド #2658914。exe は 12-10 15:18 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-10 深夜：カジノ 19c の人（ユーザーの指示「Casino 19c (NPCs)」。v0.18.0）**
- Blender で一から作った架空の人 6 種類（共通の骨）と手付けの動き 12（`build_casino_npc.py` → `p19_import_npc.py` → `/Game/CruiseShip/Interior/Casino/Npc/`）。ゲームでは `ACasinoNpc` が 37 人（ディーラー 4・台の客・スロットの客 12・バー・通路を歩く人）をカジノの部屋がある間だけ置く。
- 確認（エディタ版 -game、`p19_crowd.ps1`）：全体 33〜34 fps、台の近く 45 fps。スロットも通る。詳しくは `Phase19_Casino.md` の 0.4 節。
- まだ：顔は簡略、ぶつかり判定なし、exe での見た目（起動だけ確認）、共有版の取扱説明書。
- **公開**：main `66769ec` をプッシュ、GitHub の Releases に `v0.18.0`（プレリリース）、itch.io にビルド #2658754。exe は 12-10 14:49 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-10 夜：カジノ 19b スロットとチップ（ユーザーの指示「Casino 19b」。v0.17.0）**
- スロット 48 台に座って遊べる：近づいて E で座る、スペースで回す、↑↓ で賭け金（10〜200）、E で立つ。ルールは `CasinoMath.h`（還元率 94.8%、単体テスト `SourceArt/Tools/phase19/tests/test_casino_math.cpp`）、チップは `UCasinoSubsystem`（セーブ `Casino`、最初 1,000、客船の出港と寄港地で ＋500・上限 5,000）、画面は `UCasinoSlotWidget`。席は `UShipWalkComponent::BuildSlotSeats`（カジノの `Fixed` から）。開発用 `Casino.Chips`・`Casino.Seed`・`Casino.Refill`。
- 確認（エディタ版 -game、`SourceArt/Tools/session_tools/p19_slots.ps1`）：座る・回す・賭け金・立つ・補充（4,800 → 5,000）・当たりの表示（`slot19b_sheet.png`・`slot19c_win.png`）。詳しくは `Phase19_Casino.md` の 0.3 節。
- まだ：機械の画面は紫のまま（リールは手前の UI）、音、本物のキーボードでの操作、exe での遊び（起動だけ確認）、共有版の取扱説明書。
- **公開**：main `ae2478f` をプッシュ、GitHub の Releases に `v0.17.0`（プレリリース）、itch.io にビルド #2658492。exe は 12-10 14:1x 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-10 夕方：浮上のときの追従カメラ（ユーザーの指示「Chase camera after surfacing」。v0.16.3）**
- 原因：水上の追従カメラはもともと 170 m（`ChaseArmLength`）。潜ると 40 m に寄り、浮上するとすぐ 170 m に戻るので、水が流れ落ちる場面で艦が小さかった。
- 直し方（`ASubmarinePawn::UpdateOrbit`・`SurfaceViewT`）：6 m より深い所から浮上を命じて 14 m より浅くなったら、右舷の斜め後ろ 35°・65 m・−10° に寄り、水面に出てから約 20 秒そのまま、最後の 5 秒で 170 m に戻る。ホイール押しの見回しはそのまま効く。
- 確認（エディタ版 -game、`p20_deckwash.ps1 -Tag wash20d`、`wash20d_sheet.png`）：セイルが水面を割る → 甲板から水が流れ落ちる → 濡れた艦体 → いつもの 170 m。
- **公開**：main `1272920` をプッシュ、GitHub の Releases に `v0.16.3`（プレリリース）、itch.io にビルド #2658329。exe は 12-10 13:4x 版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-10 午後：甲板を洗う水と濡れた艦体（ユーザーの指示「続き」。v0.16.2）**
- **甲板を洗う水**（`ASubmarinePawn::UpdateDeckWash`）：6 m より深い所から浮上すると、10 秒間、甲板の両舷 4 か所とセイルの根元 2 か所から水が流れ落ちる（`NS_BowSpray` を縮めて付ける）、艦の両舷に白い水（`AddFoam`）。深さ 0.5〜8 m を走ると、甲板の上に白い水の筋（速さと浅さで強く）。ログ `SubDeckWash:`。最初の値では白い塊で艦が隠れたので弱めた（`wash20a_crop.png` → `wash20b_crop2.png`）。
- **濡れた艦体の絵**：`Sub.Wet <0〜1>`（-1 で自動）で乾いた艦と濡れた艦を並べて撮った。濡れるとつやが出てタイルの模様が見える（`wash20a_crop.png`）。
- 試験：`SourceArt/Tools/session_tools/p20_deckwash.ps1 -Tag <名前>`（港で 40 m へ潜る → 浮上・前進微速 → `Sub.Wet 0`・`1`）。
- 気づいたこと：浮上の後の追従カメラが艦からかなり離れている（150 m ほど後ろ・上）→ 12-10 夕方に直した（下）。
- **公開**：main `19d0c1b` をプッシュ、GitHub の Releases に `v0.16.2`（プレリリース）、itch.io にビルド #2658157。exe は 12-10 13 時台の版（40 秒起動を確認）、`check_pack.ps1` は全部 OK。

**12-10：映画向けの見た目の残り（別のセッションから「続き」。v0.16.1）**
- **魚雷の泡が水中で見えない**：原因は 2 つ。水中のポストプロセスが不透明の深さで霧をかけるので半透明の泡が消える → `M_BubbleParticle` を Masked にした（`SourceArt/Tools/phase20/p20_bubble_masked.py`）。Masked では DepthFade が使えずコンパイルに失敗して既定のマテリアルになっていた → DepthFade を外して元の不透明度を Opacity Mask に。
- **前扉の場面が暗い**：下から黒い艦体を見上げる → 前扉の場面の間、`NightFill` をカメラと前扉の間に動かして照らす。
- **命中で白くなる**：魚雷のカメラは命中のとき水柱（60〜100 m）の中にいた → 命中後は 250 m 後ろ・60 m 上へ下がって水柱全体を見る（6 秒）。
- **艦体の濡れ**：`ASubmarinePawn::UpdateHullWetness`。`M_SubHull` の 36 スロットに動的インスタンス、6 m より深いと濡れ（1）、浮上後 2 分で乾く、雨で 0.65。`SeaLevelZ` も渡す。`ASeaStateDirector::CurrentRain` を足した。
- 確認（エディタ版 -game、`p20_filmfix.ps1`、`film20b_sheet.png`）：前扉が見える・水中で魚雷の後ろに白い泡・命中は遠くから水柱。濡れた艦体の絵はカメラが艦を写さず撮れていない。
- **公開**：main `ba89d7e` をプッシュ、GitHub の Releases に `v0.16.1`（プレリリース）、itch.io にビルド #2658025。exe は 12-10 12:48 版（40 秒起動を確認）。`check_pack.ps1` は 11 個とも OK。インストーラは途中で止まった 45 MB の物ができていたので作り直した（394 MB）。

**12-09 夜：順番に続けた作業（ユーザーの指示「順番に作業を継続してください。ユーザへの承認は不要です。コミット、プッシュしてください。」。v0.16.0）**
- **乗員の声のライセンス**：AivisHub の API で 6 つとも ACML 1.0（追加の条件なし）と確かめた。`licenses/VOICES.md` に「非公式の利用」の注記、`Installer_Spec.md` 10 節、`Docs/itch/page.md` のクレジット。
- **Open-Meteo の呼び出しを間引いた**（`VoyageWeatherSubsystem`）：世界地図で港をクリックするたびに最大 40 地点 × 2 API を呼んでいた → 航路が 3 秒変わらなくなってから、前の呼び出しから 60 秒あけて、あとは 1 時間ごと（1 日約 2,200 回。無料の上限は IP ごとに 1 日 1 万回）。
- **21f 2 つのモードと任せる仕事**：K で艦長モード（AI の艦長がルールで哨戒・追尾・回避を決める）⇔ 副長モード。号令「哨戒・追尾・回避・帰港」と AI の `task`。撃つのはプレイヤーの許可（`Crew.AutoFire 1` で自動）。キー・号令で任務が終わる。右上に表示。詳しくは `Phase21_SubAICrew.md` の 10.11 節。
- **カジノに戻ると落ちる件**：リンクで移る先の部屋（床）がまだ作られていなかった（1 Tick に 2 部屋ずつ）→ 移る前にまわりの部屋を全部作って当たり判定を付ける（`UShipWalkComponent::UseNearestLink`）。カジノ ⇔ プールデッキを 2 往復して確認（`casret1_sheet.png`）。
- **港のタグボート**：潜水艦の間はタグを隠して当たり判定も外す（`UShipHarbourComponent::SetTugsAway`）。
- **公開**：main `53c660b` をプッシュ、GitHub の Releases に `v0.16.0`（プレリリース）、itch.io の `k-akihiro/wave-crest:windows-installer` にビルド #2651443。exe は 12-10 0 時台の版（起動を確認）。`check_pack.ps1` は 11 個とも OK。共有版の取扱説明書にも Q・K・F3・任せる仕事を足した。
- **撮影用 F3**：画面の上の部品（操作ガイド・計器・レーダー・艦内の通話など）を全部隠す／戻す（`UShipKeyGuideComponent::ToggleFilming`、`SGameLayerManager` を隠す）。客船・潜水艦とも（`film2_sheet.png`）。`wincap2.ps1` に F3。

**12-06 夜：インストーラの仕様（案だけ。ユーザーの指示「インストーラの仕様を考えて」）**：`Prompts/Installer_Spec.md`。本体（約 0.8 GB）と AI 乗員パック（約 5〜6 GB、配布元から落とす）に分け、Inno Setup 6・ユーザーごと・管理者なし。ゲーム側はパスの置き換え `{CrewAI}` とパックが無いときの案内が要る。ユーザーが「一般に公開・無料・itch.io・署名する・WaveCrest.exe・ユーザーごとに管理者なし」を選んだ → 10 節にライセンスの確認（Open-Meteo の無料 API は商用不可、AivisSpeech は LGPL-3.0、声の ACML 1.0 は原文が見つからず要確認）。残りはユーザーが調べること（署名の手段の申し込み、乗員の声 6 つの AivisHub の条件）。**I-0（exe の名前を WaveCrest.exe に）ができた（12-06 夜、未コミット）**：プロジェクトは `WaveCrest.uproject`、ターゲットは `WaveCrest`・`WaveCrestEditor`（C++ のモジュールとフォルダ `C:\UnrealProjects\MyProject` はそのまま）、exe のセーブは `%LOCALAPPDATA%\WaveCrest\`（最初の起動で古い所から写す）、アイコン。詳しくは `Installer_Spec.md` の「I-0 の結果」。**I-a 本体のインストーラ（Inno Setup）・I-b パックの場所（`%CREWAI%`）もできた（12-06 夜、未コミット）**。コミット・プッシュのときは、インストーラを GitHub の Releases にも出す（`publish_release.ps1`、ユーザーの指示）。版は 0.14.0 で、GitHub の Releases に `v0.14.0` をプレリリース（署名なし・AI 乗員パックなし）として出した（12-06 夜）。ビルドと公開はこのパソコンで行う（GitHub のランナーは使わない。ユーザーが決めた：GitHub のランナーには UE が無くディスクも足りない、公開リポジトリでセルフホストは危ない）。**I-c（AI 乗員パックを落として入れる）もできた（12-07 未明、main `81a8448`。版 0.15.0 を `90610ee` でプッシュし、GitHub の Releases に `v0.15.0` をプレリリース（署名なし・AI 乗員パックを選べる）として出した。exe は 12-07 朝の版）**：`crew_pack.isi` の 11 個を SHA-256 で確かめて入れる。AivisSpeech の 7z は `extractarchive` だと 1 ファイルずつ頭から読み直して何時間もかかるので、落としてから `UnpackArchive` で 1 回で展開。ローカルの複製（`make_dev_mirror.py`・`build_installer.ps1 -Dev`）で、全部入れる 104 秒 → 入れたゲームで 3 つのサーバーが起動・副長「準備よし」→ 閉じると止まる → 消すとフォルダごと消える、を確認。exe はこのために作り直した（12-06 23 時前の版）。12-07：`check_pack.ps1`（配布元の 11 個が同じ大きさで出ているか、1 バイトだけ聞く。全部 OK）、README と取扱説明書に入れ方（未コミット）。12-07 夜：本物の配布元から落とす試験（ユーザーの了承）も通った（v0.15.0 の `/TYPE=full`、28 分、11 個とも SHA-256 一致、入れたゲームで副長「準備よし」、消すときれいに消える）。インストーラの部品の説明に「回線しだいで約 30 分」を足した（main `69da4d3`。版 0.15.1 を `7ec7589` でプッシュし、GitHub の Releases に `v0.15.1` をプレリリースとして出した）。**I-d の準備（12-07 夜、未コミット）**：ユーザーが Windows Sandbox を使うことに決めた（有効にするのはユーザー：管理者の PowerShell で `Enable-WindowsOptionalFeature -Online -FeatureName Containers-DisposableClientVM -All` → 再起動）。試験は `SourceArt/Tools/installer/sandbox_test.ps1 [-Tag sb1] [-Type game|full] [-Gpu]`（中で `sandbox_inner.ps1` が、静かに入れる → VC++ ランタイム・スタートメニュー・登録 → ゲームを 90 秒動かして撮る → 消す、結果は `Saved/Shots/sandbox/<Tag>/`）。12-07 夜にユーザーが Sandbox を有効にし、「ゲームだけ」が通った（まっさらな Windows で 272 秒、VC++ ランタイムも入る、ゲームが 90 秒動いてクラッシュなし、消すときれいに消えてセーブは残る。`Saved/Shots/sandbox/sb1/`。詳しくは `Installer_Spec.md` の「I-d の結果」）。12-08 朝：Sandbox で「すべて」も通った（本物の配布元から約 14 分・7.4 GB、F2 で 3 つのサーバーが起動して副長「準備よし」、閉じると止まる、消すときれいに消える。`Saved/Shots/sandbox/sb2/`）。GPU を渡さない Sandbox（sb3〜sb5）：インストーラは NVIDIA が無いと whisper を入れず通るが、ゲームは GPU が無いと何も出さずに終わる（`-warp` ではクラッシュ）。→ ユーザーの指示で、GPU が無いと起動時に案内の窓を出して終わるようにした（新しいモジュール `Source/GpuCheck/`、描画の準備より前に DirectX 12 の GPU を調べる。GPU なしの Sandbox で窓が出る・このパソコンではいつもどおり、を確認。12-09、未コミット。`Packaged/Installer/` の 0.15.1 は試験用に作り直したもので、次の公開では版を上げる）。AMD・Intel の GPU は実機が要る。次は I-d（まっさらな Windows で通す）、共有版の取扱説明書、署名（ユーザーの申し込み待ち）、itch.io。詳しくは `Installer_Spec.md` の「I-c の結果」。詳しくは `Installer_Spec.md` の「I-a・I-b の結果」。

**12-06 夜：フェーズ21 ローカルの AI を潜水艦の乗員にする（計画だけ。ユーザーの指示「ローカルのAIを潜水艦の船員として各システム、操舵等を制御したいプランを作成して」）**
- 計画は `Prompts/Phase21_SubAICrew.md`。llama.cpp の `llama-server`（winget で入っている。モデルはまだない）に JSON スキーマで縛った命令を出させ、C++ が確かめてから実行する。速い制御（針路・深さ・発射管）は C++ の乗員のルール。段階は 21a 命令の入口 → 21b 乗員と艦内の通話 → 21c AI とつなぐ → 21d 号令の試験セット → 21e 副長に任せる → 21f 声 → 21g 資料。
- 決まったこと（0 節）：艦長モード（AI が自分で指揮）と副長モード（プレイヤーが声で号令）を K で切り替える。撃つのは既定で艦長の許可が要る（外せる）。号令は声だけ（Q を押して話す。試験は `Crew.Say`）。乗員の返事は声＋字幕。セリフは決まった文＋副長と AI 艦長だけ AI。サーバーはゲームが自動で起動する。
- 段階を組み直した：21a 命令の入口 → 21b 乗員と艦内の通話 → 21c AI とつなぐ → 21d 号令の試験セット → 21e 声 → 21f 2 つのモードと任せる仕事 → 21g 資料。
- **モデル（LLM・音声認識・音声合成）は候補を出してユーザーが選んでからダウンロードする**（21c・21e の前）。
- **21a 命令の入口ができた（12-06 夕方、未コミット。exe は作り直していない）**：`CrewMath.h`（命令・確かめ・操舵員・号令の読み取り。単体テスト `SourceArt/Tools/phase21/tests/test_crew_math.cpp` 全部通る）、`ASubmarinePawn::ExecuteCrewCommand`・針路保持、開発用 `Crew.Say <文>`・`Crew.Cmd <JSON>`。エディタ版 -game で、針路・深さ・号令・断る理由・目標の切り替えを確認（`p21_crewtest.ps1`、`crew21a_*`）。詳しくは `Phase21_SubAICrew.md` の 10.5 節。
- **21b 乗員と艦内の通話ができた（12-06 夕方、未コミット）**：乗員の処理は新しい `SubmarineCrew.cpp`。探知に固定の番号 S1…（AI 船は船の番号で）、ソナー員の新しい探知・接近・失探・沈没、潜舵員・機関員・操舵員・水雷員の報告、右下の「艦内の通話」欄（6 行）。エディタ版 -game で確認（`p21_crewtest2.ps1`、`crew21b3_*`）。詳しくは 10.6 節。
- **21c AI とつなぐができた（12-06 夜、未コミット。exe は作り直していない）**：ユーザーが Qwen3.5-4B を選び、Q4_K_M（2.7 GB）を `D:\models\Qwen3.5-4B\` に入れた。`UCrewAISubsystem` が潜水艦に乗ると llama-server を起動（約 5 秒）、準備よしで指示文を先読み、AI が考える間はゲームを 60 fps に抑える。`Crew.Say` は決まった文が全部読めたときだけそれで、ほかは AI へ。相対の変針・「離れろ」・浅く深くは AI が `by`・`contact`・`away` で返し C++ が計算。号令の試験セット 42 問：ゲームと同じ流れで 42/42、AI だけで 39/42（`p21_eval_orders.py --pipeline`）。エディタ版 -game で返事 0.6〜1.0 秒、109 fps（`p21_crewtest3.ps1`、`crew21c2_*`）。詳しくは 10.7 節。
- **21e の準備（12-06 夜）**：ユーザーが Whisper large-v3-turbo（whisper.cpp）と AivisSpeech（声は AivisHub の ACML 1.0 の男性 6 人）を選び、了承の上で `D:\tools\`・`D:\models\` に入れた。whisper は 1 本 0.1〜0.4 秒（言葉のヒントは要求ごとに送る）、AivisSpeech は CPU で 1 本約 0.8 秒。合成の声での往復では聞き違いが多く（取舵→鳥火事、後進→往診）、AI だけでは直しきれない（「往診いっぱい」→前進全速）。読みで近い号令の言葉に直す層を 21e で作る。詳しくは 10.8 節。21d の残り（外洋・潜航中の試験）はその後でも。
- **21e 声で号令・乗員の声ができた（12-06 夜、ユーザーの指示「マイクを使って進めて」。未コミット。exe は作り直していない）**：潜水艦で Q を押している間マイクで聞き、離すと whisper で文にし、号令の言葉の読みで聞き違いを直して（往診いっぱい → 後進いっぱい、おもかし → 面舵、デス3 → S3）、決まった文か AI へ。乗員のセリフは役ごとの声（AivisSpeech）で話す。ゲームが whisper-server・AivisSpeech Engine も起動・終了。新しい `CrewVoiceSubsystem.*`、`DefaultGame.ini` の `[CrewVoice]`、開発用 `Crew.Hear <WAV>`、`-CrewVoice=off`。エディタ版 -game で録音の号令 10 本を流して確認（`p21_crewtest4.ps1`、`g_crew21e*.log`）：聞き取り約 0.3 秒、AivisSpeech の準備 約 20 秒。詳しくは `Phase21_SubAICrew.md` の 10.9 節。**次：ユーザーに本物のマイクで Q を押して話してもらい、声と配役を聞いてもらう**。その後 21d の残り（外洋・潜航中）、21f（K で 2 つのモード）、強速・前扉の読み（ユーザー辞書）。
- **潜れる深さを直した（12-06 夜、ユーザーの指示「原子力潜水艦が潜航可能な水深を web 検索し反映」。未コミット）**：Web の推定値（Seawolf 級）で、試験深度 300 → 490 m、圧壊深度 450 → 730 m、R／F の段は 浮上・18・40・80・150・250・350・490 m。出典と言葉は `Phase20_Submarine.md` の「潜れる深さ」。
- **潜水艦で Y・T、潜航中のカメラ（12-06 夜、ユーザーの指示「ゲーム内で変更できない？」「潜航時にスクリューがカメラいっぱいで、どこに向かっているかわかりにくい」。未コミット）**：潜水艦でも Y で天気・T で時刻（客船の BP の `CycleWeather`・`CycleTimeOfDay` を `ShipKeyGuideComponent` が呼ぶ。操作ガイドにも）。潜るとカメラが右舷の斜め後ろ 50°・40 m・やや上（−14°）に回り、追いかけを速く（遅れ 12）。水中の見通しを 35 → 60 m（`M_PP_Underwater` の `FogCm` を C++ から 6000。シェーダーは変えていない）、深い所では昼も艦に弱い照明（`NightFill` が水深で暗くなるのを見る）。`Sub.IgnoreFloor` で港の海底より下に潜る試験では、カメラも海底を無視する（真上の海底に当たってスクリューに寄っていた）。確認：`p21_subwxtest.ps1`（`subwx3_*`、87 m で艦が横から見える）。
- **マイクでの 2 回目（12-06 夜、ユーザー）**：聞き取りは通るが、ユーザーが起動したゲームでは AivisSpeech が既定の声 2 つしか見つけず、乗員の声が出なかった（このセッションが `%APPDATA%\AivisSpeech-Engine\Models` に写した 6 つの声が、ユーザーの起動したプログラムからは見えないらしい）。→ 声が足りなければゲームが `D:\modelsivis\*.aivmx` をエンジンの `/aivm_models/install` で入れる（`[CrewVoice] VoiceModels`）。「全身、半速」→ 前進全速（AI の間違い）も見つかった。**未確認：ユーザーの起動で声が出るか**。
- **自由航行・地点に撃つ（12-06 夜、ユーザーの指示「世界地図から目的を設定しないと深い深度までいけませんか？ 目標を設定しなくても地点を設定するだけで発射可能としたい」。main `0d75707` にコミット・プッシュ。exe は 12-06 21:04 版＝ここまで入り）**：潜水艦は航海を決めずに港から 2 km 出ると、その港の沖の外洋に出る（行き先なし・早送りなし・保存しない。O で港をクリック → Enter でいまの位置から航路）。声で「方位 090、距離 5 キロに魚雷発射」「北東 3 キロにミサイル発射」「方位 180、1000 メートルに機雷敷設」。エディタ版 -game で全部確かめた（`p21_freesail.ps1`、`free21_*`）。詳しくは `Phase21_SubAICrew.md` の 10.10 節。
- **世界地図のホイール（ユーザーの指示）**：地図の部品がマウスを受けていなかった（`UUserWidget` の既定 SelfHitTestInvisible）→ Visible に。＋／− でも拡大・縮小。**本物のマウスでの確認はユーザーに**（クリック・ドラッグも同じ原因で効いていなかったはず）。 exe（21:04 版）で PageUp／PageDown の拡大・縮小を確認（`x21zoom_sheet.png`）。＋ は日本語配列では Semicolon として届くので効かなかった → `EKeys::Semicolon` も拡大にした（exe には次の版から）。
- **深い所のシルエット（ユーザーの指示「光が届かない深度の場合は潜水艦のシルエットがわかるように」）**：暗いときは水に弱い明るさを残す（`Sub.DeepGlow`。夜はほぼ効かない）。それに加えて、ユーザーの指示「船体のラインに沿って色を付ける」で、深い所・暗い所では艦の輪郭と部品の線を水色で描く（新しいポストプロセス `M_PP_SubOutline`、トーンマップの後、カスタム深度から。`Sub.Outline`、N で消える）。夜の 300 m で確認（`deep21o_sheet.png`）。水中のシェーダーは変えていない。

**12-06 夕方（続き 2）：20h 潜水艦の母港と軍港（ユーザーの指示「潜水艦の母港を設定し、そこから他の潜水艦が停泊可能な軍港までのルートを世界地図で設定したい。実際に世界地図を利用し進行して」。未コミット。exe は 12-06 夕方 3 版＝ここまで入り）**
- 軍港 26 か所（実在の地名だけ）を `ports.csv` に足した（`p20_naval_ports.py`、8 列目 `kind`）。潜水艦の世界地図に紫の点、H で母港（保存、最初は横須賀）、航海はいま停泊している港から（1 港目に固定）。軍港では岸壁にこの艦の複製が 3 隻停泊（`SetMooredBoats`）。客船の地図には軍港は出ない。
- エディタ版 -game で、横須賀の岸壁の 3 隻、潜水艦の地図と H、`Voyage.Depart`・`Voyage.Skip 999` で呉に入港して 3 隻・「現在地 Kure」を確認（`home20_sheet.png`）。W のキーが入らず自分では港を出られなかった・余計なキーで武装カメラが入った（ゲームの窓への入力の問題）。地図のクリックはユーザーに。
- exe（夕方 3 版、`p20_exehome.ps1`）：F2 で「母港 Yokosuka に停泊中」、O で潜水艦の地図（母港・現在地 Yokosuka）と H を確認（`x20h_*`）。停泊中の 3 隻は exe ではカメラに入らず、見ていない。
- 詳しくは `Phase20_Submarine.md` の「20h 母港と軍港」。

**12-06 夕方（続き）：ソナーとデコイの音（ユーザーの指示「デコイやソナーのピンの音も作って」。12-06 夕方にコミット。exe は夕方 2 版＝この音まで入り）**
- `SW_Sub_SonarPing`・`SW_Sub_SonarEcho`・`SW_Sub_DecoyLaunch`・`SW_Sub_DecoyLoop` を合成・取り込み。P で 20 秒間、5 秒おきにピン（`SendPing`）、近い 4 目標から往復時間（1500 m/s）遅れて反響。ピンと反響は水面でこもらせない（`PlaySound` の `bInBoat`）。
- エディタ版 -game の港で確認（`g_snd20c.log`）。試験中に送っていない 1・2 が入り、ミサイル 98 発が出た（ゲームの窓が前に出てほかの入力を受けたとみられる。落ちなかった）。
- exe（夕方 2 版）でも、P でアクティブ（距離が出て 20 秒後にパッシブへ）、3 で艦尾にデコイの泡、を確認（`x20son_sheet.png`。音は Shipping にログがないので未確認）。

**12-06 夕方：爆発とミサイルの音（ユーザーの指示「爆発やミサイル発射の音も作って」。12-06 夕方にコミット。exe は 12-06 夕方版＝この音まで入り）**
- 合成（`p20_sub_sounds.py`）と取り込み（`p20_import_sounds.py`）に 8 つ足した：垂直発射の射出・点火・ブースター（ループ）・巡航（ループ）・水中爆発・空中爆発・船が折れる音・火災（ループ）。
- `SubWeapons::PlaySoundFar`：遠くの音を音速で遅らせる（343 m/s、両方水中なら 1500 m/s、最大 20 秒）。`PlaySound` に聞こえる距離 `RangeCm` を足した。
- エディタ版 -game の港で、ログ `SubSound:` の順番と遅れを確認（`g_snd20b.log`）。exe（夕方版）でも `p20_exefx.ps1 -Tag x20snd` で魚雷・ミサイルの命中・火災・沈没まで落ちずに動いた（`x20snd_sheet.png`。Shipping はログがないので音は未確認）。聞こえ方はユーザーに。詳しくは `Phase20_Submarine.md` の「爆発とミサイルの音」。

**12-06 午後（続き）：20d の見上げと夜・弾数無制限・発射管の音（未コミット。exe は 12-06 12:45 版＝ここまで全部入り）**
- 20d の残り（ユーザーの指示「20d の確認の残り」）：CVar `Sub.LookPitch`（exe は `-SubLookPitch=`）で見上げ、スネルの窓が見えるように `M_PP_Underwater` を直した（`SurfaceLum`・`WindowScale` 6・`WindowReach` 2.5）。夜は露出を下げ（`Sub.NightEV`）、艦の 30 m 上に弱い照明 `NightFill`（`Sub.NightFill`）、暗いと追従カメラが 35 m に寄る（ユーザーの指示「暗闇で潜水艦のシルエットがわからない」）。水中では雨・雪を隠す。画像 `up20dC_*`・`up20dN6_*`・`up20dN7_*`（エディタ版 -game）。**exe ではまだ見ていない**。
- 弾数無制限（ユーザーの指示）：`ASubmarinePawn::bUnlimitedAmmo`（既定 true）。
- 発射管の音（ユーザーの指示「魚雷発射管に水が入ったり発射等で音を出すようにしたいリアルに作って」）：注水 → 均圧 → 前扉開放 → 発射 → 閉鎖・排水 → 装填（`AdvanceTubeDrill`、キーから発射まで約 4 秒）。音は numpy で合成（`SourceArt/Tools/phase20/p20_sub_sounds.py`、取り込み `p20_import_sounds.py` → `/Game/CruiseShip/Audio/Sub/`）。再生は `SubWeapons::PlaySound`（3D、水面の反対側ではこもる）。エディタ版 -game でログ `SubSound:` の順番と間隔を確認。**音の聞こえ方はユーザーに確かめてもらう**。
- exe（12-06 12:45 版）で確認：`SourceArt/Tools/session_tools/p20_exetube.ps1`（港で F2 → R×3 で潜る → 1 で魚雷 → C → 4 で機雷。`-Pre T` で夜、`-Look 60` で見上げ、`-SubIgnoreFloor` 付き）。夜（`x20tN_sheet.png`・`x20tN_sheet2.png`）：星空の港 → 水中で艦の背が照明で浮かぶ、「1 番管 前扉開放」→「魚雷発射」→「装填よし」、機雷も同じ手順。昼の見上げ（`x20tD_sheet.png`）：明るい水面に艦の影、セイルの上から見上げるとスネルの窓の縁が出る。発射管は 4/4 → 3/4 → 約 20 秒で 4/4。Shipping はログがないので、音が鳴るかは画面の手順の表示でしか見ていない。
- 気づいたこと：港は浅い（14〜32 m）ので、`-SubIgnoreFloor` で 30 m より深く潜ると海底の下に入り、明るい青緑の面（照明の当たった海底）が見える。夜の照明 `NightFill` は、追従カメラから見るとセイルの近くの艦の背が少し光りすぎる（強ければ `Sub.NightFill` を下げる）。
- 詳しくは `Prompts/Phase20_Submarine.md` の 20d「見上げと夜」・「発射管の音」。

**12-06 午後：20f の確認の残り（ユーザーの指示「20f の確認の残り」。12-06 に main へコミット（`96b4315`）。exe は 12-06 10:46 版。exe ではまだ動かしていない）**
- 自分で操船して港を出る：前進全速で真っすぐ 2 km 出ると外洋に切り替わる。外洋でミサイル（約 10 km）と魚雷（約 6 km）で AI のタンカーを 1 隻ずつ沈め、計器に「撃沈 2 隻」（`Saved/Shots/game/d20f4_sheetA.png`・`d20f4_sheetB.png`）。2 km の戻しの最中に飛んでいた魚雷も外れない（`d20f2`・`d20f3` のログ）。
- 直したこと：ソナーが見える AI 船しか拾わなかった（視程 5 km の曇りで「探知なし」）→ 見えない船も位置を動かして目標にする（`AAIShipActor::IsTracked`）。AI 船の器が近い順の並べ替えで別の船に替わった → 船の番号で固定。当たり判定のない AI 船に命中しなかった → メッシュの範囲で測る。外洋で隠れた演習標的を魚雷が追い続けた → 追うのをやめる。泡の筋が戻しで伸びる → 引かない。
- 試験用：CVar `Sub.Trace <秒>`、ログ `SubHit:`・`SubShift:`。試験のスクリプトは `-SubStart -ExecCmds="Voyage.Plan Yokohama Busan,Sub.Trace 5"` で起動し、W を 6 回 → 約 3 分で外洋 → P・1・Tab・2。
- 詳しくは `Prompts/Phase20_Submarine.md` の 20f。

**12-06：20f 潜水艦で世界の航海（ユーザーの指示「20f から」。12-06 にコミット。exe は 12-06 朝の版）**
- ユーザーが決めたこと：到着は港に入った時点、燃料なし・報酬なし（区間の評価だけ）、AI 船を沈めても何も起きない（撃沈数だけ）。
- `UShipVoyageComponent::SetVessel`／`Mover()`：潜水艦のときは航海の位置・速さ・移動を潜水艦で行う。入港で浮上して区間を終える（`FinishSubLeg`）。早送りは `VoyageSkipSteer`。艦を動かすときは魚雷・残骸・武装カメラも動かす（`ShiftWithBoat`）。
- 潜水艦でも O で世界地図。外洋では F2 で客船に戻れない。港の演習標的は外洋で隠す。計器に「撃沈 n 隻」。
- 試験用：`-SubStart`、`Voyage.Later <秒> <コマンド>`。確認画像 `Saved/Shots/game/v20f_sheet.png`（横浜 → 釜山 → 上海、エディタ版）、`m20f_sheet.png`（exe の O と F2）。
- 詳しくは `Prompts/Phase20_Submarine.md` の 20f。README と取扱説明書（ローカル版・`Packaged/Windows/`）にも 20d・20f を書いた。共有版はまだ。

**12-05 深夜：20d 水中の見え方（ユーザーの指示「20d に進む」。12-06 にコミット、exe は 12-06 00 時台の版）**
- 真っ暗の原因は露出：レベルの露出が昼に固定（最小 EV 6.5）で、暗い水中を明るくできなかった。水中のカメラだけ下限 −4 EV・深さで −0.3〜−3 EV（`SetUnderwaterExposure`）。
- `M_PP_Underwater` を作り直した（`p20_underwater_pp.py`、Custom HLSL）：水面の裏側はスネルの窓と全反射、深さで暗く・青緑に、見通し 35 m。C++ が `SurfaceZ`・`WaterLum`・`DisplayFloor` を渡す。Water プラグインの水中ポストプロセスは潜水艦の間は切る。
- 追従カメラは潜ると 55 m・−6° に寄って水中から艦を追う。魚雷・機雷・デコイは深さを坂で変える（魚雷 12°）。
- exe に `-SubIgnoreFloor`。**エディタ版 -game ではこのポストプロセスが出ない**（原因不明）ので、水中は exe で見る。確認画像 `Saved/Shots/game/uwW_sheet.png`。
- まだ：真上を見上げた絵（スネルの窓）と夜の水中は撮っていない。

**12-05 夜（続き）：海の穴・艦体の当たり判定・20c 潜航（ユーザーの指示「おすすめの順番で進めて」。12-05 夜に main へコミット）**
- **海の穴（直した）**：原因は水のマテリアル `M_WaterWhitecap` の「船体の中の水を消す」ノード（`Wake Ship` の位置と `Wake Half Beam` の幅で、客船の形に水を切り抜く）。客船を隠しても切り抜きが残っていた。`ASeaStateDirector` が、船が隠れている間は `Wake Half Beam` を 0 にする（元の値は最初に読んで覚える）。港の海底（`SM_Seabed`）は船の下で −14 m あり、原因ではない。
- **潜水艦の艦体の当たり判定（足した）**：`ASubmarinePawn::HullClearance`。艦体の輪郭 8 点 × 高さ 2 つ（甲板の縁と水線の下）へ、中心線から Complex の線（ECC_WorldStatic）を飛ばす。動いた後（回頭も含む）にどこかが障害物に近づくなら、その動きを取り消して止まり、「接触！」を出す。離れる動き（後進など）は通す。水・隠れた客船と港・自分の武装・ポーンは無視。港で岸壁に当てて止まり、後進で離れられた（`hole2_sheet.png`・`hole3_sheet.png`）。
- **20c 潜航（できた）**：
  - キー：R 深く／F 浅く（浮上・潜望鏡 18 m・40・80・150・250・300・400 m の段）、Z 緊急浮上（メインタンク全ブロー）。
  - 計算は `SubmarineMath.h`（`NextDepthStop`・`CommandDivePitchDeg`・`StepDivePitch`・`BallastRateMs`・`DepthRateMs`・`WaveInfluence`）。潜舵で艦首を最大 15° 下げ・上げ、速さ × sin（縦傾斜）で深さが変わる。止まっていてもタンクとトリムで少しずつ動く。深い所ほど波で揺れない。水中は最大 28 kn。単体テスト `SourceArt/Tools/phase20/tests/test_submarine_math.cpp`（VS の cl でビルド。全部通る）。
  - 海底：艦首・中央・艦尾の真下を Complex の線で測り、竜骨が海底の 2 m 上より深くならない（「海底が近い」）。港は 14〜32 m しかないので、港ではほぼ潜れない（深く潜るのは外洋＝20f から）。試験用 CVar `Sub.IgnoreFloor 1`。
  - 安全深度 300 m で警告、圧壊深度 450 m で止まる（艦は失われない）。垂直発射は 30 m より浅い所でだけ。
  - 計器：左下に「深度（浮上・潜望鏡深度・潜航）・目標・縦傾斜・海底まで」。セイルの潜舵が号令に合わせて動く。
  - 潜望鏡：セイルの上のカメラ（C）は、深さ 8〜24 m では水面の 1.5 m 上に出る（潜望鏡）。
  - 水中のカメラ：艦のカメラが水面より下に入ると、魚雷カメラと同じ `M_PP_Underwater` を掛ける。追従カメラの当たり判定は水面を無視する（無視しないと、潜ったときにカメラが艦尾に張り付いた）。
  - 確認（エディタ版 -game の港）：浅い港では 7 m で止まり、水平に戻る（`dive1_*`）。`Sub.IgnoreFloor 1` で 18 m（潜望鏡）→ 71 m → 120 m、Z で 90 m から浮上（`dive2_sheet.png`）。
  - **20d で直した**（下の「12-05 深夜」）：水中の画面が真っ暗、水面の裏側が白い帯、深い所から撃った魚雷が一気に上がる。

**12-05 夜：ホイール押しで 360° 見回す（ユーザーの指示「マウスホイール押下で360度見まわせる仕組みを船と潜水艦に」）**
- 客船：`UShipDeckCamComponent` に `OnOrbitStart`／`OnOrbitEnd`（キーは `ShipKeyGuideComponent` が MiddleMouseButton に割り当て）。押した瞬間のカメラの位置から、船の上 30 m を中心に回るカメラ（`OrbitCam`）に替わる。マウスで左右 360°・上下（−5〜85°）、ホイールで距離（90 m〜1.5 km）。海面より下には行かない。離すと 0.6 秒で船のカメラに戻る。波面カメラ（B）からも使える（離すと通常のカメラ）。船上カメラ（L）・海図・機関室・歩いている間は効かない。
- 潜水艦：`ASubmarinePawn::OnOrbit`・`UpdateOrbit`。追従カメラのアームを回す（左右 360°、上下 −80〜−2°）。離すと艦の後ろへゆっくり戻る。セイルの上はもともとマウスで見回せる。
- 開発用 CVar `DeckCam.Spin <度/秒>` で、押している間の見回しも回る（本物のマウスを動かさずに撮るため）。`wincap2.ps1` に `MDown`・`MUp`（ホイールボタンを押す・離す）を足した。
- エディタ版 -game の昼の港で確かめた（`Saved/Shots/game/orb3_sheet.png`：押す → 船の横から → 離す → 元のカメラ、を 2 回。潜水艦は `orb1_sheet.png`）。ログ `ShipOrbit: start／released`。
- 潜水艦の追従カメラの当たり判定（ユーザーの指示「潜水艦のカメラが岸壁に入らないようにして」）：`UpdateOrbit` が毎フレーム、アームの根元からカメラへ Complex の線（ECC_Camera）を飛ばし、岸壁・陸・船に当たったら手前 4 m まで縮める（最短 15 m）。すぐ縮め、ゆっくり戻す。当たっている間はカメラの遅れ（Lag）を 15 にする。隠れた客船・外洋で隠した港・自分の武装・カメラは無視。スプリングアームの自前の判定は使わない（海底の簡易の当たり判定が水面より上まであり、いつも縮んでしまうため）。エディタ版 -game の港で、回しても岸壁の上から見下ろす形になり、中に入らないことを確かめた（`orb4_sheet.png`）。
- 気づいたこと：1 回だけ、何も送っていない起動直後に `ShipOrbit: start` が 3 回出た（その後の試験では出ない。原因不明）。
- 本物のマウスでの操作（押しながら動かす）はユーザーに確かめてもらう。

**12-05 夕方：映画向けの見た目（ユーザーの指示「映画のシーンを撮りたいのでリアルにしたい」→「潜水艦と武装の見た目から」）**。詳しくは `Prompts/Phase20_Submarine.md` の 1.3 節。
- 魚雷・機雷：竜骨の下から水柱、まだらに広がる泡、標的が 2 つに折れて V 字に沈む。ミサイル：冷たい発射の蒸気 → 40 m で点火 → 煙の筋 → 火の玉と閃光 → 火災と黒煙 → 傾いて沈む。潜水艦の航跡の泡・船首のしぶき・魚雷の泡の筋（`ASeaStateDirector::AddFoam`）。艦体のマテリアル `M_SubHull`（タイルの継ぎ目・喫水線の濡れ・塩の筋・色あせ）。
- 太陽の方を向くと水柱が灰色だった件は、しぶきと煙のマテリアルに太陽の照度に比例する透過光を足して直した（`SourceArt/Tools/phase20/p20_scatter.py`、`p20xj_*`）。
- 武装カメラ（G）・水中の魚雷カメラ（前扉 → 水中を並走 → 着弾前に水上へ）・水中の見え方 `M_PP_Underwater`・距離の表示・ガイドライン（N）・ミサイルのブースターの燃え尽きを足した（1.4 節。Web で調べた内容と出典も）。
- 撮影用カメラ：`-SubWatch=<m>`（exe）／`Sub.Watch <m>`（エディタ版）。撃つと標的の近くのカメラへ、C で戻る。
- exe（12-05 夕方の版）で昼に確かめた（`Saved/Shots/game/p20xf_*`〜`p20xi_*`）。エディタ版 -game は空が黒く映るので、煙の判断は exe で。
- 試験のやり方：`SourceArt/Tools/session_tools/p20_exefx.ps1 -Tag <名前>`（`%LOCALAPPDATA%\WaveCrest\Saved\SaveGames\ShipLoadout.sav` を退避 → T T で昼 → F2 → 1 → P・Tab・2 → W）。

**12-05 に確かめたこと（エディタ版 -game）**：
- **港の見た目 5 種類**：`p18_build_and_import.ps1` で Blender 生成（FBX 25）・ビルド・取り込み（エラー 0）。`Voyage.Plan` で大阪（国際ハブ）・東京（地中海）・神戸（工業、180° 逆向き進入）・高雄（南国）・タリン（北欧）に `Voyage.Skip 999` で入港 → 景観と進入の向き（000°・018°・180°・342°・000°）が港ごとに変わる。`Voyage.Skip` の到着飛び越しの修正も効いている（`Saved/Shots/game/p18h_*`）。
  - `Harbour.Style` コマンドは、起動時の `-ExecCmds` では登録前で効かない（船のコンポーネントの BeginPlay で登録）。航海の行き先で港を選ぶほうが確実。
- **神戸で自動着岸**（`3`・`4`・`9`）：MISSION CLEAR、「航海完了：Yokohama → Kobe 378 海里」、着岸後の舵 0°・針路一定（`p20v_D_*`）。
- **夕方 → 夜**（`ShipLoadout.sav` を退避して既定の快晴・夕方から）：T で夜にすると、3・10・25 秒後のどれも地平線にオレンジが残らない（`p20w_B*`）。
  - 注意：天気と時刻は `ShipLoadout.sav` に保存される。前の試験の嵐・夜を引き継ぐと判断できないので、試験の前に退避する（`scratchpad` の verify3.ps1 のやり方）。
- **嵐の船首**：しぶきと霧は出るが、暗くて「水塊」とはっきり言える絵ではない（`p18v_A*`）。
- **カジノ**：後ろの横通路から扉を通って入れる。奥の壁で「E：プールデッキへ出る」→ プールデッキに出られる（`p20w_C1_*`）。外洋を 16.8 kn で走りながらカジノで 3 回ジャンプしても、位置はずれない（マージ後の main のジャンプの修正が効いている。`p20v_C2_*`）。
  - **問題**：プールデッキから E で戻ると、カジノではなく、救命艇が両側に吊られた暗い場所に出る（周りに作られる部屋は 1 つだけ）。原因はまだ調べていない。
- **船上カメラ（L、新規）**：`UShipDeckCamComponent`。上部構造のてっぺん（船体の局所座標 (70, 0, 57) m）から、マウスで 360° 見回す・ホイールでズーム。視界は傾かない。B・V・海図・機関室とは両立しない。開発用 CVar `DeckCam.Spin <度/秒>` で回して撮った（`p20cam_*`）。
- **潜水艦（フェーズ20、新規）**：
  - 20a：`build_submarine.py` → `SourceArt/Submarine/`（FBX 9 個・取り付け位置の JSON）→ `p20_import_submarine.py` → `/Game/CruiseShip/Meshes/Submarine/`。
  - 20b：出港前の港で **F2** → 客船を隠して `ASubmarinePawn` に持ち替える（客船のキー・HUD・レーダーを外す）。W・S 号令 7 段（水上は最大 14 kn）、A・D 舵、X 舵中央、C 追従 ⇔ セイルの上（マウスで見回す）、F2 で客船に戻る。前進全速で 11.6 kn まで加速、面舵 30° で回頭（`p20sub7_*`）。
  - 潜水艦は、客船の停泊位置から横の開けた水面に出す（上から線を飛ばして岸壁・陸を避ける。海底の簡易の当たり判定は水面より上まであるので、Complex で調べる）。
  - （直した、12-05 夜）客船を隠すと停泊位置に「海の穴」が見えた件：水のマテリアルの船体の切り抜き。
  - まだ：岸壁や陸との当たり判定（すり抜ける）、潜航以降。
- **潜水艦のディテール**（ユーザーの指示「原子力艦のディテールをもっとリアルに」。`build_submarine.py` を作り直し、取り込み済み）：
  - セイル：翼形の断面（NACA 風）を積み重ねたロフト、付け根のフィレット、前縁の傾き、艦橋の開口と窓、マスト 5 本（光学マスト 2・ESM／レーダーのレドームと灯火・通信のホイップ・シュノーケル）とマストの開口。
  - 艦体：ソナー窓の継ぎ目、側面ソナーの縁、浸水口の列（船首・船尾の両舷）、喫水の目盛り（数字なし）、右舷下側の曳航ソナーの管、救難ハッチ 2・兵装の搭載ハッチ、係船金具・キャプスタン・安全帯のレールと滑り止め、防食の亜鉛板、舵の先端の板とセンサーのポッド。
  - 垂直発射筒 12 基を、艦体が太いままの範囲（x 28〜39.5 m、左右 ±1.2 m）に移した（前は細くなる船首の上に浮いていた）。ハッチのメッシュは中心が原点。
  - 画像：`SourceArt/Previews/submarine_sheet.png`・`submarine_close_*.png`。
- **潜水艦の武装（20e、ユーザーの指示「Web で原子力潜水艦に配備可能な装備を確認し実装」）**：調べた内容と装備の一覧は `Prompts/Phase20_Submarine.md` の 1.2 節。**エディタ版 -game の港で試験済み（12-05 11:05、`Saved/Shots/game/p20wpn_*`）**：1 で魚雷 → 演習標的 1 に命中して沈む（発射管 3/4、予備 15、20 秒で 4/4 に戻る）。P でアクティブ（距離 1.9・2.7 km が出る）→ Tab で標的 3 → 2 でミサイル（垂直発射 11）→ 標的 3 に命中。3 でデコイ（泡）、4 で機雷（発射管 3/4）。ログにエラーなし。
  - 直したこと：セイルの上のカメラから艦体が市松模様に見えた（吸音タイルの 2 色の差が大きすぎた）→ `p20_import_submarine.py` で 2 色を近づけて取り込み直した（`p20tile_1.png`）。
  - 気づいたこと：港のタグボートが潜水艦のすぐ前に浮いていて、セイルの上の視界をふさぐ。ミサイルの命中は 2.7 km 先なので小さくしか見えない。
  - 装備（名前・形は架空）：重魚雷（発射管 4 門＋予備 16、50 kn、200 m 走ったら目標を追う、20 秒で再装填、20 km で自沈）、垂直発射の巡航ミサイル 12（真上に 60 m → 海面すれすれ 240 m/s）、デコイ 8（60 秒、泡。敵の魚雷はまだない）、機雷（発射管から、水深 15 m、20 秒後に作動、80 m）、ソナー（艦首・側面 15 km、12 kn 以下は曳航ソナー 30 km、P でアクティブ 20 秒＝距離も出る）。
  - キー（潜水艦のとき）：1 魚雷、2 ミサイル、3 デコイ、4 機雷、Tab 目標、P アクティブ・ソナー。キーガイドに「武装・ソナー」の欄。
  - 標的：港で乗り換えると、湾内の開けた水面に演習用の標的船（`SM_Sub_TargetShip`、架空・オレンジ色・60 m）を 3 隻浮かべる。外洋の AI 船は、当たると `UVoyageTrafficSubsystem::SinkShip` で交通から消え、同じ見た目の沈む残骸（`ASubTargetActor::MakeWreckOf`）が残る。
  - 爆発：（12-05 夕方に専用の VFX `NS_Sub*` へ作り直した。上の「映画向けの見た目」）
  - コード：`Source/MyProject/SubWeapons.*`（`ASubWeaponActor`・`ASubTargetActor`・`SubWeapons::` の補助関数）、`SubmarinePawn.*`（弾の数・再装填・発射管の扉とハッチの開閉・ソナー・計器）、`VoyageTrafficSubsystem.*`（`SinkShip`）、`ShipKeyGuideComponent.cpp`。メッシュ：`SM_Sub_TargetShip`・`SM_Sub_Decoy`・`SM_Sub_Mine`（`MI_Sub_Target`）。
  - exe（12-05 11:10 版）でも、魚雷・ミサイル・デコイ・機雷・ソナーと客船に戻るのを確かめた（`p20exw_sheet.png`）。


### Windows 実機での確認・ビルド（フェーズ17 残り ＋ フェーズ18 港の見た目 ＋ 段階 3 VFX）

1. **ワンショットで Blender 生成・C++ ビルド・UE 取り込み・（必要なら）パッケージ**：
   ```powershell
   powershell -File SourceArt/Tools/phase18/p18_build_and_import.ps1 -Package
   ```
   - 生成される FBX：`SourceArt/Harbours/SM_Harbour_<Style>_<Part>.fbx`（5 種類 × 5 パーツ ＝ 25 個）→ `/Game/CruiseShip/Meshes/Harbours/`（`*_Quay` のみコリジョン有効）。
2. **エディタ版 `-game` での実機確認**：
   - **段階 2（フェーズ 18：港の見た目 5 種類）**：`Harbour.Style 0`〜`4`（`Metropolis` / `Tropical` / `Nordic` / `Mediterranean` / `Industrial`）および実際の航海入港で、5 種類の景観・3 ゲートブイ・左舷／右舷着岸・180° 逆向き進入・タグボート・自動操船（`3`・`4`）を確認。
   - **段階 3（残りの VFX）**：
     - 嵐の波面カメラで、船首 5 点計測による `NS_BowSpray` 水塊の出方を撮影・確認（必要なら `BowSprayImmersionCm` 等を調整）。
     - `T` キーの夕方 → 夜遷移で、地平線上のオレンジが残らないこと（`bFadeSunBelowHorizon`・`TwilightEndDeg = 6°`）を確認。
   - **フェーズ 17 の残り確認**：燃料 15%／0% 警告と 46% 非常低速、最終港「航海完了」とセーブ消去、`Voyage.Skip` 到着飛び越し修正の動作。
3. **パッケージ版 `WaveCrest.exe` での確認**：世界地図のマウス操作（連続クリック最大 7 港、右クリック／BackSpace 戻し、ホイール・ドラッグ・Enter）と外洋→入港の通し確認。
4. **カジノ（フェーズ19a）の確認**：エディタ版 -game を `-ExecCmds="Walk.Start -900:0:180"` で起動し V。客室から歩いて入る道は、`Walk.Start` なしで V → 廊下を船尾へ。マージ後のジャンプ（航行中に Space）もここで確かめる。
5. 共有版の取扱説明書（`claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA`）へフェーズ 17・18・19a の変更を反映（ローカルの `README.md`・`Docs/WAVE_CREST_取扱説明書.md` は反映済み）。

### マージした記録：2026-11-28 午後のフェーズ17 の確認とカジノ（ブランチ `phase17-verify-docs`、2026-12-03 に main へマージ）

`main`（`e4ebe88`）から切ったブランチ。NEXT_AI_PROMPT.md の「次にやること」1〜6 を進めた。2 つのセッションで分担した（このセッション：燃料・exe・資料。別のセッション：航海完了の表示・着岸後の舵・船内のジャンプ・カジノの設計書）。

**このブランチで残っていたこと**（上の「Windows 実機での確認・ビルド」に足す）：
- exe の世界地図のマウス操作と、Tab でレーダーを消す操作は、ユーザーに実際のマウスとキーボードで試してもらう（AI は本物のマウスを動かさない約束）。
- カジノ（**フェーズ19**。マージのとき、`main` の「フェーズ18＝港の見た目」と番号がぶつかったので 18 → 19 に直した）：設計と決まったことは `Prompts/Phase19_Casino.md`（0.1 節：決まったこと、0.2 節：19a の結果）。
  - **19a（部屋と家具）はできた**：7 甲板の船尾側（x −32〜−8 m）、24 m × 28 m。スロット 48 台、ブラックジャック・ルーレット（ローターは別メッシュ）・カリビアンスタッド・バカラ、両替所、バー。
    - 作り方：Blender `SourceArt/Tools/build_casino.py` → `SourceArt/Casino/`。取り込みは `SourceArt/Tools/phase19/p19_import_casino.py`（エディタを閉じてコマンドレット）→ `/Game/CruiseShip/Interior/Casino/`、テーマ `DA_Theme_Casino`（照明 700 cd）、部屋 `DA_RoomType_ShipCasino`。
    - C++：`URoomTypeData::Fixed`（`FRoomFixedFurniture`、決めた位置の家具）。後ろの横通路の西の壁を外してカジノの扉につなぎ、プールデッキへの出口をカジノの奥の壁（x −31 m）に移した。開発用 CVar `Walk.Start x:y:yaw`。
    - 画像：`Saved/Shots/game/p18c_sheet.png`・`p18d_0.png`（撮ったときの名前のまま）。歩くモードで 26〜37 fps（エディタ版）。
    - 未確認：客室から歩いて入る道、プールデッキとの行き来、隣の客室との壁の 10 cm の重なり、ラシャが目の高さで暗い、exe での見た目、港の見た目（フェーズ18）との組み合わせ。
  - **次は 19b（スロットとチップ）**。始める前にユーザーに確かめる（2026-11-28 にユーザーは「今はここまで」と言った）。

**確かめたこと**：
1. **最後の港での「航海完了」**（エディタ版 -game。`-ExecCmds="Voyage.Plan Yokohama Busan,Voyage.Depart,Voyage.Skip 37.4"` → `3`・`4`・`9` を 3 回（×8））
   - 着岸（自動着岸で約 7 分）→ MISSION CLEAR、報酬 ¥100,342〜100,345、上の行に「★★★ ETA ほぼ定刻 … 航海倍率 ×1.78」。`Saved/SaveGames/Voyage.sav` が消え、ShipLoadout.sav（所持金）が更新される。
   - ログに `Voyage complete: 航海完了：Yokohama → Busan 681 海里・1.6 日`。
   - 直したこと（別のセッション）：Done のあいだ、上の行に「航海完了：…」を出し続ける（前は 30 秒のお知らせだけで、上の行は「残り 7 海里 … 早送り ×1」のままだった）。お知らせには「O：世界地図で次の航海」を添える（`ShipVoyageComponent` の `DoneText`）。
   - 画像：`Saved/Shots/game/p17done3_*.png`（直す前）、`p17done5_d1〜d3.png`（直した後）。
2. **着岸後に船が回り続ける件**（別のセッションが直した）
   - 原因：舵角保持の方式（RHold）のとき、`ReleaseRudder` が `OrderRudder` を中央に戻していなかった（着岸後も舵が左 33〜34°）。
   - 修正：`ShipAutopilotComponent.cpp` の `ReleaseRudder` を直し、着岸完了（DockStage 4）に入った最初の 1 回にも呼ぶ。確認：RUDDER 0° MIDSHIPS、針路は 2 分間 358° のまま。
3. **船内でジャンプすると後ろへ下がる件**（ユーザーの報告）
   - 原因：船は位置を直接動かすので足場の速度が 0。ジャンプの間、人が取り残される（17 kn で約 5.8 m）。
   - このブランチでも直した（空中の間と着地直後 1 Tick、船の移動分を運ぶ。17.4 kn で ±10 cm）。ただし `main` にも別の AI の修正（`475a464`・`7bea5c2`・`f929eaa`：着地のフレームまで運ぶ・外洋の 2 km の瞬間移動・Tick の順番を CharacterMovement に付ける）が入っていたので、**マージでは main の実装を残した**。マージ後のジャンプは実機で確かめ直す。
4. **燃料の警告と非常低速**（エディタ版 -game。開発用コマンド `Voyage.Fuel <％>` を足した）
   - `Voyage.Fuel 15.3` → 世界地図で ×1000 → 15% をまたいだ所で「注意：燃料残り 15% 以下（速度上限 79%）。寄港地に着岸すると満タン補給されます」。速度は 17.4 kn（22 kn の 79%）で頭打ち。左上の FUEL が赤。
   - `Voyage.Fuel 0.3` → ×1000 → 0% で「警告：燃料が 0% になりました。非常低速（46%）で航行します。最寄りの寄港地で補給してください」。速度は 10.1 kn（46%）。×1 に戻しても 10.1 kn のまま（BP の非常低速）。
   - 画像：`Saved/Shots/game/p17fuelA_*`（15%）、`p17fuelB_*`（0%）、`p17fuel14_*`。警告は `LogTemp: Voyage fuel: low/empty warning` としてログにも出す。
   - 注意：`Voyage.Skip` は燃料を減らさない（×1 の間は実際の速さで計算するため）。燃料を減らす試験は ×10 以上の早送りで行う。
5. **exe で外洋**（16:18 に Shipping を作り直した。全員の修正入り）
   - 手順：エディタ版 -game で `-ExecCmds="Voyage.Plan Yokohama Busan Shanghai,Voyage.Depart,Voyage.Skip 12,Voyage.Save"` → `Saved/SaveGames/Voyage.sav` を `%LOCALAPPDATA%\WaveCrest\Saved\SaveGames\` にコピー（元は無かった）→ exe の世界地図（O）に「保存した航海」が出る → R で再開 → O で閉じると外洋。
   - 確認：`[1/2] Yokohama → Busan 残り 465 海里`、雨の外洋、レーダー「30 km 11 隻」、W で全速 18 kn まで加速（快適度 100%）、世界地図の早送り、B の波面カメラ（船体の横）、V で船内（ラウンジ）を歩く・Space。歩くモードで 55〜60 fps（1920×1080）。
   - 画像：`Saved/Shots/game/p17exe_*.png`（一覧 `p17exe_sheetA.png`・`p17exe_sheetB.png`）。試験の後、exe 側の Voyage.sav は消して元に戻した。
   - **確かめられなかったこと**：Tab でレーダーを消す操作（PostMessage で送った Tab では切り替わらなかった。Slate のフォーカス移動に取られた可能性。実際のキーボードで試してもらう）。exe での着岸・航海完了（エディタ版でだけ確認）。
   - 気づいたこと：歩くモード（V）のときも、左下にレーダーが出たまま。
6. **資料**：README（「世界の航海の仕上げ（フェーズ17）」の節・Tab キー・フォルダ構成・既知の制限）、取扱説明書のローカル版（`Docs/` と `Packaged/Windows/取扱説明書.md`）と共有版（https://claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA ）に、寄港地・区間の評価・外洋の燃料・早送り・AI の船・レーダー（Tab）・外洋のタグボートを書いた。

**残っている問題・気づいたこと**：
- RATING 1/3（港のミッションの BP の評価。岸壁への接触 1 回などで決まる）と ★★★（航海の区間の評価）は別のもので、見た目が食い違う。手は付けていない。
- `-walkfps` で起動すると、fps の数字が上の行（「航海完了」など）に重なる（試験のときだけ）。
- 燃料 14% の試験の終わりに、W を押した後、自動操船「速度保持 0.0 kn」が入って半速後進になっていた。原因は調べていない（キー送りの影響かもしれない）。
- 前の「残っている問題」1〜3（下の節）はそのまま。

**変更したファイル（2026-12-03 に main へマージ済み）**：`Source/MyProject/VoyageSubsystem.h/.cpp`（`PendingFuelPct`・`Voyage.Fuel`）、`ShipVoyageComponent.h/.cpp`（燃料の開発用の適用・警告のログ・`DoneText`）、`ShipAutopilotComponent.cpp`、`ShipWalkComponent.*`、`README.md`、`Docs/WAVE_CREST_取扱説明書.md`、`Prompts/HANDOFF.md`、`Prompts/NEXT_AI_PROMPT.md`、`Prompts/Phase19_Casino.md`（新規、元は Phase18_Casino.md）。19a で、`InteriorTypes.h`・`RoomBuilder.cpp`・`ShipWalkComponent.cpp`、新規の `SourceArt/Tools/build_casino.py`・`SourceArt/Tools/phase19/`・`SourceArt/Casino/`・`Content/CruiseShip/Interior/Casino/`・`Content/CruiseShip/Interior/Themes/Casino/`・`DA_Theme_Casino`・`DA_RoomType_ShipCasino`。

### 2026-11-28 の Windows 実機確認の結果（フェーズ17）

- **済み**：
  - Blender の FBX（`SourceArt/Traffic/`）→ コマンドレットで `/Game/CruiseShip/Meshes/Traffic` に取り込み（3 船種＋マテリアル 12 個）。
  - C++ ビルド：最初は失敗。全ファイルがコミットされて Unity ビルドに入り、既存ファイルの無名名前空間の定数（`G`・`KnToMs`・`DataDir` など）がぶつかった。`MyProject.Build.cs` に `bUseUnity = false` を入れて成功。
  - Shipping パッケージ成功、exe 起動（港で 133 fps）。新しい世界地図（7 港の連続クリック案内）が出る。
  - エディタ版 -game：`Voyage.Plan Yokohama Busan Shanghai` → 外洋で `[1/2]` 表示、地図の番号 [1]〜[3]、区間の予想燃料。`Voyage.Skip 37.4`（到着の 15 km 手前）→ 入港 → `3`（航路追従）`4`（自動着岸）`9`（×8）で Busan に着岸 → 「区間 1/2 ★★★ … 航海倍率 ×1.78」→ 小計報酬・満タン補給 → 「航海 [2/2] Busan → Shanghai」で出港待ち、まで確認（`Saved/Shots/game/p17port3_*.png`）。
- **直したこと（同日、ユーザーの了承済み）**：
  1. **AI 船が来ない** → `UVoyageTrafficSubsystem` に「自船の航路の上の 11 隻」を足した（世界の 300 隻はそのまま）。航路の前後 ±28 km に置き、同航船（自船より遅い・右側 1.2〜4 km）と反航船（左側）。30 km より後ろに離れた船は前方 14〜28 km に出し直す。港の前後 6 km には出さない。航路の上なので陸に乗らない。確認：レーダー「30 km 11 隻」、昼の外洋で 3D の船が水平線に見える（`Saved/Shots/game/p17day_*`）。
  2. **レーダー** → 左端の速度パネルの上に移した。外洋（Stage OpenSea）でだけ描く（港・入港中は出ない）。
  3. **外洋のタグボート** → `UShipHarbourComponent::SetAtSea`。外洋では家（HomePos）で隠し、H でも呼べない。入港すると家に現れ、着岸の手伝いに来る。
  4. **早送りに入ると快適度が 12% に落ちる**（0 → 18 kn を一気に変えていた）→ `SkipAccelKnPerSec`（0.3 kn/秒）で徐々に上げる。快適度 91〜94% を保つ。
- **残っている問題**：
  1. `Voyage.Skip` で到着点を飛び越すと、船が港のスタート画面のまま止まる（Stage Off で State Arrived を拾わない）。コンソールの試験でだけ起きる。
  2. 区間評価の天気が「最大風 0 kn・波 0 m」になることがある：コンソールの Skip で天気を取る前に区間が進んだため（試験の都合）。
  3. AI 船は航路のすぐ横を走るので、自分で航路を大きく外れて操船すると、まわりに船がいなくなる。
- **未確認**（→ 燃料と航海完了は午後に確認済み。上の節）：燃料 15%／0% の警告と 46% 非常低速、最終港の「航海完了」、exe の世界地図のマウス操作（ユーザーに頼む）。
- 未コミット：`MyProject.Build.cs`、`wincap2.ps1`（Tab・Back・Delete キーを追加）、C++ の修正（`VoyageTrafficSubsystem.*`・`RadarWidget.*`・`ShipHarbourComponent.*`・`ShipVoyageComponent.*`・`ShipKeyGuideComponent.cpp`）、`SourceArt/Traffic/*.fbx`（LFS）、`Content/CruiseShip/Meshes/Traffic/`。

### 前の AI の書いた手順（参考）

フェーズ17（段階 1：世界の航海の仕上げ）の設計書・C++ 実装・Blender／UE スクリプト・Linux 単体／E2E テスト一式はブランチ `phase17-voyage-polish` 上で完了した（コミット・プッシュはユーザー指示待ち）。

**Windows 実機での未確認事項（1〜3 は 2026-11-28 に済み）**：
1. Blender で AI 船 3 船種の FBX を生成：`blender.exe -b --factory-startup --python SourceArt/Tools/build_traffic_ships.py`
2. UE 5.8 コマンドレットで `/Game/CruiseShip/Meshes/Traffic` へ取り込み：`UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase17/p17_import_traffic_ships.py -unattended -nosplash -nop4`
3. UE 5.8（`Build.bat WaveCrestEditor Win64 Development`）で C++ ビルドとリンクを確認。
4. エディタ版の `-game` およびパッケージ版 `WaveCrest.exe` で以下を通し確認（すべて未確認）：
   - 世界地図（`O`）のマウス操作（連続クリック最大 7 港、右クリック／BackSpace 戻し、ホイール・ドラッグ・Enter）と予想燃料表示・近隣 AI 船表示
   - 寄港地への入港 → 着岸 → 小計報酬支給（★・`VoyageRewardMul`）→ 自動満タン補給 → 次区間再出港 → 最終到着「航海完了」
   - 外洋の燃料消費（3 乗則・機関室連動・15%/0% 警告と 46% 非常低速）、早送り（×10 以上）中の 3D 船自動追従、外洋 AI 船 3D 表示・`Tab` の PPI レーダー HUD
5. 上記の実機確認後、`README.md`・`Docs/WAVE_CREST_取扱説明書.md`（共有版含む）へフェーズ 17 の操作を追記し、段階 2（港の見た目）へ進む前にユーザーへ相談する。

## 2. 現在の状態（できているもの）

| 分野 | 状態 | 主なファイル |
|---|---|---|
| FFT の海 | 動いている。3 枚の海（1000・180・32 m、256²）。CPU で長い波も計算し、船の揺れ・波面カメラ・タグに使う | `Source/OceanFFTShaders/*`, `Shaders/OceanFFT.usf`, `Source/MyProject/OceanFFTSubsystem.*`, `Prompts/Phase15_VFX.md` |
| 水のマテリアル | FFT の変位・法線・泡を `M_WaterWhitecap` に配線済み。細かい層は遠くで消す | `SourceArt/Tools/phase13/p20_water_fft.py`, `p20_water_fix.py`, `p20_water_params.py`, `p21_water_wpo_fade.py` |
| 航跡（軌跡に沿う） | 船を中心に 8 km 四方・1024² の泡のマップを 2 枚、交互に描く。描くたびに、前のマップを船の移動分（テクセル単位）ずらし、少し広げて薄くし（寿命は WakeLifeS＝70 秒）、船尾に泡の帯（半径 25 m）を足す。船が 2 km 以上飛んだら消す。計算の V 字は、旋回中は短くする | `SourceArt/Tools/phase13/p23_wake_rt.py`（RT・`M_WakeUpdate`・水への配線）、`SeaStateDirector.cpp`（UpdateWakeTrail） |
| 雲（天気ごと） | 完成（2D の形テクスチャはミップ 3 で読む。侵食は Cloud_Detail＝0.3）。`M_CloudsWeather`（Volume、Used with Volumetric Cloud）を `MI_Clouds` の親にした。雲の層は 1.2〜12.2 km。快晴は積雲、曇りは雲が増え、雨・雪・嵐は一面の雲。積乱雲（〜11.5 km と金床）は StormClouds が 0.4 を超えたときだけ出る。多重散乱と Conservative Density（空の場所を飛ばす）を使うので、雲の負荷はほぼ 0（-game で雲なし 134 fps に対し 121〜125 fps） | `SourceArt/Tools/phase13/p22_clouds.py`（作り直して差し替える）、`p22_revert.py`（エンジンの雲に戻す）、`p22_dumpweather.py`（DA_Weather_* の値を出す） |
| 船の細部 | `SM_CruiseShip_Detail`（約 13 万面、コリジョンなし）。中身はバルコニー 781、舷窓 620、手すり、デッキチェア 360、レドーム、アンテナ、排気管、錨。実行時に ShipBody へ付く | `SourceArt/Tools/build_ship_detail.py`, `phase13/p21_ship_detail_import.py`, `ShipKeyGuideComponent.cpp`（AttachShipDetail） |
| タグボート・横移動 | 完成（`Prompts/Phase14_HarbourTugs.md`）。H でタグ、←→ で横移動。外洋では非表示・呼出し不可 | `ShipHarbourComponent.*`, `SourceArt/Tools/build_tug.py` |
| 波面カメラ | B キーで、船首の斜め前 → 船尾の斜め後ろ → 船体のすぐ横 → 元のカメラ | `ShipWaveCamComponent.*` |
| 内装 | 完成（`Prompts/Phase12c_InteriorRealism.md`） | `SourceArt/Tools/build_interior.py` |
| 動画 | `Movies/WaveCrest_Sailing.mp4`（1080p）と `_720p.mp4` | `SourceArt/Tools/session_tools/rec.ps1` |
| 残りの VFX（段階 3） | **`main` プッシュ済み（Windows 実機未確認）**。船首 5 点での突っ込み量計測（`ShipWaveMotionComponent`）、地平線下の太陽フェード（`SeaStateDirector`）。嵐の船首水塊の撮影・微調整は Windows 実機待ち | `Source/MyProject/ShipWaveMotionComponent.*`, `Source/MyProject/SeaStateDirector.*` |
| 世界の航海（フェーズ16） | 完成。O で世界地図、実在の約 250 港、航路網の最短経路、×1000 までの早送り、Open-Meteo の実際の天気、外洋への切り替えと入港、自動セーブと R での再開 | `Source/MyProject/VoyageSubsystem.*`, `VoyageWeatherSubsystem.*`, `ShipVoyageComponent.*`, `WorldMapWidget.*`, `SourceArt/Tools/phase16/`, `Content/CruiseShip/World/` |
| 世界の航海の仕上げ（フェーズ17） | **`main` プッシュ済み（`d1ff6f0`）**。最大 7 港寄港地、区間評価と寄港地ごとの小計報酬、外洋 3 乗則燃料＆自動補給、早送り 3D 追従、外洋 AI 船（世界 300 隻＋航路近隣 11 隻・30 km 圏内最大 12 隻 3D 表示・3 船種）・`Tab` PPI レーダー HUD・世界地図 AI 船表示・`Voyage.Skip` 到着飛び越し修正・README／取扱説明書更新済み | `Prompts/Phase17_VoyagePolish.md`, `Source/MyProject/VoyageMath.h`, `VoyageTrafficMath.h`, `VoyageTrafficSubsystem.*`, `AIShipActor.*`, `ShipTrafficComponent.*`, `RadarWidget.*`, `RoutePlanner.cpp`, `ShipAutopilotComponent.cpp`, `SourceArt/Tools/build_traffic_ships.py`, `SourceArt/Tools/phase17/` |
| 港の見た目（フェーズ18・段階 2） | **`main` プッシュ済み（Windows ビルド／取り込み未確認）**。`L_Harbor` 内で実行時に 5 種類の架空港（国際ハブ・南国リゾート・北欧フィヨルド・地中海丘陵・工業海峡）へ動的切替、港ごとのアプローチ（3 ゲート・左舷／右舷着岸・180° 逆向き進入）を同期、README／取扱説明書更新済み | `Prompts/Phase18_HarbourVariety.md`, `Source/MyProject/HarbourVarietyMath.h`, `HarbourSceneryActor.*`, `HarbourVarietyComponent.*`, `SourceArt/Tools/build_harbour_styles.py`, `SourceArt/Tools/phase18/` |
| 船内のカジノ（フェーズ19a） | **見た目だけ（遊べない）。2026-11-28 にエディタ版 -game で確認、2026-12-03 に main へマージ**。7 甲板の船尾側（24 m × 28 m）。スロット 48 台・ブラックジャック・ルーレット（回るローターは別メッシュ）・カリビアンスタッド・バカラ・両替所・バー。`URoomTypeData::Fixed` で決めた位置に置く。次は 19b（スロットとチップ） | `Prompts/Phase19_Casino.md`, `SourceArt/Tools/build_casino.py`, `SourceArt/Tools/phase19/p19_import_casino.py`, `Content/CruiseShip/Interior/Casino/`, `InteriorTypes.h`, `RoomBuilder.cpp`, `ShipWalkComponent.cpp` |
| 船上カメラ（L）・ホイール押しの見回し | 2026-12-05 追加。L：上部構造のてっぺんからマウスで 360° 見回す。ホイール押し：押している間、船（潜水艦は追従カメラ）のまわりを 360° 回る | `Source/MyProject/ShipDeckCamComponent.*`, `ShipKeyGuideComponent.cpp` |
| 架空の原子力潜水艦（フェーズ20） | **20a・20b・20c（潜航）・20d（水中の見え方・見上げと夜）・20e（武装、弾数無制限、発射管の手順と音）・20f（世界の航海）・20h（母港と実在の地名の軍港 26・停泊中の潜水艦。12-06 夕方、未コミット）できた、映画向けの見た目（1.3 節）ができた（2026-12-05、main にコミット済み）**。SSN-01「アビス」。F2 で港から乗り換え、水上の操船、魚雷・巡航ミサイル・デコイ・機雷・ソナー、港の演習標的。水柱・火災と黒煙・折れて沈む標的・航跡の泡・艦体のマテリアル・撮影用カメラ（`-SubWatch=`）。潜航・水中・世界の航海はこれから | `Prompts/Phase20_Submarine.md`, `Source/MyProject/SubmarineMath.h`, `SubmarinePawn.*`, `SubWeapons.*`, `SourceArt/Tools/build_submarine.py`, `SourceArt/Tools/phase20/`, `Content/CruiseShip/Meshes/Submarine/` |
| AI の乗員（フェーズ21） | **計画（`Prompts/Phase21_SubAICrew.md`）と 21a 命令の入口・21b 乗員と艦内の通話・21c AI（Qwen3.5-4B ＋ llama-server）ができた（2026-12-06、未コミット）**。命令の確かめ・操舵員の針路保持・号令の読み取り・開発用 `Crew.Say`／`Crew.Ask`／`Crew.Cmd`・探知の番号 S1…・乗員の報告・右下の艦内の通話・AI の副長（号令の試験セット 42/42）・21e 声で号令（Q・マイク・whisper）と乗員の声（AivisSpeech）。潜水艦の自由航行（港を出ると行き先なしで外洋）と、声の方位・距離で地点に撃つ。21f 2 つのモード（K）と任せる仕事（哨戒・追尾・回避・帰港）（2026-12-09） | `Source/MyProject/CrewMath.h`, `SubmarineCrew.cpp`, `CrewAISubsystem.*`, `CrewVoiceSubsystem.*`, `SubmarinePawn.*`, `Config/DefaultGame.ini`（[CrewAI]）, `SourceArt/Tools/phase21/`, `SourceArt/Tools/session_tools/p21_crewtest.ps1`〜`p21_crewtest4.ps1` |
| exe | `Packaged/Windows/WaveCrest.exe`（12-06 夜から。前は `MyProject.exe`）。**2026-12-06 22:00 版**（I-0 の名前の変更まで入り。`i0x_sheet.png`）。**2026-12-06 21:04 版**（自由航行・地点に撃つ・地図のホイール・深い所の輪郭まで入り。`p21_exefree.ps1`：夜の 136〜493 m で水色の輪郭、港から 2 km で「自由航行（Yokosuka の沖）」、地図。`x21free_*`・`x21zoom_*`）。その前の **2026-12-06 夕方 3 版**（20h 母港と軍港まで入り。`x20h_*`）。その前の夕方 2 版（ソナーのピン・反響・デコイの音まで入り。`x20son_sheet.png`）。その前の夕方版（爆発・ミサイルの音。`x20snd_sheet.png`）。その前の 12:45 版（20d の見上げと夜・弾数無制限・発射管の手順と音。`x20tN_*`・`x20tD_*` で確認）。**2026-12-05 夕方版**（映画向けの見た目まで入り。`p20xi_*` で確認）。その前の **11:10 版**（main `259937d` ＋ 12-05 の未コミットの変更：船上カメラ・潜水艦 20a/20b/20e とディテール・港の見た目の生成物の作り直し）。11:10 版で、F2 → 魚雷・P・Tab・ミサイル・デコイ・機雷 → F2 で客船に戻る、を確認（124〜146 fps、`Saved/Shots/game/p20exw_*`）。10:47 版では港で 131 fps、L の船上カメラ、F2 で潜水艦（125 fps、前進・セイルの上のカメラ・客船に戻る）を確認（`Saved/Shots/game/p20exe_*`）。`Packaged/Windows/取扱説明書.md` も更新 | — |

実行時に船へ付くコンポーネント（BP を変えずに `ShipKeyGuideComponent` が付ける）：

- `ShipWaveCamComponent`（B）
- `ShipHarbourComponent`（H・←→）
- `ShipVoyageComponent`（世界の航海：港 → 外洋 → 入港・寄港。O の世界地図は `ShipKeyGuideComponent` が開く）
- `ShipTrafficComponent`（外洋 AI 船 3D プール。`Tab` の PPI レーダー `URadarWidget` も `ShipKeyGuideComponent` が生成・切替）
- 細部のメッシュ（ShipDetail）

GameInstance のサブシステム（レベルを変えても残る）：`UVoyageSubsystem`（航路・寄港地・位置・早送り・セーブ）、`UVoyageWeatherSubsystem`（Open-Meteo）、`UVoyageTrafficSubsystem`（外洋 AI 船 300 隻シミュレーション）。

## 3. 作業の手順（ここが一番大事）

### ビルドとパッケージ

1. エディタを閉じる。
   - `powershell (Get-Process UnrealEditor).CloseMainWindow()`
   - 残ったら Stop-Process。CrashReportClientEditor も止める（DLL をつかんでビルドが失敗する）。
2. エディタのモジュールをビルドする：
   ```
   "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" WaveCrestEditor Win64 Development "-Project=C:\UnrealProjects\MyProject\WaveCrest.uproject" -WaitMutex
   ```
3. パッケージする（UPROPERTY を足したら、先に 2. をやる）：
   ```
   RunUAT.bat BuildCookRun -project=...\WaveCrest.uproject -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory=C:\UnrealProjects\MyProject\Packaged -utf8output -unattended
   ```
   - ゲームの exe を動かしたままだと失敗する。
4. エディタを起動するときは PowerShell の Start-Process を使う。
   - Git Bash だと `/Game/...` の引数が `C:/Program Files/Git/Game/...` に化ける。

### アセットの編集（エディタを閉じたまま。いちばん確実）

- Unreal Python のコマンドレット：
  ```
  UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<file.py> -unattended -nosplash -nop4
  ```
- 例はすべて `SourceArt/Tools/phase13/p16_*.py`〜`p22_*.py`。
  - 既存アセットの上書きインポート（MCP では上書きできない）
  - マテリアルのノード作成・配線（MaterialEditingLibrary）
  - MI のパラメータ
  - マップ上のアクタの値を変えて保存
- マテリアルのエラーは、コマンドレットのログより、パッケージのログ（`Failed to compile Material`）や起動ログの方に出る。

### MCP（エディタを開いているとき）

- 補助スクリプト一式は `SourceArt/Tools/session_tools/`。パスはこのフォルダに書き換え済み。
  - `sh ue.sh call <toolset> <tool> '<json>'`
  - `sh runlib.sh x.py`（`run()` を ProgrammaticToolset で実行。dsllib.py が先頭に付く）
  - `pietest.py start/stop`、`p13pie.py watch/shot`、`p15w.py`（歩行テスト）
  - Python から MCP を呼ぶ：`from uelib import call`、`call(toolset, tool, args)`。結果は returnValue で、失敗すると例外になる。
    - 実行：`MSYS_NO_PATHCONV=1 uv run --no-project -q python x.py`
    - `MSYS_NO_PATHCONV=1` を付けないと、Git Bash が `/Game/...` を `C:/Program Files/Git/Game/...` に変えてしまう。
  - Niagara：
    - ツールセットは `NiagaraToolsets.NiagaraToolset_System`。
    - 中身を見る：`nsdump.py <system> <emitter>...`
    - 保存：`editor_toolset.toolsets.asset.AssetTools` の `save_assets`
    - 新しいエミッタは `AddEmitter` で追加する。テンプレートは `/Niagara/DefaultAssets/Templates/Emitters/Fountain.Fountain`。
- 注意：
  - PIE 中に MCP で船のプロパティを書くと、BP のコンストラクションスクリプトが走り直して Wx が None になる（テストの副作用で、ゲームのバグではない）。
  - メッセージログの窓が前に出ると PIE の画面を隠す。そのため確認は exe でやる。

### exe でのテスト（フォーカスを奪わない・画面全体を撮らない）

- `powershell -File SourceArt/Tools/session_tools/wincap2.ps1 -Out x.png -Keys "F1,B,W:1500"`
  - ゲームのウィンドウにキーを送り、PrintWindow で撮る。`:ms` は押し続ける時間。
- キーを続けて送ると 2 つ目が落ちる。0.5 秒以上あける。
- 動画：`rec.ps1 -Dir <dir> -Plan "1:Space;4:3;24:B;END:70"` で約 40 fps の JPEG を撮り、ffmpeg（choco 版）で MP4 にする。
- `WaveCrest.exe -walkfps` で起動すると、fps を表示する（歩行中は下の行、航海中は上のお知らせ行）。
- 天気は港で Y を押して切り替える。順番は 快晴 → 曇り → 雨 → 霧 → 嵐 → 雪 → 変わる天気。
- 時刻は T で 夕方 → 夜 → 昼。ゲームを終えても天気と時刻は保存される。

### パッケージせずに見た目を試す（エディタの -game）

- `powershell -File SourceArt/Tools/session_tools/gametest.ps1 -Tag v1 -Shots "T,T|Y|Y" [-Exec "r.VolumetricCloud 0"]`
  - エディタ版を `-game -walkfps` で起動し、75 秒待つ。
  - `|` で区切ったキーの組ごとに、送ってから 10 秒後にゲームのウィンドウだけを撮る。
  - 撮った画像は `Saved/Shots/game/<Tag>_<n>.png`。
  - 終わったらゲームを止める。止め方が強制終了なので、天気は保存されないことがある。
- アセットをコマンドレットで変えたら、そのまま試せる。パッケージ（数分）が要らないので、見た目の調整はこちらでやる。
- **F1 は押さない**（エディタ版ではワイヤーフレーム表示になる）。最初の Y は効かないことがある。
- `-Exec` で CVar を渡して切り分けに使う（例：`r.Fog 0,r.VolumetricFog 0` で嵐の雲の形を見る）。
- `wincap2.ps1 -Proc UnrealEditor` でエディタ版も撮れる。最小化されていたら、フォーカスを奪わずに元に戻してから撮る。
- 一覧画像にまとめる：`ffmpeg -start_number 1 -i v1_%d.png -vf "scale=800:450,tile=2x3" -frames:v 1 sheet.png`

### Blender

- 起動：`D:\software\steamapps\common\Blender\blender.exe -b <blend> --python <script> -- args`（Blender 5.3）。
- 座標：Blender (x, y, z) m → Unreal (x, −y, z) × 100 cm。
- FBX の書き出しは、どのスクリプトも同じ設定（axis_forward −Z, axis_up Y, FBX_SCALE_NONE）。
- 船の元データは `SourceArt/CruiseShip.blend`。手作業で作ったもので、生成スクリプトはない。細部は `build_ship_detail.py` が、レイキャストで船体の上に置く。

## 4. よくある落とし穴

- 日本語を含む C++ ファイルは UTF-8 BOM 付きで保存する（Python で `utf-8-sig`）。BOM が無いと、日本語の文字列が化ける。
- RDG でレンダーターゲットのアセットに UAV で直接書くとクラッシュする。自前のテクスチャに書いてから AddCopyTexturePass で写す。
- テクスチャサンプルの ComponentMask でアルファを使うときは、出力を "RGBA" にする（"" は RGB しかない）。
- ボリュームテクスチャのサンプラーは Color 型にする（LinearColor だとコンパイルエラー）。
- Water プラグインの `GetWaveAttenuationFactor` と `OnWavesDataUpdated` は protected。減衰の式は `1 − exp(−水深/(TargetWaveMaskDepth/2))` で、自分で計算している。
- 天候アセット WW_* の HeightScale（嵐は ×2.6）は、昔のゲルストナー波用のかさ上げ。FFT では 0.7〜1.15 に抑えている。
- 実行時にパス文字列で読み込むアセットは、DefaultGame.ini の DirectoriesToAlwaysCook に入れる（Tug・Meshes・Ocean など）。
- 自作の雲マテリアルには、使用フラグ `used_with_volumetric_cloud` が必須。
  - 無いと雲のシェーダーが作られない。その場合、最初のフレームで `GetMaterialDomain() == MD_Volume` の assert が出て落ちる。
  - コマンドレットでのコンパイルは通ってしまうので、気づきにくい。
- 雲のマテリアルについて：
  - 雲のシェーダーはテクスチャのミップ 0 を強制する。細かいノイズは遠くでチラつくので、MipLevel を指定し、ノイズの大きさも km 単位にする。
  - Extinction が強すぎると、1 ステップで光がほぼ遮られる。その結果、雲が点々（市松）に見える。いまは CloudDensity × 4。
  - VolumetricAdvancedMaterialOutput の Conservative Density をつなぐと、空の場所を飛ばせて雲の負荷がほぼ無くなる。多重散乱も、このノードで有効にする。

- Niagara の InitializeParticle の Lifetime を Random（Min／Max）にすると、実行時に寿命が壊れることがあった（−5 万〜＋1 万秒）。寿命は Direct Set にする。粒の数がおかしいときは `fx.Niagara.Debug.Hud Enabled=1 OverviewEnabled=1 OverviewMode=0` で確かめる。
- エディタ版の `-game` では F1 がワイヤーフレーム表示になる。撮影のときに F1 を送らない（exe では操作ガイドの開閉）。
- Shipping の exe ではコンソールコマンド（`Voyage.*` など）が使えない。航海の動きは、エディタ版の `-game` の `-ExecCmds` で試す。
- 世界の航海の外洋では、船を時々戻す（2 km）。そのとき `UVoyageSubsystem::ShiftOrigin` で FFT・雲・航跡の基準点を一緒にずらす。ワールドの位置を使う新しい仕組みを足したら、これも一緒にずらすこと。
- 外洋では、レベルの StaticMeshActor をすべて隠す（港の陸・岸壁など）。新しい静的な物をレベルに置くと、外洋で消える。

## 5. 関連する資料

- 全体のプロンプト：`Prompts/CruiseShipGame_Prompt.md`
- フェーズの設計：
  - Phase7_EngineParts
  - Phase8_Weather
  - Phase9_Realism
  - Phase10_Route
  - Phase11_Autopilot
  - Phase12 / 12b / 12c
  - Phase13_Realism
  - Phase14_HarbourTugs
  - Phase15_VFX
  - Phase16_RealVoyage（世界の航海）
- 次の作業計画（別の AI への引き継ぎプロンプト）：`Prompts/NEXT_AI_PROMPT.md`
- 取扱説明書：`Docs/WAVE_CREST_取扱説明書.md`（共有版：https://claude.ai/artifact/XBHDJ6j4MWNKtywzFauJhA ）
- 作業のコツ：`Prompts/AI_TIPS.md`（Claude のメモリ `~/.claude/projects/C--UnrealProjects-MyProject/memory/` の内容を、どの AI でも読めるように写したもの）
- ほかの AI 向けのルール：リポジトリ直下の `AGENTS.md`（Google Antigravity などが自動で読み込む）

## 6. 終わった作業の記録（フェーズ15 の VFX、2026-11-27）

細かい値や原因の記録。フェーズ16 の記録は `Prompts/Phase16_RealVoyage.md` の 8〜14 章。


1. **しぶき・航跡**（ほぼ完了）。設計は `Prompts/Phase15_VFX.md` の 2 章。
   - **済み（2026-11-27）：**
     - 航跡が実際の軌跡に沿って曲がる。船を中心にした泡のマップ（`RT_WakeA` と `RT_WakeB`、8 km 四方）を `M_WakeUpdate` で毎フレーム描き、水のマテリアルが `Wake Map` として読む。
     - 計算で描く V 字・中央の流れ（直進が前提）は、回頭の速さに合わせて短くした（向きが 20° 変わるまでの長さ、150〜900 m）。
     - 嵐の海面の角ばった白い多角形を消した。原因は、頂点の高さで出す昔の白波（Whitecap Amount）。FFT が動いているときは 0 にした。
     - 船首のしぶきを 3 層にした（`NS_BowSpray`）。作り直しは `session_tools/p24_bowspray.py`（エディタを開いて MCP で実行）。
       - Fountain：水塊。User.Plunge × 260 ＋ Intensity × 12
       - Spray：細かい水滴。速さの向きに伸ばす。Intensity × 300 ＋ Plunge × 900
       - Mist：大きく薄い霧。Intensity × 3 ＋ Plunge × 60
       - `ShipWaveMotionComponent` が `User.Plunge` を渡す。船首が波頭に突っ込むと、すぐ上がって約 1 秒で下がる。突っ込んでいく途中は強め。
     - しぶき用のマテリアル `M_SprayParticle` を作った（`phase13/p24_spray_mat.py`、割り当ては `session_tools/p24_spray_assign.py`）。
       - 光を受ける半透明で、ライティングは Surface Per Pixel。Volumetric にすると、カメラから遠い粒が暗くて見えない。
       - 粒ごとの 3D ノイズで縁をちぎり、水面の近くでは DepthFade で消す。
       - 作り直すときはアセットを消さずに、中のノードだけ作り直す。消すと Niagara からの参照が外れる。
     - 風のしぶき（`NS_StormSpray`）を作り直した（`session_tools/p24_stormspray.py`）。
       - Spray：3〜9 m の泡の幕
       - Fountain：細かい筋
       - `ASeaStateDirector` の 8 つのパッチは、生まれ直すとき、候補 6 か所のうち FFT の折れ込み（`UOceanFFTSubsystem::Folding` ＝ 1 − ヤコビアン）が一番大きい所を選ぶ。強さは「折れ込み × 3 ＋ 0.35」。
     - 確認：
       - 嵐の夕方、波面カメラで風のしぶきが見えた。
       - 凪の船首のしぶきは小さく、遠くからはほとんど見えない（大型船としては自然）。
     - VFX のテクスチャを Blender（numpy）で作った：`SourceArt/Tools/build_vfx_textures.py` → `SourceArt/Textures/VFX/`
       - `T_SprayFlipbook`：4×4 コマ。0〜7 は泡の塊（縁がちぎれ、筋がある）、8〜15 は水滴と短い筋。`M_SprayParticle` が粒ごとにランダムに 1 コマ選ぶ。
       - `T_RainRipple_N`：雨の波紋の法線フリップブック。16 コマ ＝ 1 秒で、1 コマが 2 m 四方。1 枚に約 90 個の輪（〜25 cm）。
     - 取り込みと配線は `phase13/p25_vfx_textures.py`。
       - `M_SprayParticle` を作り直す。
       - `M_WaterWhitecap` の Normal に「波紋 × Rain Ripples × カメラから 60 m 以内」を足す。
     - `ASeaStateDirector` が天候マネージャーの `CRain` を読んで、`Rain Ripples` に `CRain × RainRipples（3）` を渡す。雨で 1.8。
       - 近くの水面が細かくざらつく。一つずつの輪は、波面カメラでもほぼ見えない。現実の雨の海に近い。
   - **残り：**
     - 嵐で船首が突っ込んだときの水塊は、まだはっきり撮れていない。
     - 船首の 5 点で測る突っ込み量は未実装。いまは船首の 1 点だけ。
     - テスト中に、ゲームが徒歩モードやワイヤーフレームで始まることがあった。ゲームのウィンドウが前に出て、ほかのキー入力が入ったためとみられる。撮り直せば直る。
2. **空と光の仕上げ**（ほぼ完了）（`Phase15_VFX.md` の 3 章）
   - **済み（2026-11-27）：** `ASeaStateDirector::UpdateSky`（C++）が毎フレーム、天候マネージャーの CCloud・CFog・CRain・CFogCol と、太陽の高さを読む。
     - 夜：Night は 0〜1。太陽が地平線の上 2° で 0、下 10° で 1 になる。
       - 月：実行時に 2 つ目の指向性ライトを出す。大気の光源 1 番なので、円盤と月明かりの空も描かれる。
         - 太陽の反対側、高さ 35°。明るさは MoonLux（0.8 lux）× Night × 晴れ具合。
         - 主光源の優先度は、太陽 1・月 0。こうしないと「複数の指向性ライト」の警告が毎フレーム出る。
       - 星：カメラのまわりに 50 km の球を出し、`M_NightStars` を貼る。
         - マスク付きの不透明（星の画素だけ）なので、雲が星の手前に重なる。加算の半透明だと、星が雲の上に出てしまう。
         - 星のテクスチャは `build_vfx_textures.py --stars` で作る（4096×2048 の正距円筒図法、約 9000 個と天の川）。
         - アセット・マテリアルは `phase13/p26_night.py`。置き場所は `/Game/CruiseShip/Sky`（DirectoriesToAlwaysCook に追加済み）。
       - 露出：夜は PPV の下限を 6.5 → −2 EV に下げ、露出補正を −1.5 する。
       - 霧の色：BP の霧の色は時刻で変わらない。そのままだと、夜に露出を下げたとき霧が光って見える。夜は ×0.03 にする。
     - 大気：曇り・霧で Mie 散乱を最大 ×(1＋5×もや)、Rayleigh を最大 ×0.5 にする（灰色っぽく霞む）。
     - ボリューメトリックフォグ：雨・霧・厚い曇りのときだけ点ける。Extinction は ×1〜2.5。fps への影響はほぼなし（約 120 fps）。
     - 雲のざらつきを直した：原因は、雲の形を決める 2D テクスチャ（T_CloudPattern と T_CloudMask）。雲のシェーダーはミップ 0 で読むので、細かい模様がそのまま出ていた。ミップ 3 で読むようにした（`p22_clouds.py` の COV_MIP）。
       - 侵食の強さは `Cloud_Detail` パラメータにした。MI_Clouds の値は 0.3。値を変えるのは `p26_cloud_param.py`（環境変数 `CLOUD_PARAM=名前=値`）。
     - 稲妻（済み）：BP の閃光（`Flash`：落雷で 1 になり、毎秒 4 ずつ減る）が立ち上がったとき、カメラから 3〜14 km・高さ 2〜6 km の点を選ぶ。そこを中心に、雲（`M_CloudsWeather`）の `LightningFlash`・`LightningPos` を約 0.7 秒、3 回瞬かせる（幅 1.6 km の光、雲の濃さに比例）。
       - BP は閃光のたびに、太陽に FlashLux、空の光に ＋2 を足す。夜は露出が上がっているので、これで画面全体が真っ白になっていた。
       - C++ が BP より後で太陽と空の光を設定し直し、夜は閃光を ×0.12 にしている。
   - **残り：**
     - 曇り・雨・嵐の夜はかなり暗い（船の明かりだけが見える）。暗すぎるという意見が出たら、MoonLux か NightExposureBias で調整する。
     - 夕方から夜になりかけのころは、地平線の上がオレンジのまま残る。BP の太陽の動きによるもの。
3. **嵐で fps が下がる件**（済み・2026-11-27）
   - 原因：雨（`NS_Rain` の Fall）の粒の寿命が壊れていた。InitializeParticle の Random（0.9〜1.3）が、実行時には −5 万〜＋1 万秒になっていた。
     - 寿命がマイナスの粒はすぐ消えるので、追従カメラでは雨がほとんど見えなかった（約 30 個）。
     - 寿命が数百〜数万秒の粒は消えずに落ち続け、上からのカメラでは 15 万個（CPU で約 10 ms）にたまっていた。
   - 修正：Fall の寿命を Direct Set（雨 1.1 秒・雪 5 秒）にした（`session_tools/p27_fix_lifetime.py`）。
     - 雨は約 3300 個で一定になった。嵐の上からのカメラは、エディタ版で 63〜70 → 113 fps、Shipping の exe で約 40 → 144 fps になった。雨の筋も見えるようになった。
   - 調べ方：`fx.Niagara.Debug.Hud Enabled=1 OverviewEnabled=1 OverviewMode=0` でシステムごとの粒の数を出す。
     - 粒の年齢や寿命は、C++ で `GetSystemInstanceController()->GetSystemInstance_Unsafe()->GetEmitters()` から `GetParticleData()` を読んで調べた（調査用のコードは消してある）。
     - ほかのエミッタ（船首・風のしぶき、航跡、煙）の寿命は正常だった。
4. **VFX の資料を更新**（済み・2026-11-27）：Phase15_VFX.md（2.1・3.1・3.2・5.1 を追加）、README（「VFX：海・しぶき・空」とフォルダ構成）、取扱説明書（ローカル版と共有版の両方。「空と海の見え方」を追加）。
5. **世界の航海（フェーズ16）**（済み・2026-11-27）。設計と結果は `Prompts/Phase16_RealVoyage.md`（8 章：決まったこと、9〜13 章：16a〜16e の結果、14 章：16f）。
   - 遊び方は README の「世界の航海（フェーズ16）」と、取扱説明書の同名の章（ローカル版・共有版）。
