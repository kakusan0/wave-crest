"""Phase 22a': build the F-35B / assault ship materials and one instance per Blender material slot (see p22_slots.py).
Run after p22_textures.py, with the editor closed:
  UnrealEditor-Cmd.exe <project>/WaveCrest.uproject -run=pythonscript -script=<project>/SourceArt/Tools/phase22/p22_materials.py -unattended -nosplash -nop4

/Game/CruiseShip/Meshes/Jet/  (node by node, with values and reasons: Prompts/Phase22/materials.md)
  M_JetPBR          opaque, lit. Base / Normal / ORM (R AO, G roughness, B metallic) textures, each with an "...Amount" switch
                    (0 = use the constant Tint / RoughBase / MetalBase), a tiled detail normal (DetailScale U/V), "Wetness"
                    (rain / spray: darker and glossy; the pawn sets it).
                    Have Glass V: Fresnel(HaveGlassExp) x HaveGlass -> at grazing angles a little more metallic, glossier and
                    a faint gold-copper tint (HGMetal / HGRoughDrop / HGSpecular / HGTint).
                    MaskTex (T_F35B_Skin_Mask: R tape / seams, G random per panel, B edge wear / fasteners) x MaskAmount:
                    tape glossier (TapeRough / TapeMetal / TapeTone), panels differ (PanelRoughVar / PanelMetalVar / PanelToneVar),
                    worn edges (WearRough / WearTone).
                    GrimeTex (T_Grain_M: R scuffs, G grime, B random) on the detail UVs x ScuffAmount / GrimeAmount: fine
                    scratches on the cockpit's black anodised metal, plastic and rubber.
                    Emissive = EmissiveColor x min(Heat, HeatClamp) ^ HeatPow (nozzle glow; deck lights use Heat as brightness).
  M_JetGlass        translucent, two-sided bridge glass (the ship).
  M_JetCanopy       Thin Translucent (Substrate: blend mode TranslucentColoredTransmittance): clear and faintly amber straight on,
                    a gold metallic reflection at grazing angles (Fresnel). Two-sided.
  M_JetPcd          the panoramic cockpit display: glossy cover glass (reflects the outside) + emissive picture
                    (ScreenTex x ScreenColor x ScreenBrightness) through a fine pixel grid that fades with distance.
  M_JetNozzleLiner  the ceramic liner inside the 3BSM nozzle: off-white ceramic; Heat (0..HeatMax) glows with the black-body
                    colour, hotter deeper inside (local X: DepthStart / DepthLength).
  MI_<slot>         one instance per Blender material slot; p22_import_jet.py gives the meshes them by slot name.
C++ uses Heat (nozzle parts, 0..3), Wetness, EmissiveColor: keep these names.
"""
import os, sys
import unreal

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.path.join(os.getcwd(), "SourceArt", "Tools", "phase22")
sys.path.insert(0, HERE)
from p22_slots import DST, ROOT, mi_name

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
from p22_slots import TEXTURES

M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide
LERP, SAT = unreal.MaterialExpressionLinearInterpolate, unreal.MaterialExpressionSaturate
MP = unreal.MaterialProperty
ST = unreal.MaterialSamplerType
fails = []


def say(*a):
    unreal.log_warning("P22 " + " ".join(str(x) for x in a))


TEX = {n: unreal.load_asset("%s/%s" % (DST, n)) for n, k in TEXTURES}
missing = [n for n, t in TEX.items() if not t]
if missing:
    say("textures missing (run p22_textures.py first):", missing)
# made by the texture unit (linear: R tape / seams, G random per panel, B edge wear / fasteners); used only if it is there
if EAL.does_asset_exist("%s/T_F35B_Skin_Mask" % DST):
    TEX["T_F35B_Skin_Mask"] = unreal.load_asset("%s/T_F35B_Skin_Mask" % DST)
say("T_F35B_Skin_Mask:", "found" if TEX.get("T_F35B_Skin_Mask") else "not yet (MaskAmount stays 0)")
BLACK = unreal.load_asset("/Engine/EngineResources/Black") or unreal.load_asset("/Engine/EngineResources/DefaultTexture")


def fresh(name):
    path = "%s/%s" % (DST, name)
    # an existing material is deleted and made again: delete_all_material_expressions asserts (!IsRooted) on these assets in
    # UE 5.8. The instances get their parent set again below (mi()), the meshes refer to the instances only.
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return AT.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())


