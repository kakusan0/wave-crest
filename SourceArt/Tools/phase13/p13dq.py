OB = "editor_toolset.toolsets.object.ObjectTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    comps = call(AC + "get_components", actor=ref(LV + "BP_CruiseShip_C_6"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]
    for c in comps:
        out[c["refPath"].split(".")[-1]] = call(OB + "get_properties", instance=c, properties=["DecalMaterial", "DecalSize", "RelativeLocation", "RelativeRotation", "bVisible", "FadeScreenSize"])["returnValue"][:500]
    m = ref("/Game/CruiseShip/Materials/Decals/M_ShipDecal.M_ShipDecal")
    out["mat"] = call(OB + "get_properties", instance=m, properties=["MaterialDomain", "BlendMode"])["returnValue"]
    return out
