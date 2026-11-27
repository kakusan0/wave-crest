SC = "editor_toolset.toolsets.scene.SceneTools."
def run():
    out = {}
    for (x, y) in [(0, 6000), (0, 20000), (0, 80000), (-40000, 30000), (60000, 60000), (8000, 3800)]:
        r = call(SC + "trace_world", start={"x": x, "y": y, "z": 5000}, end={"x": x, "y": y, "z": -50000})["returnValue"]
        out["%d,%d" % (x, y)] = str(r)[:260]
    return out
