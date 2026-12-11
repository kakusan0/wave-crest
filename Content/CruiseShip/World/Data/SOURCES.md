# 世界の航路データの出典（フェーズ16a、2026-11-27 取得）

| ファイル | 出典 | ライセンス |
|---|---|---|
| raw/marnet_plus_20km.gpkg | Eurostat SeaRoute（https://github.com/eurostat/searoute）の海上ネットワーク marnet | EUPL-1.2（raw/searoute_LICENSE.txt） |
| raw/ports/ne_10m_ports.* | Natural Earth（https://www.naturalearthdata.com/）Ports 1:10m | パブリックドメイン |
| raw/land/ne_50m_land.* | Natural Earth Land 1:50m | パブリックドメイン |

作ったもの（`SourceArt/Tools/phase16/build_world.py`、Blender で実行）：
- `sea_nodes.csv`・`sea_edges.csv`：marnet から作った航路網のグラフ。EUPL-1.2 の派生物なので、配布するときは出典とライセンスを添える。
- `ports.csv`：Natural Earth の港（scalerank ≤ 5 と、客船がよく使う数港）。Natural Earth に無い主な港（釜山・仁川・那覇・博多・済州・ヴェネツィア・ジェノヴァ・ナポリ・リスボン・コペンハーゲン）は、名前と位置だけを足した。
- `T_WorldMap.png`：Natural Earth の陸地から描いた世界地図（正距円筒図法、4096×2048）。
- `routes_sample.json`・`T_WorldMap_check.png`：確認用の航路。
- `land_50m.bin`（v0.26）：Natural Earth Land 1:50m を三角形に分けたもの（`SourceArt/Tools/phase16/build_land_vec.py`、Blender で実行）。世界地図を拡大したときに陸地と海岸線を図形で描く。パブリックドメイン。
