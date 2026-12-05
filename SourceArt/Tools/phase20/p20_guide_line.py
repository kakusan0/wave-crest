"""Phase 20: material of the weapon / target guide line (commandlet, editor closed).

/Game/CruiseShip/FX/M_GuideLine  unlit translucent, Emissive = Color * Brightness / EyeAdaptation, so the line keeps the
same brightness on screen by day and by night. Opacity = Color.A. Drawn on stretched /Engine/BasicShapes/Cylinder
segments by ASubmarinePawn::UpdateGuideLine.

UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_guide_line.py -unattended -nosplash -nop4
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/CruiseShip/FX/M_GuideLine"
fails = []

m = unreal.load_asset(PATH) if EAL.does_asset_exist(PATH) else AT.create_asset(
    "M_GuideLine", "/Game/CruiseShip/FX", unreal.Material, unreal.MaterialFactoryNew())
MEL.delete_all_material_expressions(m)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)   # drawn after the underwater fog


def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, x, y)
    for k, v in p.items():
        e.set_editor_property(k, v)
    return e


def con(a, ao, b, bi):
    if not MEL.connect_material_expressions(a, ao, b, bi):
        fails.append("%s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))


col = node(unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name="Color", default_value=unreal.LinearColor(1.0, 0.7, 0.2, 0.8))
rgb = node(unreal.MaterialExpressionComponentMask, -650, 0, r=True, g=True, b=True)
con(col, "", rgb, "")
alpha = col   # the vector parameter's own "A" pin (its default pin is RGB only)
bright = node(unreal.MaterialExpressionScalarParameter, -900, 250, parameter_name="Brightness", default_value=1.2)
eye = node(unreal.MaterialExpressionEyeAdaptation, -900, 350)
emax = node(unreal.MaterialExpressionMax, -700, 350)
emax.set_editor_property("const_b", 1e-6)
con(eye, "", emax, "A")
m1 = node(unreal.MaterialExpressionMultiply, -450, 0)
con(rgb, "", m1, "A"); con(bright, "", m1, "B")
d = node(unreal.MaterialExpressionDivide, -250, 0)   # the engine multiplies emissive by the exposure: divide it out
con(m1, "", d, "A"); con(emax, "", d, "B")
MEL.connect_material_property(d, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(col, "A", unreal.MaterialProperty.MP_OPACITY)
MEL.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log_warning("P20GUIDE done, %d failures %s" % (len(fails), " | ".join(fails)))
