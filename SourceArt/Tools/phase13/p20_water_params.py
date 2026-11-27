import unreal
MEL = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/CruiseShip/Materials/Water/M_WaterWhitecap")
nodes = {}
def walk(n):
    if not n or n.get_name() in nodes: return
    nodes[n.get_name()] = n
    for e in MEL.get_inputs_for_material_expression(m, n): walk(e)
walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
for n in nodes.values():
    if isinstance(n, unreal.MaterialExpressionScalarParameter) and str(n.get_editor_property("parameter_name")) == "FFT Foam":
        n.set_editor_property("default_value", 0.6)
MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
