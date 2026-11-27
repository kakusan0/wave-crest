SC = "editor_toolset.toolsets.scene.SceneTools."
def run():
    out = {}
    for x in (-14000, 0, 14000):
        for y in (-1800, 0, 1800):
            d = call(SC + "trace_world", start={"x": x, "y": y, "z": -50}, end={"x": x, "y": y, "z": -20000})["returnValue"]
            out["%d,%d" % (x, y)] = d
    return out
