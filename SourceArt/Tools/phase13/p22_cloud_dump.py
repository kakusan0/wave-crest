import unreal
MEL = unreal.MaterialEditingLibrary
out = []
mi = unreal.load_asset("/Game/CruiseShip/Materials/MI_Clouds")
p = mi.get_editor_property("parent")
out.append("MI_Clouds parent %s" % p.get_path_name())
while isinstance(p, unreal.MaterialInstance):
    p = p.get_editor_property("parent"); out.append("  -> %s" % p.get_path_name())
for fn, getter in (("scalar", MEL.get_scalar_parameter_names), ("vector", MEL.get_vector_parameter_names), ("texture", MEL.get_texture_parameter_names)):
    names = [str(n) for n in getter(p)]
    out.append("%s: %s" % (fn, names))
    for n in names:
        try:
            if fn == "scalar": out.append("   %s = %s" % (n, MEL.get_material_instance_scalar_parameter_value(mi, n)))
            elif fn == "vector": out.append("   %s = %s" % (n, MEL.get_material_instance_vector_parameter_value(mi, n)))
            else:
                t = MEL.get_material_instance_texture_parameter_value(mi, n); out.append("   %s = %s" % (n, t.get_path_name() if t else None))
        except Exception as e:
            out.append("   %s ? %s" % (n, e))
open("C:/UnrealProjects/MyProject/Saved/p22_cloud.log", "w").write("\n".join(out))