def kit(m):
    def node(cls, x, y, **p):
        e = MEL.create_material_expression(m, cls, x, y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def con(a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi):
            fails.append("%s: %s.%s -> %s.%s" % (m.get_name(), a.get_name(), ao, b.get_name(), bi))

    def op(cls, a, b, x, y, ao="", bo=""):
        e = node(cls, x, y)
        con(a, ao, e, "A")
        con(b, bo, e, "B")
        return e

    def lerp(a, b, al, x, y, ao="", bo="", alo=""):
        e = node(LERP, x, y)
        con(a, ao, e, "A")
        con(b, bo, e, "B")
        con(al, alo, e, "Alpha")
        return e

    def sp(name, v, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)

    def vp(name, c, x, y):
        return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(c[0], c[1], c[2], 1.0))

    def const(v, x, y):
        return node(unreal.MaterialExpressionConstant, x, y, r=v)

    def tex(name, t, st, uvn, x, y):
        e = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=name, texture=t, sampler_type=st)
        con(uvn, "", e, "UVs")
        return e

    def one(cls, src, x, y, ao="", **p):
        e = node(cls, x, y, **p)
        con(src, ao, e, "")
        return e
    return node, con, op, lerp, sp, vp, const, tex, one


def prop(e, out, p, mat):
    if not MEL.connect_material_property(e, out, p):
        fails.append("%s: property %s" % (mat.get_name(), p))


def inp(e, i):
    """an expression's i-th input name as this engine names it (Power: Base / Exp..., Noise: Position / FilterWidth)"""
    return list(MEL.get_material_expression_input_names(e))[i]


def mask1(mat, src, ch, x, y):
    """one channel of src (ComponentMask; Multiply etc. have no R / G outputs)"""
    e = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        e.set_editor_property(c, c == ch)
    if not MEL.connect_material_expressions(src, "", e, ""):
        fails.append("mask %s" % src.get_name())
    return e


def finish(m):
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


# ---------------------------------------------------------------- M_JetPBR
m = fresh("M_JetPBR")
MEL.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_NANITE)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
node, con, op, lerp, sp, vp, const, tex, one = kit(m)
uv0 = node(unreal.MaterialExpressionTextureCoordinate, -2800, 0)
uv = op(M, uv0, sp("UVScale", 1.0, -2800, 120), -2600, 0)
dsc = node(unreal.MaterialExpressionAppendVector, -2600, 300)
con(sp("DetailScaleU", 32.0, -2800, 260), "", dsc, "A")
con(sp("DetailScaleV", 32.0, -2800, 360), "", dsc, "B")
uvd = op(M, uv0, dsc, -2400, 300)
bt = tex("BaseTex", TEX["T_F35B_Skin_BC"], ST.SAMPLERTYPE_COLOR, uv, -2200, -300)
nt = tex("NormalTex", TEX["T_F35B_Skin_N"], ST.SAMPLERTYPE_NORMAL, uv, -2200, 0)
ot = tex("ORMTex", TEX["T_F35B_Skin_ORM"], ST.SAMPLERTYPE_MASKS, uv, -2200, 300)
dt = tex("DetailNormal", TEX["T_Grain_N"], ST.SAMPLERTYPE_NORMAL, uvd, -2200, 600)
# the default MaskTex is any linear mask texture: MaskAmount 0 switches it off
mk = tex("MaskTex", TEX["T_Grain_M"], ST.SAMPLERTYPE_MASKS, uv, -2200, 1700)
gt = tex("GrimeTex", TEX["T_Grain_M"], ST.SAMPLERTYPE_MASKS, uvd, -2200, 2100)
wet = sp("Wetness", 0.0, -1200, 900)
mamt = sp("MaskAmount", 0.0, -2000, 1600)
tape = op(M, mk, mamt, -1900, 1700, ao="R")                                                   # 0..1 tape / seam
pan = op(M, op(S, mk, const(0.5, -2000, 1900), -1900, 1850, ao="G"), mamt, -1750, 1850)       # -0.5..0.5 per panel
wear = op(M, mk, mamt, -1900, 2000, ao="B")                                                   # 0..1 edge wear
scuff = op(M, gt, sp("ScuffAmount", 0.0, -2000, 2300), -1900, 2200, ao="R")                   # 0..1 scratches
grime = op(M, op(S, gt, const(0.5, -2000, 2450), -1900, 2400, ao="G"), sp("GrimeAmount", 0.0, -2000, 2550), -1750, 2400)
# Have Glass V: grazing-angle factor (0 straight on .. 1 at grazing angles), only where HaveGlass > 0
fr = node(unreal.MaterialExpressionFresnel, -1900, -900, exponent=3.0, base_reflect_fraction=0.0)
con(sp("HaveGlassExp", 3.0, -2100, -900), "", fr, "ExponentIn")
hg = op(M, fr, sp("HaveGlass", 0.0, -2100, -800), -1700, -900)
# base colour
tint = vp("Tint", (1, 1, 1), -1900, -500)
b1 = lerp(const(1.0, -1900, -400), bt, sp("BaseTexAmount", 1.0, -1900, -320), -1700, -400, bo="RGB")
b2 = op(M, tint, b1, -1500, -450, ao="RGB")
tone = op(A, const(1.0, -1700, -250),
          op(A, op(M, tape, sp("TapeTone", 0.05, -1700, -150), -1550, -200),
             op(A, op(M, pan, sp("PanelToneVar", 0.08, -1700, -50), -1550, -100),
                op(A, op(M, wear, sp("WearTone", 0.12, -1700, 50), -1550, 0),
                   op(M, scuff, sp("ScuffTone", 0.6, -1700, 150), -1550, 100), -1400, 50), -1300, -50), -1200, -150), -1100, -250)
