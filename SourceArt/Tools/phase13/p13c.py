MT = "editor_toolset.toolsets.material.MaterialTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
TX = "editor_toolset.toolsets.texture.TextureTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
F = "/Game/CruiseShip/Materials"
TF = F + "/Textures"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Textures/Ship/"
MPC = F + "/MPC_World.MPC_World"
TEX = {"T_HullPlate_BC": "BC", "T_HullPlate_N": "N", "T_HullPlate_ORM": "M", "T_DeckTeak_BC": "BC", "T_DeckTeak_N": "N",
       "T_DeckTeak_ORM": "M", "T_PaintedMetal_BC": "BC", "T_PaintedMetal_N": "N", "T_PaintedMetal_ORM": "M",
       "T_DetailPaint_N": "N", "T_Grime_M": "M"}

UV_CODE = """float3 a = abs(N);
float2 uv = (a.z > 0.65) ? P.xy : ((a.y >= a.x) ? float2(P.x, P.z) : float2(P.y, P.z));
return uv / 100.0;"""
NRM_CODE = """float3 n = normalize(float3(TN.xy + DN.xy * DK, TN.z));
n.xy *= NK;
float3 a = abs(N);
float3 Nn = normalize(N);
float3 T; float3 B;
if (a.z > 0.65) { T = float3(1, 0, 0); B = float3(0, -1, 0); }
else if (a.y >= a.x) { T = float3(1, 0, 0); B = float3(0, 0, -1); }
else { T = float3(0, 1, 0); B = float3(0, 0, -1); }
return normalize(T * n.x + B * n.y + Nn * max(n.z, 0.2));"""
COL_CODE = """float3 c = BC * Tint.rgb;
c *= lerp(1.0 - Macro, 1.0 + Macro * 0.5, G2.g);
float up = saturate((NL.z - 0.6) * 2.5);
float wl = saturate(1.0 - abs(P.z - 30.0) / 90.0);
float wls = G1.r * saturate(1.0 - P.z / 350.0) * step(0.0, P.z);
float wmask = saturate(wl * (0.55 + 0.45 * G1.b) + wls * 0.45) * WaterAmt * (1.0 - up);
c = lerp(c, float3(0.07, 0.08, 0.05), wmask);
float rust = G1.r * saturate((G2.b - 0.55) * 4.0) * RustAmt * (1.0 - up);
c = lerp(c, float3(0.18, 0.07, 0.025), saturate(rust));
float soot = saturate((P.z - SootZ) / 700.0) * (0.55 + 0.45 * G1.b) * SootAmt;
c = lerp(c, float3(0.015, 0.015, 0.015), saturate(soot));
c = lerp(c, c * 1.12 + 0.02, up * DeckWear * G2.r);
c *= lerp(1.0, 0.55, Wet);
c = lerp(c, float3(0.85, 0.88, 0.92), saturate(up * Snow * 1.2));
return c;"""
RGH_CODE = """float up = saturate((NL.z - 0.6) * 2.5);
float r = R * RoughMul;
float puddle = up * saturate((G2.g - 0.45) * 5.0);
r = lerp(r, r * 0.3, Wet);
r = lerp(r, 0.04, Wet * puddle);
r = lerp(r, 0.8, saturate(up * Snow * 1.2));
return r;"""


def expr(m, cls, x, y, props=None):
    e = call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]
    if props:
        call(OB + "set_properties", instance=e, values=json.dumps(props))
    return e


def con(a, b, inp, outn=""):
    call(MT + "connect_expressions", from_expression=a, from_output_name=outn, to_expression=b, to_input_name=inp)


def custom(m, x, y, code, otype, inputs, desc):
    e = expr(m, "MaterialExpressionCustom", x, y, {"Code": code, "OutputType": otype, "Description": desc})
    call(OB + "set_properties", instance=e, values=json.dumps({"Inputs": [{"InputName": inputs[0]}]}))
    if len(inputs) > 1:
        cur = json.loads(call(OB + "get_properties", instance=e, properties=["Inputs"])["returnValue"])["Inputs"]
        arr = list(cur)
        for n in inputs[1:]:
            el = json.loads(json.dumps(cur[0]))
            el["inputName"] = n
            arr.append(el)
        call(OB + "set_properties", instance=e, values=json.dumps({"Inputs": arr}))
    return e


