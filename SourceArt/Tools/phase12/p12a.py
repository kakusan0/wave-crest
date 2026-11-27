MT = "editor_toolset.toolsets.material.MaterialTools."
TX = "editor_toolset.toolsets.texture.TextureTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
R = "/Game/CruiseShip/Interior"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Interior/Textures/"
TEX = ["Wood", "Planks", "Marble", "Tile", "Carpet", "Tatami", "Fabric", "Plaster", "Geo"]
def expr(m, cls, x, y, props=None):
    e = call(MT + "add_expression", material_or_function=m, expression_class=ref("/Script/Engine." + cls), x=x, y=y)["returnValue"]
    if props:
        call(OB + "set_properties", instance=e, values=json.dumps(props))
    return e
def con(a, b, inp, outn=""):
    call(MT + "connect_expressions", from_expression=a, from_output_name=outn, to_expression=b, to_input_name=inp)
def run():
    out = {"tex": {}}
    for f in ("", "/Materials", "/Materials/Textures", "/Modules", "/Furniture", "/Themes", "/Data"):
        if not call(AS + "exists", path=R + f)["returnValue"]:
            call(AS + "create_folder", path=R + f)
    for n in TEX:
        p = R + "/Materials/Textures/T_Int_" + n
        if not call(AS + "exists", path=p)["returnValue"]:
            call(TX + "import_file", folder_path=R + "/Materials/Textures", asset_name="T_Int_" + n, source_file=SRC + "T_Int_" + n + ".png")
        out["tex"][n] = call(TX + "get_size", texture=ref(p + ".T_Int_" + n))["returnValue"]
    mp = R + "/Materials/M_Interior"
    if not call(AS + "exists", path=mp)["returnValue"]:
        m = call(MT + "create_material", folder_path=R + "/Materials", asset_name="M_Interior")["returnValue"]
        tc = expr(m, "MaterialExpressionTextureCoordinate", -1100, 0)
        til = expr(m, "MaterialExpressionScalarParameter", -1100, 120, {"ParameterName": "Tiling", "DefaultValue": 1.0})
        mul = expr(m, "MaterialExpressionMultiply", -950, 40)
        con(tc, mul, "A"); con(til, mul, "B")
        tex = expr(m, "MaterialExpressionTextureSampleParameter2D", -800, 0, {"ParameterName": "Tex", "Texture": R + "/Materials/Textures/T_Int_Plaster.T_Int_Plaster"})
        out["tex_in"] = call(MT + "get_expression_input_names", expression=tex)["returnValue"]
        con(mul, tex, "UVs")
        ca = expr(m, "MaterialExpressionVectorParameter", -800, -300, {"ParameterName": "ColorA", "DefaultValue": {"R": 0.5, "G": 0.5, "B": 0.5, "A": 1}})
        cb = expr(m, "MaterialExpressionVectorParameter", -800, -150, {"ParameterName": "ColorB", "DefaultValue": {"R": 0.8, "G": 0.8, "B": 0.8, "A": 1}})
        lp = expr(m, "MaterialExpressionLinearInterpolate", -500, -150)
        con(ca, lp, "A"); con(cb, lp, "B"); con(tex, lp, "Alpha", "R")
        call(MT + "connect_to_output", expression=lp, output_name="", material_property="MP_BaseColor")
        ro = expr(m, "MaterialExpressionScalarParameter", -500, 100, {"ParameterName": "Roughness", "DefaultValue": 0.6})
        call(MT + "connect_to_output", expression=ro, output_name="", material_property="MP_Roughness")
        me = expr(m, "MaterialExpressionScalarParameter", -500, 200, {"ParameterName": "Metallic", "DefaultValue": 0.0})
        call(MT + "connect_to_output", expression=me, output_name="", material_property="MP_Metallic")
        em = expr(m, "MaterialExpressionScalarParameter", -500, 300, {"ParameterName": "Emissive", "DefaultValue": 0.0})
        emm = expr(m, "MaterialExpressionMultiply", -300, 250)
        con(lp, emm, "A"); con(em, emm, "B")
        call(MT + "connect_to_output", expression=emm, output_name="", material_property="MP_EmissiveColor")
        call(MT + "recompile", material_or_function=m)
        out["M_Interior"] = "made"
    gp = R + "/Materials/M_InteriorGlass"
    if not call(AS + "exists", path=gp)["returnValue"]:
        m = call(MT + "create_material", folder_path=R + "/Materials", asset_name="M_InteriorGlass")["returnValue"]
        call(OB + "set_properties", instance=m, values=json.dumps({"BlendMode": "BLEND_Translucent", "TwoSided": True}))
        c = expr(m, "MaterialExpressionVectorParameter", -500, 0, {"ParameterName": "Color", "DefaultValue": {"R": 0.45, "G": 0.55, "B": 0.6, "A": 1}})
        call(MT + "connect_to_output", expression=c, output_name="", material_property="MP_BaseColor")
        o = expr(m, "MaterialExpressionScalarParameter", -500, 150, {"ParameterName": "Opacity", "DefaultValue": 0.25})
        call(MT + "connect_to_output", expression=o, output_name="", material_property="MP_Opacity")
        r = expr(m, "MaterialExpressionScalarParameter", -500, 250, {"ParameterName": "Roughness", "DefaultValue": 0.05})
        call(MT + "connect_to_output", expression=r, output_name="", material_property="MP_Roughness")
        call(MT + "recompile", material_or_function=m)
        out["M_InteriorGlass"] = "made"
    call(AS + "save_assets", asset_paths=[R + "/Materials/M_Interior", R + "/Materials/M_InteriorGlass"] + [R + "/Materials/Textures/T_Int_" + n for n in TEX])
    return out
