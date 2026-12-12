"""Phase 22a': build the F-35B / assault ship materials and one instance per Blender material slot (see p22_slots.py).
Run after p22_textures.py, with the editor closed:
  UnrealEditor-Cmd.exe <project>/WaveCrest.uproject -run=pythonscript -script=<project>/SourceArt/Tools/phase22/p22_materials.py -unattended -nosplash -nop4

/Game/CruiseShip/Meshes/Jet/
  M_JetPBR     opaque, lit. Base / Normal / ORM (R AO, G roughness, B metallic) textures, each with an "...Amount" switch
               (0 = use the constant Tint / RoughBase / MetalBase), a tiled detail normal (DetailScale U/V), "Wetness"
               (rain / spray: darker and glossy; the pawn sets it), emissive = EmissiveColor x Heat (nozzle glow, deck lights).
  M_JetGlass   translucent, two-sided canopy / bridge glass (gold tint of the canopy coating).
  MI_<slot>    one instance per Blender material slot; p22_import_jet.py gives the meshes them by slot name.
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

M, A, S = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract
LERP, SAT = unreal.MaterialExpressionLinearInterpolate, unreal.MaterialExpressionSaturate
fails = []


def say(*a):
    unreal.log_warning("P22 " + " ".join(str(x) for x in a))


TEX = {n: unreal.load_asset("%s/%s" % (DST, n)) for n, k in TEXTURES}
missing = [n for n, t in TEX.items() if not t]
if missing:
    say("textures missing (run p22_textures.py first):", missing)

def fresh(name):
    path = "%s/%s" % (DST, name)
    if EAL.does_asset_exist(path):
        m = unreal.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = AT.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())
    return m


def kit(m):
    def node(cls, x, y, **p):
        e = MEL.create_material_expression(m, cls, x, y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def con(a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi):
            fails.append("%s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))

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
    return node, con, op, lerp, sp, vp, const, tex


# ---------------------------------------------------------------- M_JetPBR
m = fresh("M_JetPBR")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
node, con, op, lerp, sp, vp, const, tex = kit(m)
ST = unreal.MaterialSamplerType
uv0 = node(unreal.MaterialExpressionTextureCoordinate, -2400, 0)
uv = op(M, uv0, sp("UVScale", 1.0, -2400, 120), -2200, 0)
dsc = node(unreal.MaterialExpressionAppendVector, -2200, 300)
con(sp("DetailScaleU", 32.0, -2400, 260), "", dsc, "A")
con(sp("DetailScaleV", 32.0, -2400, 360), "", dsc, "B")
uvd = op(M, uv0, dsc, -2000, 300)
bt = tex("BaseTex", TEX["T_F35B_Skin_BC"], ST.SAMPLERTYPE_COLOR, uv, -1800, -300)
nt = tex("NormalTex", TEX["T_F35B_Skin_N"], ST.SAMPLERTYPE_NORMAL, uv, -1800, 0)
ot = tex("ORMTex", TEX["T_F35B_Skin_ORM"], ST.SAMPLERTYPE_MASKS, uv, -1800, 300)
dt = tex("DetailNormal", TEX["T_Grain_N"], ST.SAMPLERTYPE_NORMAL, uvd, -1800, 600)
wet = sp("Wetness", 0.0, -1200, 900)
# base colour
tint = vp("Tint", (1, 1, 1), -1500, -500)
b1 = lerp(const(1.0, -1500, -400), bt, sp("BaseTexAmount", 1.0, -1500, -320), -1300, -400, bo="RGB")
b2 = op(M, tint, b1, -1100, -450, ao="RGB")
b3 = op(M, b2, lerp(const(1.0, -1100, -300), const(0.62, -1100, -240), wet, -950, -300), -800, -400)
MEL.connect_material_property(b3, "", unreal.MaterialProperty.MP_BASE_COLOR)
# roughness / metallic / AO
orm_a = sp("ORMAmount", 1.0, -1500, 400)
r1 = lerp(sp("RoughBase", 0.5, -1300, 250), ot, orm_a, -1100, 300, bo="G")
r2 = op(A, r1, sp("RoughAdd", 0.0, -1100, 420), -950, 320)
sat_r = node(SAT, -820, 200)
con(r2, "", sat_r, "")
r3 = lerp(sat_r, sp("WetRoughness", 0.14, -800, 520), wet, -600, 250)
MEL.connect_material_property(r3, "", unreal.MaterialProperty.MP_ROUGHNESS)
mt = lerp(sp("MetalBase", 0.0, -1300, 550), ot, orm_a, -1100, 550, bo="B")
MEL.connect_material_property(mt, "", unreal.MaterialProperty.MP_METALLIC)
ao = lerp(const(1.0, -1300, 700), ot, op(M, orm_a, sp("AOStrength", 1.0, -1500, 760), -1300, 760), -1100, 700, bo="R")
MEL.connect_material_property(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
# normal: main normal (or flat) + detail normal xy, flatter when wet
flat = node(unreal.MaterialExpressionConstant3Vector, -1500, 900, constant=unreal.LinearColor(0, 0, 1, 1))
n1 = lerp(flat, nt, sp("NormalAmount", 1.0, -1500, 1000), -1300, 900, bo="RGB")
dmask = node(unreal.MaterialExpressionComponentMask, -1500, 1100, r=True, g=True, b=False, a=False)
con(dt, "", dmask, "")
dk = op(M, sp("DetailStrength", 0.2, -1500, 1200), lerp(const(1.0, -1500, 1300), const(0.4, -1500, 1360), wet, -1350, 1300), -1200, 1200)
dxy = op(M, dmask, dk, -1100, 1100)
dv = node(unreal.MaterialExpressionAppendVector, -950, 1100)
con(dxy, "", dv, "A")
con(const(0.0, -1100, 1250), "", dv, "B")
nrm = op(A, n1, dv, -800, 950)
MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
em = op(M, vp("EmissiveColor", (1.0, 0.35, 0.08), -1100, 1500), sp("Heat", 0.0, -1100, 1600), -900, 1500, ao="RGB")
MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
PBR = m
say("M_JetPBR built", fails)

# ---------------------------------------------------------------- M_JetGlass
g = fresh("M_JetGlass")
g.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
g.set_editor_property("two_sided", True)
g.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
node, con, op, lerp, sp, vp, const, tex = kit(g)
MEL.connect_material_property(vp("GlassColor", (0.55, 0.45, 0.22), -600, 0), "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(sp("GlassRoughness", 0.04, -600, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.connect_material_property(sp("GlassMetallic", 0.35, -600, 250), "", unreal.MaterialProperty.MP_METALLIC)
fres = node(unreal.MaterialExpressionFresnel, -800, 400)
op_ = op(A, sp("Opacity", 0.14, -800, 300), op(M, fres, sp("EdgeOpacity", 0.45, -800, 550), -600, 450), -450, 350)
MEL.connect_material_property(op_, "", unreal.MaterialProperty.MP_OPACITY)
MEL.recompile_material(g)
EAL.save_loaded_asset(g)
GLASS = g
say("M_JetGlass built")


def mi(name, parent, vec=None, sca=None, tex=None):
    path = "%s/%s" % (DST, name)
    if EAL.does_asset_exist(path):
        inst = unreal.load_asset(path)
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


def flat_mi(name, rgb, rough, metal=0.0, detail="T_Grain_N", dstrength=0.15, dscale=16.0, extra=None, vec=None):
    s = {"BaseTexAmount": 0.0, "ORMAmount": 0.0, "NormalAmount": 0.0, "RoughBase": rough, "MetalBase": metal,
         "DetailStrength": dstrength, "DetailScaleU": dscale, "DetailScaleV": dscale}
    s.update(extra or {})
    v = {"Tint": rgb}
    v.update(vec or {})
    return mi(name, PBR, v, s, {"DetailNormal": detail})


MIS = {
    "Jet_Skin": mi("MI_F35B_Skin", PBR, {"Tint": (1, 1, 1)}, {"DetailStrength": 0.12, "DetailScaleU": 96.0, "DetailScaleV": 96.0},
                   {"BaseTex": "T_F35B_Skin_BC", "NormalTex": "T_F35B_Skin_N", "ORMTex": "T_F35B_Skin_ORM", "DetailNormal": "T_Grain_N"}),
    "Jet_Dark": flat_mi("MI_F35B_Dark", (0.012, 0.012, 0.013), 0.55, 0.1),
    "Jet_Nozzle": flat_mi("MI_F35B_Nozzle", (0.09, 0.075, 0.065), 0.42, 0.85, dstrength=0.3, extra={"Heat": 0.0},
                          vec={"EmissiveColor": (1.0, 0.32, 0.06)}),
    "Jet_Tire": flat_mi("MI_F35B_Tire", (0.018, 0.018, 0.018), 0.9, 0.0, dstrength=0.4),
    "Jet_Glass": mi("MI_F35B_Glass", GLASS, {"GlassColor": (0.55, 0.45, 0.22)}, {"Opacity": 0.12}),
    "Cockpit_Plastic": flat_mi("MI_Cockpit_Plastic", (0.02, 0.02, 0.022), 0.72, 0.0, dstrength=0.35, dscale=12.0),
    "Cockpit_Seat": flat_mi("MI_Cockpit_Seat", (0.05, 0.05, 0.042), 0.9, 0.0, detail="T_Weave_N", dstrength=0.6, dscale=8.0),
    "Cockpit_Metal": flat_mi("MI_Cockpit_Metal", (0.08, 0.08, 0.085), 0.42, 0.7, dstrength=0.2),
    "Cockpit_Screen": flat_mi("MI_Cockpit_Screen", (0.004, 0.005, 0.006), 0.06, 0.0, dstrength=0.02),
    "Cockpit_Handle": flat_mi("MI_Cockpit_Handle", (0.6, 0.45, 0.03), 0.55, 0.0),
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
# the slots added for the detail passes (placeholders until their own look is made)
MIS.update({
    "Jet_Tape": flat_mi("MI_F35B_Tape", (0.30, 0.32, 0.34), 0.45, 0.15),
    "Jet_NozzleLiner": flat_mi("MI_F35B_NozzleLiner", (0.22, 0.19, 0.16), 0.6, 0.1, extra={"Heat": 0.0}, vec={"EmissiveColor": (1.0, 0.3, 0.05)}),
    "Jet_Intake": flat_mi("MI_F35B_Intake", (0.55, 0.55, 0.53), 0.5, 0.0),
    "Cockpit_PcdBezel": flat_mi("MI_Cockpit_PcdBezel", (0.015, 0.015, 0.017), 0.55, 0.3),
    "Cockpit_PcdGlass": flat_mi("MI_Cockpit_PcdGlass", (0.004, 0.005, 0.006), 0.05, 0.0, dstrength=0.01),
    "Cockpit_Harness": flat_mi("MI_Cockpit_Harness", (0.09, 0.1, 0.075), 0.85, 0.0, detail="T_Weave_N", dstrength=0.5, dscale=10.0),
    "Cockpit_Warning": flat_mi("MI_Cockpit_Warning", (0.65, 0.5, 0.03), 0.55, 0.0),
    "Cockpit_Rubber": flat_mi("MI_Cockpit_Rubber", (0.015, 0.015, 0.015), 0.9, 0.0, dstrength=0.5),
})
bad = [s for s, i in MIS.items() if i.get_name() != mi_name(s)]
say("instances made:", len(MIS), "name mismatches:", bad, "failed connections:", fails)
