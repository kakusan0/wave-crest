MT = "editor_toolset.toolsets.material.MaterialTools."
def run():
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    ex = {e["refPath"].split(":")[-1]: e for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]}
    mk = [e for k, e in ex.items() if k.startswith("MaterialExpressionMakeMaterialAttributes")][0]
    brk = [e for k, e in ex.items() if k.startswith("MaterialExpressionBreakMaterialAttributes")][0]
    call(MT + "connect_expressions", from_expression=brk, from_output_name="OpacityMask", to_expression=mk, to_input_name="OpacityMask")
    call(MT + "recompile", material_or_function=m)
    ins = call(MT + "get_expression_inputs", material_or_function=m, expression=mk)["returnValue"]
    return {"om": [i for i in ins if i["input_name"] == "OpacityMask"]}
