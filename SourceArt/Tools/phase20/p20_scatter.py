"""Phase 20 film look: light passing through spray and smoke (commandlet, editor closed).

A lit translucent sprite is dark on the side away from the sun, so a water column or a white smoke trail filmed
toward the sun reads grey, and BaseColor cannot go above 1. Real spray and thin smoke glow when backlit because
light scatters through them. This adds
    Emissive = BaseColor * SunIlluminance(at the pixel) * ScatterFill
to M_SprayParticle and M_SmokeParticle. The sun's illuminance comes from the sky atmosphere (light 0), so the fill
follows the time of day, and a sun-height factor (0 below the horizon, 1 from ~6 degrees up) turns it off at night. Re-runnable: the old fill nodes are removed first.

UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_scatter.py -unattended -nosplash -nop4
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
MATS = {
    "/Game/CruiseShip/FX/M_SprayParticle": 0.10,
    "/Game/CruiseShip/FX/M_SmokeParticle": 0.06,
}
log = []


paths = dict(MATS)
for path, fill in paths.items():
    m = unreal.load_asset(path)
    if not m:
        log.append("MISSING " + path)
        continue
    base = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)
    if not base:
        log.append("no base colour " + path)
        continue
    # drop an older fill (re-run)
    old = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if old:
        MEL.delete_material_expression(m, old)
    x, y = base.get_editor_property("material_expression_editor_x"), base.get_editor_property("material_expression_editor_y")
    sun = MEL.create_material_expression(m, unreal.MaterialExpressionSkyAtmosphereLightIlluminance, x, y + 500)
    sun.set_editor_property("light_index", 0)
    par = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y + 650)
    par.set_editor_property("parameter_name", "ScatterFill")
    par.set_editor_property("default_value", fill)
    # fade with the sun's height: 0 once it is below the horizon, full from about 6 degrees up (night uses the moon only)
    sdir = MEL.create_material_expression(m, unreal.MaterialExpressionSkyAtmosphereLightDirection, x, y + 800)
    sdir.set_editor_property("light_index", 0)
    sz = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, x + 150, y + 800)
    for c, v in (("r", False), ("g", False), ("b", True), ("a", False)):
        sz.set_editor_property(c, v)
    MEL.connect_material_expressions(sdir, "", sz, "")
    up = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, x + 250, y + 800)
    up.set_editor_property("const_b", 10.0)
    MEL.connect_material_expressions(sz, "", up, "A")
    sat = MEL.create_material_expression(m, unreal.MaterialExpressionSaturate, x + 350, y + 800)
    MEL.connect_material_expressions(up, "", sat, "")
    k = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, x + 200, y + 650)
    MEL.connect_material_expressions(par, "", k, "A"); MEL.connect_material_expressions(sat, "", k, "B")
    m1 = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, x + 250, y + 500)
    ok = MEL.connect_material_expressions(sun, "", m1, "A") and MEL.connect_material_expressions(k, "", m1, "B")
    m2 = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, x + 450, y + 450)
    ok = ok and MEL.connect_material_expressions(base, "", m2, "A") and MEL.connect_material_expressions(m1, "", m2, "B")
    ok = ok and MEL.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    log.append("%s fill %.2f %s" % (path, fill, "ok" if ok else "CONNECT FAILED"))

unreal.log_warning("P20SCATTER " + " | ".join(log))
