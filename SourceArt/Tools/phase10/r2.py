SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
P = "/Game/CruiseShip/Blueprints/BP_Route"
BPATH = P + ".BP_Route"
C = BPATH + "_C:"
SGP = "/Game/CruiseShip/Blueprints/SG_Route"
F = "/Game/CruiseShip/Materials"
N = 8

DATA = [("Count", "int", 2), ("Sel", "int", -1), ("Drag", "bool", False)]
for k in range(N):
    DATA += [("WX%d" % k, "float", 0.0), ("WY%d" % k, "float", 0.0), ("WS%d" % k, "float", 15.0), ("WR%d" % k, "float", 600.0)]
TUNE = [("Draft", "float", 8.0), ("UKC", "float", 2.0), ("OffWarn", "float", 300.0), ("ArriveDist", "float", 250.0), ("DefSpeed", "float", 16.0),
        ("DefRadius", "float", 600.0), ("TargetTime", "float", 600.0)]
MAP = [("MapX1", "float", 400000.0), ("MapY0", "float", -150000.0), ("CmPerPx", "float", 416.6667), ("GridX0", "float", -100000.0),
       ("GridY0", "float", -150000.0), ("Cell", "float", 5000.0), ("GridNX", "int", 90), ("GridNY", "int", 100),
       ("FMin", "Vector", {"X": 100000.0, "Y": 115000.0, "Z": 0}), ("FMax", "Vector", {"X": 150000.0, "Y": 165000.0, "Z": 0}),
       ("TssA", "Vector", {"X": 125000.0, "Y": -18000.0, "Z": 0}), ("TssB", "Vector", {"X": 230000.0, "Y": 65000.0, "Z": 0}),
       ("TssHalf", "float", 18000.0), ("TssSep", "float", 2500.0)]
VIEW = [("Open", "bool", False), ("Zoom", "float", 0.68), ("PanX", "float", 40.0), ("PanY", "float", -20.0), ("OriginX", "float", 30.0),
        ("OriginY", "float", 60.0), ("Slot", "int", 1), ("Kind", "int", 0), ("Mode", "int", 0), ("GuideOn", "bool", True), ("Msg", "string", "")]
EVAL = [("TotDist", "float", 0.0), ("TotTime", "float", 0.0), ("FuelEst", "float", 0.0), ("Danger", "int", 0), ("Caution", "int", 0),
        ("Ack", "bool", False), ("Rmin", "float", 405.0), ("TmpDepth", "float", 0.0), ("MinD", "float", 0.0), ("HitF", "bool", False),
        ("HitW", "bool", False), ("HitS", "bool", False), ("Cum", "float", 0.0), ("InfoStr", "string", ""), ("CheckStr", "string", ""),
        ("TmpMX", "float", 0.0), ("TmpMY", "float", 0.0), ("TmpAt", "int", 0), ("TmpDo", "bool", False), ("TmpSpd", "float", 15.0)]
for k in range(N - 1):
    EVAL += [("SD%d" % k, "float", 0.0), ("SB%d" % k, "float", 0.0), ("ST%d" % k, "float", 0.0), ("SF%d" % k, "int", 0), ("SM%d" % k, "string", "")]
for k in range(N):
    EVAL += [("TF%d" % k, "int", 0), ("TM%d" % k, "string", "")]
NAV = [("Leg", "int", 1), ("XTE", "float", 0.0), ("NextDist", "float", 0.0), ("NextBrg", "float", 0.0), ("NavStr", "string", ""),
       ("Off", "bool", False), ("StartT", "float", 0.0), ("Started", "bool", False), ("AckUsed", "bool", False), ("RouteBonus", "float", 1.0),
       ("ResultStr", "string", "")]


