"""Import SM_CruiseShip_Detail (Nanite, no collision) with the exterior's materials by slot name."""
import unreal
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
log = []
ext = unreal.load_asset("/Game/CruiseShip/Meshes/SM_CruiseShip_Exterior")
slots = {str(s.get_editor_property("material_slot_name")): s.get_editor_property("material_interface") for s in ext.get_editor_property("static_materials")}
log.append("exterior slots: %s" % ", ".join("%s=%s" % (k, v.get_name() if v else None) for k, v in slots.items()))
log.append("exterior nanite: %s" % ext.get_editor_property("nanite_settings").get_editor_property("enabled"))
t = unreal.AssetImportTask()
t.filename = "C:/UnrealProjects/MyProject/SourceArt/SM_CruiseShip_Detail.fbx"
t.destination_path = "/Game/CruiseShip/Meshes"
t.destination_name = "SM_CruiseShip_Detail"
t.replace_existing = True
t.automated = True
o = unreal.FbxImportUI()
o.import_materials = False
o.import_textures = False
o.static_mesh_import_data.combine_meshes = True
o.static_mesh_import_data.auto_generate_collision = False
t.options = o
AT.import_asset_tasks([t])
m = unreal.load_asset("/Game/CruiseShip/Meshes/SM_CruiseShip_Detail")
fixed = []
for s in m.get_editor_property("static_materials"):
    n = str(s.get_editor_property("material_slot_name"))
    mi = slots.get(n)
    if mi:
        s.set_editor_property("material_interface", mi)
    else:
        log.append("no material for slot %s" % n)
    fixed.append(s)
m.set_editor_property("static_materials", fixed)
ns = m.get_editor_property("nanite_settings")
ns.set_editor_property("enabled", False)
m.set_editor_property("nanite_settings", ns)
bs = m.get_editor_property("body_setup")
if bs:
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
EAL.save_loaded_asset(m)
log.append("imported; slots %s" % [str(s.get_editor_property("material_slot_name")) for s in m.get_editor_property("static_materials")])
open("C:/UnrealProjects/MyProject/Saved/p21.log", "w", encoding="utf-8").write("\n".join(log))
