MT = "editor_toolset.toolsets.material.MaterialTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    out = {}
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    br = mk = None
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        n = e["refPath"].split(":")[-1]
        if n.startswith("MaterialExpressionBreakMaterialAttributes"): br = e
        if n.startswith("MaterialExpressionMakeMaterialAttributes"): mk = e
    for i in range(8):
        call(MT + "connect_expressions", from_expression=br, from_output_name="CustomizedUV%d" % i, to_expression=mk, to_input_name="CustomizedUVs_%d" % i)
    out["mk_inputs"] = str(call(MT + "get_expression_inputs", material_or_function=m, expression=mk)["returnValue"])[:1500]
    out["compile"] = call(MT + "recompile", material_or_function=m)["returnValue"]
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Materials/Water/M_WaterWhitecap"])
    return out
