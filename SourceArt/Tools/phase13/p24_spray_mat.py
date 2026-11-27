"""M_SprayParticle (Phase 15, 2.): lit translucent sprite for bow spray, wind spray and mist.
The engine's DefaultSpriteMaterial is unlit, so the spray glowed white at night. This one takes the scene light
(translucency volume), frays the edge of each sprite with a per-particle 3D noise and fades where it meets the water.
Particle colour RGB = albedo, alpha = opacity. Run as a pythonscript commandlet with the editor closed.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
P = "/Game/CruiseShip/FX/M_SprayParticle"
log = []
# keep the asset (the Niagara renderers reference it) and rebuild its graph
if EAL.does_asset_exist(P):
    m = unreal.load_asset(P)
    MEL.delete_all_material_expressions(m)
else:
    m = AT.create_asset("M_SprayParticle", "/Game/CruiseShip/FX", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)  # the translucency volume only lights particles near the camera
m.set_editor_property("used_with_niagara_sprites", True)
m.set_editor_property("two_sided", True)

X = -1800
def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, X + x, y)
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
M, A, S = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionSubtract

uv = node(unreal.MaterialExpressionTextureCoordinate, 0, 0)
pc = node(unreal.MaterialExpressionParticleColor, 0, 300)
pr = node(unreal.MaterialExpressionParticleRandom, 0, 500)
# radial distance from the sprite centre, 0 at the centre .. 1 at the edge
dist = node(unreal.MaterialExpressionDistance, 200, 0)
con(uv, "", dist, "A")
con(node(unreal.MaterialExpressionConstant2Vector, 50, 100, r=0.5, g=0.5), "", dist, "B")
r = op(M, dist, None, 400, 0, cb=2.0)
# per-particle 3D noise: uv * 3 offset by the particle's random number
pos = node(unreal.MaterialExpressionAppendVector, 400, 200)
con(op(A, op(M, uv, None, 200, 200, cb=3.0), op(M, pr, None, 200, 300, cb=17.0), 300, 200), "", pos, "A")
con(op(M, pr, None, 300, 350, cb=5.0), "", pos, "B")
noise = node(unreal.MaterialExpressionNoise, 550, 200, scale=1.0, levels=3, output_min=0.0, output_max=1.0, turbulence=True)
con(pos, "", noise, "")   # the first input (Position); its pin name does not match "Position"
# wispy blob: solid core, edge eaten by the noise
shape = node(unreal.MaterialExpressionSaturate, 900, 100)
con(op(S, op(M, op(S, None, r, 600, 0, ca=1.0), None, 750, 0, cb=1.8), op(M, op(S, None, noise, 750, 200, ca=1.0), None, 850, 200, cb=0.9), 950, 50), "", shape, "")
alpha = node(unreal.MaterialExpressionComponentMask, 300, 420, r=False, g=False, b=False, a=True)
con(pc, "RGBA", alpha, "")
opac = op(M, shape, alpha, 1100, 200)
fade = node(unreal.MaterialExpressionDepthFade, 1250, 200, fade_distance_default=150.0)
con(opac, "", fade, "Opacity")
rgb = node(unreal.MaterialExpressionComponentMask, 300, 300, r=True, g=True, b=True, a=False)
con(pc, "", rgb, "")
MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(fade, "", unreal.MaterialProperty.MP_OPACITY)
rough = node(unreal.MaterialExpressionConstant, 1100, 400, r=0.45)
MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
log.append("built")
open("C:/UnrealProjects/MyProject/Saved/p24_spray_mat.log", "w").write("\n".join(log))
