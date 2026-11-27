MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    out = {}
    m = ref("/Water/Materials/WaterSurface/Water_Material.Water_Material")
    ex = call(MT + "get_expressions", material_or_function=m)["returnValue"]
    out["classes"] = sorted(set(e["refPath"].split(":")[-1].rstrip("0123456789").rstrip("_") for e in ex))
    for e in ex:
        n = e["refPath"].split(":")[-1]
        if "MaterialAttributes" in n:
            pl = json.loads(call(OB + "list_properties", instance=e)["returnValue"])
            keys = [k[0].upper() + k[1:] for k in pl if "attribute" in k.lower()]
            out[n] = call(OB + "get_properties", instance=e, properties=keys)["returnValue"][:700]
    sw = ref("/Water/Materials/WaterSurface/Water_Material.Water_Material:MaterialExpressionStaticSwitchParameter_6")
    out["sw_in"] = str(call(MT + "get_expression_inputs", material_or_function=m, expression=sw)["returnValue"])[:600]
    return out
