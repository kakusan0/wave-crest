SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 自動操船（C++）
- 自動操船は C++ の UShipAutopilotComponent（BP_CruiseShip の部品 ShipAutopilot）。船の BP 変数（OrderL/OrderR・OrderRudder/RudderInput・ThrusterInput）をリフレクションで書き換えて操船する。船の変数名を変えたら C++ 側の名前も直す
- プレイヤーが舵・テレグラフ・スラスターを触ったら、その系統の自動を外す（書いた値と違えば手動操作とみなす）
- 着岸は「岸壁の線」への誘導。接近中は 4kn 以上を保って舵を効かせる。線に乗れなければ中止して手動に戻す
- 報酬倍率 RewardMul（手動着岸 ×1.1／自動着岸 ×0.8）を GrantReward が掛ける
- 早送りは TimeWarp（要求値）と実際の時間の速さを分け、警告・着岸・海図表示・低速では等速にする
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("C++ は Source/MyProject の航路計画だけ", "C++ は Source/MyProject の航路計画と自動操船だけ")
    if "## 自動操船（C++）" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "len": len(ins)}
