"""Phase 20d: underwater look for cameras below the surface (commandlet, editor closed).

/Game/CruiseShip/FX/M_PP_Underwater  post-process material (before DOF), put on a camera by the C++ (SubmarinePawn:
the chase / sail cameras when they are under the sea, and the weapon camera). Per pixel, with V the view ray and d the
distance from the camera (a Custom HLSL node does the work):

  surface pixel (the ray goes up and the pixel lies at or above the sea surface SurfaceZ):
      the underside of the surface. Inside Snell's window (within ~48.6 deg of straight up) the bright sky light,
      outside it total internal reflection of the deep water. The rendered surface itself is not used (seen from below it
      came out white). Water path = distance to the surface plane. The window shows SurfaceLum (the light at the surface)
      and its fog runs WindowReach times further than the sideways fog: light from straight above carries much further.
  under-water pixel:
      SceneColor * exp(-(d + pixel depth) * Absorb)   red goes first, then green: things turn blue-green with distance
                                                       and with depth (the sunlight came down through the water too)
               * exp(-pixel depth / LightFallCm)  sunlight is weaker the deeper the thing is
  fog   = 1 - exp(-path / FogCm)               how much water lies between the camera and the pixel
  water = WaterColor * WaterLum * LumScale * up(V.z) * EyeAdaptation   in-scattered light, brighter looking up
  out   = lerp(pixel, water, fog)
  water never drops below DisplayFloor (pre-exposed units, set by the C++). The C++ also lets the camera's auto exposure
  open up under the sea (the level holds it to daylight, min EV 6.5, which made the water black) with a bias that
  darkens it with depth.

WaterLum (lux) is set every frame by the C++: the sun and moon (illuminance times height) times exp(-camera depth /
LightFall), so the water darkens as the boat goes deeper. SurfaceZ is the sea surface above the camera (cm, world).

UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_underwater_pp.py -unattended -nosplash -nop4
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


def mask(src, x, y, r=False, g=False, b=False, a=False, so=""):
    e = node(unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=a)
    con(src, so, e, "")
    return e


def sparam(name, v, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)


def vparam(name, c, x, y):
    return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*c))


HLSL = r"""
// R = pixel - camera and H = surface - camera height are taken outside (world positions are large-world doubles)
float d = length(R);
d = (d < 2000000.0) ? d : 2000000.0;               // distance along the ray (SceneDepth is the view-plane depth); no inf / NaN
float vz = clamp(V.z, -1.0, 1.0);
vz = (vz == vz) ? vz : 0.0;
float rz = clamp(R.z, -2000000.0, 2000000.0);
rz = (rz == rz) ? rz : vz * d;
float3 sc = clamp(Scene, 0.0, 40.0);                      // the surface seen from below can come out huge: never let it through
float up = saturate(vz * 1.5 + 0.5) * 1.4 + 0.35;
// in-scattered light in pre-exposed units; never below DisplayFloor so the water stays readable when the exposure is
// held for daylight (the C++ lowers the floor with depth)
float litw = max(Lum * Scale * Eye, Floor);
float3 water = WaterCol * litw * up;

float tS = vz > 0.002 ? max(H, 0.0) / vz : 1e9;
bool surf = vz > 0.002 && rz > H - 250.0;   // the pixel lies at (or above) the surface: its underside