b3 = op(M, b2, tone, -1300, -450)
b4 = lerp(b3, op(M, b3, vp("HGTint", (1.12, 1.03, 0.85), -1300, -650), -1150, -600, bo="RGB"), hg, -1000, -500)
b5 = op(M, b4, lerp(const(1.0, -1000, -300), const(0.62, -1000, -240), wet, -850, -300), -700, -400)
prop(b5, "", MP.MP_BASE_COLOR, m)
# roughness
orm_a = sp("ORMAmount", 1.0, -1900, 400)
r1 = lerp(sp("RoughBase", 0.5, -1700, 250), ot, orm_a, -1500, 300, bo="G")
r2 = op(A, r1, sp("RoughAdd", 0.0, -1500, 420), -1350, 320)
r3 = lerp(r2, sp("TapeRough", 0.36, -1500, 520), tape, -1200, 350)
rvar = op(A, op(M, pan, sp("PanelRoughVar", 0.12, -1350, 600), -1200, 600),
          op(A, op(M, wear, sp("WearRough", 0.08, -1350, 700), -1200, 700),
             op(A, op(M, scuff, sp("ScuffRough", 0.25, -1350, 800), -1200, 800),
                op(M, grime, sp("GrimeRough", 0.2, -1350, 900), -1200, 900), -1050, 850), -950, 750), -850, 650)
r4 = op(S, op(A, r3, rvar, -800, 400), op(M, hg, sp("HGRoughDrop", 0.22, -950, 500), -800, 500), -700, 420)
r5 = one(unreal.MaterialExpressionClamp, r4, -600, 400, min_default=0.03, max_default=1.0)
r6 = lerp(r5, sp("WetRoughness", 0.14, -600, 520), wet, -450, 420)
prop(r6, "", MP.MP_ROUGHNESS, m)
# metallic
mt = lerp(sp("MetalBase", 0.0, -1700, 1000), ot, orm_a, -1500, 1000, bo="B")
mvar = op(A, op(M, tape, sp("TapeMetal", 0.05, -1500, 1150), -1350, 1150),
          op(A, op(M, pan, sp("PanelMetalVar", 0.08, -1500, 1250), -1350, 1250),
             op(M, hg, sp("HGMetal", 0.3, -1500, 1350), -1350, 1350), -1200, 1300), -1100, 1200)
