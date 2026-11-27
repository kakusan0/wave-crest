SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
MT = "editor_toolset.toolsets.material.MaterialTools."
F = "/Game/CruiseShip/Materials"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Weather/"
DST = "/Game/CruiseShip/Meshes/Weather"
MPC = F + "/MPC_World.MPC_World"


def expr(m, cls, x, y, props=None):
    e = call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]
    if props:
        call(OB + "set_properties", instance=e, values=json.dumps(props))
    return e


def con(a, b, inp, outn=""):
    call(MT + "connect_expressions", from_expression=a, from_output_name=outn, to_expression=b, to_input_name=inp)


def build_mat(out):
    p = F + "/M_RainGlass"
    if call(AS + "exists", path=p)["returnValue"]:
        return ref(p + ".M_RainGlass")
    m = call(MT + "create_material", folder_path=F, asset_name="M_RainGlass")["returnValue"]
    call(OB + "set_properties", instance=m, values=json.dumps({"BlendMode": "BLEND_Translucent", "TwoSided": False}))
    tc = expr(m, "MaterialExpressionTextureCoordinate", -1400, 0, {"UTiling": 9.0, "VTiling": 9.0})
    pan = expr(m, "MaterialExpressionPanner", -1200, 0, {"SpeedX": 0.0, "SpeedY": 0.12})
    con(tc, pan, "Coordinate")
    zero = expr(m, "MaterialExpressionConstant", -1200, 200, {"R": 0.0})
    ap = expr(m, "MaterialExpressionAppendVector", -1000, 0)
    con(pan, ap, "A"); con(zero, ap, "B")
    nz = expr(m, "MaterialExpressionNoise", -800, 0, {"NoiseFunction": "NOISEFUNCTION_VoronoiALU", "Scale": 1.0, "Quality": 1, "Levels": 1,
                                                    "OutputMin": 0.0, "OutputMax": 1.0, "bTurbulence": False})
    out["noise_in"] = call(MT + "get_expression_input_names", expression=nz)["returnValue"]
    con(ap, nz, "World Position")
    # droplet = saturate((0.32 - n) * 6)
    sub = expr(m, "MaterialExpressionSubtract", -600, 0, {"ConstA": 0.32})
    out["sub_in"] = call(MT + "get_expression_input_names", expression=sub)["returnValue"]
    con(nz, sub, "B")
    mul = expr(m, "MaterialExpressionMultiply", -450, 0, {"ConstB": 6.0})
    con(sub, mul, "A")
    sat = expr(m, "MaterialExpressionSaturate", -300, 0)
    con(mul, sat, "")
    rain = expr(m, "MaterialExpressionCollectionParameter", -450, 200)
    call(OB + "set_properties", instance=rain, values=json.dumps({"Collection": MPC, "ParameterName": "Rain"}))
    op = expr(m, "MaterialExpressionMultiply", -150, 100)
    con(sat, op, "A"); con(rain, op, "B")
    op2 = expr(m, "MaterialExpressionMultiply", 0, 100, {"ConstB": 0.55})
    con(op, op2, "A")
    col = expr(m, "MaterialExpressionConstant3Vector", -150, -150, {"Constant": {"R": 0.75, "G": 0.8, "B": 0.85, "A": 1}})
    ro = expr(m, "MaterialExpressionConstant", -150, -50, {"R": 0.05})
    call(MT + "connect_to_output", expression=col, output_name="", material_property="MP_BaseColor")
    call(MT + "connect_to_output", expression=ro, output_name="", material_property="MP_Roughness")
    call(MT + "connect_to_output", expression=op2, output_name="", material_property="MP_Opacity")
    call(MT + "recompile", material_or_function=m)
    return m


def run():
    out = {"imp": {}}
    mat = build_mat(out)
    for nm in ["SM_Bridge_RainGlass", "SM_CruiseShip_Wiper"]:
        p = DST + "/" + nm
        if not call(AS + "exists", path=p)["returnValue"]:
            try:
                out["imp"][nm] = len(call(SM + "import_file", folder_path=DST, asset_name=nm, source_file=SRC + nm + ".fbx",
                                          import_materials=False, import_textures=False, combine_meshes=True)["returnValue"])
            except Exception as e:
                out["imp"][nm] = "ERR " + str(e)[:200]
                continue
        mr = ref(p + "." + nm)
        slots = call(SM + "get_material_slots", mesh=mr)["returnValue"]
        out[nm + "_slots"] = slots
        for slot in slots:
            m = mat if slot == "RainGlass" else ref(F + "/MI_Metal.MI_Metal")
            call(SM + "set_material", mesh=mr, slot_name=slot, material=m)
        out[nm + "_bounds"] = call(SM + "get_bounds", mesh=mr)["returnValue"] if False else ""
    return out
