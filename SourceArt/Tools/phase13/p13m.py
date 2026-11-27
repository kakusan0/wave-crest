AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    ship = ref(LV + "BP_CruiseShip_C_6")
    comps = call(AC + "get_components", actor=ship, component_type=None)["returnValue"]
    out["comps"] = [c["refPath"].split(".")[-1] for c in comps]
    for c in comps:
        nm = c["refPath"].split(".")[-1]
        if nm in ("BowSpray", "Wake", "WakeFX", "BowSprayFX") or "Spray" in nm or "Wake" in nm:
            out[nm] = call(OB + "get_properties", instance=c, properties=["Asset", "RelativeLocation"])["returnValue"][:400]
    wx = call("editor_toolset.toolsets.scene.SceneTools.find_actors", name="WeatherManager")["returnValue"] if False else None
    return out
