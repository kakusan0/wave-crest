"""Phase 15, 2.: import the Blender VFX textures, give M_SprayParticle the spray flipbook and add rain ripples to the water.
  T_SprayFlipbook  -> /Game/CruiseShip/FX      (one random frame of 4x4 per particle, replaces the procedural noise)
  T_RainRipple_N   -> /Game/CruiseShip/FX      (normal flipbook, 16 frames = 1 s, one frame tile = 2 m)
  M_WaterWhitecap: normal += ripples * "Rain Ripples" (0..1, set by ASeaStateDirector from the weather's rain),
                   faded out beyond ~60 m from the camera (mip 0 would shimmer further away).
Textures come from SourceArt/Tools/build_vfx_textures.py. Run as a pythonscript commandlet with the editor closed.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
SRC = "C:/UnrealProjects/MyProject/SourceArt/Textures/VFX/"
DST = "/Game/CruiseShip/FX"
log = []

# ---- import (overwrite)
tasks = []
for n in ("T_SprayFlipbook", "T_RainRipple_N"):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", SRC + n + ".png")
    t.set_editor_property("destination_path", DST)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    tasks.append(t)
AT.import_asset_tasks(tasks)
spray = unreal.load_asset(DST + "/T_SprayFlipbook")
rip = unreal.load_asset(DST + "/T_RainRipple_N")
rip.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
rip.set_editor_property("srgb", False)
spray.set_editor_property("srgb", True)
for t in (spray, rip):
    EAL.save_loaded_asset(t)
log.append("imported")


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
        if a is not None: con(a, ao, e, "A")
        elif ca is not None: e.set_editor_property("const_a", ca)
        if b is not None: con(b, bo, e, "B")
        elif cb is not None: e.set_editor_property("const_b", cb)
        return e
    def un(cls, a, x, y, ao=""):
        e = node(cls, x, y); con(a, ao, e, ""); return e
    return node, con, op, un
M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide
FLOOR, FRAC = unreal.MaterialExpressionFloor, unreal.MaterialExpressionFrac


def flip_uv(node, con, op, un, uv, frame, x, y):
    """uv of frame (0..15) in a 4x4 sheet"""
    col = op(S, frame, op(M, un(FLOOR, op(M, frame, None, x, y + 80, cb=0.25), x + 120, y + 80), None, x + 240, y + 80, cb=4.0), x + 360, y)
    row = un(FLOOR, op(M, frame, None, x, y + 160, cb=0.25), x + 120, y + 160)
    off = node(unreal.MaterialExpressionAppendVector, x + 480, y + 80)
    con(col, "", off, "A"); con(row, "", off, "B")
    return op(M, op(A, uv, off, x + 600, y), None, x + 720, y, cb=0.25)


# ---- M_SprayParticle: flipbook frame per particle instead of procedural noise
P = DST + "/M_SprayParticle"
m = unreal.load_asset(P)
MEL.delete_all_material_expressions(m)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
m.set_editor_property("used_with_niagara_sprites", True)
m.set_editor_property("two_sided", True)
node, con, op, un = helpers(m, -1800, 0)
uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
pc = node(unreal.MaterialExpressionParticleColor, 0, 400)
pr = node(unreal.MaterialExpressionParticleRandom, 0, 200)
frame = un(FLOOR, op(M, pr, None, 150, 200, cb=15.999), 300, 200)
fuv = flip_uv(node, con, op, un, uv, frame, 450, 0)
tex = node(unreal.MaterialExpressionTextureSample, 1300, 0, texture=spray)
con(fuv, "", tex, "UVs")
ta = node(unreal.MaterialExpressionComponentMask, 1500, 100, r=False, g=False, b=False, a=True); con(tex, "RGBA", ta, "")
trgb = node(unreal.MaterialExpressionComponentMask, 1500, 0, r=True, g=True, b=True, a=False); con(tex, "RGBA", trgb, "")
pa = node(unreal.MaterialExpressionComponentMask, 300, 450, r=False, g=False, b=False, a=True); con(pc, "RGBA", pa, "")
prgb = node(unreal.MaterialExpressionComponentMask, 300, 380, r=True, g=True, b=True, a=False); con(pc, "RGBA", prgb, "")
fade = node(unreal.MaterialExpressionDepthFade, 1800, 150, fade_distance_default=150.0)
con(un(unreal.MaterialExpressionSaturate, op(M, op(M, ta, pa, 1650, 150), None, 1700, 150, cb=1.4), 1750, 150), "", fade, "Opacity")
MEL.connect_material_property(op(M, trgb, prgb, 1700, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(fade, "", unreal.MaterialProperty.MP_OPACITY)
MEL.connect_material_property(node(unreal.MaterialExpressionConstant, 1700, 300, r=0.45), "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
log.append("spray material rebuilt")

# ---- water: rain ripples
W = "/Game/CruiseShip/Materials/Water/M_WaterWhitecap"
w = unreal.load_asset(W)
if "Rain Ripples" in [str(x) for x in MEL.get_scalar_parameter_names(w)]:
    log.append("water already has ripples")
else:
    make = MEL.get_material_property_input_node(w, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
    names = [str(x) for x in MEL.get_material_expression_input_names(make)]
    ins = MEL.get_inputs_for_material_expression(w, make)
    ni = names.index("Normal")
    old_n = ins[ni]
    old_out = MEL.get_input_node_output_name_for_material_expression(make, ins[ni]) if hasattr(MEL, "get_input_node_output_name_for_material_expression") else ""
    log.append("normal fed by %s (%s)" % (old_n.get_name() if old_n else None, old_out))
    node, con, op, un = helpers(w, 2600, 4400)
    amt = node(unreal.MaterialExpressionScalarParameter, 0, 0, parameter_name="Rain Ripples", default_value=0.0, group="Rain")
    wp = node(unreal.MaterialExpressionWorldPosition, 0, 150)
    xy = node(unreal.MaterialExpressionComponentMask, 150, 150, r=True, g=True, b=False, a=False); con(wp, "", xy, "")
    tuv = un(FRAC, op(M, xy, None, 300, 150, cb=1.0 / 200.0), 450, 150)          # one frame tile = 2 m
    tm = node(unreal.MaterialExpressionTime, 0, 300)
    fr = un(FLOOR, op(M, un(FRAC, tm, 150, 300), None, 300, 300, cb=15.999), 450, 300)
    fuv = flip_uv(node, con, op, un, tuv, fr, 600, 150)
    rs = node(unreal.MaterialExpressionTextureSample, 1450, 150, texture=rip, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
              mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=0)
    con(fuv, "", rs, "UVs")
    rxy = node(unreal.MaterialExpressionComponentMask, 1650, 150, r=True, g=True, b=False, a=False); con(rs, "", rxy, "")
    # only near the camera
    cd = node(unreal.MaterialExpressionCameraPositionWS, 1300, 400)
    dist = node(unreal.MaterialExpressionDistance, 1450, 400); con(wp, "", dist, "A"); con(cd, "", dist, "B")
    near = un(unreal.MaterialExpressionSaturate, op(S, None, op(M, dist, None, 1600, 400, cb=1.0 / 6000.0), 1750, 400, ca=1.0), 1900, 400)
    k = op(M, amt, near, 2050, 300)
    add_xy = op(M, rxy, k, 2200, 150)
    add3 = node(unreal.MaterialExpressionAppendVector, 2350, 150); con(add_xy, "", add3, "A")
    zero = node(unreal.MaterialExpressionConstant, 2250, 250, r=0.0); con(zero, "", add3, "B")
    nsum = op(A, None, add3, 2500, 100)
    if old_n is not None:
        con(old_n, old_out or "", nsum, "A")
    else:
        nsum.set_editor_property("const_a", 0.0)
        log.append("normal had no input; ripples added to 0")
    nn = un(unreal.MaterialExpressionNormalize, nsum, 2650, 100)
    con(nn, "", make, "Normal")
    log.append("water ripples wired")
MEL.recompile_material(w)
EAL.save_loaded_asset(w)
open("C:/UnrealProjects/MyProject/Saved/p25_vfx.log", "w").write("\n".join(log))
