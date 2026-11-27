OB = "editor_toolset.toolsets.object.ObjectTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    comps = call(AC + "get_components", actor=ref(LV + "BP_CruiseShip_C_6"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]
    out["n"] = len(comps)
    for c in comps[:4] + comps[-2:]:
        out[c["refPath"].split(".")[-1]] = call(OB + "get_properties", instance=c, properties=["DecalMaterial", "DecalSize", "RelativeLocation", "RelativeRotation"])["returnValue"][:400]
    return out
