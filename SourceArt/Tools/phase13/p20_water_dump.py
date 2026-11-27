import unreal
MEL = unreal.MaterialEditingLibrary
out = []
for path in ("/Game/CruiseShip/Materials/Water/M_WaterWhitecap", "/Game/CruiseShip/Materials/Water/MI_WaterOceanBase", "/Game/CruiseShip/Materials/MI_Water_Ocean"):
    m = unreal.load_asset(path)
    out.append("== %s %s" % (path, type(m).__name__))
    if isinstance(m, unreal.Material):
        out.append("use_material_attributes %s" % m.get_editor_property("use_material_attributes"))
        for prop in ("MP_MATERIAL_ATTRIBUTES", "MP_WORLD_POSITION_OFFSET", "MP_NORMAL", "MP_BASE_COLOR", "MP_OPACITY", "MP_ROUGHNESS"):
            try:
                n = MEL.get_material_property_input_node(m, getattr(unreal.MaterialProperty, prop))
                out.append("%s <- %s" % (prop, n.get_name() + ":" + type(n).__name__ if n else None))
            except Exception as e:
                out.append("%s err %s" % (prop, e))
        root = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
        def walk(n, d, seen):
            if not n or d > 3 or n.get_name() in seen: return
            seen.add(n.get_name())
            extra = ""
            if isinstance(n, unreal.MaterialExpressionMaterialFunctionCall):
                f = n.get_editor_property("material_function")
                extra = " fn=" + (f.get_path_name() if f else "None")
            out.append("  " * d + n.get_name() + ":" + type(n).__name__ + extra)
            for i in MEL.get_inputs_for_material_expression(m, n):
                walk(i, d + 1, seen)
        walk(root, 1, set())
    else:
        out.append("parent %s" % m.get_editor_property("parent").get_path_name())
open("C:/UnrealProjects/MyProject/Saved/p20_dump.log", "w", encoding="utf-8").write("\n".join(out))
