MT = "editor_toolset.toolsets.material.MaterialTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
MAT = "/Game/CruiseShip/Materials/Water/M_WaterWhitecap"
FOAM = "/Water/Textures/Foam/T_WaterFlow_01_Foam_Tiled.T_WaterFlow_01_Foam_Tiled"


def run():
    out = {}
    m = ref(MAT + ".M_WaterWhitecap")
    exprs = call(MT + "get_expressions", material_or_function=m)["returnValue"]
    names = {e["refPath"].split(":")[-1]: e for e in exprs}
    if any(k.startswith("MaterialExpressionVectorParameter") and
           json.loads(call(OB + "get_properties", instance=e, properties=["ParameterName"])["returnValue"])["ParameterName"] == "Wake Ship"
           for k, e in names.items()):
        return {"note": "already built"}
    white = names["MaterialExpressionSaturate_3"]
    lerps = [names["MaterialExpressionLinearInterpolate_%d" % i] for i in range(3)]
    brk = [e for k, e in names.items() if k.startswith("MaterialExpressionBreakMaterialAttributes")][0]
    mk = [e for k, e in names.items() if k.startswith("MaterialExpressionMakeMaterialAttributes")][0]

    X, Y = 3000, 1500
    pos = [0]

    def add(cls):
        pos[0] += 1
        return call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls),
                    x=X + (pos[0] % 8) * 180, y=Y + (pos[0] // 8) * 140)["returnValue"]

    def con(a, ao, b, bi):
        call(MT + "connect_expressions", from_expression=a, from_output_name=ao, to_expression=b, to_input_name=bi)

    def setp(e, d):
        call(OB + "set_properties", instance=e, values=json.dumps(d))

    def const(v):
        c = add("MaterialExpressionConstant"); setp(c, {"R": v}); return c

    def param(name, v):
        p = add("MaterialExpressionScalarParameter"); setp(p, {"ParameterName": name, "DefaultValue": v, "Group": "Wake"}); return p

    def op(cls, a, b, ao="", bo=""):
        e = add(cls); con(a, ao, e, "A"); con(b, bo, e, "B"); return e

    def un(cls, a, ao=""):
        e = add(cls); con(a, ao, e, ""); return e

    def mask(src, r, g, b, a):
        e = add("MaterialExpressionComponentMask"); setp(e, {"R": r, "G": g, "B": b, "A": a}); con(src, "", e, ""); return e

    wp = add("MaterialExpressionWorldPosition")
    xy = mask(wp, True, True, False, False)
    ship = add("MaterialExpressionVectorParameter")
    setp(ship, {"ParameterName": "Wake Ship", "DefaultValue": {"r": 0, "g": 0, "b": 1, "a": 0}, "Group": "Wake"})
    sp = mask(ship, True, True, False, False)
    dr = mask(ship, False, False, True, True)
    strength, length = param("Wake Strength", 0.0), param("Wake Length", 60000.0)
    hhl, hb = param("Wake Hull Half Length", 15000.0), param("Wake Half Beam", 1900.0)

    rel = op("MaterialExpressionSubtract", xy, sp)
    along = op("MaterialExpressionMultiply", op("MaterialExpressionDotProduct", rel, dr), const(-1.0))   # + = behind midships
    lat2 = op("MaterialExpressionSubtract", op("MaterialExpressionDotProduct", rel, rel), op("MaterialExpressionMultiply", along, along))
    lat = un("MaterialExpressionSquareRoot", op("MaterialExpressionMax", lat2, const(0.0)))
    a = op("MaterialExpressionSubtract", along, hhl)                       # + = behind the stern
    apos = op("MaterialExpressionMax", a, const(0.0))
    behind = un("MaterialExpressionSaturate", op("MaterialExpressionMultiply", a, const(0.01)))

    # Kelvin arms: cusp line at 19.47 deg (tan = 0.354) starting at the stern quarters, widening with distance
    armC = op("MaterialExpressionAdd", op("MaterialExpressionMultiply", apos, const(0.354)), op("MaterialExpressionMultiply", hb, const(0.8)))
    armOff = un("MaterialExpressionAbs", op("MaterialExpressionSubtract", lat, armC))
    armW = op("MaterialExpressionAdd", op("MaterialExpressionMultiply", apos, const(0.03)), const(250.0))
    arm = op("MaterialExpressionMultiply", un("MaterialExpressionSaturate", un("MaterialExpressionOneMinus", op("MaterialExpressionDivide", armOff, armW))), behind)
    # turbulent propeller wash in the centre
    washW = op("MaterialExpressionAdd", op("MaterialExpressionMultiply", hb, const(0.9)), op("MaterialExpressionMultiply", apos, const(0.04)))
    wash = op("MaterialExpressionMultiply", un("MaterialExpressionSaturate", un("MaterialExpressionOneMinus", op("MaterialExpressionDivide", lat, washW))),
              un("MaterialExpressionSaturate", op("MaterialExpressionAdd", op("MaterialExpressionMultiply", a, const(0.002)), const(1.0))))
    # foam running along the hull sides
    sideOff = un("MaterialExpressionAbs", op("MaterialExpressionSubtract", lat, hb))
    sideBand = un("MaterialExpressionSaturate", un("MaterialExpressionOneMinus", op("MaterialExpressionDivide", sideOff, const(400.0))))
    alongIn = un("MaterialExpressionSaturate", op("MaterialExpressionDivide", op("MaterialExpressionSubtract", hhl, un("MaterialExpressionAbs", along)), const(2000.0)))
    side = op("MaterialExpressionMultiply", sideBand, alongIn)
    # dissolve with distance behind the ship (= age)
    fade = un("MaterialExpressionSaturate", un("MaterialExpressionOneMinus", op("MaterialExpressionDivide", apos, length)))
    fade2 = op("MaterialExpressionMultiply", fade, fade)
    raw = op("MaterialExpressionMax", op("MaterialExpressionMax", op("MaterialExpressionMultiply", arm, const(0.7)), wash),
             op("MaterialExpressionMultiply", side, const(0.6)))
    raw = op("MaterialExpressionMultiply", op("MaterialExpressionMultiply", raw, fade2), strength)
    tex = add("MaterialExpressionTextureSample"); setp(tex, {"Texture": FOAM})
    con(op("MaterialExpressionDivide", xy, const(700.0)), "", tex, "UVs")
    wake = op("MaterialExpressionMultiply", raw, op("MaterialExpressionMultiply", tex, const(1.6), "R"))
    total = un("MaterialExpressionSaturate", op("MaterialExpressionAdd", white, wake))
    for l in lerps:
        con(total, "", l, "Alpha")

    # clip the water inside the hull footprint (tapered toward the bow, blunt stern)
    fromBow = op("MaterialExpressionAdd", along, hhl)
    front = un("MaterialExpressionSaturate", op("MaterialExpressionDivide", fromBow, const(5000.0)))
    stern = un("MaterialExpressionSaturate", op("MaterialExpressionDivide", op("MaterialExpressionSubtract", hhl, along), const(800.0)))
    width = op("MaterialExpressionMultiply", op("MaterialExpressionMultiply", hb, const(0.85)), op("MaterialExpressionMin", front, stern))
    inside = un("MaterialExpressionSaturate", op("MaterialExpressionDivide", op("MaterialExpressionSubtract", width, lat), const(100.0)))
    keep = un("MaterialExpressionOneMinus", inside)
    om = add("MaterialExpressionMultiply")
    con(brk, "OpacityMask", om, "A"); con(keep, "", om, "B")
    con(om, "", mk, "OpacityMask")
    call(MT + "recompile", material_or_function=m)
    call(AS + "save_assets", asset_paths=[MAT])
    out["nodes"] = pos[0]
    return out
