SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
CLS = "/Script/MyProject.RoutePlanner"


def run():
    out = {}
    acts = call(SC + "find_actors", name="", tag="", collision_channels=[], actor_type=ref(CLS))["returnValue"]
    if acts:
        a = acts[0]
    else:
        a = call(SC + "add_to_scene_from_class", actor_type=ref(CLS), name="RoutePlanner", xform={"location": {"x": 0, "y": 0, "z": 0}})["returnValue"]
        call(AC + "set_label", actor=a, label="RoutePlanner")
    out["actor"] = a
    grid = json.loads(call(AS + "read_file", file_path="C:/UnrealProjects/MyProject/Saved/ChartData/DepthGrid.json")["returnValue"])
    routes = json.loads(call(AS + "read_file", file_path="C:/UnrealProjects/MyProject/Saved/ChartData/Routes.json")["returnValue"])
    vals = {"ChartClass": "/Game/CruiseShip/UI/WBP_Chart.WBP_Chart_C",
            "MarkerMesh": "/Game/CruiseShip/Meshes/Weather/SM_RouteMarker.SM_RouteMarker",
            "LineMesh": "/Game/CruiseShip/Meshes/Weather/SM_RouteLine.SM_RouteLine",
            "DepthGrid": grid["depth"], "GridNX": grid["nx"], "GridNY": grid["ny"],
            "SuggestHarbor": [{"X": p[0] * 100.0, "Y": p[1] * 100.0} for p in routes["harbor"]],
            "SuggestFree": [{"X": p[0] * 100.0, "Y": p[1] * 100.0} for p in routes["free"]]}
    out["set"] = call(OB + "set_properties", instance=a, values=json.dumps(vals))["returnValue"]
    chk = json.loads(call(OB + "get_properties", instance=a, properties=["ChartClass", "MarkerMesh", "DepthGrid", "SuggestHarbor", "SuggestFree"])["returnValue"])
    out["chk"] = {k: (len(v) if isinstance(v, list) else v) for k, v in chk.items()}
    out["harbor0"] = chk["SuggestHarbor"][:2]
    for p in ["/Game/CruiseShip/Blueprints/BP_Route", "/Game/CruiseShip/Blueprints/SG_Route"]:
        try:
            out["del " + p.split("/")[-1]] = call(AS + "delete", path=p)["returnValue"]
        except Exception as e:
            out["del " + p.split("/")[-1]] = str(e)[:200]
    G = {"refPath": "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip:EventGraph"}
    r = call(BP + "find_node_types", graph=G, type_id_filter="RoutePlanner", context_pins=[])["returnValue"]
    out["ids"] = [x if isinstance(x, str) else dict(x).get("type_id", x) for x in r][:80]
    return out