mt2 = one(SAT, op(A, mt, mvar, -950, 1050), -800, 1050)
prop(mt2, "", MP.MP_METALLIC, m)
spec = op(A, sp("SpecularBase", 0.5, -950, 1450), op(M, hg, sp("HGSpecular", 0.25, -1100, 1500), -950, 1550), -800, 1450)
prop(one(SAT, spec, -650, 1450), "", MP.MP_SPECULAR, m)
ao = lerp(const(1.0, -1700, 1600), ot, op(M, orm_a, sp("AOStrength", 1.0, -1900, 1500), -1700, 1500), -1500, 1550, bo="R")
prop(ao, "", MP.MP_AMBIENT_OCCLUSION, m)
# normal: main normal (or flat) + detail normal xy, flatter when wet
flat = node(unreal.MaterialExpressionConstant3Vector, -1900, 2700, constant=unreal.LinearColor(0, 0, 1, 1))
n1 = lerp(flat, nt, sp("NormalAmount", 1.0, -1900, 2800), -1700, 2700, bo="RGB")
dmask = one(unreal.MaterialExpressionComponentMask, dt, -1900, 2900, r=True, g=True, b=False, a=False)
dk = op(M, sp("DetailStrength", 0.2, -1900, 3000), lerp(const(1.0, -1900, 3100), const(0.4, -1900, 3160), wet, -1750, 3100), -1600, 3000)
dxy = op(M, dmask, dk, -1500, 2900)
dv = node(unreal.MaterialExpressionAppendVector, -1350, 2900)
con(dxy, "", dv, "A")
con(const(0.0, -1500, 3050), "", dv, "B")
nrm = op(A, n1, dv, -1200, 2750)
prop(nrm, "", MP.MP_NORMAL, m)
# emissive: EmissiveColor x min(Heat, HeatClamp) ^ HeatPow (default colour black: only the slots that set a colour glow)
heat = op(unreal.MaterialExpressionMin, sp("Heat", 0.0, -1500, 3400), sp("HeatClamp", 100.0, -1500, 3500), -1350, 3400)
hpow = node(unreal.MaterialExpressionPower, -1200, 3400)
con(heat, "", hpow, "Base")
con(sp("HeatPow", 1.0, -1350, 3550), "", hpow, inp(hpow, 1))
em = op(M, vp("EmissiveColor", (0.0, 0.0, 0.0), -1200, 3250), hpow, -1000, 3300, ao="RGB")
prop(em, "", MP.MP_EMISSIVE_COLOR, m)
finish(m)
PBR = m
say("M_JetPBR built")

# ---------------------------------------------------------------- M_JetGlass (the ship's bridge windows)
g = fresh("M_JetGlass")
g.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
g.set_editor_property("two_sided", True)
g.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
node, con, op, lerp, sp, vp, const, tex, one = kit(g)
prop(vp("GlassColor", (0.55, 0.45, 0.22), -600, 0), "RGB", MP.MP_BASE_COLOR, g)
prop(sp("GlassRoughness", 0.04, -600, 150), "", MP.MP_ROUGHNESS, g)
prop(sp("GlassMetallic", 0.35, -600, 250), "", MP.MP_METALLIC, g)
fres = node(unreal.MaterialExpressionFresnel, -800, 400)
op_ = op(A, sp("Opacity", 0.14, -800, 300), op(M, fres, sp("EdgeOpacity", 0.45, -800, 550), -600, 450), -450, 350)
prop(op_, "", MP.MP_OPACITY, g)
finish(g)
GLASS = g
say("M_JetGlass built")

# ---------------------------------------------------------------- M_JetCanopy (Thin Translucent, gold coating)
c = fresh("M_JetCanopy")
c.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_THIN_TRANSLUCENT)
# with Substrate the thin-translucent blend mode is "Translucent Colored Transmittance" (plain Translucent = grey transmittance)
c.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT_COLORED_TRANSMITTANCE)
c.set_editor_property("two_sided", True)
c.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)   # shown as "Surface ForwardShading"; required by Thin Translucent
node, con, op, lerp, sp, vp, const, tex, one = kit(c)
cf = node(unreal.MaterialExpressionFresnel, -1200, 200, exponent=4.0, base_reflect_fraction=0.04)
con(sp("GoldExp", 4.0, -1400, 200), "", cf, "ExponentIn")
k = one(SAT, op(M, cf, sp("GoldStrength", 1.0, -1400, 320), -1050, 250), -900, 250)    # 0 straight on .. 1 grazing
prop(vp("GoldColor", (1.0, 0.74, 0.32), -900, -200), "RGB", MP.MP_BASE_COLOR, c)
prop(lerp(sp("MetalFront", 0.05, -900, 0), sp("MetalEdge", 0.85, -900, 80), k, -700, 0), "", MP.MP_METALLIC, c)
prop(sp("CanopyRoughness", 0.035, -700, 120), "", MP.MP_ROUGHNESS, c)
prop(sp("CanopySpecular", 0.5, -700, 200), "", MP.MP_SPECULAR, c)
prop(lerp(sp("OpacityFront", 0.06, -700, 300), sp("OpacityEdge", 0.65, -700, 380), k, -500, 320), "", MP.MP_OPACITY, c)
trans = lerp(vp("TransmitFront", (0.93, 0.86, 0.66), -700, 480), vp("TransmitEdge", (0.6, 0.45, 0.18), -700, 600), k, -500, 520,
             ao="RGB", bo="RGB")
