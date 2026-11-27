OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    p = "/Water/Materials/WaterSurface/Water_Material_Ocean.Water_Material_Ocean"
    out = []
    for i in range(4):
        par = json.loads(call(OB + "get_properties", instance=ref(p), properties=["Parent"])["returnValue"])["Parent"]
        if not par: break
        p = par["refPath"]; out.append(p)
    return {"chain": out}
