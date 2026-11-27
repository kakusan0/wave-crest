"""Dump M_WaterWhitecap: lerps fed by the foam total, and what feeds that total (to find where to add the wake trail)."""
import unreal
MEL = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/CruiseShip/Materials/Water/M_WaterWhitecap")
nodes = {}
def walk(n):
    if not n or n.get_name() in nodes: return
    nodes[n.get_name()] = n
    for e in MEL.get_inputs_for_material_expression(m, n): walk(e)
walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
out = ["nodes=%d" % len(nodes)]
def nm(e): return e.get_name() if e else "-"
for k, n in sorted(nodes.items()):
    if k.startswith("MaterialExpressionLinearInterpolate"):
        ins = MEL.get_inputs_for_material_expression(m, n)
        out.append("%s <- %s" % (k, [nm(i) for i in ins]))
for k, n in sorted(nodes.items()):
    if k.startswith("MaterialExpressionSaturate") or k.startswith("MaterialExpressionAdd"):
        ins = MEL.get_inputs_for_material_expression(m, n)
        out.append("%s <- %s" % (k, [nm(i) for i in ins]))
for k, n in nodes.items():
    if isinstance(n, unreal.MaterialExpressionScalarParameter) and "Wake" in str(n.get_editor_property("parameter_name")):
        out.append("param %s %s" % (k, n.get_editor_property("parameter_name")))
open("C:/UnrealProjects/MyProject/Saved/p23_dump.log", "w").write("\n".join(out))
