"""Night sky (Phase 15, 3.): T_NightStars + M_NightStars in /Game/CruiseShip/Sky (always cooked).
M_NightStars: unlit, additive, two-sided; used on a huge sphere that ASeaStateDirector spawns around the camera.
The star direction is taken from the pixel's world position relative to the camera, so the sphere's UVs do not matter.
Parameters: "Night" (0..1, ASeaStateDirector from the sun elevation x clear sky), "StarBrightness".
Run as a pythonscript commandlet with the editor closed.
"""
import math
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/CruiseShip/Sky"
log = []

t = unreal.AssetImportTask()
t.set_editor_property("filename", "C:/UnrealProjects/MyProject/SourceArt/Textures/VFX/T_NightStars.png")
t.set_editor_property("destination_path", DIR)
t.set_editor_property("replace_existing", True)
t.set_editor_property("automated", True)
AT.import_asset_tasks([t])
tex = unreal.load_asset(DIR + "/T_NightStars")
tex.set_editor_property("srgb", True)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)   # keep single-texel stars
tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
EAL.save_loaded_asset(tex)

P = DIR + "/M_NightStars"
if EAL.does_asset_exist(P):
    m = unreal.load_asset(P)
    MEL.delete_all_material_expressions(m)
else:
    m = AT.create_asset("M_NightStars", DIR, unreal.Material, unreal.MaterialFactoryNew())
# masked, not additive: the star texels are opaque geometry 50 km away, so the volumetric clouds (traced up to the
# scene depth) are drawn in front of them; the rest is clipped and the sky atmosphere shows through
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.5)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)

X = -1600
def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, X + x, y)
    for k, v in p.items():
        e.set_editor_property(k, v)
    return e
def con(a, ao, b, bi):
    if not MEL.connect_material_expressions(a, ao, b, bi):
        log.append("FAILED %s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))
def op(cls, a, b=None, x=0, y=0, cb=None, ca=None):
    e = node(cls, x, y)
    if a is not None: con(a, "", e, "A")
    elif ca is not None: e.set_editor_property("const_a", ca)
    if b is not None: con(b, "", e, "B")
    elif cb is not None: e.set_editor_property("const_b", cb)
    return e
def un(cls, a, x, y):
    e = node(cls, x, y); con(a, "", e, ""); return e
def mask(a, r, g, b, x, y):
    e = node(unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=False); con(a, "", e, ""); return e
M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide

wp = node(unreal.MaterialExpressionWorldPosition, 0, 0)
cam = node(unreal.MaterialExpressionCameraPositionWS, 0, 120)
d = un(unreal.MaterialExpressionNormalize, op(S, wp, cam, 200, 50), 350, 50)
dx, dy, dz = mask(d, True, False, False, 500, 0), mask(d, False, True, False, 500, 80), mask(d, False, False, True, 500, 160)
at2 = node(unreal.MaterialExpressionArctangent2Fast, 650, 40)
con(dy, "", at2, "Y"); con(dx, "", at2, "X")
u = op(A, op(M, at2, None, 800, 40, cb=1.0 / (2 * math.pi)), None, 950, 40, cb=0.5)
acs = node(unreal.MaterialExpressionArccosineFast, 650, 160); con(dz, "", acs, "")
v = op(M, acs, None, 800, 160, cb=1.0 / math.pi)
uv = node(unreal.MaterialExpressionAppendVector, 1100, 100); con(u, "", uv, "A"); con(v, "", uv, "B")
s = node(unreal.MaterialExpressionTextureSample, 1250, 100, texture=tex)
con(uv, "", s, "UVs")
rgb = node(unreal.MaterialExpressionComponentMask, 1450, 100, r=True, g=True, b=True, a=False); con(s, "RGB", rgb, "")
night = node(unreal.MaterialExpressionScalarParameter, 1250, 300, parameter_name="Night", default_value=0.0)
bright = node(unreal.MaterialExpressionScalarParameter, 1250, 380, parameter_name="StarBrightness", default_value=3.0)
# fade toward the horizon (extinction near the sea)
hz = un(unreal.MaterialExpressionSaturate, op(M, dz, None, 650, 300, cb=6.0), 800, 300)
k = op(M, op(M, night, bright, 1450, 330), hz, 1600, 330)
MEL.connect_material_property(op(M, rgb, k, 1750, 150), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lum = node(unreal.MaterialExpressionDotProduct, 1600, 450)
con(rgb, "", lum, "A"); con(node(unreal.MaterialExpressionConstant3Vector, 1450, 500, constant=unreal.LinearColor(0.33, 0.33, 0.33, 0)), "", lum, "B")
MEL.connect_material_property(op(M, op(M, lum, k, 1750, 450), None, 1900, 450, cb=8.0), "", unreal.MaterialProperty.MP_OPACITY_MASK)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
log.append("built")
open("C:/UnrealProjects/MyProject/Saved/p26_night.log", "w").write("\n".join(log))
