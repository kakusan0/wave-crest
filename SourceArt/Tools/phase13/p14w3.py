MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
MODE = open("C:/UnrealProjects/MyProject/Saved/p13/mode.txt", "r").read().strip()
def run():
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    ex = {e["refPath"].split(":")[-1]: e for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]}
    mk = [e for k, e in ex.items() if k.startswith("MaterialExpressionMakeMaterialAttributes")][0]
    brk = [e for k, e in ex.items() if k.startswith("MaterialExpressionBreakMaterialAttributes")][0]
    ins = call(MT + "get_expression_inputs", material_or_function=m, expression=mk)["returnValue"]
    om = [i for i in ins if i["input_name"] == "OpacityMask"][0]["expression"]
    om_ins = call(MT + "get_expression_inputs", material_or_function=m, expression=ref(om["refPath"]))["returnValue"]
    keep = [i for i in om_ins if i["input_name"] == "B"][0]["expression"]
    if MODE == "keep":
        call(MT + "connect_expressions", from_expression=ref(keep["refPath"]), from_output_name="", to_expression=mk, to_input_name="OpacityMask")
    elif MODE == "orig":
        call(MT + "connect_expressions", from_expression=brk, from_output_name="OpacityMask", to_expression=mk, to_input_name="OpacityMask")
    call(MT + "recompile", material_or_function=m)
    return {"om": om["refPath"].split(":")[-1], "keep": keep["refPath"].split(":")[-1], "om_ins": str(om_ins)[:400]}
