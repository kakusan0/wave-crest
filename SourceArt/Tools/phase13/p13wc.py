MT = "editor_toolset.toolsets.material.MaterialTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
F = "/Game/CruiseShip/Materials/Water"
MAT = F + "/M_WaterWhitecap"
BASE = F + "/MI_WaterOceanBase"
G_BASE = "69B8D336-16ED-4D49-9AA4-97292F050F7A"
G_ROUGH = "D1DD967C-4CAD-47D3-9E63-46FB08ECF210"
G_OPAC = "B8F50FBA-2A75-4EC1-9EF6-72CFEB27BF51"
FOAM = "/Water/Textures/Foam/T_WaterFlow_01_Foam_Tiled.T_WaterFlow_01_Foam_Tiled"


def setp(e, d):
    call(OB + "set_properties", instance=e, values=json.dumps(d))


def run():
    out = {}
    if not call(AS + "exists", path=MAT)["returnValue"]:
        call(AS + "duplicate", path="/Water/Materials/WaterSurface/Water_Material", new_path=MAT)
    if not call(AS + "exists", path=BASE)["returnValue"]:
        call(AS + "duplicate", path="/Water/Materials/WaterSurface/Water_Material_Ocean", new_path=BASE)
    m = ref(MAT + ".M_WaterWhitecap")
    call(MI + "set_parent", instance=ref(BASE + ".MI_WaterOceanBase"), parent=m)
    call(MI + "set_parent", instance=ref("/Game/CruiseShip/Materials/MI_Water_Ocean.MI_Water_Ocean"), parent=ref(BASE + ".MI_WaterOceanBase"))

    sw = call(MT + "get_property_input", material=m, material_property="MP_MaterialAttributes")["returnValue"]["expression"]
    out["sw"] = sw
    if "SetMaterialAttributes" in sw["refPath"]:
        out["note"] = "already wired"
        return out

    def add(cls, x, y):
        return call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]

    def con(a, ao, b, bi):
        call(MT + "connect_expressions", from_expression=a, from_output_name=ao, to_expression=b, to_input_name=bi)

    X = 3000
    call(MT + "delete_unused_expressions", material=m)
    get = add("MaterialExpressionBreakMaterialAttributes", X, 0)
    out["get_in"] = call(MT + "get_expression_input_names", expression=get)["returnValue"]
    go = call(MT + "get_expression_output_names", expression=get)["returnValue"]
    out["get_out"] = go
    con(sw, "", get, out["get_in"][0])

    wp = add("MaterialExpressionWorldPosition", X, 400)
    mz = add("MaterialExpressionComponentMask", X + 200, 400)
    setp(mz, {"R": False, "G": False, "B": True, "A": False})
    con(wp, "", mz, "")
    mxy = add("MaterialExpressionComponentMask", X + 200, 550)
    setp(mxy, {"R": True, "G": True, "B": False, "A": False})
    con(wp, "", mxy, "")

    def param(name, val, y):
        p = add("MaterialExpressionScalarParameter", X + 200, y)
        setp(p, {"ParameterName": name, "DefaultValue": val, "Group": "Whitecaps"})
        return p
    ph = param("Whitecap Height", 150.0, 700)
    ps = param("Whitecap Softness", 150.0, 800)
    pa = param("Whitecap Amount", 0.0, 900)
    pt = param("Whitecap Tile", 1500.0, 1000)

    sub = add("MaterialExpressionSubtract", X + 400, 400)
    con(mz, "", sub, "A"); con(ph, "", sub, "B")
    div = add("MaterialExpressionDivide", X + 550, 400)
    con(sub, "", div, "A"); con(ps, "", div, "B")
    sat = add("MaterialExpressionSaturate", X + 700, 400)
    con(div, "", sat, "")

    uv = add("MaterialExpressionDivide", X + 400, 550)
    con(mxy, "", uv, "A"); con(pt, "", uv, "B")
    tex = add("MaterialExpressionTextureSample", X + 550, 550)
    setp(tex, {"Texture": FOAM})
    con(uv, "", tex, "UVs")
    m1 = add("MaterialExpressionMultiply", X + 850, 450)
    con(sat, "", m1, "A"); con(tex, "R", m1, "B")
    m2 = add("MaterialExpressionMultiply", X + 1000, 450)
    con(m1, "", m2, "A"); con(pa, "", m2, "B")
    mask = add("MaterialExpressionSaturate", X + 1150, 450)
    con(m2, "", mask, "")

    white = add("MaterialExpressionConstant3Vector", X + 1150, 200)
    setp(white, {"Constant": {"r": 0.82, "g": 0.86, "b": 0.88, "a": 1}})
    rough = add("MaterialExpressionConstant", X + 1150, 300)
    setp(rough, {"R": 0.55})
    one = add("MaterialExpressionConstant", X + 1150, 350)
    setp(one, {"R": 1.0})

    def lerp(a, ao, b, y):
        l = add("MaterialExpressionLinearInterpolate", X + 1350, y)
        con(a, ao, l, "A"); con(b, "", l, "B"); con(mask, "", l, "Alpha")
        return l
    lc = lerp(get, "BaseColor", white, 0)
    lr = lerp(get, "Roughness", rough, 150)
    lo = lerp(get, "Opacity", one, 300)
    st = add("MaterialExpressionMakeMaterialAttributes", X + 1600, 0)
    si = call(MT + "get_expression_input_names", expression=st)["returnValue"]
    out["set_in"] = si
    repl = {"BaseColor": lc, "Roughness": lr, "Opacity": lo}
    for pin in si:
        if pin in repl:
            con(repl[pin], "", st, pin)
        elif pin in go:
            con(get, pin, st, pin)
    call(MT + "connect_to_output", expression=st, output_name="", material_property="MP_MaterialAttributes")
    call(MT + "recompile", material_or_function=m)
    call(AS + "save_assets", asset_paths=[MAT, BASE, "/Game/CruiseShip/Materials/MI_Water_Ocean"])
    return out
