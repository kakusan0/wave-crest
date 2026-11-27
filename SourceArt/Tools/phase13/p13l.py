MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    out = {}
    c = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.WaterBodyOcean_2.WaterBodyOceanComponent")
    out["mat"] = call(OB + "get_properties", instance=c, properties=["WaterMaterial", "UnderwaterPostProcessMaterial", "WaterHLODMaterial", "WaterStaticMeshMaterial"])["returnValue"]
    m = ref("/Water/Materials/WaterSurface/Water_Material_Ocean.Water_Material_Ocean")
    ps = call(MI + "list_parameters", material=m)["returnValue"]
    out["n"] = len(ps)
    out["params"] = " | ".join("%s:%s" % (p["type"][0], p["name"]) for p in ps)
    return out
