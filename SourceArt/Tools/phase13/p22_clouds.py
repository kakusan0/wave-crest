"""Weather clouds with cumulonimbus (Phase 15): M_CloudsWeather, a Volume-domain material for the VolumetricCloud.

It keeps the parameter names the weather manager already blends (Cloud_GlobalCoverage, Cloud_GlobalDensity, StormClouds),
so MI_Clouds is simply re-parented and the Blueprint keeps driving it:
  coverage  -> fair-weather cumulus (tops 2-3.5 km) closing into a grey layer
  storm     -> cumulonimbus cells: columns to ~11 km that spread into an anvil; a few always stand far off
  density   -> extinction (thicker, darker clouds)
The cloud layer is set to 1.2 km .. 12.2 km. Run as a pythonscript commandlet with the editor closed.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/CruiseShip/Materials/M_CloudsWeather"
log = []

if EAL.does_asset_exist(PATH):
    EAL.delete_asset(PATH)
m = AT.create_asset("M_CloudsWeather", "/Game/CruiseShip/Materials", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("material_domain", unreal.MaterialDomain.MD_VOLUME)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
# Without this usage flag the cloud shaders (FVolumetricCloudShadowPS etc.) are never compiled; the renderer falls back to the
# default surface material and asserts "GetMaterialDomain() == MD_Volume" on the first frame.
m.set_editor_property("used_with_volumetric_cloud", True)

X = -2400
COV_MIP = 3   # the cloud shaders force mip 0; the coverage maps' fine grain then shows as speckle on every cloud
def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, X + x, y)
    for k, v in p.items():
        e.set_editor_property(k, v)
    return e
def con(a, ao, b, bi):
    if not MEL.connect_material_expressions(a, ao, b, bi):
        log.append("FAILED %s.%s -> %s.%s" % (type(a).__name__, ao, type(b).__name__, bi))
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
def mul(a, b=None, **k): return op(unreal.MaterialExpressionMultiply, a, b, **k)
def add(a, b=None, **k): return op(unreal.MaterialExpressionAdd, a, b, **k)
def sub(a, b=None, **k): return op(unreal.MaterialExpressionSubtract, a, b, **k)
def div(a, b=None, **k): return op(unreal.MaterialExpressionDivide, a, b, **k)
def mx(a, b=None, **k): return op(unreal.MaterialExpressionMax, a, b, **k)
def sat(a, x=0, y=0):
    e = node(unreal.MaterialExpressionSaturate, x, y); con(a, "", e, ""); return e
def lerp(a, b, t, x=0, y=0, ca=None, cb=None):
    e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
    if a is not None: con(a, "", e, "A")
    else: e.set_editor_property("const_a", ca)
    if b is not None: con(b, "", e, "B")
    else: e.set_editor_property("const_b", cb)
    con(t, "", e, "Alpha")
    return e
def mask(a, r, g, b, x=0, y=0, ao=""):
    e = node(unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=False); con(a, ao, e, ""); return e
def scalar(name, v, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)
def smooth(v, lo, hi, x=0, y=0):
    """saturate((v - lo) / (hi - lo))"""
    return sat(mul(sub(v, cb=lo, x=x, y=y), cb=1.0 / (hi - lo), x=x + 120, y=y), x + 240, y)

# ---- parameters (names shared with the weather manager)
cov_p = scalar("Cloud_GlobalCoverage", -0.4, 0, 0)
den_p = scalar("Cloud_GlobalDensity", 0.008, 0, 120)
storm_p = scalar("StormClouds", 0.0, 0, 240)
wind = node(unreal.MaterialExpressionVectorParameter, 0, 360, parameter_name="CloudWind",
            default_value=unreal.LinearColor(0.004, 0.0015, 0, 0))        # km/s
cov = sat(add(mul(cov_p, cb=0.5, x=200, y=0), cb=0.5, x=350, y=0), 500, 0)     # 0..1
cb_amt = smooth(storm_p, 0.4, 1.0, 200, 240)                                    # cumulonimbus only in a real storm

# ---- position in km, drifting with the wind
wp = node(unreal.MaterialExpressionWorldPosition, 0, 600)
pk0 = mul(wp, cb=1.0 / 100000.0, x=200, y=600)
# Phase 16e: the open-sea world is re-centred now and then; CloudOriginKm keeps the clouds where they were
corg = node(unreal.MaterialExpressionVectorParameter, 0, 520, parameter_name="CloudOriginKm", default_value=unreal.LinearColor(0, 0, 0, 0))
pk = add(pk0, mask(corg, True, True, True, 120, 520), x=280, y=600)
t = node(unreal.MaterialExpressionTime, 0, 700)
drift = mul(mask(wind, True, True, False, 200, 360, "RGB"), t, x=350, y=500)
pxy = add(mask(pk, True, True, False, 350, 600), drift, x=500, y=560)
alt = mask(pk, False, False, True, 350, 700)                                     # km

# ---- coverage map (large scale) and cumulonimbus cells
uv_cov = mul(pxy, cb=1.0 / 14.0, x=650, y=560)
covtex = node(unreal.MaterialExpressionTextureSample, 800, 520, texture=unreal.load_asset("/Engine/EngineSky/VolumetricClouds/T_CloudPattern"),
              sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
              mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=COV_MIP)   # mip 0 grain showed as speckle
con(uv_cov, "", covtex, "UVs")
covmap = mask(covtex, True, False, False, 1000, 520, "RGB")
thr = sub(None, cov, ca=1.0, x=1000, y=420)                                      # 1 - coverage
lowmask = smooth(sub(covmap, thr, x=1100, y=480), -0.15, 0.25, 1250, 480)       # where low clouds are
uv_cb = mul(pxy, cb=1.0 / 55.0, x=650, y=760)
cbtex = node(unreal.MaterialExpressionTextureSample, 800, 740, texture=unreal.load_asset("/Engine/EngineSky/VolumetricClouds/T_CloudMask"),
             sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
             mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=COV_MIP)
con(uv_cb, "", cbtex, "UVs")
cbmap = node(unreal.MaterialExpressionComponentMask, 1000, 740, r=False, g=False, b=False, a=True)
con(cbtex, "RGBA", cbmap, "")

# ---- low cloud profile: base 1.2 km, top 2..3.5 km (taller where the coverage map is dense)
top = add(lerp(None, None, cov, 1250, 600, ca=1.8, cb=3.0), mul(lowmask, cb=0.5, x=1250, y=650), x=1450, y=620)
lowbase = smooth(alt, 1.2, 1.6, 1450, 700)
lowtop = sat(div(sub(top, alt, x=1600, y=620), None, cb=0.7, x=1750, y=620), 1900, 620)
low = mul(mul(lowbase, lowtop, x=2050, y=650), lowmask, x=2200, y=600)

# ---- cumulonimbus: a column where the cell map is strong, widening into an anvil above ~9 km, capped at 11.5 km
cbthr = sub(None, mul(cb_amt, cb=0.5, x=1100, y=820), ca=1.0, x=1250, y=820)     # 1 - 0.5*amount
anvil = mul(smooth(alt, 8.5, 10.8, 1250, 900), cb=0.22, x=1500, y=900)
waist = mul(smooth(alt, 1.2, 3.0, 1250, 980), cb=-0.06, x=1500, y=980)            # narrower near the base
thr_cb = add(sub(cbthr, anvil, x=1650, y=860), waist, x=1800, y=900)
cbcore = smooth(sub(cbmap, thr_cb, x=1950, y=800), 0.0, 0.2, 2100, 800)
cbtop = sat(div(sub(None, alt, ca=11.5, x=1950, y=950), None, cb=0.5, x=2100, y=950), 2250, 950)
cbbase = smooth(alt, 1.1, 1.5, 1950, 1050)
# the anvil and waist terms move the threshold even without a storm, so gate the whole tower by the storm amount
cb = mul(mul(mul(cbcore, cbtop, x=2400, y=880), cbbase, x=2550, y=900), sat(mul(cb_amt, cb=4.0, x=2400, y=1000), 2550, 1000), x=2650, y=900)

shape = mx(low, cb, x=2700, y=700)

# ---- detail: 3D Perlin-Worley erosion
PW = unreal.load_asset("/Engine/EngineSky/VolumetricClouds/VT_PerlinWorley_Balanced")
def pw(scale_km, speed, mip, x, y):
    uvw = add(mul(pk, cb=1.0 / scale_km, x=x, y=y), mul(t, cb=speed, x=x, y=y + 100), x=x + 150, y=y + 30)
    # the cloud shaders force mip 0 (USE_FORCE_TEXTURE_MIP); a fixed coarser mip keeps the noise from sparkling at a distance
    n = node(unreal.MaterialExpressionTextureSample, x + 300, y, texture=PW, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
             mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=mip)
    con(uvw, "", n, "UVs")
    return mask(n, True, False, False, x + 500, y, "RGB")
# two octaves: billows (8 km) and lumps (3 km); smaller Worley cells read as speckle from the sea
nmix = add(mul(pw(8.0, 0.002, 0, 650, 1150), cb=0.65, x=1200, y=1150), mul(pw(3.0, 0.004, 1, 650, 1350), cb=0.35, x=1200, y=1350), x=1350, y=1250)
detail_p = scalar("Cloud_Detail", 0.4, 1350, 1350)   # erosion strength (0 = smooth blobs)
eros = mul(sub(None, nmix, ca=1.0, x=1500, y=1250), detail_p, x=1650, y=1250)
# remap(shape, eros, 1): keeps the cores solid and only frays the edges (no hard cut-off -> no blocky edges)
dens = sat(div(sub(shape, eros, x=2850, y=800), sub(None, eros, ca=1.0, x=2850, y=880), x=3000, y=800), 3150, 800)

# ---- advanced output: multiple scattering (bright, soft clouds) and a cheap conservative density so empty sky is skipped
adv = node(unreal.MaterialExpressionVolumetricAdvancedMaterialOutput, 3500, 1500,
           const_phase_g=0.6, const_phase_g2=-0.25, const_phase_blend=0.3,
           multi_scattering_approximation_octave_count=2, const_multi_scattering_contribution=0.55,
           const_multi_scattering_occlusion=0.45, const_multi_scattering_eccentricity=0.5,
           gray_scale_material=True)
con(shape, "", adv, "ConservativeDensity")

# ---- extinction, albedo
ext_k = mul(den_p, cb=4.0, x=2850, y=1000)
ext = mul(dens, mul(ext_k, add(mul(cb, cb=0.6, x=2850, y=1100), cb=1.0, x=3000, y=1100), x=3150, y=1050), x=3300, y=900)
dark = sat(add(mul(storm_p, cb=0.55, x=2850, y=1250), mul(cov, cb=0.2, x=2850, y=1350), x=3000, y=1300), 3150, 1300)
alb = lerp(None, None, dark, 3300, 1250, ca=0.97, cb=0.4)
MEL.connect_material_property(alb, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(ext, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

# ---- lightning inside the clouds: ASeaStateDirector sets LightningFlash (0..1, flicker) and LightningPos (x, y km, z = km altitude)
flash = scalar("LightningFlash", 0.0, 2850, 1550)
lpos = node(unreal.MaterialExpressionVectorParameter, 2850, 1650, parameter_name="LightningPos", default_value=unreal.LinearColor(0, 0, 4, 0))
lp3 = mask(lpos, True, True, True, 3000, 1650)
pk3 = mask(pk, True, True, True, 3000, 1750)
ld = node(unreal.MaterialExpressionDistance, 3150, 1700)
con(pk3, "", ld, "A"); con(lp3, "", ld, "B")
# a glow ~1.5 km across inside the cloud, softer further out
glow = node(unreal.MaterialExpressionExponential, 3300, 1700)
con(mul(mul(ld, ld, x=3250, y=1750), cb=-1.0 / (1.6 * 1.6), x=3300, y=1780), "", glow, "")
lcol = node(unreal.MaterialExpressionConstant3Vector, 3300, 1850, constant=unreal.LinearColor(0.75, 0.8, 1.0, 0))
lem = mul(mul(mul(flash, glow, x=3450, y=1650), dens, x=3600, y=1650), lcol, x=3750, y=1700)
MEL.connect_material_property(mul(lem, cb=120.0, x=3900, y=1700), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(m)
EAL.save_loaded_asset(m)

# ---- MI_Clouds now inherits from it (the weather manager's MID is made from MI_Clouds)
mi = unreal.load_asset("/Game/CruiseShip/Materials/MI_Clouds")
mi.set_editor_property("parent", m)
MEL.update_material_instance(mi)
EAL.save_loaded_asset(mi)

# ---- taller cloud layer for the towers
unreal.EditorLoadingAndSavingUtils.load_map("/Game/CruiseShip/Maps/L_Harbor")
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a.get_class().get_name() == "VolumetricCloud":
        c = a.get_component_by_class(unreal.VolumetricCloudComponent)
        c.set_editor_property("layer_bottom_altitude", 1.2)
        c.set_editor_property("layer_height", 11.0)
        c.set_editor_property("material", mi)
        log.append("cloud layer set")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log.append("done")
open("C:/UnrealProjects/MyProject/Saved/p22_clouds.log", "w").write("\n".join(log))
