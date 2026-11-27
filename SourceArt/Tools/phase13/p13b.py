SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."


def props(o, names):
    try:
        return call(OB + "get_properties", instance=o, properties=names)["returnValue"][:900]
    except Exception as e:
        return "ERR " + str(e)[:200]


def run():
    out = {}
    W = "/Game/CruiseShip/Weather/"
    ww = ref(W + "WW_Moderate.WW_Moderate")
    out["ww_props"] = [p["name"] if isinstance(p, dict) else p for p in call(OB + "list_properties", instance=ww)["returnValue"]][:40]
    out["ww"] = props(ww, ["GerstnerWaveGenerator"])
    ocean = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.WaterBodyOcean_2")
    comps = call(AC + "get_components", actor=ocean, component_type=None)["returnValue"]
    out["ocean_comps"] = [c["refPath"].split(".")[-1] for c in comps]
    for c in comps:
        if "WaterBodyOcean" in c["refPath"].split(".")[-1] or "Ocean" in c["refPath"].split(".")[-1]:
            out["ocean_comp_mat"] = props(c, ["WaterMaterial", "WaterHLODMaterial", "UnderwaterPostProcessMaterial", "WaterInfoMaterial"])
    pp = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.PostProcessVolume_0")
    out["pp"] = props(pp, ["Settings", "bUnbound"])
    return out
