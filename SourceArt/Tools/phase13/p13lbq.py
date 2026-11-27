MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    m = ref("/Game/CruiseShip/Materials/Decals/MI_Decal_LB01.MI_Decal_LB01")
    out = {"tex": call(MI + "get_texture_parameter", instance=m, name="Tex")["returnValue"]}
    for k in ("Cols", "Rows", "Cell", "Opacity"):
        out[k] = call(MI + "get_scalar_parameter", instance=m, name=k)["returnValue"]
    t = ref("/Game/CruiseShip/Materials/Decals/T_Decal_Numbers.T_Decal_Numbers")
    out["texprops"] = call(OB + "get_properties", instance=t, properties=["SRGB", "CompressionSettings", "AddressX", "AddressY"])["returnValue"]
    return out
