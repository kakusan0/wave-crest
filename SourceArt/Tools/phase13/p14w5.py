MT = "editor_toolset.toolsets.material.MaterialTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    ex = {e["refPath"].split(":")[-1]: e for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]}
    mk = [e for k, e in ex.items() if k.startswith("MaterialExpressionMakeMaterialAttributes")][0]
    call(MT + "connect_expressions", from_expression=ex["MaterialExpressionMultiply_26"], from_output_name="", to_expression=mk, to_input_name="OpacityMask")
    call(MT + "recompile", material_or_function=m)
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Materials/Water/M_WaterWhitecap"])
    return {"ok": 1}
