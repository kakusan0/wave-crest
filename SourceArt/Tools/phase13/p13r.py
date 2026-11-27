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
    # 1. regenerate wave sets with the new steepness rule
    for n in ("WW_Calm", "WW_Moderate", "WW_Rough", "WW_Storm"):
        sub = ref(W + "%s.%s:GerstnerWaterWaves_0" % (n, n))
        gen = ref(W + "%s.%s:GerstnerWaterWaves_0.JonswapWaveGenerator_0" % (n, n))
        call(OB + "set_properties", instance=gen, values=json.dumps({"NumWindWaves": 24, "WindTailFactor": 6.0}))
        call(OB + "set_properties", instance=sub, values=json.dumps({"MaxWaveHeight": 0}))
        ws = json.loads(call(OB + "get_properties", instance=sub, properties=["GerstnerWaves", "MaxWaveHeight"])["returnValue"])
        st = sorted(w["steepness"] for w in ws["GerstnerWaves"])
        out[n] = "n=%d max=%.0f steep %.3f..%.3f shortest=%.0fcm" % (len(st), ws["MaxWaveHeight"], st[0], st[-1], min(w["waveLength"] for w in ws["GerstnerWaves"]))
    call(AS + "save_assets", asset_paths=[W + n for n in ("WW_Calm", "WW_Moderate", "WW_Rough", "WW_Storm")])
    # 2. editor default sea = moderate
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"),
         values=json.dumps({"WaterWavesAsset": W + "WW_Moderate.WW_Moderate"}))
    # 3. wave-driven motion on the ship
    B = ref(BPATH)
    try:
        out["comp"] = call(AC + "add_component", owner=B, component_type=ref("/Script/MyProject.ShipWaveMotionComponent"), name="WaveMotion")["returnValue"]
    except Exception as e:
        out["comp"] = "ERR " + str(e)[:300]
    call(BP + "compile_blueprint", blueprint=B)
    # 4. storm spray system + director
    fx = "/Game/CruiseShip/FX/NS_StormSpray"
    if not call(AS + "exists", path=fx)["returnValue"]:
        out["dup"] = call(AS + "duplicate", source_path="/Game/CruiseShip/FX/NS_BowSpray", destination_path=fx)["returnValue"]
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
