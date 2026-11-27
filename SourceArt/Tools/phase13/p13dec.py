MT = "editor_toolset.toolsets.material.MaterialTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
TX = "editor_toolset.toolsets.texture.TextureTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
D = "/Game/CruiseShip/Materials/Decals"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Textures/Decals/"
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
C = BPATH + "_C:"
ARGS = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/dec.json", "r").read())


def setp(e, d):
    call(OB + "set_properties", instance=e, values=json.dumps(d))


def build_material():
    p = D + "/M_ShipDecal"
    if call(AS + "exists", path=p)["returnValue"]:
        return ref(p + ".M_ShipDecal")
    m = call(MT + "create_material", folder_path=D, asset_name="M_ShipDecal")["returnValue"]
    setp(m, {"MaterialDomain": "MD_DeferredDecal", "BlendMode": "BLEND_Translucent"})

    def add(cls, x, y):
        return call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]

    def con(a, ao, b, bi):
        call(MT + "connect_expressions", from_expression=a, from_output_name=ao, to_expression=b, to_input_name=bi)

    def sp(name, v, x, y):
        e = add("MaterialExpressionScalarParameter", x, y)
        setp(e, {"ParameterName": name, "DefaultValue": v})
        return e
    cols, rows, cell = sp("Cols", 1.0, -1400, 200), sp("Rows", 1.0, -1400, 300), sp("Cell", 0.0, -1400, 400)
    fm = add("MaterialExpressionFmod", -1200, 350); con(cell, "", fm, "A"); con(cols, "", fm, "B")
    dv = add("MaterialExpressionDivide", -1200, 450); con(cell, "", dv, "A"); con(cols, "", dv, "B")
    fl = add("MaterialExpressionFloor", -1050, 450); con(dv, "", fl, "")
    off = add("MaterialExpressionAppendVector", -900, 400); con(fm, "", off, "A"); con(fl, "", off, "B")
    grid = add("MaterialExpressionAppendVector", -900, 250); con(cols, "", grid, "A"); con(rows, "", grid, "B")
    tc = add("MaterialExpressionTextureCoordinate", -900, 100)
    ad = add("MaterialExpressionAdd", -700, 200); con(tc, "", ad, "A"); con(off, "", ad, "B")
    uv = add("MaterialExpressionDivide", -550, 200); con(ad, "", uv, "A"); con(grid, "", uv, "B")
    tex = add("MaterialExpressionTextureSampleParameter2D", -400, 200)
    setp(tex, {"ParameterName": "Tex", "Texture": D + "/T_Decal_Name.T_Decal_Name"})
    con(uv, "", tex, "UVs")
    tint = add("MaterialExpressionVectorParameter", -400, -100)
    setp(tint, {"ParameterName": "Tint", "DefaultValue": {"r": 0.02, "g": 0.04, "b": 0.1, "a": 1}})
    op = sp("Opacity", 1.0, -400, 450)
    mul = add("MaterialExpressionMultiply", -150, 300); con(tex, "A", mul, "A"); con(op, "", mul, "B")
    rough = add("MaterialExpressionConstant", -150, 100); setp(rough, {"R": 0.4})
    call(MT + "connect_to_output", expression=tint, output_name="", material_property="MP_BaseColor")
    call(MT + "connect_to_output", expression=rough, output_name="", material_property="MP_Roughness")
    call(MT + "connect_to_output", expression=mul, output_name="", material_property="MP_Opacity")
    call(MT + "recompile", material_or_function=m)
    return m


def mi(name, tex, tint, cols=1, rows=1, cell=0, opacity=1.0):
    p = D + "/" + name
    inst = ref(p + "." + name) if call(AS + "exists", path=p)["returnValue"] else \
        call(MI + "create", folder_path=D, asset_name=name, parent=ref(D + "/M_ShipDecal.M_ShipDecal"))["returnValue"]
    call(MI + "set_texture_parameter", instance=inst, name="Tex", value=ref(D + "/%s.%s" % (tex, tex)))
    call(MI + "set_vector_parameter", instance=inst, name="Tint", value={"r": tint[0], "g": tint[1], "b": tint[2], "a": 1})
    for k, v in (("Cols", cols), ("Rows", rows), ("Cell", cell), ("Opacity", opacity)):
        call(MI + "set_scalar_parameter", instance=inst, name=k, value=float(v))
    return p


