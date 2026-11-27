OB = "editor_toolset.toolsets.object.ObjectTools."
MT = "editor_toolset.toolsets.material.MaterialTools."
def run():
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    out = {"p": call(OB + "get_properties", instance=m, properties=["BlendMode", "ShadingModel", "OpacityMaskClipValue", "bUseMaterialAttributes"])["returnValue"]}
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        n = e["refPath"].split(":")[-1]
        if n.startswith("MaterialExpressionLinearInterpolate"):
            out[n] = str(call(MT + "get_expression_inputs", material_or_function=m, expression=e)["returnValue"])[-220:]
    return out
