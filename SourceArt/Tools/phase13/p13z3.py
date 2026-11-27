MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def nm(e):
    return e["refPath"].split(".")[-1] if isinstance(e, dict) and e.get("refPath") else str(e)[:80]
def run():
    out = {}
    m = ref("/Water/Materials/WaterSurface/Water_Material.Water_Material")
    for p in ["MP_BaseColor", "MP_Roughness", "MP_Normal", "MP_WorldPositionOffset", "MP_Specular", "MP_Opacity", "MP_EmissiveColor", "MP_CustomData0", "MP_CustomData1", "MP_MaterialAttributes"]:
        try:
            out[p] = str(call(MT + "get_property_input", material=m, material_property=p)["returnValue"])[:300]
        except Exception as e:
            out[p] = "ERR " + str(e)[:120]
    return out
