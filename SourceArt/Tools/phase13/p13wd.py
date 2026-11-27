MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    out = {}
    m = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap")
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        n = e["refPath"].split(":")[-1]
        if "MaterialAttributes" in n:
            out[n] = [call(MT + "get_expression_output_names", expression=e)["returnValue"], call(MT + "get_expression_input_names", expression=e)["returnValue"],
                      call(OB + "get_properties", instance=e, properties=["AttributeGetTypes"] if "Get" in n else ["AttributeSetTypes"])["returnValue"]]
    return out
