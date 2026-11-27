NS = "NiagaraToolsets.NiagaraToolset_System."
W = "/Game/CruiseShip/Weather/"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def setin(s, script, module, inp, struct, value):
    r = {"system": s, "emitterName": "Fall", "scriptName": script, "moduleName": module, "rendererIndex": -1, "inputNameStack": [inp]}
    call(NS + "SetStackInputData", stackInputRef=r, inputData={"struct": {"refPath": struct}, "value": value})
def run():
    out = {}
    upd = {"Fog": {"fogDensity": 0.45, "cloud": 0.5, "sunLux": 150, "fogColor": {"r": 0.28, "g": 0.3, "b": 0.33, "a": 1}},
           "Storm": {"fogDensity": 0.06, "sunLux": 30, "fogColor": {"r": 0.05, "g": 0.06, "b": 0.07, "a": 1}, "cloud": 1.0},
           "Rain": {"fogDensity": 0.025, "sunLux": 100, "cloud": 0.7},
           "Snow": {"fogDensity": 0.05, "cloud": 0.75}}
    for n, v in upd.items():
        out[n] = call(OB + "set_properties", instance=ref(W + "DA_Weather_%s.DA_Weather_%s" % (n, n)), values=json.dumps(v))["returnValue"]
    s = ref("/Game/CruiseShip/FX/NS_Snow.NS_Snow")
    setin(s, "ParticleSpawnScript", "InitializeParticle", "Sprite Size", "/Script/CoreUObject.Vector2f", {"x": 14.0, "y": 14.0})
    setin(s, "EmitterUpdateScript", "SpawnRate", "SpawnRate", "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression", {"hlslExpression": "User.Intensity * 4000.0"})
    r = ref("/Game/CruiseShip/FX/NS_Rain.NS_Rain")
    setin(r, "ParticleSpawnScript", "InitializeParticle", "Sprite Size", "/Script/CoreUObject.Vector2f", {"x": 2.5, "y": 120.0})
    setin(r, "ParticleSpawnScript", "InitializeParticle", "Color", "/Script/CoreUObject.LinearColor", {"r": 0.8, "g": 0.85, "b": 0.92, "a": 0.5})
    lc = ref(LV + "DirectionalLight_0.LightComponent0")
    props = json.loads(call(OB + "list_properties", instance=lc)["returnValue"])
    out["cloudprops"] = [k for k in props if "loud" in k]
    try:
        out["setcs"] = call(OB + "set_properties", instance=lc, values=json.dumps({"bCastCloudShadows": True}))["returnValue"]
    except Exception as e:
        out["setcs"] = str(e)[:200]
    out["mob"] = call(OB + "get_properties", instance=lc, properties=["Mobility"])["returnValue"]
    out["fogloc"] = call("editor_toolset.toolsets.actor.ActorTools.get_actor_transform", actor=ref(LV + "ExponentialHeightFog_0"))["returnValue"]
    return out