tto = node(unreal.MaterialExpressionThinTranslucentMaterialOutput, -250, 520)
tin = list(MEL.get_material_expression_input_names(tto))
say("thin translucent output inputs:", tin)
con(trans, "", tto, tin[0] if tin else "")
finish(c)
CANOPY = c
say("M_JetCanopy built")

# ---------------------------------------------------------------- M_JetPcd (panoramic cockpit display)
p = fresh("M_JetPcd")
p.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
p.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
node, con, op, lerp, sp, vp, const, tex, one = kit(p)
puv = node(unreal.MaterialExpressionTextureCoordinate, -1800, 0)
st_ = tex("ScreenTex", BLACK, ST.SAMPLERTYPE_COLOR, puv, -1600, -200)
pic = op(A, op(M, st_, sp("ScreenTexAmount", 1.0, -1600, 20), -1400, -150, ao="RGB"), sp("ScreenBase", 0.12, -1600, 100), -1250, -100)
# pixel grid: |frac(uv * res) - 0.5| * 2 = 0 in a pixel's middle, 1 on its border
res = node(unreal.MaterialExpressionAppendVector, -1600, 300)
con(sp("GridU", 1280.0, -1800, 250), "", res, "A")
con(sp("GridV", 400.0, -1800, 350), "", res, "B")
cell = one(unreal.MaterialExpressionAbs, op(S, one(unreal.MaterialExpressionFrac, op(M, puv, res, -1450, 250), -1300, 250),
                                             const(0.5, -1300, 350), -1150, 280), -1000, 280)
cell2 = op(M, cell, const(2.0, -1000, 380), -850, 300)
cmax = op(unreal.MaterialExpressionMax, mask1(p, cell2, "r", -850, 380), mask1(p, cell2, "g", -850, 450), -700, 300)
line = node(unreal.MaterialExpressionSmoothStep, -550, 300)
con(sp("GridLine", 0.7, -700, 420), "", line, "Min")
con(const(1.0, -700, 480), "", line, "Max")
con(cmax, "", line, "Value")
# fade the grid out with distance (it would shimmer): 1 near .. 0 beyond GridFadeEnd (cm)
pd = node(unreal.MaterialExpressionPixelDepth, -900, 600)
fade = one(SAT, op(D, op(S, sp("GridFadeEnd", 160.0, -900, 700), pd, -750, 650), sp("GridFadeRange", 110.0, -900, 800), -600, 700), -450, 700)
gmask = op(S, const(1.0, -400, 300), op(M, op(M, line, sp("GridDarken", 0.55, -550, 550), -400, 450), fade, -250, 500), -150, 350)
emis = op(M, op(M, op(M, pic, vp("ScreenColor", (0.55, 1.0, 0.7), -1250, -300), -1050, -200, bo="RGB"),
                   sp("ScreenBrightness", 60.0, -1050, -50), -850, -150), gmask, -100, -100)
prop(emis, "", MP.MP_EMISSIVE_COLOR, p)
prop(vp("GlassTint", (0.006, 0.007, 0.008), -400, -350), "RGB", MP.MP_BASE_COLOR, p)
prop(sp("PcdRoughness", 0.05, -400, 650), "", MP.MP_ROUGHNESS, p)
prop(sp("PcdSpecular", 0.5, -400, 750), "", MP.MP_SPECULAR, p)
prop(const(0.0, -400, 850), "", MP.MP_METALLIC, p)
finish(p)
PCD = p
say("M_JetPcd built")

