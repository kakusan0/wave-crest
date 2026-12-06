"""
Phase 21: the submarine's outline in the dark sea (user: "deep down the hull's position cannot be made out: colour it
along its lines").

/Game/CruiseShip/FX/M_PP_SubOutline  post-process material, after tonemapping (so the underwater pass, which dims every
light with depth, does not put it out). The boat's meshes draw into custom depth (SubmarinePawn); where the custom
depth changes from "boat" to "nothing", or jumps between parts of the boat (sail, rudders), a line is drawn in
LineColor. Strength (0..1) is set by the C++ (deeper and darker = stronger; CVar Sub.Outline, N hides it).

UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=SourceArt/Tools/phase21/p21_sub_outline.py -unattended -nosplash -nop4
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/CruiseShip/FX/M_PP_SubOutline"
log = []

m = unreal.load_asset(PATH) if EAL.does_asset_exist(PATH) else AT.create_asset(
    "M_PP_SubOutline", "/Game/CruiseShip/FX", unreal.Material, unreal.MaterialFactoryNew())
MEL.delete_all_material_expressions(m)
m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)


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


HLSL = r"""
// custom depth (13): the boat's meshes only; elsewhere it is far away
float2 uv = GetDefaultSceneTextureUV(Parameters, 13);
float2 t = View.BufferSizeAndInvSize.zw * Width;
float c = CD;
bool inC = c < 1000000.0;
float edge = 0.0;
for (int i = 0; i < 8; i++)
{
    float a = i * 0.7853982;
    float n = SceneTextureLookup(uv + float2(cos(a), sin(a)) * t, 13, false).r;
    bool inN = n < 1000000.0;
    if (inN != inC)
    {
        edge = 1.0;                                   // the outline of the boat
    }
    else if (inC && abs(n - c) > c * 0.03 + 30.0)
    {
        edge = max(edge, 0.55);                       // a step between parts (the sail, the planes, the rudders)
    }
}
// a faint tint over the whole hull too, so its shape reads between the lines
float fill = inC ? 0.12 : 0.0;
float k = saturate(max(edge, fill) * Strength);
return lerp(Scene, LineCol, k);
"""

scene = node(unreal.MaterialExpressionSceneTexture, -1400, 0)
scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
srgb = mask(scene, -1150, 0, r=True, g=True, b=True, so="Color")
cdt = node(unreal.MaterialExpressionSceneTexture, -1400, 200)
cdt.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_CUSTOM_DEPTH)
cd = mask(cdt, -1150, 200, r=True, so="Color")
width = node(unreal.MaterialExpressionScalarParameter, -1400, 400, parameter_name="Width", default_value=2.0)
strength = node(unreal.MaterialExpressionScalarParameter, -1400, 500, parameter_name="Strength", default_value=0.0)
col = node(unreal.MaterialExpressionVectorParameter, -1400, 600, parameter_name="LineColor",
           default_value=unreal.LinearColor(0.25, 0.85, 1.0, 1.0))
col3 = mask(col, -1150, 600, r=True, g=True, b=True)

c = node(unreal.MaterialExpressionCustom, -800, 200)
c.set_editor_property("code", HLSL)
c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
c.set_editor_property("description", "SubOutline")
names = ["Scene", "CD", "Width", "Strength", "LineCol"]
inputs = []
for n in names:
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", n)
    inputs.append(ci)
c.set_editor_property("inputs", inputs)
for n, src in zip(names, [srgb, cd, width, strength, col3]):
    con(src, "", c, n)

MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log_warning("P21OUTLINE done, %d failures %s" % (len([l for l in log if l.startswith("FAILED")]), " | ".join(log)))
