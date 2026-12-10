# itch.io のページの文（WAVE CREST 波頭）

itch.io の「Create new project」の欄に、そのまま貼るための文です。日本語と英語を並べて 1 ページにします（itch.io のページは 1 つの言語しか持てないため）。

## 出すまでの手順

あなたがすること（アカウントと鍵はあなたのもの。私は触りません）：
1. itch.io のアカウントを作る（無ければ）。
2. 「Create new project」で下の「欄の値」と「本文」を入れ、カバーとスクリーンショット（このフォルダの `cover.png`・`shot1〜5.png`）を上げる。**Visibility は Draft のまま**保存する。
3. butler を入れる（[公式の説明](https://itch.io/docs/butler/installing.html)。itch.io のアプリからでも、zip からでも）。PATH に通す。
4. `butler login` を 1 回だけ実行する（ブラウザで許可する。鍵は `%USERPROFILE%\.config\itch\` に置かれ、リポジトリには入らない）。
5. 私に「ユーザー名/wave-crest」を伝える。

私がすること：
6. `powershell -File SourceArt/Tools/installer/publish_itch.ps1 -Target <ユーザー名>/wave-crest -DryRun` で確かめてから、`-DryRun` なしで上げる（チャンネル `windows-installer`、版は ProjectVersion）。
7. Draft のページで、ファイルが Windows として出ていることを確かめてもらい、Public にするのはあなた。

## 欄の値

| 欄 | 値 |
| --- | --- |
| Title | WAVE CREST 波頭 |
| Project URL | `wave-crest`（`https://<あなたのユーザー名>.itch.io/wave-crest`） |
| Short description（短い説明） | Steer a 300 m cruise ship — or a fictional nuclear submarine — through real ports, real distances and real weather. / 300 m の客船と架空の潜水艦で、本物の港と天気の海を航海する。 |
| Classification | Games |
| Kind of project | Downloadable |
| Release status | In development |
| Pricing | No payments（無料。投げ銭なし） |
| Uploads | `windows`（ポータブル版・itch.io アプリ自動差分更新対応）＋ `windows-installer`（インストーラ版）。`publish_itch.ps1` で両方上げる |
| Genre | Simulation |
| Tags | ship, sailing, simulation, submarine, ocean, weather, 3D, singleplayer, voice-control, ai |
| AI generation disclosure | Yes（下の「AI について」を参照。itch.io の欄で、どれに AI を使ったかを選ぶ） |
| Custom noun | game |
| Platforms | Windows |
| Languages | Japanese（English は一部） |
| Inputs | Keyboard, Mouse, Microphone |
| Accessibility | — |
| Cover image | `Docs/itch/cover.png`（630×500） |
| Screenshots | `Docs/itch/shot1.png`〜`shot5.png` |
| Trailer | YouTube などに上げた動画の URL（`Movies/WaveCrest_Sailing.mp4` を上げる場合） |
| Visibility | 最初は Draft（下書き）→ 確かめてから Public |

## 本文（Description）

```
WAVE CREST 波頭

全長 300 m の豪華客船を、自分で操船するゲームです。
港を出て 3 つのゲートを通り、岸壁に着岸すればクリア。世界地図を開けば、実在の約 250 の港のあいだを、本物の距離と、その場所の実際の天気の中で航海できます。
港で F2 を押すと、架空の原子力潜水艦にも乗り換えられます。潜航・魚雷・ソナー、そして AI の乗員に声で号令を出せます。

■ できること
・客船の操船：テレグラフと舵、スラスター、タグボート、自動操船と自動着岸
・天気：快晴から嵐・雪まで。FFT で作った波、船首のしぶき、旋回で曲がる航跡、夜の星と月
・世界の航海：最大 7 港の寄港地、外洋の燃料、ほかの船とレーダー、×1000 までの早送り
・船内を歩く：客室・ダイニング・カジノ（スロット／ルーレット／ブラックジャック／バカラ／ポーカー）・甲板
・潜水艦：潜航（試験深度 490 m）、魚雷・巡航ミサイル・デコイ・機雷、ソナー、護衛艦と対潜戦、水中の見え方
・AI の乗員（入れたときだけ）：Q を押してマイクで号令 →「面舵いっぱい」「深さ 150」「方位 090、距離 5 キロに魚雷発射」。副長はパソコンの中で動く AI です

■ 動く環境
・Windows 10／11（64 ビット）
・DirectX 12 に対応した GPU（無いと、起動時に案内が出て終わります）
・空き容量：ゲームだけ 約 0.6 GB、AI の乗員も入れると 約 7〜8 GB
・AI の乗員：NVIDIA の GPU（VRAM 6 GB 以上）をおすすめします。声の号令は NVIDIA の GPU が要ります

■ 入れ方
【おすすめ：itch.io 公式アプリで自動アップデート（ポータブル版）】
1. itch.io 公式アプリ（https://itch.io/app ）をインストールして起動します。
2. アプリ内でこのページを開き、「インストール」から `wave-crest-windows.zip`（ポータブル版）を選びます。
3. 以降はアプリから起動するだけで、新しいバージョンが出たときに変更分だけ自動で差分アップデートされます。

【AI 乗員パックもまとめて入れる場合（インストーラ版）】
1. `WAVE_CREST_Setup_<版>.exe` を落として開きます。管理者の権限は要りません。
2. コード署名をしていないので、Windows の SmartScreen が出たら「詳細情報」→「実行」を押します。
3. 「ゲームだけ」か「すべて（AI の乗員つき）」を選びます。AI の乗員（約 5.9 GB）は、セットアップ中にそれぞれの配布元から落とします（回線しだいで約 30 分）。あとから入れることもできます。

■ インターネットとプライバシー
・天気のために、ゲームの中の船の位置（緯度・経度）を Open-Meteo に送ります。名前やパソコンの情報は送りません。
・マイクの声と AI は、すべてあなたのパソコンの中で処理します。外には送りません。マイクは Q を押している間だけ使います。

■ 使っているもの
・Unreal Engine 5.8 で作りました。船・港・潜水艦は Blender で作った架空のもので、実在の船・会社・ロゴは出てきません。
・天気：Open-Meteo（CC BY 4.0）／航路網：Eurostat SeaRoute（EUPL-1.2）／地図と港：Natural Earth
・AI の乗員：llama.cpp と Qwen3.5-4B、whisper.cpp、AivisSpeech Engine（LGPL-3.0）と AivisHub の声（ACML 1.0、声の作者は VOICES.md。非公式の利用で、話者ご本人とは関係ありません）。ライセンスはインストール先の NOTICES.txt と CrewAI\licenses にあります。

■ まだできないこと
・客船の効果音はまだありません（潜水艦の音はあります）。
・開発中です。操作や中身は変わることがあります。
・取扱説明書：インストール先フォルダの `取扱説明書.md` に入っています。

---

WAVE CREST

Steer a 300 m cruise liner yourself. Leave the harbour, pass three buoy gates and berth at the terminal to clear the mission. Open the world map to sail between about 250 real ports, over real distances, in the real weather of that place and time.
Press F2 in port to switch to a fictional nuclear submarine: dive, fire torpedoes, use sonar — and give orders to an AI crew by voice.

Features
- Ship handling: telegraph, rudder, thrusters, tugboats, autopilot and auto-berthing
- Weather from clear skies to storms and snow, with an FFT ocean, bow spray, a curving wake, and stars and moon at night
- World voyages with up to 7 ports of call, fuel at sea, other ships, radar, and time skip up to x1000
- Walk inside the ship: cabins, dining, a playable casino (slots, roulette, blackjack, baccarat, stud poker) and the decks
- Submarine: diving (test depth 490 m), torpedoes, cruise missiles, decoys, mines, sonar, escort destroyers & ASW combat, and an underwater view
- AI crew (optional): hold Q and speak orders into your microphone. The executive officer is an AI that runs on your PC. Voice orders are in Japanese.

Requirements
- Windows 10 / 11 (64-bit)
- A DirectX 12 graphics card (without one, the game shows a message and closes)
- Disk: about 0.6 GB for the game, about 7-8 GB with the AI crew
- AI crew: an NVIDIA GPU with 6 GB of VRAM or more is recommended; voice orders need an NVIDIA GPU

Install
Recommended (automatic delta updates via the itch.io app):
1. Install and open the itch.io desktop app (https://itch.io/app).
2. Open this page in the app and click "Install", choosing `wave-crest-windows.zip` (portable build).
3. Launch from the itch.io app — future updates are downloaded and applied automatically as small delta patches.

Standalone installer (includes optional AI crew pack downloader):
1. Download and run WAVE_CREST_Setup_<version>.exe. No administrator rights are needed.
2. The installer is not code-signed. If Windows SmartScreen appears, click "More info" and then "Run anyway".
3. Choose "Game only" or "Everything" (with the AI crew). The AI crew (about 5.9 GB) is downloaded from its original sources during setup (about 30 minutes, depending on your connection). You can add it later.

Internet and privacy
- For the weather, the game sends the in-game position of your ship (latitude and longitude) to Open-Meteo. Your name and information about your PC are not sent.
- Your voice and the AI are processed entirely on your PC and are never sent anywhere. The microphone is used only while you hold Q.

Credits
- Made with Unreal Engine 5.8. The ships, harbours and submarine were made in Blender and are fictional; no real ships, companies or logos appear.
- Weather: Open-Meteo (CC BY 4.0). Sea routes: Eurostat SeaRoute (EUPL-1.2). Map and ports: Natural Earth.
- AI crew: llama.cpp with Qwen3.5-4B, whisper.cpp, AivisSpeech Engine (LGPL-3.0) and voices from AivisHub (ACML 1.0; creators in VOICES.md; unofficial use, not affiliated with the speakers). Licences are in NOTICES.txt and CrewAI\licenses in the install folder.

Not yet
- The cruise ship has no sound effects yet (the submarine does).
- The game is in development; controls and content may change.
- The menus and the manual are in Japanese.
```

## AI について（itch.io の AI の欄）

itch.io は、生成 AI を使った物があるかを聞きます。正直に答えます。
- ゲームの中で動く AI：副長（Qwen3.5-4B）、音声認識（whisper）、乗員の声（AivisSpeech と AivisHub の声）。
- 作るのに使った AI：コードとスクリプト、文章の多くは AI（Claude）と一緒に書いた。
- 船・港・潜水艦のメッシュは、Blender の Python スクリプトで作った（生成 AI の画像や 3D モデルは使っていない）。音はプログラム（numpy）で合成した。

## 出す前に確かめること

- [x] 乗員の声 6 つの条件（12-09：6 つとも ACML 1.0 で独自の条項なし。営利・非営利とも可、クレジットは任意。`Installer_Spec.md` 10 節）。
- [ ] Open-Meteo：無料の API は商用でない使い方だけ。無料で配り、寄付も付けないので今のまま。
- [ ] ページの文の「動く環境」と大きさを、出す版のインストーラで合わせる。
