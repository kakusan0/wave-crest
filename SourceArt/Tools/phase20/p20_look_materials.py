"""Phase 20 look (film shots): the submarine hull master material and the fire / smoke particle materials.

Run with the editor closed, after `blender -b --factory-startup --python SourceArt/Tools/build_sub_textures.py`:
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_look_materials.py -unattended -nosplash -nop4

  /Game/CruiseShip/Meshes/Submarine/T_SubTile_N, T_SubTile_M, T_SubGrime   (textures)
  /Game/CruiseShip/Meshes/Submarine/M_SubHull      opaque, lit. Anechoic tiles (normal + seams + a few missing tiles
      showing the steel), large-scale paint fade, salt streaks above the water, and a wet band at the waterline:
      everything below  SeaLevelZ + WetHeightCm (ragged) is dark and glossy. "Wetness" (0..1) wets the whole boat
      (just surfaced, rain); the C++ pawn sets it on a dynamic instance.
  MI_SubHull_Top / MI_SubHull_Low                  the upper hull / the lower hull and sail-side surfaces; these replace
      MI_Sub_Hull / MI_Sub_HullLow on every submarine mesh slot "Sub_Hull" / "Sub_HullLow".
  /Game/CruiseShip/FX/T_SmokeFlipbook, T_FireFlipbook
  /Game/CruiseShip/FX/M_SmokeParticle             lit translucent smoke puffs (one random frame of 4x4 per particle).
      Particle colour RGB = albedo (white steam .. black oil smoke), alpha = opacity.
  /Game/CruiseShip/FX/M_FireParticle              unlit additive flame / fireball; the frame flickers 12 times a second.
      Particle colour RGB x alpha = brightness (use values far above 1, e.g. 20-80, for daylight).
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
SUB = "/Game/CruiseShip/Meshes/Submarine"
FX = "/Game/CruiseShip/FX"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Textures/"
log = []
M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide
LERP, SAT = unreal.MaterialExpressionLinearInterpolate, unreal.MaterialExpressionSaturate
FLOOR, FRAC = unreal.MaterialExpressionFloor, unreal.MaterialExpressionFrac


def say(*a):
    unreal.log_warning("P20LOOK " + " ".join(str(x) for x in a))


# ---------------------------------------------------------------- textures
def import_tex(src, dst, name, srgb, normal=False):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", src)
    t.set_editor_property("destination_path", dst)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    AT.import_asset_tasks([t])
    tex = unreal.load_asset("%s/%s" % (dst, name))
    if normal:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    else:
        tex.set_editor_property("srgb", srgb)
        if not srgb:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    EAL.save_loaded_asset(tex)
    return tex


tile_n = import_tex(SRC + "Sub/T_SubTile_N.png", SUB, "T_SubTile_N", False, normal=True)
tile_m = import_tex(SRC + "Sub/T_SubTile_M.png", SUB, "T_SubTile_M", False)
grime = import_tex(SRC + "Sub/T_SubGrime.png", SUB, "T_SubGrime", False)
smoke_t = import_tex(SRC + "VFX/T_SmokeFlipbook.png", FX, "T_SmokeFlipbook", True)
fire_t = import_tex(SRC + "VFX/T_FireFlipbook.png", FX, "T_FireFlipbook", True)
say("textures imported")


def fresh(path, name, folder):
    """keep an existing material asset (meshes / Niagara reference it) and rebuild its graph"""
    if EAL.does_asset_exist(path):
        m = unreal.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    return m


def helpers(m, X, Y):
    def node(cls, x, y, **p):
        e = MEL.create_material_expression(m, cls, X + x, Y + y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def con(a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi):
            log.append("FAILED %s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))

    def op(cls, a, b=None, x=0, y=0, ao="", bo="", cb=None, ca=None):
        e = node(cls, x, y)
        if a is not None:
            con(a, ao, e, "A")
        elif ca is not None:
            e.set_editor_property("const_a", ca)
        if b is not None:
            con(b, bo, e, "B")
        elif cb is not None:
            e.set_editor_property("const_b", cb)
        return e

    def un(cls, a, x, y, ao=""):
        e = node(cls, x, y)
        con(a, ao, e, "")
        return e

    def lerp(a, b, alpha, x, y, ao="", bo="", alo=""):
        e = node(LERP, x, y)
        con(a, ao, e, "A")
        con(b, bo, e, "B")
        con(alpha, alo, e, "Alpha")
        return e

    def sp(name, v, x, y, group="Hull"):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v, group=group)

    def vp(name, c, x, y, group="Hull"):
        return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name,
                    default_value=unreal.LinearColor(c[0], c[1], c[2], 1.0), group=group)
    return node, con, op, un, lerp, sp, vp


# ---------------------------------------------------------------- M_SubHull
m = fresh(SUB + "/M_SubHull", "M_SubHull", SUB)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
node, con, op, un, lerp, sp, vp = helpers(m, -3000, 0)

uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
tuv = op(M, uv, sp("TileScale", 1.0, 0, 100), 200, 0)
guv = op(M, uv, sp("GrimeScale", 0.25, 0, 300), 200, 300)
tn = node(unreal.MaterialExpressionTextureSampleParameter2D, 400, 0, parameter_name="TileNormal", texture=tile_n,
          sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, group="Hull")
con(tuv, "", tn, "UVs")
tm = node(unreal.MaterialExpressionTextureSampleParameter2D, 400, 250, parameter_name="TileMask", texture=tile_m,
          sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, group="Hull")
con(tuv, "", tm, "UVs")
gm = node(unreal.MaterialExpressionTextureSampleParameter2D, 400, 500, parameter_name="Grime", texture=grime,
          sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, group="Hull")
con(guv, "", gm, "UVs")

# colour: two close tile colours, darker seams, bare steel where a tile is missing, large paint fade
base0 = lerp(vp("ColorA", (0.014, 0.015, 0.017), 700, -200), vp("ColorB", (0.017, 0.018, 0.021), 700, -100), tm, 900, -150, alo="B")
seam = op(S, None, op(M, tm, sp("SeamDark", 0.5, 700, 100), 900, 50, ao="R"), 1050, 50, ca=1.0)
base1 = op(M, base0, seam, 1200, -100)
base2 = lerp(base1, vp("BareColor", (0.05, 0.045, 0.04), 1050, 200), tm, 1350, -50, alo="G")
fa = sp("FadeAmount", 0.3, 700, 650)
fade = op(A, op(S, None, fa, 900, 650, ca=1.0), op(M, op(M, gm, fa, 900, 750, ao="G"), None, 1050, 750, cb=2.0), 1200, 650)
base3 = op(M, base2, fade, 1500, 0)

# height above the sea (cm), ragged with the large noise, gives the wet band at the waterline
wp = node(unreal.MaterialExpressionWorldPosition, 0, 900)
wz = node(unreal.MaterialExpressionComponentMask, 200, 900, r=False, g=False, b=True, a=False)
con(wp, "", wz, "")
h = op(S, wz, sp("SeaLevelZ", 0.0, 200, 1000), 400, 900)
rag = op(M, op(S, gm, None, 400, 1100, ao="G", cb=0.5), None, 600, 1100, cb=120.0)
over = op(S, op(A, h, rag, 650, 900), sp("WetHeightCm", 60.0, 650, 1000), 800, 900)
wetline = un(SAT, op(S, None, op(D, over, sp("WetFadeCm", 80.0, 800, 1100), 950, 950), 1100, 950, ca=1.0), 1250, 950)
wet = node(unreal.MaterialExpressionMax, 1400, 950)
con(wetline, "", wet, "A")
con(sp("Wetness", 0.0, 1250, 1100), "", wet, "B")
dry = op(S, None, wet, 1550, 1050, ca=1.0)
above = un(SAT, op(M, h, None, 1250, 1250, cb=1.0 / 150.0), 1400, 1250)
salt = op(M, op(M, op(M, gm, sp("SaltAmount", 0.5, 1250, 1350), 1450, 1300, ao="R"), dry, 1600, 1300), above, 1750, 1300)
base4 = lerp(base3, vp("SaltColor", (0.11, 0.11, 0.1), 1600, 200), salt, 1800, 0)
darken = lerp(node(unreal.MaterialExpressionConstant, 1800, 300, r=1.0), sp("WetDarken", 0.55, 1800, 400), wet, 2000, 300)
basef = op(M, base4, darken, 2200, 0)
MEL.connect_material_property(basef, "", unreal.MaterialProperty.MP_BASE_COLOR)

# roughness: rough rubber, speckled, salt even rougher; wet = glossy
dryr = op(A, sp("DryRoughness", 0.82, 1800, 600), op(M, gm, None, 1800, 700, ao="B", cb=0.12), 2000, 600)
dryr = lerp(dryr, node(unreal.MaterialExpressionConstant, 2000, 750, r=0.95), salt, 2150, 650)
rough = lerp(dryr, sp("WetRoughness", 0.18, 2150, 800), wet, 2350, 650)
MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.connect_material_property(node(unreal.MaterialExpressionConstant, 2350, 850, r=0.0), "", unreal.MaterialProperty.MP_METALLIC)

# normal: tile normal at NormalStrength (a little flatter under a water film)
flat = node(unreal.MaterialExpressionConstant3Vector, 1800, 1500, constant=unreal.LinearColor(0, 0, 1, 1))
ns = op(M, sp("NormalStrength", 1.0, 1800, 1600), op(S, None, op(M, wet, None, 1950, 1700, cb=0.4), 2100, 1700, ca=1.0), 2250, 1600)
nrm = lerp(flat, tn, ns, 2400, 1500, bo="RGB")
MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
say("M_SubHull built")


def mi(name, parent, vec=None, sca=None):
    path = "%s/%s" % (SUB, name)
    if EAL.does_asset_exist(path):
        inst = unreal.load_asset(path)
    else:
        inst = AT.create_asset(name, SUB, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    inst.set_editor_property("parent", parent)
    for k, v in (vec or {}).items():
        MEL.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
    for k, v in (sca or {}).items():
        MEL.set_material_instance_scalar_parameter_value(inst, k, v)
    MEL.update_material_instance(inst)
    EAL.save_loaded_asset(inst)
    return inst


top = mi("MI_SubHull_Top", m)
low = mi("MI_SubHull_Low", m, {"ColorA": (0.034, 0.031, 0.031), "ColorB": (0.04, 0.037, 0.037), "BareColor": (0.07, 0.05, 0.04)},
         {"SaltAmount": 0.3})
n_set = 0
for a in EAL.list_assets(SUB, recursive=False):
    o = unreal.load_asset(a)
    if not isinstance(o, unreal.StaticMesh):
        continue
    changed = False
    for i, s in enumerate(o.get_editor_property("static_materials")):
        k = str(s.material_slot_name)
        if k == "Sub_Hull":
            o.set_material(i, top); changed = True
        elif k == "Sub_HullLow":
            o.set_material(i, low); changed = True
    if changed:
        EAL.save_loaded_asset(o)
        n_set += 1
say("hull MIs set on", n_set, "meshes")


# ---------------------------------------------------------------- particle materials
def flip_uv(node, con, op, un, uv, frame, x, y):
    """uv of frame (0..15) in a 4x4 sheet"""
    col = op(S, frame, op(M, un(FLOOR, op(M, frame, None, x, y + 80, cb=0.25), x + 120, y + 80), None, x + 240, y + 80, cb=4.0), x + 360, y)
    row = un(FLOOR, op(M, frame, None, x, y + 160, cb=0.25), x + 120, y + 160)
    off = node(unreal.MaterialExpressionAppendVector, x + 480, y + 80)
    con(col, "", off, "A")
    con(row, "", off, "B")
    return op(M, op(A, uv, off, x + 600, y), None, x + 720, y, cb=0.25)


def pmasks(node, con, pc):
    """particle colour RGB and A through component masks (as M_SprayParticle does)"""
    rgb = node(unreal.MaterialExpressionComponentMask, 300, 380, r=True, g=True, b=True, a=False)
    con(pc, "RGBA", rgb, "")
    a = node(unreal.MaterialExpressionComponentMask, 300, 450, r=False, g=False, b=False, a=True)
    con(pc, "RGBA", a, "")
    return rgb, a


# smoke: lit translucent
m = fresh(FX + "/M_SmokeParticle", "M_SmokeParticle", FX)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property("used_with_niagara_sprites", True)
m.set_editor_property("used_with_niagara_ribbons", True)
m.set_editor_property("two_sided", True)
node, con, op, un, lerp, sp, vp = helpers(m, -1800, 0)
uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
pc = node(unreal.MaterialExpressionParticleColor, 0, 400)
pr = node(unreal.MaterialExpressionParticleRandom, 0, 200)
frame = un(FLOOR, op(M, pr, None, 150, 200, cb=15.999), 300, 200)
tex = node(unreal.MaterialExpressionTextureSample, 1300, 0, texture=smoke_t)
con(flip_uv(node, con, op, un, uv, frame, 450, 0), "", tex, "UVs")
fade = node(unreal.MaterialExpressionDepthFade, 1800, 150, fade_distance_default=250.0)
prgb, pa = pmasks(node, con, pc)
con(un(SAT, op(M, op(M, tex, pa, 1600, 150, ao="A"), None, 1700, 150, cb=1.2), 1750, 150), "", fade, "Opacity")
MEL.connect_material_property(op(M, tex, prgb, 1700, 0, ao="RGB"), "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(fade, "", unreal.MaterialProperty.MP_OPACITY)
MEL.connect_material_property(node(unreal.MaterialExpressionConstant, 1700, 300, r=1.0), "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
say("M_SmokeParticle built")

# fire: unlit additive, flickering frames
m = fresh(FX + "/M_FireParticle", "M_FireParticle", FX)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("used_with_niagara_sprites", True)
m.set_editor_property("used_with_niagara_ribbons", True)
m.set_editor_property("two_sided", True)
node, con, op, un, lerp, sp, vp = helpers(m, -1800, 0)
uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
pc = node(unreal.MaterialExpressionParticleColor, 0, 400)
pr = node(unreal.MaterialExpressionParticleRandom, 0, 200)
tm_ = node(unreal.MaterialExpressionTime, 0, 300)
step = un(FLOOR, op(M, tm_, None, 150, 300, cb=12.0), 300, 300)
frame = un(FLOOR, op(M, un(FRAC, op(A, pr, op(M, step, None, 400, 300, cb=0.3819), 550, 250), 700, 250), None, 850, 250, cb=15.999), 1000, 250)
tex = node(unreal.MaterialExpressionTextureSample, 1300, 0, texture=fire_t)
con(flip_uv(node, con, op, un, uv, frame, 450, 0), "", tex, "UVs")
fade = node(unreal.MaterialExpressionDepthFade, 1800, 150, fade_distance_default=200.0)
prgb, pa = pmasks(node, con, pc)
con(op(M, tex, pa, 1600, 150, ao="A"), "", fade, "Opacity")
em = op(M, op(M, tex, prgb, 1700, 0, ao="RGB"), fade, 1950, 0)
MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
say("M_FireParticle built")
for line in log:
    say(line)
say("done", len(log), "connection failures")