def sp(m, name, val, x, y):
    return expr(m, "MaterialExpressionScalarParameter", x, y, {"ParameterName": name, "DefaultValue": float(val)})


def tex(m, name, default, x, y, stype):
    return expr(m, "MaterialExpressionTextureSampleParameter2D", x, y, {"ParameterName": name, "Texture": TF + "/%s.%s" % (default, default), "SamplerType": stype})


def build_material(out):
    mp = F + "/M_ShipPBR"
    if call(AS + "exists", path=mp)["returnValue"]:
        out["M_ShipPBR"] = "exists"
        return
    m = call(MT + "create_material", folder_path=F, asset_name="M_ShipPBR")["returnValue"]
    call(OB + "set_properties", instance=m, values=json.dumps({"bTangentSpaceNormal": False}))
    lp = expr(m, "MaterialExpressionLocalPosition", -2600, 0)
    nws = expr(m, "MaterialExpressionVertexNormalWS", -2600, 200)
    nl = expr(m, "MaterialExpressionTransform", -2400, 200, {"TransformSourceType": "TRANSFORMSOURCE_World", "TransformType": "TRANSFORM_Local"})
    con(nws, nl, "")
    uvc = custom(m, -2200, 0, UV_CODE, "CMOT_Float2", ["P", "N"], "ShipUV (m)")
    con(lp, uvc, "P"); con(nl, uvc, "N")
    def scaled(param, val, y):
        p = sp(m, param, val, -2200, y)
        d = expr(m, "MaterialExpressionDivide", -2000, y)
        con(uvc, d, "A"); con(p, d, "B")
        return d
    uv_main, uv_det, uv_g1, uv_g2 = scaled("TileM", 8, 300), scaled("DetailTileM", 1, 450), scaled("GrimeTileM", 4, 600), scaled("MacroTileM", 64, 750)
    tbc = tex(m, "BaseColorTex", "T_HullPlate_BC", -1700, -400, "SAMPLERTYPE_Color")
    tn = tex(m, "NormalTex", "T_HullPlate_N", -1700, -100, "SAMPLERTYPE_Normal")
    torm = tex(m, "ORMTex", "T_HullPlate_ORM", -1700, 200, "SAMPLERTYPE_Masks")
    tdn = tex(m, "DetailNormalTex", "T_DetailPaint_N", -1700, 500, "SAMPLERTYPE_Normal")
    tg1 = tex(m, "GrimeTex", "T_Grime_M", -1700, 800, "SAMPLERTYPE_Masks")
    tg2 = tex(m, "MacroTex", "T_Grime_M", -1700, 1100, "SAMPLERTYPE_Masks")
    for t, uv in ((tbc, uv_main), (tn, uv_main), (torm, uv_main), (tdn, uv_det), (tg1, uv_g1), (tg2, uv_g2)):
        con(uv, t, "UVs")
    def mpc(n, y):
        e = expr(m, "MaterialExpressionCollectionParameter", -1300, y)
        call(OB + "set_properties", instance=e, values=json.dumps({"Collection": MPC, "ParameterName": n}))
        return e
    wet, snow = mpc("Wet", 1300), mpc("SnowCover", 1400)
    # colour
    col = custom(m, -900, -400, COL_CODE, "CMOT_Float3",
                 ["BC", "G1", "G2", "P", "NL", "Tint", "Macro", "WaterAmt", "RustAmt", "SootAmt", "SootZ", "DeckWear", "Wet", "Snow"], "ShipColor")
    tint = expr(m, "MaterialExpressionVectorParameter", -1300, -600, {"ParameterName": "Tint", "DefaultValue": {"R": 1, "G": 1, "B": 1, "A": 1}})
    con(tbc, col, "BC", "RGB"); con(tg1, col, "G1", "RGB"); con(tg2, col, "G2", "RGB"); con(lp, col, "P"); con(nl, col, "NL"); con(tint, col, "Tint")
    for i, (n, v) in enumerate((("Macro", 0.06), ("WaterAmt", 0.0), ("RustAmt", 0.0), ("SootAmt", 0.0), ("SootZ", 6000.0), ("DeckWear", 0.0))):
        con(sp(m, n, v, -1300, -300 + 80 * i), col, n)
    con(wet, col, "Wet"); con(snow, col, "Snow")
    call(MT + "connect_to_output", expression=col, output_name="", material_property="MP_BaseColor")
    # roughness
    rg = custom(m, -900, 300, RGH_CODE, "CMOT_Float1", ["R", "NL", "G2", "Wet", "Snow", "RoughMul"], "ShipRough")
    con(torm, rg, "R", "G"); con(nl, rg, "NL"); con(tg2, rg, "G2", "RGB"); con(wet, rg, "Wet"); con(snow, rg, "Snow")
    con(sp(m, "RoughMul", 1.0, -1300, 500), rg, "RoughMul")
    call(MT + "connect_to_output", expression=rg, output_name="", material_property="MP_Roughness")
    call(MT + "connect_to_output", expression=torm, output_name="R", material_property="MP_AmbientOcclusion")
    met = sp(m, "Metallic", 0.0, -900, 500)
    call(MT + "connect_to_output", expression=met, output_name="", material_property="MP_Metallic")
    # normal (projected tangent frame -> local -> world)
    nr = custom(m, -900, 700, NRM_CODE, "CMOT_Float3", ["TN", "DN", "DK", "N", "NK"], "ShipNormal")
    con(tn, nr, "TN", "RGB"); con(tdn, nr, "DN", "RGB"); con(nl, nr, "N")
    con(sp(m, "DetailNormal", 0.5, -1300, 700), nr, "DK"); con(sp(m, "NormalStrength", 1.0, -1300, 800), nr, "NK")
    nw = expr(m, "MaterialExpressionTransform", -600, 700, {"TransformSourceType": "TRANSFORMSOURCE_Local", "TransformType": "TRANSFORM_World"})
    con(nr, nw, "")
    call(MT + "connect_to_output", expression=nw, output_name="", material_property="MP_Normal")
    em = expr(m, "MaterialExpressionVectorParameter", -900, 900, {"ParameterName": "Emissive", "DefaultValue": {"R": 0, "G": 0, "B": 0, "A": 1}})
    call(MT + "connect_to_output", expression=em, output_name="", material_property="MP_EmissiveColor")
    call(MT + "recompile", material_or_function=m)
    call(AS + "save_assets", asset_paths=[mp])
    out["M_ShipPBR"] = "made"