float3 px;
float path;
if (surf)
{
    // Snell's window: straight up is the bright sky light, past ~48.6 deg from vertical the surface reflects the deep water
    float win = smoothstep(0.60, 0.74, vz);
    float edge = smoothstep(0.58, 0.66, vz) * (1.0 - smoothstep(0.66, 0.74, vz));
    // the window shows the light at the surface (SurfLum, not dimmed by the camera's depth: the water path does that below)
    // WinScale = how many times brighter than the in-scattered light at the surface (relative, so a dull overcast day or
    // the floor the C++ keeps for the night still shows the window)
    float3 sky = SkyCol * max(SurfLum * Scale * Eye, Floor) * WinScale * (0.75 + 0.25 * saturate(vz));
    float3 tir = WaterCol * litw * 0.45;
    // a little of the rendered ripples (luminance only, clamped) so the underside is not a flat sheet
    float rip = saturate(dot(sc, float3(0.3, 0.5, 0.2)) / (dot(sc, float3(0.3, 0.5, 0.2)) + 4.0));
    px = (lerp(tir, sky, win) + sky * edge * 0.35) * (0.8 + 0.4 * rip);
    path = min(tS, d);
}
else
{
    float pd = max(H - rz, 0.0);
    // the light reaching the thing came down through pd of water (red absorbed first), then d of water to the eye
    px = sc * exp(-(d + pd) * Absorb) * exp(-pd / LightFall);
    path = d;
}
// light coming straight down carries much further than the sideways view (the window is still a bright disc at ~100 m)
float fog = 1.0 - exp(-path / (surf ? FogCm * WinReach : FogCm));
return lerp(px, water, fog);
"""

scene = node(unreal.MaterialExpressionSceneTexture, -1600, 0)
scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
srgb = mask(scene, -1350, 0, r=True, g=True, b=True, so="Color")

wp = node(unreal.MaterialExpressionWorldPosition, -1700, 300)
cam = node(unreal.MaterialExpressionCameraPositionWS, -1700, 400)
sub = node(unreal.MaterialExpressionSubtract, -1500, 350)
con(wp, "", sub, "A")
con(cam, "", sub, "B")
vdir = node(unreal.MaterialExpressionNormalize, -1350, 350)
con(sub, "", vdir, "")
camz = mask(cam, -1500, 450, b=True)

absorb = vparam("Absorb", (0.00055, 0.00016, 0.00012, 0.0), -1500, 550)
absorb3 = mask(absorb, -1300, 550, r=True, g=True, b=True)
fogcm = sparam("FogCm", 3500.0, -1500, 650)
lum = sparam("WaterLum", 60000.0, -1500, 750)
scale = sparam("LumScale", 0.03, -1500, 850)
col = vparam("WaterColor", (0.05, 0.32, 0.36, 1.0), -1500, 950)
col3 = mask(col, -1300, 950, r=True, g=True, b=True)
sky = vparam("SkyColor", (0.55, 0.85, 0.95, 1.0), -1500, 1050)
sky3 = mask(sky, -1300, 1050, r=True, g=True, b=True)
winscale = sparam("WindowScale", 6.0, -1500, 1150)
surflum = sparam("SurfaceLum", 60000.0, -1700, 1150)
winreach = sparam("WindowReach", 2.5, -1700, 1250)
surfz = sparam("SurfaceZ", 0.0, -1500, 1250)
hgt = node(unreal.MaterialExpressionSubtract, -1300, 1250)
con(surfz, "", hgt, "A")
con(camz, "", hgt, "B")
fall = sparam("LightFallCm", 4000.0, -1500, 1350)
eye = node(unreal.MaterialExpressionEyeAdaptation, -1500, 1450)
floor = sparam("DisplayFloor", 0.01, -1500, 1550)

c = node(unreal.MaterialExpressionCustom, -900, 400)
c.set_editor_property("code", HLSL)
c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
c.set_editor_property("description", "Underwater")
names = ["Scene", "R", "H", "V", "Absorb", "FogCm", "Lum", "Scale", "WaterCol", "SkyCol", "WinScale",
         "LightFall", "Eye", "Floor", "SurfLum", "WinReach"]
inputs = []
for n in names:
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", n)
    inputs.append(ci)
c.set_editor_property("inputs", inputs)
for n, src in zip(names, [srgb, sub, hgt, vdir, absorb3, fogcm, lum, scale, col3, sky3, winscale, fall, eye, floor,
                         surflum, winreach]):
    con(src, "", c, n)

MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log_warning("P20UWPP done, %d failures %s" % (len([l for l in log if l.startswith("FAILED")]), " | ".join(log)))
