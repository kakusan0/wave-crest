"""Interior realism (Phase 16): reimport the interior kit and add relief/wear to M_Interior.

Run with the editor closed:
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=<this file> -unattended -nosplash
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
R = "/Game/CruiseShip/Interior"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Interior/"
TEXF = R + "/Materials/Textures"
PATS = ["Wood", "Planks", "Marble", "Tile", "Carpet", "Tatami", "Fabric", "Plaster", "Geo"]
# per pattern: normal strength, cavity AO
RELIEF = {"Planks": (1.0, 0.6), "Tile": (0.8, 0.5), "Carpet": (1.0, 0.35), "Tatami": (1.0, 0.3), "Fabric": (1.0, 0.2),
          "Plaster": (0.7, 0.0), "Wood": (0.8, 0.15), "Marble": (0.5, 0.0), "Geo": (0.6, 0.15)}
MODS = ["SM_Int_Wall", "SM_Int_Wall_Panel", "SM_Int_Wall_Shoji", "SM_Int_Wall_Window", "SM_Int_Wall_Glass", "SM_Int_Wall_Door",
        "SM_Int_Wall_DoorArch", "SM_Int_Corner", "SM_Int_Floor", "SM_Int_Floor_Medallion", "SM_Int_Ceiling", "SM_Int_Ceiling_Cove",
        "SM_Int_Pillar", "SM_Int_Pillar_Round", "SM_Int_Stair", "SM_Int_Railing", "SM_Int_BalconyDeck"]
FURN = ["SM_Furn_DiningRound4", "SM_Furn_DiningRect6", "SM_Furn_Cafe2", "SM_Furn_SofaSet", "SM_Furn_SofaL", "SM_Furn_BedDouble",
        "SM_Furn_BedTwin", "SM_Furn_Desk", "SM_Furn_Wardrobe", "SM_Furn_Bookshelf", "SM_Furn_BookshelfLow", "SM_Furn_BarCounter",
        "SM_Furn_ReadingNook", "SM_Furn_Plant", "SM_Furn_Palm", "SM_Furn_FloorLamp", "SM_Furn_Painting", "SM_Furn_PaintingWide",
        "SM_Furn_Rug", "SM_Furn_RugRound", "SM_Furn_Chandelier", "SM_Furn_CeilingLamp", "SM_Furn_LowTable", "SM_Furn_RattanSet",
        "SM_Furn_PlanterBench"]
log = []


def say(*a):
    s = " ".join(str(x) for x in a)
    log.append(s)
    unreal.log_warning("P16 " + s)


def task(src, folder, name, opts=None):
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = folder
    t.destination_name = name
    t.replace_existing = True
    t.replace_existing_settings = False
    t.automated = True
    t.save = False
    if opts is not None:
        t.options = opts
    return t


# ------------------------------------------------------------------ textures
def import_textures():
    tasks = [task(SRC + "Textures/T_Int_%s_N.png" % n, TEXF, "T_Int_%s_N" % n) for n in PATS]
    tasks.append(task(SRC + "Textures/T_Int_Grime.png", TEXF, "T_Int_Grime"))
    AT.import_asset_tasks(tasks)
    for n in PATS:
        tx = unreal.load_asset("%s/T_Int_%s_N" % (TEXF, n))
        tx.set_editor_property("srgb", False)
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        EAL.save_loaded_asset(tx)
    g = unreal.load_asset(TEXF + "/T_Int_Grime")
    g.set_editor_property("srgb", False)
    g.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
    EAL.save_loaded_asset(g)
    say("textures ok")


# ------------------------------------------------------------------ meshes
def mesh_opts():
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_materials = False
    o.import_textures = False
    o.import_as_skeletal = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = True
    return o


def import_meshes():
    fallback = {}
    for sub, names in (("Modules", MODS), ("Furniture", FURN)):
        for nm in names:
            path = "%s/%s/%s" % (R, sub, nm)
            old = unreal.load_asset(path)
            keep = {}
            ctf = None
            nanite = False
            if old:
                for sm in old.get_editor_property("static_materials"):
                    keep[str(sm.get_editor_property("material_slot_name"))] = sm.get_editor_property("material_interface")
                bs = old.get_editor_property("body_setup")
                ctf = bs.get_editor_property("collision_trace_flag") if bs else None
                nanite = old.get_editor_property("nanite_settings").get_editor_property("enabled")
            AT.import_asset_tasks([task(SRC + sub + "/" + nm + ".fbx", R + "/" + sub, nm, mesh_opts())])
            new = unreal.load_asset(path)
            mats = new.get_editor_property("static_materials")
            fixed = []
            for sm in mats:
                slot = str(sm.get_editor_property("material_slot_name"))
                m = keep.get(slot)
                if m is None:
                    key = "Accent1" if slot == "Int_Accent" else slot.replace("Int_", "")
                    m = unreal.load_asset("%s/Themes/Modern/MI_Modern_%s" % (R, key)) if slot != "Int_Glass" else \
                        unreal.load_asset("%s/Themes/Modern/MI_Modern_Glass" % R)
                    fallback.setdefault(nm, []).append(slot)
                if m:
                    sm.set_editor_property("material_interface", m)
                fixed.append(sm)
            new.set_editor_property("static_materials", fixed)
            if ctf is not None:
                new.get_editor_property("body_setup").set_editor_property("collision_trace_flag", ctf)
            if nanite:
                ns = new.get_editor_property("nanite_settings")
                ns.set_editor_property("enabled", True)
                new.set_editor_property("nanite_settings", ns)
            EAL.save_loaded_asset(new)
    say("meshes ok; new slots:", fallback)
    # an import may have made stray materials next to the meshes
    for sub in ("Modules", "Furniture"):
        for a in EAL.list_assets(R + "/" + sub, recursive=False):
            if unreal.EditorAssetLibrary.find_asset_data(a).asset_class_path.asset_name in ("Material", "MaterialInstanceConstant"):
                say("stray material removed", a)
                EAL.delete_asset(a)


# ------------------------------------------------------------------ M_Interior
def param(mat, cls, name, x, y, value=None):
    e = MEL.create_material_expression(mat, cls, x, y)
    e.set_editor_property("parameter_name", name)
    if value is not None:
        e.set_editor_property("default_value", value)
    return e


def upgrade_material():
    mat = unreal.load_asset(R + "/Materials/M_Interior")
    have = [str(p) for p in MEL.get_scalar_parameter_names(mat)]
    if "NormalStrength" in have:
        say("material already upgraded")
        return
    lerp_col = MEL.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.get_material_property_input_node(mat, unreal.MaterialProperty.MP_ROUGHNESS)
    ins = MEL.get_inputs_for_material_expression(mat, lerp_col)        # ColorA, ColorB, Tex
    tex = ins[2]
    uv = MEL.get_inputs_for_material_expression(mat, tex)[0]           # TexCoord * Tiling
    say("graph", lerp_col.get_name(), rough.get_name(), tex.get_name(), uv.get_name() if uv else None)
    # relief: tangent-space normal map lerped toward flat by NormalStrength
    nt = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -800, 450)
    nt.set_editor_property("parameter_name", "NormalTex")
    nt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    nt.set_editor_property("texture", unreal.load_asset(TEXF + "/T_Int_Plaster_N"))
    MEL.connect_material_expressions(uv, "", nt, "UVs")
    ns = param(mat, unreal.MaterialExpressionScalarParameter, "NormalStrength", -800, 650, 1.0)
    flat = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -800, 750)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    nl = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, 500)
    MEL.connect_material_expressions(flat, "", nl, "A")
    MEL.connect_material_expressions(nt, "RGB", nl, "B")
    MEL.connect_material_expressions(ns, "", nl, "Alpha")
    MEL.connect_material_property(nl, "", unreal.MaterialProperty.MP_NORMAL)
    # wear / dust: a large soft mask darkens the colour and varies the roughness so tiles do not repeat visibly
    tc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1300, 900)
    gs = param(mat, unreal.MaterialExpressionScalarParameter, "GrimeScale", -1300, 1000, 0.23)
    gm = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1100, 950)
    MEL.connect_material_expressions(tc, "", gm, "A")
    MEL.connect_material_expressions(gs, "", gm, "B")
    gt = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, 950)
    gt.set_editor_property("parameter_name", "GrimeTex")
    gt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE)
    gt.set_editor_property("texture", unreal.load_asset(TEXF + "/T_Int_Grime"))
    MEL.connect_material_expressions(gm, "", gt, "UVs")
    wear = param(mat, unreal.MaterialExpressionScalarParameter, "Wear", -900, 1150, 0.12)
    om = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -700, 1150)
    MEL.connect_material_expressions(wear, "", om, "")
    wl = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, 1000)
    wl.set_editor_property("const_b", 1.0)
    MEL.connect_material_expressions(om, "", wl, "A")
    MEL.connect_material_expressions(gt, "R", wl, "Alpha")
    bc = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, -150)
    MEL.connect_material_expressions(lerp_col, "", bc, "A")
    MEL.connect_material_expressions(wl, "", bc, "B")
    MEL.connect_material_property(bc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # roughness: base + (grime - 0.5) * RoughVar + (0.5 - mask) * RoughMask   (grooves and weave gaps are duller)
    rv = param(mat, unreal.MaterialExpressionScalarParameter, "RoughVar", -700, 1300, 0.2)
    rm = param(mat, unreal.MaterialExpressionScalarParameter, "RoughMask", -700, 1400, 0.15)
    s1 = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, -500, 1250)
    s1.set_editor_property("const_b", 0.5)
    MEL.connect_material_expressions(gt, "R", s1, "A")
    m1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 1250)
    MEL.connect_material_expressions(s1, "", m1, "A")
    MEL.connect_material_expressions(rv, "", m1, "B")
    s2 = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, -500, 1400)
    s2.set_editor_property("const_a", 0.5)
    MEL.connect_material_expressions(tex, "R", s2, "B")
    m2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 1400)
    MEL.connect_material_expressions(s2, "", m2, "A")
    MEL.connect_material_expressions(rm, "", m2, "B")
    a1 = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -200, 1300)
    MEL.connect_material_expressions(rough, "", a1, "A")
    MEL.connect_material_expressions(m1, "", a1, "B")
    a2 = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -100, 1350)
    MEL.connect_material_expressions(a1, "", a2, "A")
    MEL.connect_material_expressions(m2, "", a2, "B")
    sat = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, 0, 1350)
    MEL.connect_material_expressions(a2, "", sat, "")
    MEL.connect_material_property(sat, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # cavity occlusion from the pattern (plank joints, grout, weave)
    ca = param(mat, unreal.MaterialExpressionScalarParameter, "CavityAO", -500, 1550, 0.0)
    al = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, 1550)
    al.set_editor_property("const_a", 1.0)
    MEL.connect_material_expressions(tex, "R", al, "B")
    MEL.connect_material_expressions(ca, "", al, "Alpha")
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    say("material upgraded")


def update_instances():
    parent = unreal.load_asset(R + "/Materials/M_Interior")
    n = 0
    for a in EAL.list_assets(R + "/Themes", recursive=True):
        mi = unreal.load_asset(a)
        if not isinstance(mi, unreal.MaterialInstanceConstant) or mi.get_editor_property("parent") != parent:
            continue
        tx = MEL.get_material_instance_texture_parameter_value(mi, "Tex")
        pat = tx.get_name().replace("T_Int_", "") if tx else "Plaster"
        if pat not in RELIEF:
            continue
        strength, cav = RELIEF[pat]
        metal = MEL.get_material_instance_scalar_parameter_value(mi, "Metallic")
        emis = MEL.get_material_instance_scalar_parameter_value(mi, "Emissive")
        if metal > 0.5:
            strength, cav = 0.15, 0.0          # polished brass/steel trims keep a clean finish
        if emis > 0.5:
            strength, cav = 0.0, 0.0           # lamp shades and light strips
        MEL.set_material_instance_texture_parameter_value(mi, "NormalTex", unreal.load_asset("%s/T_Int_%s_N" % (TEXF, pat)))
        MEL.set_material_instance_scalar_parameter_value(mi, "NormalStrength", strength)
        MEL.set_material_instance_scalar_parameter_value(mi, "CavityAO", cav)
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi)
        n += 1
    say("instances updated", n)


import_textures()
upgrade_material()
update_instances()
import_meshes()
open("C:/UnrealProjects/MyProject/Saved/p16_import.log", "w", encoding="utf-8").write("\n".join(log))