# ---------------------------------------------------------------- M_JetNozzleLiner (ceramic liner, black-body glow)
n = fresh("M_JetNozzleLiner")
n.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
n.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
n.set_editor_property("two_sided", True)       # the liner is seen from inside the tube
node, con, op, lerp, sp, vp, const, tex, one = kit(n)
lp = node(unreal.MaterialExpressionLocalPosition, -1800, 300)
# depth along the part's local axis (the nozzle parts keep the aircraft axes: +X = forward = deeper into the engine)
dep = one(SAT, op(D, op(S, op(unreal.MaterialExpressionDotProduct, lp, vp("DepthAxis", (1, 0, 0), -1800, 420), -1600, 350, bo="RGB"),
                         sp("DepthStart", -60.0, -1600, 480), -1450, 380), sp("DepthLength", 80.0, -1450, 500), -1300, 400), -1150, 400)
depth = lerp(const(1.0, -1150, 520), dep, sp("DepthAmount", 1.0, -1150, 600), -1000, 450)
h = one(SAT, op(D, sp("Heat", 0.0, -1600, 0), sp("HeatMax", 3.0, -1600, 100), -1450, 50), -1300, 50)   # C++ passes 0..3
# blotchy soot / heat streaks: noise on the local position (cm)
nz = node(unreal.MaterialExpressionNoise, -1600, 700, scale=0.04, levels=3, output_min=0.0, output_max=1.0)
con(lp, "", nz, inp(nz, 0))
blot = lerp(const(1.0, -1300, 750), nz, sp("Mottle", 0.35, -1300, 850), -1150, 750)
hd = op(M, op(M, h, depth, -1000, 100), blot, -850, 150)
temp = lerp(sp("TempCold", 650.0, -850, 300), sp("TempHot", 1450.0, -850, 380), hd, -650, 300)
bb = node(unreal.MaterialExpressionBlackBody, -500, 300)
con(temp, "", bb, "Temp")
# the black-body node already grows as T^4; GlowStrength scales it, saturate(hd x 4) keeps the cold liner dark (no glow at Heat 0)
glow = op(M, op(M, bb, sp("GlowStrength", 400.0, -500, 450), -350, 350), one(SAT, op(M, hd, const(4.0, -500, 550), -350, 500), -200, 500), -100, 400)
prop(glow, "", MP.MP_EMISSIVE_COLOR, n)
ceramic = vp("CeramicColor", (0.62, 0.58, 0.52), -850, -300)
soot = vp("SootColor", (0.12, 0.10, 0.09), -850, -200)
bc = lerp(ceramic, soot, op(M, op(S, const(1.0, -850, -100), nz, -700, -100), sp("Soot", 0.4, -850, 0), -550, -100), -400, -250, ao="RGB", bo="RGB")
# a glowing surface is mostly emission: less diffuse when hot
prop(op(M, bc, op(S, const(1.0, -400, -50), op(M, hd, const(0.6, -550, 50), -400, 50), -250, 0), -150, -150), "", MP.MP_BASE_COLOR, n)
prop(sp("LinerRoughness", 0.7, -400, 150), "", MP.MP_ROUGHNESS, n)
prop(const(0.0, -400, 230), "", MP.MP_METALLIC, n)
finish(n)
LINER = n
say("M_JetNozzleLiner built")


