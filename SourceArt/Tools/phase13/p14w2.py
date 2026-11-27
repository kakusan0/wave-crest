MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    out = {}
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    ship = None
    masks = []
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        n = e["refPath"].split(":")[-1]
        if n.startswith("MaterialExpressionVectorParameter"):
            if json.loads(call(OB + "get_properties", instance=e, properties=["ParameterName"])["returnValue"])["ParameterName"] == "Wake Ship":
                ship = e
        if n.startswith("MaterialExpressionComponentMask"):
            masks.append(e)
    outs = call(MT + "get_expression_output_names", expression=ship)["returnValue"]
    out["outs"] = outs
    rgba = [o for o in outs if o.upper() in ("RGBA",)]
    for e in masks:
        ins = call(MT + "get_expression_inputs", material_or_function=m, expression=e)["returnValue"]
        if ins and isinstance(ins[0].get("expression"), dict) and ins[0]["expression"].get("refPath") == ship["refPath"]:
            p = json.loads(call(OB + "get_properties", instance=e, properties=["B", "A"])["returnValue"])
            if p["B"] and p["A"]:
                call(MT + "connect_expressions", from_expression=ship, from_output_name=rgba[0] if rgba else outs[-1], to_expression=e, to_input_name="")
                out["fixed"] = e["refPath"].split(":")[-1]
    try:
        call(MT + "recompile", material_or_function=m)
        out["compile"] = "ok"
    except Exception as ex:
        out["compile"] = str(ex)[:600]
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Materials/Water/M_WaterWhitecap"])
    return out
