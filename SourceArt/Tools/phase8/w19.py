NS = "NiagaraToolsets.NiagaraToolset_System."
def setin(s, script, module, inp, struct, value):
    r = {"system": s, "emitterName": "Fall", "scriptName": script, "moduleName": module, "rendererIndex": -1, "inputNameStack": [inp]}
    call(NS + "SetStackInputData", stackInputRef=r, inputData={"struct": {"refPath": struct}, "value": value})
def run():
    out = {}
    for name, rate, mind in [("NS_Rain", "User.Intensity * 3000.0", 600.0), ("NS_Snow", "User.Intensity * 2500.0", 300.0)]:
        s = ref("/Game/CruiseShip/FX/%s.%s" % (name, name))
        setin(s, "EmitterUpdateScript", "SpawnRate", "SpawnRate", "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression", {"hlslExpression": rate})
        rr = {"system": s, "emitterName": "Fall", "scriptName": "", "moduleName": "", "rendererIndex": 0, "inputNameStack": []}
        call(NS + "SetRendererData", renderer=rr, rendererData={"propertyValues": json.dumps({"bEnableCameraDistanceCulling": True, "MinCameraDistance": mind, "MaxCameraDistance": 8000.0})})
        d = json.loads(call(NS + "GetRendererData", rendererRef=rr)["returnValue"]["propertyValues"])
        out[name] = (d["bEnableCameraDistanceCulling"], d["MinCameraDistance"], d["MaxCameraDistance"])
    return out
