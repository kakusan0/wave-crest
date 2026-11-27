MT = "editor_toolset.toolsets.material.MaterialTools."
F = "/Game/CruiseShip/Materials"
MPC = F + "/MPC_World.MPC_World"
def expr(m, cls, x, y, props=None):
    e = call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]
    if props:
        call(OB + "set_properties", instance=e, values=json.dumps(props))
    return e
def con(a, b, inp, outn=""):
    call(MT + "connect_expressions", from_expression=a, from_output_name=outn, to_expression=b, to_input_name=inp)
def run():
    out = {}
    mpc = ref(MPC)
    cur = json.loads(call(OB + "get_properties", instance=mpc, properties=["ScalarParameters"])["returnValue"])["ScalarParameters"]
    names = [p["parameterName"] for p in cur]
    sp = [{"ParameterName": p["parameterName"], "DefaultValue": p["defaultValue"], "Id": p["id"]} for p in cur]
    for n in ["Wet", "SnowCover", "Fog", "Rain"]:
        if n not in names:
            sp.append({"ParameterName": n, "DefaultValue": 0.0})
    call(OB + "set_properties", instance=mpc, values=json.dumps({"ScalarParameters": sp}))
    out["mpc"] = call(OB + "get_properties", instance=mpc, properties=["ScalarParameters"])["returnValue"]
    m = ref(F + "/M_ShipBase.M_ShipBase")
    ex = {}
    for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]:
        try:
            pn = json.loads(call(OB + "get_properties", instance=e, properties=["ParameterName"])["returnValue"])["ParameterName"]
            ex[pn] = e
        except Exception:
            pass
    out["ex"] = list(ex.keys())
    if "WetCP" in ex or len(ex) > 4:
        return out
    bc, ro, em = ex["BaseColor"], ex["Roughness"], ex["Emissive"]
    def cp(n, y):
        e = expr(m, "MaterialExpressionCollectionParameter", -900, y)
        call(OB + "set_properties", instance=e, values=json.dumps({"Collection": MPC, "ParameterName": n}))
        return e
    wet = cp("Wet", 500); snow = cp("SnowCover", 650); fog = cp("Fog", 800)
    nrm = expr(m, "MaterialExpressionVertexNormalWS", -900, 950)
    mask = expr(m, "MaterialExpressionComponentMask", -750, 950, {"R": False, "G": False, "B": True, "A": False})
    con(nrm, mask, "")
    out["mask_in"] = call(MT + "get_expression_input_names", expression=mask)["returnValue"]
    up = expr(m, "MaterialExpressionMultiply", -600, 900)
    con(mask, up, "A"); con(snow, up, "B")
    upsat = expr(m, "MaterialExpressionSaturate", -480, 900)
    con(up, upsat, "")
    # wet darkening
    dark = expr(m, "MaterialExpressionMultiply", -600, 0, {"ConstB": 0.55})
    con(bc, dark, "A")
    lw = expr(m, "MaterialExpressionLinearInterpolate", -450, 0)
    con(bc, lw, "A"); con(dark, lw, "B"); con(wet, lw, "Alpha")
    white = expr(m, "MaterialExpressionConstant3Vector", -450, 150, {"Constant": {"R": 0.88, "G": 0.9, "B": 0.95, "A": 1}})
    ls = expr(m, "MaterialExpressionLinearInterpolate", -300, 0)
    con(lw, ls, "A"); con(white, ls, "B"); con(upsat, ls, "Alpha")
    call(MT + "connect_to_output", expression=ls, output_name="", material_property="MP_BaseColor")
    # roughness
    rw = expr(m, "MaterialExpressionMultiply", -600, 250, {"ConstB": 0.25})
    con(ro, rw, "A")
    lr = expr(m, "MaterialExpressionLinearInterpolate", -450, 250)
    con(ro, lr, "A"); con(rw, lr, "B"); con(wet, lr, "Alpha")
    lr2 = expr(m, "MaterialExpressionLinearInterpolate", -300, 250, {"ConstB": 0.75})
    con(lr, lr2, "A"); con(upsat, lr2, "Alpha")
    call(MT + "connect_to_output", expression=lr2, output_name="", material_property="MP_Roughness")
    # emissive boost in fog
    fg = expr(m, "MaterialExpressionMultiply", -600, 400, {"ConstB": 4.0})
    con(fog, fg, "A")
    fg1 = expr(m, "MaterialExpressionAdd", -480, 400, {"ConstB": 1.0})
    con(fg, fg1, "A")
    emm = expr(m, "MaterialExpressionMultiply", -300, 400)
    con(em, emm, "A"); con(fg1, emm, "B")
    call(MT + "connect_to_output", expression=emm, output_name="", material_property="MP_EmissiveColor")
    call(MT + "recompile", material_or_function=m)
    out["done"] = True
    return out
