MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    m = ref("/Water/Materials/WaterSurface/Water_Material.Water_Material")
    ex = call(MT + "get_expressions", material_or_function=m)["returnValue"]
    fns = []
    for e in ex:
        n = e["refPath"].split(".")[-1]
        if "FunctionCall" in n:
            try:
                f = json.loads(call(OB + "get_properties", instance=e, properties=["MaterialFunction"])["returnValue"])["MaterialFunction"]
                fns.append(f["refPath"].split(".")[-1] if f else None)
            except Exception:
                pass
    return {"n": len(ex), "fns": fns}
