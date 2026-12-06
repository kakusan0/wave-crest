SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 航路計画（C++）
- 航路計画だけ C++（Source/MyProject の ARoutePlanner。レベルに RoutePlanner として1つ置く）。航路の計算・海図の操作・ガイド・航海中の追従は C++ 側。WBP_Chart（見た目）と船の入力・StartMission・GrantReward は Blueprint から Route|関数名 で呼ぶ
- 水深と提案航路は SourceArt/Tools/chartgen.py の水深関数から作る（海底メッシュ・海図画像も同じ関数）。作り直したら Saved/ChartData にコピーし、RoutePlanner の DepthGrid と SuggestHarbor/SuggestFree に流し込む
- 大きな処理（ループや配列が要るもの）を Blueprint の DSL で書かない。数百ノードを超えるとエディタが数分止まる。C++ に足すか、小さな関数に分けて書き込みごとに保存する
- C++ を変えたらエディタを閉じて Build.bat WaveCrestEditor Win64 Development でビルドする（Visual Studio 2022 以降が必要）
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("プロジェクトは Blueprint のみ（C++ を足す場合はユーザーに相談）", "ロジックは Blueprint 中心。C++ は Source/MyProject の航路計画だけ（新しく C++ を足す場合はユーザーに相談）")
    if "## 航路計画（C++）" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "len": len(ins), "bp_only_left": "Blueprint のみ（" in ins}
