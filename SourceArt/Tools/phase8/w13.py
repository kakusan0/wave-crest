SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
WP = "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    WB = ref(WP)
    for n in ["SunActor", "FogActor", "SkyActor", "CloudActor", "Ocean"]:
        call(BP + "set_variable_instance_editable", blueprint=WB, variable_name=n, instance_editable=True)
    call(BP + "compile_blueprint", blueprint=WB)
    acts = call(SC + "find_actors", name="", tag="", collision_channels=[], actor_type=ref(WP + "_C"))["returnValue"]
    if acts:
        a = acts[0]
    else:
        a = call(SC + "add_to_scene_from_class", actor_type=ref(WP + "_C"), name="WeatherManager", xform={"location": {"x": 0, "y": 0, "z": 3000}})["returnValue"]
    out["actor"] = a
    vals = {"SunActor": LV + "DirectionalLight_0", "FogActor": LV + "ExponentialHeightFog_0", "SkyActor": LV + "SkyLight_0",
            "CloudActor": LV + "VolumetricCloud_0", "Ocean": LV + "WaterBodyOcean_2"}
    out["set"] = call(OB + "set_properties", instance=a, values=json.dumps(vals))["returnValue"]
    out["back"] = call(OB + "get_properties", instance=a, properties=list(vals.keys()))["returnValue"]
    return out
