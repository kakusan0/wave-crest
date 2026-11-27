NS = "NiagaraToolsets.NiagaraToolset_System."
FX = "/Game/CruiseShip/FX"
FLT = "/Script/Niagara.NiagaraFloat"
COL = "/Script/CoreUObject.LinearColor"
V3 = "/Script/CoreUObject.Vector3f"
V2 = "/Script/CoreUObject.Vector2f"
HLSL = "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"
ENS = "/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"
EN = "/Niagara/Enums/ENiagara_SizeScaleMode.ENiagara_SizeScaleMode"
def setin(s, script, module, inp, struct, value):
    r = {"system": s, "emitterName": "Fall", "scriptName": script, "moduleName": module, "rendererIndex": -1, "inputNameStack": [inp]}
    try:
        call(NS + "SetStackInputData", stackInputRef=r, inputData={"struct": {"refPath": struct}, "value": value})
        return "ok"
    except Exception as e:
        return "ERR %s.%s: %s" % (module, inp, str(e)[:200])
SPECS = {
    "NS_Rain": dict(rate="User.Intensity * 6000.0", life=(0.9, 1.3), color=(0.75, 0.8, 0.88, 0.35), size=(1.5, 90.0), radius=2800.0,
                    speed=1400.0, cone=4.0, gravity=-900.0, drag=0.0, align="VelocityAligned"),
    "NS_Snow": dict(rate="User.Intensity * 2500.0", life=(4.0, 6.0), color=(1.0, 1.0, 1.0, 0.9), size=(5.0, 5.0), radius=2600.0,
                    speed=120.0, cone=60.0, gravity=-160.0, drag=1.5, align="Automatic"),
}
def run():
    out = {}
    for name, sp in SPECS.items():
        s = ref(FX + "/%s.%s" % (name, name))
        res = []
        try:
            call(NS + "AddUserVariables", system=s, variablesToAdd=[{"name": "Intensity", "description": "0..1", "type": {"classStructOrEnum": {"refPath": FLT}},
                                                                    "defaultValue": {"struct": {"refPath": FLT}, "value": {"value": 0.0}}}])
        except Exception as e:
            res.append("uv " + str(e)[:100])
        res.append(setin(s, "EmitterUpdateScript", "SpawnRate", "SpawnRate", HLSL, {"hlslExpression": sp["rate"]}))
        res.append(setin(s, "ParticleSpawnScript", "InitializeParticle", "Lifetime Min", FLT, {"value": sp["life"][0]}))
        res.append(setin(s, "ParticleSpawnScript", "InitializeParticle", "Lifetime Max", FLT, {"value": sp["life"][1]}))
        c = sp["color"]
        res.append(setin(s, "ParticleSpawnScript", "InitializeParticle", "Color", COL, {"r": c[0], "g": c[1], "b": c[2], "a": c[3]}))
        res.append(setin(s, "ParticleSpawnScript", "InitializeParticle", "Sprite Size Mode", ENS, {"enum": {"refPath": EN}, "enumName": "ENiagara_SizeScaleMode::NewEnumerator4"}))
        res.append(setin(s, "ParticleSpawnScript", "InitializeParticle", "Sprite Size", V2, {"x": sp["size"][0], "y": sp["size"][1]}))
        res.append(setin(s, "ParticleSpawnScript", "ShapeLocation", "Sphere Radius", FLT, {"value": sp["radius"]}))
        res.append(setin(s, "ParticleSpawnScript", "AddVelocity", "Velocity Speed", FLT, {"value": sp["speed"]}))
        res.append(setin(s, "ParticleSpawnScript", "AddVelocity", "Cone Angle", FLT, {"value": sp["cone"]}))
        res.append(setin(s, "ParticleSpawnScript", "AddVelocity", "Cone Axis", V3, {"x": 0.08, "y": 0.0, "z": -1.0}))
        res.append(setin(s, "ParticleUpdateScript", "GravityForce", "Gravity", V3, {"x": 0, "y": 0, "z": sp["gravity"]}))
        res.append(setin(s, "ParticleUpdateScript", "Drag", "Drag", FLT, {"value": sp["drag"]}))
        try:
            call(NS + "SetModuleEnabled", moduleRef={"system": s, "emitterName": "Fall", "scriptName": "ParticleUpdateScript", "moduleName": "ScaleColor", "rendererIndex": -1, "inputNameStack": []}, bEnabled=False)
        except Exception as e:
            res.append("sc " + str(e)[:100])
        rr = {"system": s, "emitterName": "Fall", "scriptName": "", "moduleName": "", "rendererIndex": 0, "inputNameStack": []}
        try:
            call(NS + "SetRendererData", renderer=rr, rendererData={"propertyValues": json.dumps({"Alignment": sp["align"], "bCastShadows": False})})
            res.append("rend ok")
        except Exception as e:
            res.append("rend ERR " + str(e)[:300])
        res.append(str(call(NS + "GetStackIssues", system=s)["returnValue"])[:300])
        out[name] = res
    return out
