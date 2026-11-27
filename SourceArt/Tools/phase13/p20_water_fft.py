"""Wire the FFT ocean render targets into M_WaterWhitecap (run with the editor closed, as a pythonscript commandlet).

  World Position Offset += sum of the three displacement cascades (cm)          ["FFT Weight"]
  Normal = whiteout blend of the FFT slope normal and the engine's detail normal
  whitecap mask += FFT foam (where the surface folds) x the foam texture         ["FFT Foam"]
Cascades fade with camera distance (32 m patch by ~350 m, 180 m patch by ~3 km) so the far sea does not shimmer.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
MAT = "/Game/CruiseShip/Materials/Water/M_WaterWhitecap"
RT = "/Game/CruiseShip/Ocean/"
PATCH = [1000.0, 180.0, 32.0]
log = []

m = unreal.load_asset(MAT)
if any(p == "FFT Weight" for p in [str(x) for x in MEL.get_scalar_parameter_names(m)]):
    raise SystemExit("already wired")

# existing nodes, found by walking back from the attributes output
nodes = {}
def walk(n):
    if not n or n.get_name() in nodes:
        return
    nodes[n.get_name()] = n
    for e in MEL.get_inputs_for_material_expression(m, n):
        walk(e)
make = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
walk(make)
brk = nodes["MaterialExpressionBreakMaterialAttributes_0"]
sat9 = nodes["MaterialExpressionSaturate_9"]
add5 = nodes["MaterialExpressionAdd_5"]
foamtex = nodes["MaterialExpressionTextureSample_1"]

X, Y = -3200, 1800
def node(cls, dx, dy, **props):
    e = MEL.create_material_expression(m, cls, X + dx, Y + dy)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e
def con(a, ao, b, bi):
    if not MEL.connect_material_expressions(a, ao, b, bi):
        log.append("FAILED %s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))
def mask(src, out, r, g, b, a, dx, dy):
    e = node(unreal.MaterialExpressionComponentMask, dx, dy, r=r, g=g, b=b, a=a)
    con(src, out, e, "")
    return e
def mul(a, b_node=None, const=None, dx=0, dy=0, ao="", bo=""):
    e = node(unreal.MaterialExpressionMultiply, dx, dy)
    con(a, ao, e, "A")
    if b_node is not None:
        con(b_node, bo, e, "B")
    else:
        e.set_editor_property("const_b", const)
    return e
def add(a, b, dx, dy, ao="", bo=""):
    e = node(unreal.MaterialExpressionAdd, dx, dy)
    con(a, ao, e, "A")
    con(b, bo, e, "B")
    return e
def fade(dist, start, length, dx, dy):
    """1 near the camera, 0 beyond start+length (cm)."""
    s = node(unreal.MaterialExpressionSubtract, dx, dy, const_b=start)
    con(dist, "", s, "A")
    d = mul(s, const=1.0 / length, dx=dx + 150, dy=dy)
    sat = node(unreal.MaterialExpressionSaturate, dx + 300, dy)
    con(d, "", sat, "")
    om = node(unreal.MaterialExpressionOneMinus, dx + 450, dy)
    con(sat, "", om, "")
    return om

# shared inputs
wp = node(unreal.MaterialExpressionWorldPosition, 0, 0)
try:
    wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
except Exception as e:
    log.append("wp offset: %s" % e)
xy = mask(wp, "", True, True, False, False, 200, 0)
xym = mul(xy, const=0.01, dx=350, dy=0)                 # metres
cam = node(unreal.MaterialExpressionCameraPositionWS, 0, 200)
dist = node(unreal.MaterialExpressionDistance, 200, 200)
con(wp, "", dist, "A")
con(cam, "", dist, "B")
f1 = fade(dist, 150000.0, 150000.0, 400, 300)
f2 = fade(dist, 15000.0, 20000.0, 400, 450)
weight = node(unreal.MaterialExpressionScalarParameter, 1200, -200, parameter_name="FFT Weight", default_value=1.0)
foamp = node(unreal.MaterialExpressionScalarParameter, 1200, 1400, parameter_name="FFT Foam", default_value=1.5)

disp, norm = [], []
for c in range(3):
    uv = mul(xym, const=1.0 / PATCH[c], dx=600, dy=600 + c * 300)
    d = node(unreal.MaterialExpressionTextureSample, 800, 600 + c * 300, texture=unreal.load_asset(RT + "RT_OceanDisp%d" % c),
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    con(uv, "", d, "UVs")
    n = node(unreal.MaterialExpressionTextureSample, 800, 1600 + c * 300, texture=unreal.load_asset(RT + "RT_OceanNorm%d" % c),
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    con(uv, "", n, "UVs")
    disp.append(d)
    norm.append(n)

# ---- world position offset
dsum = add(add(disp[0], disp[1], 1100, 600, "RGB", "RGB"), disp[2], 1250, 650, "", "RGB")
dw = mul(dsum, weight, dx=1400, dy=600)
wpo = add(brk, dw, 1600, 600, "WorldPositionOffset", "")
con(wpo, "", make, "WorldPositionOffset")

# ---- normal: slopes -> world normal -> tangent space, whiteout-blended with the engine's detail normal
s0 = mask(norm[0], "", True, True, False, False, 1100, 1600)
s1 = mul(mask(norm[1], "", True, True, False, False, 1100, 1900), f1, dx=1250, dy=1900)
s2 = mul(mask(norm[2], "", True, True, False, False, 1100, 2200), f2, dx=1250, dy=2200)
ssum = add(add(s0, s1, 1400, 1700), s2, 1550, 1800)
neg = mul(ssum, const=-1.0, dx=1700, dy=1800)
one = node(unreal.MaterialExpressionConstant, 1700, 1950, r=1.0)
app = node(unreal.MaterialExpressionAppendVector, 1850, 1850)
con(neg, "", app, "A")
con(one, "", app, "B")
wn = node(unreal.MaterialExpressionNormalize, 2000, 1850)
con(app, "", wn, "")
tn = node(unreal.MaterialExpressionTransform, 2150, 1850,
          transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
          transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
con(wn, "", tn, "")
exy = mask(brk, "Normal", True, True, False, False, 2150, 2100)
ez = mask(brk, "Normal", False, False, True, False, 2150, 2250)
txy = mask(tn, "", True, True, False, False, 2350, 1850)
tz = mask(tn, "", False, False, True, False, 2350, 2000)
nxy = add(txy, exy, 2500, 1900)
nz = mul(tz, ez, dx=2500, dy=2100)
napp = node(unreal.MaterialExpressionAppendVector, 2650, 2000)
con(nxy, "", napp, "A")
con(nz, "", napp, "B")
nn = node(unreal.MaterialExpressionNormalize, 2800, 2000)
con(napp, "", nn, "")
con(nn, "", make, "Normal")

# ---- foam: folds of the surface, broken up by the existing foam texture, added to the whitecap mask
fa = add(add(mask(norm[0], "", False, False, False, True, 1100, 2600), mul(mask(norm[1], "", False, False, False, True, 1100, 2750), f1, dx=1250, dy=2750), 1400, 2650),
         mul(mask(norm[2], "", False, False, False, True, 1100, 2900), f2, dx=1250, dy=2900), 1550, 2750)
ft = mul(mul(fa, foamtex, dx=1700, dy=2750, bo="R"), foamp, dx=1850, dy=2750)
newadd = add(add5, ft, 2000, 2700)
con(newadd, "", sat9, "")

MEL.recompile_material(m)
EAL.save_loaded_asset(m)
log.append("wired")
open("C:/UnrealProjects/MyProject/Saved/p20_water.log", "w", encoding="utf-8").write("\n".join(log))