def run():
    out = {}
    # meshes + materials
    BASE = ref(F + "/M_ShipBase.M_ShipBase")
    mis = {}
    for n, rgb, em in (("Route_Mark", (1.0, 0.45, 0.05), (3.0, 1.2, 0.1)), ("Route_Line", (0.1, 0.9, 1.0), (0.2, 1.6, 2.0))):
        p = F + "/MI_" + n
        inst = ref(p + ".MI_" + n) if call(AS + "exists", path=p)["returnValue"] else call(MI + "create", folder_path=F, asset_name="MI_" + n, parent=BASE)["returnValue"]
        call(MI + "set_vector_parameter", instance=inst, name="BaseColor", value={"r": rgb[0], "g": rgb[1], "b": rgb[2], "a": 1})
        call(MI + "set_vector_parameter", instance=inst, name="Emissive", value={"r": em[0], "g": em[1], "b": em[2], "a": 1})
        mis[n] = inst
    for nm, mat in (("SM_RouteMarker", "Route_Mark"), ("SM_RouteLine", "Route_Line")):
        p = "/Game/CruiseShip/Meshes/Weather/" + nm
        if not call(AS + "exists", path=p)["returnValue"]:
            call(SM + "import_file", folder_path="/Game/CruiseShip/Meshes/Weather", asset_name=nm, source_file="C:/UnrealProjects/MyProject/SourceArt/Weather/%s.fbx" % nm,
                 import_materials=False, import_textures=False, combine_meshes=True)
        mr = ref(p + "." + nm)
        for slot in call(SM + "get_material_slots", mesh=mr)["returnValue"]:
            call(SM + "set_material", mesh=mr, slot_name=slot, material=mis[mat])
    # save game for routes
    if not call(AS + "exists", path=SGP)["returnValue"]:
        call(BP + "create", folder_path="/Game/CruiseShip/Blueprints", asset_name="SG_Route", asset_type=ref("/Script/Engine.SaveGame"))
    SG = ref(SGP + ".SG_Route")
    have = json.dumps(call(BP + "list_variables", blueprint=SG)["returnValue"])
    for n, t in [("Count", "int"), ("Mode", "int")] + [(p % k, "float") for k in range(N) for p in ("WX%d", "WY%d", "WS%d", "WR%d")]:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=SG, name=n, type_name=t)
    call(BP + "compile_blueprint", blueprint=SG)
    # route blueprint
    if not call(AS + "exists", path=P)["returnValue"]:
        call(BP + "create", folder_path="/Game/CruiseShip/Blueprints", asset_name="BP_Route", asset_type=ref("/Script/Engine.Actor"))
    B = ref(BPATH)
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    vals = {}
    for group, cat, editable in ((DATA, "Route|Data", False), (TUNE, "Route|Tuning", True), (MAP, "Route|Map", True), (VIEW, "Route|View", False),
                                 (EVAL, "Route|Eval", False), (NAV, "Route|Nav", False)):
        for n, t, d in group:
            if '"%s"' % n not in have:
                call(BP + "add_variable", blueprint=B, name=n, type_name=t)
            call(BP + "set_variable_category", blueprint=B, variable_name=n, category=cat)
            if editable:
                call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
            vals[n] = d
    for n, cls, ct in (("DepthGrid", None, "Array"), ("ChartUI", "/Game/CruiseShip/UI/WBP_Chart.WBP_Chart_C", None),
                       ("Ship", "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C", None)):
        if '"%s"' % n not in have:
            if cls:
                call(BP + "add_object_variable", blueprint=B, name=n, object_class=ref(cls))
            else:
                call(BP + "add_variable", blueprint=B, name=n, type_name="float", container_type=ct)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Route|Refs")
    # suggested routes (from chartgen Routes.json), up to 8 points each
    routes = json.loads(call(AS + "read_file", file_path="C:/UnrealProjects/MyProject/Saved/ChartData/Routes.json")["returnValue"])
    for key, tag in (("harbor", "H"), ("free", "F")):
        pts = routes[key][:N]
        vals["Sug%sN" % tag] = len(pts)
        if '"Sug%sN"' % tag not in have:
            call(BP + "add_variable", blueprint=B, name="Sug%sN" % tag, type_name="int")
        call(BP + "set_variable_category", blueprint=B, variable_name="Sug%sN" % tag, category="Route|Suggest")
        for k in range(N):
            p = pts[k] if k < len(pts) else pts[-1]
            for ax, v in (("X", p[0] * 100.0), ("Y", p[1] * 100.0)):
                n = "Sug%s%s%d" % (tag, ax, k)
                if '"%s"' % n not in have:
                    call(BP + "add_variable", blueprint=B, name=n, type_name="float")
                call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Route|Suggest")
                call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
                vals[n] = v
    # guide components
    comps = [c["refPath"].split(":")[-1] for c in call(AC + "get_components", actor=B)["returnValue"]] if False else []
    for k in range(N):
        try:
            call(AC + "add_component", owner=B, component_type=ref("/Script/Engine.StaticMeshComponent"), name="WpGuide%d" % k)
        except Exception as e:
            out.setdefault("cerr", []).append(str(e)[:80])
    for k in range(N - 1):
        try:
            call(AC + "add_component", owner=B, component_type=ref("/Script/Engine.StaticMeshComponent"), name="SegGuide%d" % k)
        except Exception as e:
            out.setdefault("cerr", []).append(str(e)[:80])
    call(BP + "compile_blueprint", blueprint=B)
    for k in range(N):
        call(OB + "set_properties", instance=ref(C + "WpGuide%d_GEN_VARIABLE" % k), values=json.dumps(
            {"StaticMesh": "/Game/CruiseShip/Meshes/Weather/SM_RouteMarker.SM_RouteMarker", "CastShadow": False, "bAbsoluteLocation": True,
             "bAbsoluteRotation": True, "bAbsoluteScale": True, "BodyInstance": {"CollisionEnabled": "NoCollision"}}))
    for k in range(N - 1):
        call(OB + "set_properties", instance=ref(C + "SegGuide%d_GEN_VARIABLE" % k), values=json.dumps(
            {"StaticMesh": "/Game/CruiseShip/Meshes/Weather/SM_RouteLine.SM_RouteLine", "CastShadow": False, "bAbsoluteLocation": True,
             "bAbsoluteRotation": True, "bAbsoluteScale": True, "BodyInstance": {"CollisionEnabled": "NoCollision"}}))
    # depth grid
    grid = json.loads(call(AS + "read_file", file_path="C:/UnrealProjects/MyProject/Saved/ChartData/DepthGrid.json")["returnValue"])
    vals["DepthGrid"] = grid["depth"]
    call(BP + "compile_blueprint", blueprint=B)
    out["cdo"] = call(OB + "set_properties", instance=B, values=json.dumps(vals, ensure_ascii=False))["returnValue"]
    chk = json.loads(call(OB + "get_properties", instance=B, properties=["DepthGrid", "SugHN", "SugFN", "SugHX2", "FMin"])["returnValue"])
    out["grid_len"] = len(chk["DepthGrid"]); out["sug"] = (chk["SugHN"], chk["SugFN"], chk["SugHX2"], chk["FMin"])
    return out