def mi(name, parent, vec=None, sca=None, tex=None):
    path = "%s/%s" % (DST, name)
    if EAL.does_asset_exist(path):
        inst = unreal.load_asset(path)
        MEL.clear_all_material_instance_parameters(inst)     # the parent may change: start from its defaults
    else:
        inst = AT.create_asset(name, DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    inst.set_editor_property("parent", parent)
    for k, v in (vec or {}).items():
        MEL.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
    for k, v in (sca or {}).items():
        MEL.set_material_instance_scalar_parameter_value(inst, k, v)
    for k, v in (tex or {}).items():
        if TEX.get(v):
            MEL.set_material_instance_texture_parameter_value(inst, k, TEX[v])
    MEL.update_material_instance(inst)
    EAL.save_loaded_asset(inst)
    return inst


def flat_mi(name, rgb, rough, metal=0.0, detail="T_Grain_N", dstrength=0.15, dscale=16.0, extra=None, vec=None, grime=None):
    s = {"BaseTexAmount": 0.0, "ORMAmount": 0.0, "NormalAmount": 0.0, "RoughBase": rough, "MetalBase": metal,
         "DetailStrength": dstrength, "DetailScaleU": dscale, "DetailScaleV": dscale}
    s.update(extra or {})
    v = {"Tint": rgb}
    v.update(vec or {})
    t = {"DetailNormal": detail}
    if grime:
        t["GrimeTex"] = grime
    return mi(name, PBR, v, s, t)


skin_s = {"DetailStrength": 0.12, "DetailScaleU": 96.0, "DetailScaleV": 96.0, "HaveGlass": 1.0}
if TEX.get("T_F35B_Skin_Mask"):
    skin_s["MaskAmount"] = 1.0
skin_t = {"BaseTex": "T_F35B_Skin_BC", "NormalTex": "T_F35B_Skin_N", "ORMTex": "T_F35B_Skin_ORM", "DetailNormal": "T_Grain_N",
          "MaskTex": "T_F35B_Skin_Mask"}     # MaskTex is set only if the texture exists (TEX.get in mi())
# black anodised metal / plastic / rubber: fine scuffs from T_Grain_M (R) on the detail UVs
SCUFF = {"ScuffAmount": 0.6, "GrimeAmount": 1.0}
MIS = {
    "Jet_Skin": mi("MI_F35B_Skin", PBR, {"Tint": (1, 1, 1)}, skin_s, skin_t),
    "Jet_Dark": flat_mi("MI_F35B_Dark", (0.012, 0.012, 0.013), 0.55, 0.1),
    "Jet_Nozzle": flat_mi("MI_F35B_Nozzle", (0.09, 0.075, 0.065), 0.42, 0.85, dstrength=0.3,
                          extra={"Heat": 0.0, "HeatClamp": 3.0, "HeatPow": 2.0}, vec={"EmissiveColor": (0.35, 0.1, 0.02)}),   # outer metal: only a dull glow (max 9 x 0.35)
    "Jet_Tire": flat_mi("MI_F35B_Tire", (0.018, 0.018, 0.018), 0.9, 0.0, dstrength=0.4),
    "Jet_Glass": mi("MI_F35B_Glass", CANOPY),
    "Cockpit_Plastic": flat_mi("MI_Cockpit_Plastic", (0.02, 0.02, 0.022), 0.72, 0.0, dstrength=0.35, dscale=12.0,
                               extra={"ScuffAmount": 0.35, "GrimeAmount": 1.0, "ScuffRough": -0.15}, grime="T_Grain_M"),
    "Cockpit_Seat": flat_mi("MI_Cockpit_Seat", (0.05, 0.05, 0.042), 0.9, 0.0, detail="T_Weave_N", dstrength=0.6, dscale=8.0,
                            extra={"GrimeAmount": 1.0, "GrimeRough": 0.1, "ScuffAmount": 0.3, "ScuffTone": 0.3, "SpecularBase": 0.35},
                            grime="T_Grain_M"),
    # black anodised aluminium: dark, semi-metallic, satin; scratches show brighter and glossier metal
    "Cockpit_Metal": flat_mi("MI_Cockpit_Metal", (0.03, 0.03, 0.033), 0.48, 0.55, dstrength=0.15, dscale=24.0,
                             extra=dict(SCUFF, ScuffTone=2.5, ScuffRough=-0.25), grime="T_Grain_M"),
    "Cockpit_Screen": flat_mi("MI_Cockpit_Screen", (0.004, 0.005, 0.006), 0.06, 0.0, dstrength=0.02),
    "Cockpit_Handle": flat_mi("MI_Cockpit_Handle", (0.6, 0.45, 0.03), 0.55, 0.0, extra=SCUFF, grime="T_Grain_M"),
    "Wpn_Body": flat_mi("MI_Wpn_Body", (0.32, 0.33, 0.33), 0.5, 0.1),
    "Wpn_Dark": flat_mi("MI_Wpn_Dark", (0.04, 0.04, 0.04), 0.55, 0.2),
    "Wpn_Band": flat_mi("MI_Wpn_Band", (0.5, 0.36, 0.05), 0.55, 0.0),
    "Drone_Orange": flat_mi("MI_Drone_Orange", (0.8, 0.18, 0.01), 0.45, 0.0),
    "Drone_White": flat_mi("MI_Drone_White", (0.7, 0.7, 0.68), 0.45, 0.0),
    "Ship_Deck": mi("MI_Ship_Deck", PBR, {"Tint": (1, 1, 1)}, {"NormalAmount": 0.0, "DetailStrength": 0.6, "DetailScaleU": 128.0,
                                                               "DetailScaleV": 16.0, "AOStrength": 0.5},
                    {"BaseTex": "T_Deck_BC", "ORMTex": "T_Deck_ORM", "DetailNormal": "T_NonSkid_N"}),
    "Ship_Hull": mi("MI_Ship_Hull", PBR, {"Tint": (1.6, 1.6, 1.6)}, {"DetailStrength": 0.1, "DetailScaleU": 4.0, "DetailScaleV": 4.0},
                    {"BaseTex": "T_ShipPlate_BC", "NormalTex": "T_ShipPlate_N", "ORMTex": "T_ShipPlate_ORM", "DetailNormal": "T_Grain_N"}),
    "Ship_Boot": mi("MI_Ship_Boot", PBR, {"Tint": (0.35, 0.09, 0.07)}, {"BaseTexAmount": 0.5},
                    {"BaseTex": "T_ShipPlate_BC", "NormalTex": "T_ShipPlate_N", "ORMTex": "T_ShipPlate_ORM", "DetailNormal": "T_Grain_N"}),
    "Ship_Dark": flat_mi("MI_Ship_Dark", (0.015, 0.015, 0.017), 0.6, 0.1),
    "Ship_Glass": mi("MI_Ship_Glass", GLASS, {"GlassColor": (0.05, 0.08, 0.1)}, {"Opacity": 0.75}),
    "Ship_Light": flat_mi("MI_Ship_Light", (0.8, 0.7, 0.4), 0.5, 0.0, extra={"Heat": 6.0}, vec={"EmissiveColor": (1.0, 0.8, 0.45)}),
}
MIS.update({
    # RAM tape / caulk: the same gunmetal, a little glossier and smoother than the panels
    "Jet_Tape": flat_mi("MI_F35B_Tape", (0.27, 0.29, 0.31), 0.34, 0.15, dstrength=0.06, dscale=64.0, extra={"HaveGlass": 1.0}),
    "Jet_NozzleLiner": mi("MI_F35B_NozzleLiner", LINER, None, {"Heat": 0.0}),
    "Jet_Intake": flat_mi("MI_F35B_Intake", (0.55, 0.55, 0.53), 0.5, 0.0, extra={"GrimeAmount": 1.0, "GrimeRough": 0.15}, grime="T_Grain_M"),
    "Cockpit_PcdBezel": flat_mi("MI_Cockpit_PcdBezel", (0.018, 0.018, 0.02), 0.5, 0.45, dscale=24.0,
                                extra=dict(SCUFF, ScuffTone=2.0, ScuffRough=-0.2), grime="T_Grain_M"),
    "Cockpit_PcdGlass": mi("MI_Cockpit_PcdGlass", PCD),
    "Cockpit_Harness": flat_mi("MI_Cockpit_Harness", (0.09, 0.1, 0.075), 0.88, 0.0, detail="T_Weave_N", dstrength=0.7, dscale=14.0,
                               extra={"GrimeAmount": 1.0, "GrimeRough": 0.08, "SpecularBase": 0.35}, grime="T_Grain_M"),
    "Cockpit_Warning": flat_mi("MI_Cockpit_Warning", (0.65, 0.5, 0.03), 0.6, 0.0,
                               extra={"ScuffAmount": 0.5, "ScuffTone": -0.5, "GrimeAmount": 1.0}, grime="T_Grain_M"),
    "Cockpit_Rubber": flat_mi("MI_Cockpit_Rubber", (0.015, 0.015, 0.015), 0.88, 0.0, dstrength=0.5,
                              extra={"GrimeAmount": 1.0, "GrimeRough": 0.1, "SpecularBase": 0.35, "ScuffAmount": 0.3, "ScuffRough": -0.3},
                              grime="T_Grain_M"),
})
bad = [s for s, i in MIS.items() if i.get_name() != mi_name(s)]
say("instances made:", len(MIS), "name mismatches:", bad, "failed connections:", len(fails), fails)
