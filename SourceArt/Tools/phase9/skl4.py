SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 操船モード（リアルさ）
- 運動モデルは BP_CruiseShip の UpdateShip。テレグラフ/舵は「号令(OrderL/OrderR/OrderRudder)→復唱の遅れ→実行(ExecL/ExecR/ExecRudder)」。TelegraphStep は実行中の左舷の段で、HUD 用
- 主機は左右別の回転 RpmL/RpmR、推力 ShaftFL/FR、速度は 推力−速度²−0.15速度 で積分する。前進↔後進は回転 0 で RevDelay 待つ
- プリセットの数値は DataAsset /Game/CruiseShip/Data/DA_Realism_<Casual|Standard|Real>。ApplyRealism が Ship|Realism の R* 変数へ写す。値を BP に直書きしない
- 速度・回頭を変える処理を足すときは、UpdateShip の後で CurrentSpeed を直接クランプする（UpdateFuel・UpdateWeather と同じ方式）。ピボット点の回転補正は UpdateShip 内だけで行う
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    if "## 操船モード" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "len": len(ins)}
