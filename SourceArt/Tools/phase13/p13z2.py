MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    out = {}
    m = ref("/Water/Materials/WaterSurface/Water_Material.Water_Material")
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        if "FunctionCall" not in e["refPath"]: continue
        f = json.loads(call(OB + "get_properties", instance=e, properties=["MaterialFunction"])["returnValue"])["MaterialFunction"]
        if not f or not any(k in f["refPath"] for k in ("WaterTextureSurface", "SetWaveAttributes", "ComputeGerstnerWaves", "WaterAttributes")): continue
        names = []
        for x in call(MT + "get_expressions", material_or_function=ref(f["refPath"]))["returnValue"]:
            if "Parameter" in x["refPath"]:
                try:
                    names.append(json.loads(call(OB + "get_properties", instance=x, properties=["ParameterName"])["returnValue"])["ParameterName"])
                except Exception:
                    pass
            elif "FunctionCall" in x["refPath"]:
                ff = json.loads(call(OB + "get_properties", instance=x, properties=["MaterialFunction"])["returnValue"])["MaterialFunction"]
                names.append("fn:" + (ff["refPath"].split(".")[-1] if ff else "?"))
        out[f["refPath"].split(".")[-1]] = names
    return out