def hull_y(x, z, side):
    """Distance-based trace from outside toward the centreline; returns the hull surface y (cm)."""
    s = 6000.0 * side
    d = call(SC + "trace_world", start={"x": x, "y": s, "z": z}, end={"x": x, "y": 0, "z": z})["returnValue"]
    return s - side * float(d) if d else None


def stern_x(y, z):
    d = call(SC + "trace_world", start={"x": -20000, "y": y, "z": z}, end={"x": 0, "y": y, "z": z})["returnValue"]
    return -20000 + float(d) if d else None


def run():
    out = {}
    for t in ("T_Decal_Name", "T_Decal_Stern", "T_Decal_Draft", "T_Decal_Bulb", "T_Decal_Numbers"):
        if not call(AS + "exists", path=D + "/" + t)["returnValue"]:
            call(TX + "import_file", folder_path=D, asset_name=t, source_file=SRC + t + ".png")
    build_material()
    navy, white, black = (0.015, 0.03, 0.08), (0.85, 0.85, 0.85), (0.02, 0.02, 0.02)
    mats = {"name": mi("MI_Decal_Name", "T_Decal_Name", navy), "stern": mi("MI_Decal_Stern", "T_Decal_Stern", navy),
            "draft": mi("MI_Decal_Draft", "T_Decal_Draft", white), "bulb": mi("MI_Decal_Bulb", "T_Decal_Bulb", white)}
    for n in range(1, 19):
        mats["lb%d" % n] = mi("MI_Decal_LB%02d" % n, "T_Decal_Numbers", black, 5, 5, n - 1)
    # decal specs: (name, mat, x, z, side, width, height, depth, kind)
    specs = ARGS["specs"]
    placed = []
    pending = []
    have = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]]
    existing = [c["refPath"].split(":")[-1].replace("_GEN_VARIABLE", "") for c in call(AC + "get_components", actor=ref(BPATH), component_type=None)["returnValue"]] if False else []
    for s in specs:
        name, mat, x, z, side, w, h, depth, kind = s
        if kind == "stern":
            sx = stern_x(0, z)
            loc, yaw = {"x": sx, "y": 0, "z": z}, 0.0
        else:
            y = hull_y(x, z, side)
            if y is None:
                out[name] = "no hit"
                continue
            loc, yaw = {"x": x, "y": y, "z": z}, (-90.0 if side > 0 else 90.0) + ARGS.get("yaw_add", 0)
        if name in have:
            comp = ref(C + name + "_GEN_VARIABLE")
        else:
            comp = call(AC + "add_component", owner=ref(BPATH), component_type=ref("/Script/Engine.DecalComponent"), name=name)["returnValue"]
        call(AC + "set_parent_component", component=comp, parent=ref(C + "ShipBody_GEN_VARIABLE"))
        vals = {"DecalMaterial": mats[mat] + "." + mats[mat].split("/")[-1], "DecalSize": {"x": depth, "y": w / 2, "z": h / 2},
                "RelativeLocation": loc, "RelativeRotation": {"pitch": 0, "yaw": yaw, "roll": ARGS.get("roll", 0)}, "FadeScreenSize": 0.0}
        setp(ref(C + name + "_GEN_VARIABLE"), vals)
        pending.append((name, vals))
        placed.append((name, round(loc["x"]), round(loc["y"]), round(loc["z"])))
    out["placed"] = placed
    call(BP + "compile_blueprint", blueprint=ref(BPATH))
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor", BPATH.split(".")[0], D + "/M_ShipDecal"] + [mats[k] for k in mats] + [D + "/" + t for t in ("T_Decal_Name", "T_Decal_Stern", "T_Decal_Draft", "T_Decal_Bulb", "T_Decal_Numbers")])
    return out
