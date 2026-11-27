SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 船内を歩くモード
- BP_CruiseShip の Walk（UShipWalkComponent）が、デッキ7（床 z 21m・x -8〜42m）の部屋を ARoomBuilder で作って ShipBody に付ける。部屋の配置とドアは C++ の既定値。部屋を足すときは、上部構造の窓の帯（3m おき・側面は |y| 15.3m）に合わせる
- 部屋は乗客の近く（22m）だけ作る。隣と共有する壁は OmitWalls で省く。動く部屋は bMovable、影と距離場はオフ
- 船体と内装の部品は Complex as Simple で当たる（ドアの開口を通るため）
- PIE の fps は低く出る。速さは exe（-walkfps）で測る。C++ に UPROPERTY を足したら、パッケージの前にエディタをビルドする
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("・海（波の生成・揺れ・海の見た目）・船体のマーキングだけ", "・海（波の生成・揺れ・海の見た目）・船体のマーキング・船内を歩くモードだけ")
    if "## 船内を歩くモード" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    return {"r": call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]}
