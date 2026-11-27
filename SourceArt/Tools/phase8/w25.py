MT = "editor_toolset.toolsets.material.MaterialTools."
M = "/Game/CruiseShip/Materials/M_RainGlass.M_RainGlass"


def expr(m, cls, x, y, props=None):
    e = call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]
    if props:
        call(OB + "set_properties", instance=e, values=json.dumps(props))
    return e


def con(a, b, inp, outn=""):
    call(MT + "connect_expressions", from_expression=a, from_output_name=outn, to_expression=b, to_input_name=inp)


def run():
    out = {}
    m = ref(M)
    ex = {e["refPath"].split(":")[-1]: e for e in call(MT + "get_expressions", material_or_function=m)["returnValue"]}
    out["have"] = list(ex.keys())
    ap, nz, rain = ex["MaterialExpressionAppendVector_0"], ex["MaterialExpressionNoise_0"], ex["MaterialExpressionCollectionParameter_0"]
    sc = expr(m, "MaterialExpressionMultiply", -900, 300, {"ConstB": 0.35})
    con(ap, sc, "A")
    n2 = expr(m, "MaterialExpressionNoise", -750, 300, {"NoiseFunction": "NOISEFUNCTION_GradientALU", "Scale": 1.0, "Quality": 1, "Levels": 2,
                                                       "OutputMin": 0.0, "OutputMax": 1.0, "bTurbulence": False})
    con(sc, n2, "World Position")
    t1 = expr(m, "MaterialExpressionMultiply", -600, 300, {"ConstB": 0.24})
    con(n2, t1, "A")
    thr = expr(m, "MaterialExpressionAdd", -480, 300, {"ConstB": 0.12})
    con(t1, thr, "A")
    sub = expr(m, "MaterialExpressionSubtract", -350, 150)
    con(thr, sub, "A"); con(nz, sub, "B")
    mul = expr(m, "MaterialExpressionMultiply", -230, 150, {"ConstB": 9.0})
    con(sub, mul, "A")
    sat = expr(m, "MaterialExpressionSaturate", -120, 150)
    con(mul, sat, "")
    op = expr(m, "MaterialExpressionMultiply", 0, 250)
    con(sat, op, "A"); con(rain, op, "B")
    op2 = expr(m, "MaterialExpressionMultiply", 120, 250, {"ConstB": 0.4})
    con(op, op2, "A")
    em = expr(m, "MaterialExpressionMultiply", 120, 50)
    col = expr(m, "MaterialExpressionConstant3Vector", -120, 50, {"Constant": {"R": 0.55, "G": 0.6, "B": 0.66, "A": 1}})
    con(col, em, "A"); con(sat, em, "B")
    call(MT + "connect_to_output", expression=op2, output_name="", material_property="MP_Opacity")
    call(MT + "connect_to_output", expression=em, output_name="", material_property="MP_EmissiveColor")
    call(MT + "delete_unused_expressions", material=m)
    call(MT + "recompile", material_or_function=m)
    out["ok"] = True
    return out
