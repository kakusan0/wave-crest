"""Wake trail that follows the ship's real (curved) track (Phase 15, 2.).

Creates, in /Game/CruiseShip/Ocean (always cooked):
  RT_WakeA / RT_WakeB   1024^2 R16F ping-pong foam maps centred on the ship (ASeaStateDirector picks the size, ~8 km)
  M_WakeUpdate          draws the next map: the previous one shifted by the ship's move, blurred a little (the wash spreads)
                        and faded, plus a capsule of foam from the stern's last position to its current one
and wires the map into M_WaterWhitecap: "Wake Map" (texture), "Wake Map Origin" (x, y = centre in cm, z = size in cm),
"Wake Trail Gain". The trail is added to the foam total that drives the foam colour / roughness lerps.
Run as a pythonscript commandlet with the editor closed. Re-running rebuilds M_WakeUpdate; the water wiring is done once.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/CruiseShip/Ocean"
FOAM = "/Water/Textures/Foam/T_WaterFlow_01_Foam_Tiled.T_WaterFlow_01_Foam_Tiled"
RES = 1024
log = []

# ---- render targets
rts = {}
for n in ("RT_WakeA", "RT_WakeB"):
    p = DIR + "/" + n
    rt = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, DIR, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    rt.set_editor_property("size_x", RES)
    rt.set_editor_property("size_y", RES)
    rt.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_R16F)
    rt.set_editor_property("clear_color", unreal.LinearColor(0, 0, 0, 0))
    rt.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    rt.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    EAL.save_loaded_asset(rt)
    rts[n] = rt


def make_helpers(m, X, Y):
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

    def mask(a, r, g, b, x, y, ao=""):
        e = node(unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=False)
        con(a, ao, e, "")
        return e

    def mask_a(a, x, y):
        """the A channel of a vector parameter as a scalar"""
        e = node(unreal.MaterialExpressionComponentMask, x, y, r=False, g=False, b=False, a=True)
        con(a, "RGBA", e, "")
        return e
    return node, con, op, un, mask, mask_a


# ---- M_WakeUpdate
UP = DIR + "/M_WakeUpdate"
if EAL.does_asset_exist(UP):
    EAL.delete_asset(UP)
u = AT.create_asset("M_WakeUpdate", DIR, unreal.Material, unreal.MaterialFactoryNew())
u.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
node, con, op, un, mask, mask_a = make_helpers(u, -2000, 0)
M, A, S, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract, unreal.MaterialExpressionDivide

uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
shift = node(unreal.MaterialExpressionVectorParameter, 0, 120, parameter_name="Shift", default_value=unreal.LinearColor(0, 0, 0, 0))
seg = node(unreal.MaterialExpressionVectorParameter, 0, 300, parameter_name="Segment", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 0.5))
decay = node(unreal.MaterialExpressionScalarParameter, 0, 480, parameter_name="Decay", default_value=0.999)
blur = node(unreal.MaterialExpressionScalarParameter, 0, 560, parameter_name="Blur", default_value=0.15)
radius = node(unreal.MaterialExpressionScalarParameter, 0, 640, parameter_name="Radius", default_value=0.002)
strength = node(unreal.MaterialExpressionScalarParameter, 0, 720, parameter_name="Strength", default_value=0.0)

prevuv = op(A, uv, mask(shift, True, True, False, 200, 120), 400, 60)
T = 1.0 / RES
def tap(dx, dy, y):
    src = prevuv if (dx == 0 and dy == 0) else op(A, prevuv, node(unreal.MaterialExpressionConstant2Vector, 450, y, r=dx * T, g=dy * T), 600, y)
    s = node(unreal.MaterialExpressionTextureSampleParameter2D, 800, y, parameter_name="Prev", texture=rts["RT_WakeB"],
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    con(src, "", s, "UVs")
    return mask(s, True, False, False, 1000, y, "RGB")
c = tap(0, 0, 0)
around = op(A, op(A, tap(1.5, 0, 150), tap(-1.5, 0, 300), 1200, 220), op(A, tap(0, 1.5, 450), tap(0, -1.5, 600), 1200, 520), 1350, 350)
avg = op(M, around, None, 1500, 350, cb=0.25)
lp = node(unreal.MaterialExpressionLinearInterpolate, 1650, 100)
con(c, "", lp, "A"); con(avg, "", lp, "B"); con(blur, "", lp, "Alpha")
faded = op(M, lp, decay, 1800, 100)

# capsule from the stern's previous position (Segment.zw, already in this frame's uv) to its current one (Segment.xy)
a = mask(seg, True, True, False, 200, 300)
bz = node(unreal.MaterialExpressionComponentMask, 200, 380, r=False, g=False, b=True, a=False); con(seg, "RGBA", bz, "")
bw = mask_a(seg, 200, 440)
b = node(unreal.MaterialExpressionAppendVector, 350, 400); con(bz, "", b, "A"); con(bw, "", b, "B")
pa = op(S, uv, a, 500, 300)
ba = op(S, b, a, 500, 400)
h = un(unreal.MaterialExpressionSaturate, op(D, op(unreal.MaterialExpressionDotProduct, pa, ba, 650, 300),
                                              op(unreal.MaterialExpressionMax, op(unreal.MaterialExpressionDotProduct, ba, ba, 650, 400), None, 800, 400, cb=1e-10),
                                              950, 350), 1100, 350)
dist = un(unreal.MaterialExpressionLength, op(S, pa, op(M, ba, h, 1250, 400), 1400, 350), 1550, 350)
stamp = op(M, un(unreal.MaterialExpressionSaturate, op(S, None, op(D, dist, radius, 1700, 400), 1850, 400, ca=1.0), 2000, 400), strength, 2150, 400)
out = op(unreal.MaterialExpressionMax, faded, stamp, 2300, 200)
MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(u)
EAL.save_loaded_asset(u)
log.append("M_WakeUpdate built")

# ---- water material: sample the map and add it to the foam total
W = "/Game/CruiseShip/Materials/Water/M_WaterWhitecap"
m = unreal.load_asset(W)
if "Wake Map" in [str(x) for x in MEL.get_texture_parameter_names(m)]:
    log.append("water already wired")
else:
    nodes = {}
    def walk(n):
        if not n or n.get_name() in nodes:
            return
        nodes[n.get_name()] = n
        for e in MEL.get_inputs_for_material_expression(m, n):
            walk(e)
    walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
    sat9, add15 = nodes["MaterialExpressionSaturate_9"], nodes["MaterialExpressionAdd_15"]
    node, con, op, un, mask, mask_a = make_helpers(m, 2600, 3400)
    wp = node(unreal.MaterialExpressionWorldPosition, 0, 0)
    org = node(unreal.MaterialExpressionVectorParameter, 0, 150, parameter_name="Wake Map Origin", default_value=unreal.LinearColor(0, 0, 800000, 0))
    gain = node(unreal.MaterialExpressionScalarParameter, 0, 300, parameter_name="Wake Trail Gain", default_value=1.0)
    for e in (org, gain):
        e.set_editor_property("group", "Wake")
    size = mask(org, False, False, True, 200, 220)
    wuv = op(A, op(D, op(S, mask(wp, True, True, False, 200, 0), mask(org, True, True, False, 200, 150), 400, 50), size, 550, 100), None, 700, 100,
             cb=0.5)
    mp = node(unreal.MaterialExpressionTextureSampleParameter2D, 900, 100, parameter_name="Wake Map", texture=rts["RT_WakeA"],
              sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, group="Wake")
    con(wuv, "", mp, "UVs")
    trail = mask(mp, True, False, False, 1100, 100, "RGB")
    # fade out at the map's border (clamp addressing would smear the edge texels)
    edge = un(unreal.MaterialExpressionSaturate, op(M, op(unreal.MaterialExpressionMin, wuv, op(S, None, wuv, 850, 250, ca=1.0), 1000, 250), None, 1150, 250, cb=25.0), 1300, 250)
    edge1 = op(M, mask(edge, True, False, False, 1450, 220), mask(edge, False, True, False, 1450, 300), 1600, 250)
    ftex = node(unreal.MaterialExpressionTextureSample, 900, 400, texture=unreal.load_asset(FOAM))
    con(op(D, mask(wp, True, True, False, 600, 400), None, 750, 400, cb=900.0), "", ftex, "UVs")
    fr = mask(ftex, True, False, False, 1100, 400, "RGB")
    # dense near the ship, broken into foam streaks as it thins out
    streaky = un(unreal.MaterialExpressionSaturate, op(M, op(A, trail, op(M, fr, trail, 1250, 450), 1400, 400), None, 1550, 400, cb=1.2), 1700, 400)
    total_trail = op(M, op(M, streaky, edge1, 1850, 300), gain, 2000, 300)
    na = op(A, add15, total_trail, 2150, 200)
    con(na, "", sat9, "")
    log.append("water wired")
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
open("C:/UnrealProjects/MyProject/Saved/p23_wake_rt.log", "w").write("\n".join(log))