def import_textures(out):
    if not call(AS + "exists", path=TF)["returnValue"]:
        call(AS + "create_folder", path=TF)
    for n, kind in TEX.items():
        p = TF + "/" + n
        if not call(AS + "exists", path=p)["returnValue"]:
            call(TX + "import_file", folder_path=TF, asset_name=n, source_file=SRC + n + ".png")
        t = ref(p + "." + n)
        if kind == "N":
            call(OB + "set_properties", instance=t, values=json.dumps({"SRGB": False, "CompressionSettings": "TC_Normalmap"}))
        elif kind == "M":
            call(OB + "set_properties", instance=t, values=json.dumps({"SRGB": False, "CompressionSettings": "TC_Masks"}))
    call(AS + "save_assets", asset_paths=[TF + "/" + n for n in TEX])
    out["tex"] = len(TEX)


def run():
    out = {}
    import_textures(out)
    build_material(out)
    old = {}
    for n in ("MI_Hull_White", "MI_Hull_Red", "MI_Deck_Wood", "MI_Funnel", "MI_Metal", "MI_Lifeboat"):
        i = ref(F + "/%s.%s" % (n, n))
        old[n] = {"c": call(MI + "get_vector_parameter", instance=i, name="BaseColor")["returnValue"],
                  "r": call(MI + "get_scalar_parameter", instance=i, name="Roughness")["returnValue"],
                  "m": call(MI + "get_scalar_parameter", instance=i, name="Metallic")["returnValue"]}
    out["old"] = old
    ship = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6")
    comps = call(AC + "get_components", actor=ship, component_type=ref("/Script/Engine.StaticMeshComponent"))["returnValue"]
    ov = {}
    for c in comps:
        try:
            v = json.loads(call(OB + "get_properties", instance=c, properties=["OverrideMaterials", "StaticMesh"])["returnValue"])
            if v.get("OverrideMaterials"):
                ov[c["refPath"].split(".")[-1]] = len(v["OverrideMaterials"])
        except Exception:
            pass
    out["overrides"] = ov
    return out
