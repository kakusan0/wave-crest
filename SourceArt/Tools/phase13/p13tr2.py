SC = "editor_toolset.toolsets.scene.SceneTools."
def hy(x, z):
    d = call(SC + "trace_world", start={"x": x, "y": 6000, "z": z}, end={"x": x, "y": 0, "z": z})["returnValue"]
    return round(6000 - float(d), 1) if d else None
def run():
    out = {}
    for x in (-12000, -13000, -14000, -14500):
        out[str(x)] = [hy(x, z) for z in (-700, -320, 0, 300, 900)]
    for x in (12000, 13000, 13500, 14000):
        out[str(x)] = [hy(x, z) for z in (-700, -320, 0, 300, 900)]
    return out
