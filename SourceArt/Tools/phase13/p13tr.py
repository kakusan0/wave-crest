AC = "editor_toolset.toolsets.actor.ActorTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
B = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
def hy(x, z, side):
    s = 6000.0 * side
    d = call(SC + "trace_world", start={"x": x, "y": s, "z": z}, end={"x": x, "y": 0, "z": z})["returnValue"]
    return round(s - side * float(d), 1) if d else None
def run():
    out = {}
    try:
        call(AC + "remove_component", component=ref(B + "_C:DecalNameS_GEN_VARIABLE"))
    except Exception:
        pass
    call(BP + "compile_blueprint", blueprint=ref(B))
    for (x, z) in [(11800, 950), (13500, -320), (13500, 300), (-13500, -320), (14200, 250), (14600, 250), (14000, -400)]:
        out["%d,%d" % (x, z)] = (hy(x, z, 1), hy(x, z, -1))
    for z in (900, 500, -200):
        d = call(SC + "trace_world", start={"x": -20000, "y": 0, "z": z}, end={"x": 0, "y": 0, "z": z})["returnValue"]
        out["stern z%d" % z] = -20000 + float(d) if d else None
    xs = [5775 - 1150 * i for i in range(9)]
    out["lb"] = [(x, hy(x, 1800, 1), hy(x, 1800, -1)) for x in xs]
    return out
