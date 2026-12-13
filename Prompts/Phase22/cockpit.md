# 操縦席とヘルメット表示

機体の組み立てに使うファイルは `Content/CruiseShip/Jet/Data/F35B_parts_cockpit.json`。Blender はメートルで左が +Y、UE はセンチメートルで右が +Y。変換は `f35b_common.pivot` にまとめてある。

## モデル

- `f35b_cockpit.py` の `build_cockpit` で床、側壁、コンソール、計器フードとペダルを作る。左右のペダルは上の軸を原点に独立した FBX に出し、軸は固定側に残す。スティックは台座、スロットルはスライド部を原点とする。
- `build_pcd` は横長画面の枠とガラスを分ける。表示用の UV はガラスの全面を使う。座席やカメラの位置を調整するときは `EYE` と `PCD_C` を同時に確認する。
- 作り直すときは `build_f35b.py -- --only cockpit` を Blender のバックグラウンドモードで実行する。UE の `p22_import_jet.py` は環境変数 `P22_ONLY=Cockpit,PedalL,PedalR,Stick,Throttle,Canopy,PcdBezel,PcdGlass,Seat` で絞れる。再出力時に上書きされるローカル変更を先に確認する。

## ゲーム内の確認

`AJetPawn::UpdateCockpit` で入力に追従させ、`UJetViewComponent` が表示を更新する。展示機の画面は機体の位置・姿勢のみ。プレイヤー機の画面下段は燃料残量、設定割合、脚の状態。設定割合はモードによって設定速度または出力を表す。H でヘルメット表示を切り替える。F3 の撮影モードでは重ねた表示を隠し、機体に組み込んだ画面は残す。

2026-12-13 に `p22_jet.ps1 -Tag helmetA -Cockpit` を実行。39 パーツを読み込み、昼夜の切替と帰船を確認した。画像は `Saved/Shots/game/helmetA_night.png`、`helmetA_clear.png`、`helmetA_day.png`、ログは `Saved/Logs/g_helmetA_20261213_102934.log`。夜の甲板で VSM 負荷警告あり。通常視点から足元のペダルは見えない。
