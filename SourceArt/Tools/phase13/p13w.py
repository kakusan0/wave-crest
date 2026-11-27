OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    for path in ["WaterBodyOcean_2.WaterBodyOceanComponent", "WaterBodyOcean_2", "ExponentialHeightFog_0.HeightFogComponent0"]:
        try:
            pl = json.loads(call(OB + "list_properties", instance=ref(LV + path))["returnValue"])
            names = [k for k in pl if any(s in k.lower() for s in ("wave", "depth", "attenu", "secondfog", "fogdensity"))]
            out[path] = call(OB + "get_properties", instance=ref(LV + path), properties=[n[0].upper() + n[1:] for n in names])["returnValue"][:900] if names else "none"
        except Exception as e:
            out[path] = "ERR " + str(e)[:200]
    return out
