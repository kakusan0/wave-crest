OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
W = "/Game/CruiseShip/Weather/"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"


def run():
    out = {}
    comps = call(AC + "get_components", actor=ref(LV + "BP_CruiseShip_C_6"), component_type=None)["returnValue"]
    out["motion"] = [c["refPath"].split(".")[-1] for c in comps if "Wave" in c["refPath"].split(".")[-1]]
    w = json.loads(call(OB + "get_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"), properties=["WaterWavesAsset"])["returnValue"])
    out["ocean"] = w

    fx = "/Game/CruiseShip/FX/NS_StormSpray"
    if not call(AS + "exists", path=fx)["returnValue"]:
        out["dup"] = call(AS + "duplicate", path="/Game/CruiseShip/FX/NS_BowSpray", new_path=fx)["returnValue"]
    found = call(SC + "find_actors", root=None, name="SeaStateDirector", actor_type=ref("/Script/MyProject.SeaStateDirector"), tag="", bounds=None, collision_channels=[])["returnValue"]
    out["found"] = found
    if not found:
        d = call(SC + "add_to_scene_from_class", actor_type=ref("/Script/MyProject.SeaStateDirector"), name="SeaStateDirector",
                 xform={"location": {"x": 0, "y": 0, "z": 0}})["returnValue"]
        call(AC + "set_label", actor=d, label="SeaStateDirector")
    else:
        d = found[0]
    call(OB + "set_properties", instance=d, values=json.dumps({"StormSprayFX": fx + ".NS_StormSpray"}))
    out["d"] = d
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor", "/Game/CruiseShip/Blueprints/BP_CruiseShip", fx])
    return out
