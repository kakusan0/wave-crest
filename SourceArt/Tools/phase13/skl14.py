SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("- 海の TargetWaveMaskDepth は 1。大きくすると GPU の波だけが小さくなり、揺れとずれる",
        "- 水深は海底・岸壁などに付けた WaterTerrain コンポーネントから取る（新しい海底や陸を置いたら付ける）。TargetWaveMaskDepth は 1500。WaveMotion は海底へのトレース（複雑コリジョン）で同じ水深を使う\n- 航跡・舷側の泡・船体内の水の除去は M_WaterWhitecap のノード（Wake Ship / Wake Strength / Wake Length）で、SeaStateDirector が船から値を渡す")
    ins = ins.replace("- エディタ上の WW の差し替えは GPU に完全には反映されない。海の見た目は PIE で確認する",
        "- エディタで WW を差し替えたら、水体のプロパティ（MaxWaveHeightOffset など）を1つ書き換えると GPU の波が更新される。揺れ・航跡・霧は PIE で確認する\n- 水のマテリアルを変えると、シェーダーのコンパイル中は海が消えて見える。ShaderCompileWorker が終わってから撮る")
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "has": "WaterTerrain" in ins}
