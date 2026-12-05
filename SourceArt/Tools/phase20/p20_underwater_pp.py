"""Phase 20 (film): underwater look for cameras below the surface (commandlet, editor closed).

/Game/CruiseShip/FX/M_PP_Underwater  post-process material (before tonemapping), used by the weapon camera when it is
under the sea (SubmarinePawn). Per pixel, with d = distance from the camera:
    absorbed = SceneColor * exp(-d * Absorb)             red goes first, then green: things turn blue-green with distance
    fog      = 1 - exp(-d / FogCm)                       how much water lies between the camera and the pixel
    water    = WaterColor * WaterLum * LumScale * up      in-scattered light; brighter looking up toward the surface
    out      = lerp(absorbed, water * EyeAdaptation, fog)
WaterLum (lux) is set every frame by the C++ from the sun and moon (their illuminance times their height).
EyeAdaptation turns the physical value into the pre-exposed units of the scene colour.

UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_underwater_pp.py -unattended -nosplash -nop4
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/CruiseShip/FX/M_PP_Underwater"
log = []

m = unreal.load_asset(PATH) if EAL.does_asset_exist(PATH) else AT.create_asset(
    "M_PP_Underwater", "/Game/CruiseShip/FX", unreal.Material, unreal.MaterialFactoryNew())
MEL.delete_all_material_expressions(m)
m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)


def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, x, y)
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


def mask(src, x, y, r=False, g=False, b=False, a=False, so=""):
    e = node(unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=a)
    con(src, so, e, "")
    return e


def sparam(name, v, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)


def vparam(name, c, x, y):
    return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*c))


M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide
EXP = unreal.MaterialExpressionExponential

scene = node(unreal.MaterialExpressionSceneTexture, -1600, 0)
scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
srgb = mask(scene, -1350, 0, r=True, g=True, b=True, so="Color")
depth = node(unreal.MaterialExpressionSceneDepth, -1600, 300)
dist = mask(depth, -1400, 300, r=True)

# absorption: SceneColor * exp(-d * Absorb)
absorb = vparam("Absorb", (0.00055, 0.00016, 0.00012, 0.0), -1400, 420)
absorb3 = mask(absorb, -1200, 420, r=True, g=True, b=True)
tr = un(EXP, op(M, op(M, dist, absorb3, -1000, 380), None, -850, 380, cb=-1.0), -700, 380)
absorbed = op(M, srgb, tr, -500, 100)

# fog = 1 - exp(-d / FogCm)
fogcm = sparam("FogCm", 2200.0, -1400, 600)
fog = op(S, None, un(EXP, op(M, op(D, dist, fogcm, -1100, 600), None, -950, 600, cb=-1.0), -800, 600), -650, 600, ca=1.0)

# up factor from the view direction: brighter toward the surface
wp = node(unreal.MaterialExpressionWorldPosition, -1600, 800)
cam = node(unreal.MaterialExpressionCameraPositionWS, -1600, 900)
vdir = un(unreal.MaterialExpressionNormalize, op(S, wp, cam, -1400, 850), -1250, 850)
vz = mask(vdir, -1100, 850, b=True)
upf = op(A, op(M, un(unreal.MaterialExpressionSaturate, op(A, op(M, vz, None, -950, 850, cb=1.5), None, -800, 850, cb=0.5), -650, 850),
               None, -500, 850, cb=1.4), None, -350, 850, cb=0.35)

lum = sparam("WaterLum", 60000.0, -1400, 1050)
scale = sparam("LumScale", 0.03, -1400, 1150)
col = vparam("WaterColor", (0.05, 0.32, 0.36, 1.0), -1400, 1250)
col3 = mask(col, -1200, 1250, r=True, g=True, b=True)
eye = node(unreal.MaterialExpressionEyeAdaptation, -1400, 1400)
water = op(M, op(M, op(M, op(M, col3, lum, -1000, 1150), scale, -850, 1150), upf, -700, 1100), eye, -500, 1100)

out = node(unreal.MaterialExpressionLinearInterpolate, -200, 300)
con(absorbed, "", out, "A")
con(water, "", out, "B")
con(fog, "", out, "Alpha")
MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log_warning("P20UWPP done, %d failures %s" % (len([l for l in log if l.startswith("FAILED")]), " | ".join(log)))
