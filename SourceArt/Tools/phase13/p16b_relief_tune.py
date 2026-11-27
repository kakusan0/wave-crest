"""Tone down relief on wood and metal trims (run like p16_interior_import.py, editor closed)."""
import unreal
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
R = "/Game/CruiseShip/Interior"
STRENGTH = {"Wood": 0.3, "Plaster": 0.5}
parent = unreal.load_asset(R + "/Materials/M_Interior")
out = []
for a in EAL.list_assets(R + "/Themes", recursive=True):
    mi = unreal.load_asset(a)
    if not isinstance(mi, unreal.MaterialInstanceConstant) or mi.get_editor_property("parent") != parent:
        continue
    tx = MEL.get_material_instance_texture_parameter_value(mi, "Tex")
    pat = tx.get_name().replace("T_Int_", "") if tx else ""
    metal = MEL.get_material_instance_scalar_parameter_value(mi, "Metallic")
    s = None
    if metal > 0.05:
        s = 0.0
    elif pat in STRENGTH:
        s = STRENGTH[pat]
    if s is None:
        continue
    MEL.set_material_instance_scalar_parameter_value(mi, "NormalStrength", s)
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    out.append("%s %s metal=%.2f -> %.2f" % (mi.get_name(), pat, metal, s))
open("C:/UnrealProjects/MyProject/Saved/p16b.log", "w", encoding="utf-8").write("\n".join(out))
