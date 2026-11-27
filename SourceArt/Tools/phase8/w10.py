AC = "editor_toolset.toolsets.actor.ActorTools."
P = "/Game/CruiseShip/Weather/BP_WeatherManager"
B = ref(P + ".BP_WeatherManager")
TUN = [("StartPlan", "int", 0), ("BlendTime", "float", 40.0), ("PortBlendTime", "float", 4.0), ("ChangeAfter", "float", 90.0),
       ("LightningGapMin", "float", 4.0), ("LightningGapMax", "float", 12.0), ("FlashLux", "float", 2500.0)]
ST = [("Plan", "int"), ("TIdx", "int"), ("NextIdx", "int"), ("ChangeAt", "float"), ("Clock", "float"), ("Voyage", "bool"), ("BlendSpeed", "float"),
      ("SinceChange", "float"), ("WaveApplied", "int"), ("NeedWaves", "bool"), ("DoChange", "bool"), ("Flash", "float"), ("NextFlash", "float"),
      ("ForecastStr", "string"), ("TName", "string"), ("TWaveSet", "int"), ("TFogCol", "LinearColor"), ("TSunCol", "LinearColor"),
      ("CFogCol", "LinearColor"), ("CSunCol", "LinearColor"), ("TVis", "float")]
FL = ["Cloud", "CloudDen", "Storm", "Fog", "Sun", "Sky", "Rain", "Snow", "WindX", "WindY", "WaveMul", "SpeedLoss", "Wet", "SnowCover", "Light", "Reward", "Dock"]
def run():
    out = {}
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    allv = [(n, t, "Weather|Tuning") for n, t, _ in TUN] + [(n, t, "Weather|State") for n, t in ST] + \
           [("T" + f, "float", "Weather|State") for f in FL] + [("C" + f, "float", "Weather|State") for f in FL]
    for n, t, cat in allv:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=B, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category=cat)
    for n, _, _ in TUN:
        call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
    for n in ["SunActor", "FogActor", "SkyActor", "CloudActor", "Ocean", "Presets", "WavesArr", "CloudMID"]:
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Weather|Refs")
    comps = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=B)["returnValue"]] if False else []
    for name, asset in [("RainFX", "NS_Rain"), ("SnowFX", "NS_Snow")]:
        try:
            c = call(AC + "add_component", owner=B, component_type=ref("/Script/Niagara.NiagaraComponent"), name=name)["returnValue"]
            out[name] = c
        except Exception as e:
            out[name] = "ERR " + str(e)[:200]
    call(BP + "compile_blueprint", blueprint=B)
    C = P + ".BP_WeatherManager_C:"
    for name, asset in [("RainFX", "NS_Rain"), ("SnowFX", "NS_Snow")]:
        t = ref(C + name + "_GEN_VARIABLE")
        out[name + "_set"] = call(OB + "set_properties", instance=t, values=json.dumps({"Asset": "/Game/CruiseShip/FX/%s.%s" % (asset, asset), "bAbsoluteLocation": True}))["returnValue"]
    W = "/Game/CruiseShip/Weather/"
    vals = {n: v for n, _, v in TUN}
    vals.update({"WaveApplied": -1, "NextIdx": -1, "BlendSpeed": 0.75,
                 "Presets": [W + "DA_Weather_%s.DA_Weather_%s" % (n, n) for n in ["Clear", "Cloudy", "Rain", "Fog", "Storm", "Snow"]],
                 "WavesArr": [W + "%s.%s:GerstnerWaterWaves_0" % (n, n) for n in ["WW_Calm", "WW_Moderate", "WW_Rough", "WW_Storm"]]})
    try:
        out["cdo"] = call(OB + "set_properties", instance=B, values=json.dumps(vals))["returnValue"]
    except Exception as e:
        out["cdo"] = "ERR " + str(e)[:500]
    call(BP + "compile_blueprint", blueprint=B)
    out["back"] = call(OB + "get_properties", instance=B, properties=["Presets", "WavesArr", "WaveApplied"])["returnValue"]
    return out
