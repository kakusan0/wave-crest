AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    for a in ("StaticMeshActor_0", "StaticMeshActor_3", "StaticMeshActor_4", "StaticMeshActor_8", "StaticMeshActor_9", "StaticMeshActor_11"):
        have = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=ref(LV + a), component_type=None)["returnValue"]]
        if not any("WaterTerrain" in h for h in have):
            out[a] = call(AC + "add_component", owner=ref(LV + a), component_type=ref("/Script/Water.WaterTerrainComponent"), name="WaterTerrain")["returnValue"]
    oc = ref(LV + "WaterBodyOcean_2.WaterBodyOceanComponent")
    call(OB + "set_properties", instance=oc, values=json.dumps({"TargetWaveMaskDepth": 1500.0}))
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])
    return out
