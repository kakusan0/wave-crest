import unreal
MEL = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/CruiseShip/Materials/Water/M_WaterWhitecap")
out = []
def pins(n):
    names = MEL.get_material_expression_input_names(n)
    ins = MEL.get_inputs_for_material_expression(m, n)
    res = []
    for i, nm in enumerate(names):
        e = ins[i] if i < len(ins) else None
        o = ""
        try:
            o = MEL.get_input_node_output_name_for_material_expression(n, e) if e else ""
        except Exception:
            pass
        res.append("%s <- %s%s" % (nm, (e.get_name() + ":" + type(e).__name__.replace("MaterialExpression", "")) if e else "-", (" ." + o) if o else ""))
    return res
mk = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
out.append("== Make: ")
out += ["  " + s for s in pins(mk)]
seen = set()
def walk(n, d):
    if not n or n.get_name() in seen or d > 6:
        return
    seen.add(n.get_name())
    out.append("== %s %s" % (n.get_name(), ("fn=" + n.get_editor_property("material_function").get_name()) if isinstance(n, unreal.MaterialExpressionMaterialFunctionCall) else ""))
    out.extend("  " + s for s in pins(n))
    for e in MEL.get_inputs_for_material_expression(m, n):
        walk(e, d + 1)
walk(mk, 0)
open("C:/UnrealProjects/MyProject/Saved/p20_dump2.log", "w", encoding="utf-8").write("\n".join(out))
