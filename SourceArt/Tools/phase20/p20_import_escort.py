"""Phase 20i: import the fictional escort destroyer SM_Sub_Escort and assign its materials.

Run with the editor closed (after build_escort_ship.py):
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_import_escort.py -unattended -nosplash -nop4
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
DST = "/Game/CruiseShip/Meshes/Submarine"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Submarine/SM_Sub_Escort.fbx"
TEX = "/Game/CruiseShip/Interior/Materials/Textures/T_Int_%s"


def mi(name, src, a, b, tex=None, scalars=None):
    path = "%s/%s" % (DST, name)
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset("/Game/CruiseShip/Interior/Themes/Luxury/%s" % src, path)
    m = unreal.load_asset(path)
    MEL.set_material_instance_vector_parameter_value(m, "ColorA", unreal.LinearColor(*a, 1.0))
    MEL.set_material_instance_vector_parameter_value(m, "ColorB", unreal.LinearColor(*b, 1.0))
    if tex:
        MEL.set_material_instance_texture_parameter_value(m, "Tex", unreal.load_asset(TEX % tex))
        MEL.set_material_instance_texture_parameter_value(m, "NormalTex", unreal.load_asset((TEX % tex) + "_N"))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(m, k, v)
    MEL.update_material_instance(m)
    EAL.save_loaded_asset(m)
    return m


def main():
    mats = {
        "Escort_Hull": mi("MI_Escort_Hull", "MI_Luxury_Stone", (0.24, 0.27, 0.30), (0.29, 0.32, 0.35), "Plaster",
                          {"Roughness": 0.58, "Metallic": 0.15, "NormalStrength": 0.18}),
        "Escort_Deck": mi("MI_Escort_Deck", "MI_Luxury_Stone", (0.11, 0.12, 0.14), (0.15, 0.16, 0.18), "Plaster",
                          {"Roughness": 0.72, "Metallic": 0.08, "NormalStrength": 0.25}),
        "Escort_Dark": mi("MI_Escort_Dark", "MI_Luxury_Stone", (0.05, 0.06, 0.07), (0.08, 0.09, 0.10), "Plaster",
                          {"Roughness": 0.45, "Metallic": 0.35, "NormalStrength": 0.15}),
        "Escort_Glass": mi("MI_Escort_Glass", "MI_Luxury_Trim", (0.03, 0.05, 0.08), (0.06, 0.10, 0.14), None,
                           {"Roughness": 0.08, "Metallic": 0.65}),
        "Escort_Boot": mi("MI_Escort_Boot", "MI_Luxury_Stone", (0.16, 0.04, 0.04), (0.22, 0.06, 0.06), "Plaster",
                          {"Roughness": 0.62, "Metallic": 0.05, "NormalStrength": 0.2}),
    }
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_materials = False
    o.import_textures = False
    o.import_as_skeletal = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = True
    t = unreal.AssetImportTask()
    t.filename = SRC
    t.destination_path = DST
    t.destination_name = "SM_Sub_Escort"
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.options = o
    AT.import_asset_tasks([t])

    sm = unreal.load_asset("%s/SM_Sub_Escort" % DST)
    if sm:
        for i, slot in enumerate(sm.static_materials):
            nm = str(slot.material_slot_name)
            if nm in mats:
                sm.set_material(i, mats[nm])
        EAL.save_loaded_asset(sm)
        unreal.log_warning("P20i imported SM_Sub_Escort successfully")


main()
