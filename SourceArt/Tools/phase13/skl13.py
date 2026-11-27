SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 海と船の見た目（フェーズ13）
- 波は WW_Calm/Moderate/Rough/Storm の生成器 UJonswapWaveGenerator（C++）で作る。エンジンの GerstnerWaterWaveGeneratorSpectrum は中身が空で波を作らない。生成器の値を変えたら、WW の GerstnerWaterWaves_0 に何か書いて（MaxWaveHeight など）RecomputeWaves を走らせる
- 船の揺れは WaveMotion（UShipWaveMotionComponent）が水体の GetWaveInfoAtPosition で決める。BP のサイン波の揺れ（RollAmplitude など）は見た目には使われない
- 海の見た目の風連動は SeaStateDirector（C++）。海のマテリアルは M_WaterWhitecap（Water_Material の複製、白波追加）→ MI_WaterOceanBase → MI_Water_Ocean
- 海の TargetWaveMaskDepth は 1。大きくすると GPU の波だけが小さくなり、揺れとずれる
- 船体の PBR は M_ShipPBR（座標投影、UV 不要）。マーキングのデカールは ShipMarkings（C++ の既定値で位置を持つ）。BP 部品テンプレートの値は、置いた船に反映されないことがあるので、位置などは C++ の既定値か BP の新規部品で持たせる
- エディタ上の WW の差し替えは GPU に完全には反映されない。海の見た目は PIE で確認する
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("C++ は Source/MyProject の航路計画・自動操船・内装の組み立てだけ", "C++ は Source/MyProject の航路計画・自動操船・内装の組み立て・海（波の生成・揺れ・海の見た目）・船体のマーキングだけ")
    if "## 海と船の見た目（フェーズ13）" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "len": len(ins)}
