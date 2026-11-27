import unreal
MEL = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/CruiseShip/Materials/Water/M_WaterWhitecap")
nodes = {}
def walk(n):
    if not n or n.get_name() in nodes: return
    nodes[n.get_name()] = n
    for e in MEL.get_inputs_for_material_expression(m, n): walk(e)
walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
fixed = 0
for n in list(nodes.values()):
    if isinstance(n, unreal.MaterialExpressionComponentMask) and n.get_editor_property("a") and not n.get_editor_property("r"):
        src = MEL.get_inputs_for_material_expression(m, n)[0]
        if isinstance(src, unreal.MaterialExpressionTextureSample):
            MEL.connect_material_expressions(src, "RGBA", n, "")
            fixed += 1
MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
open("C:/UnrealProjects/MyProject/Saved/p20_fix.log", "w").write("fixed %d" % fixed)
