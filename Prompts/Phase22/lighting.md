# Phase 22 の照明確認

甲板灯は `AAssaultShipActor`、機体内の補助灯と露出は `UJetViewComponent` が制御する。キャノピーの内側と外側は視点を切り替えるときに材質の値を変える。操縦席での確認は甲板の白線、水平線、計器の数字を一枚に収める。

夜間の比較は次のコマンドで行える。

```powershell
powershell -File SourceArt/Tools/phase22/p22_show.ps1 -Tag lightAB -Time night -Steps "Jet.Show deck+Jet.View cockpit|Jet.DeckLights 0|Jet.DeckLights -1+Jet.DeckLightScale 0.25"
```

通常・消灯・25% の順に比較する。消灯時も計器盤は読めるが、外からの照り返しと甲板線の明るさも変わる。夜間はパネルの補助灯を下げている。影描画の負荷警告は `Saved/Logs` で `Non-Nanite Marking Job Queue overflow` を検索して確認する。
