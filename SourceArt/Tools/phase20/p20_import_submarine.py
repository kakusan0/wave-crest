"""Phase 20a: import the fictional submarine SSN-01 "Abyss" and make its materials.

Run with the editor closed (after `blender -b --factory-startup --python SourceArt/Tools/build_submarine.py -- meshes`):
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_import_submarine.py -unattended -nosplash -nop4

Meshes and material instances go to /Game/CruiseShip/Meshes/Submarine (cooked with /Game/CruiseShip/Meshes).
The materials are instances of the interior master M_Interior (two colours, a pattern, normal, roughness, emissive):
the hull uses the tile pattern at a small scale for the anechoic tiles.
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
DST = "/Game/CruiseShip/Meshes/Submarine"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Submarine/"
TEX = "/Game/CruiseShip/Interior/Materials/Textures/T_Int_%s"
MESHES = ["SM_Sub_Hull", "SM_Sub_SailPlanes", "SM_Sub_Fin", "SM_Sub_PumpJet", "SM_Sub_Rotor", "SM_Sub_TubeDoor",
          "SM_Sub_VLSHatch", "SM_Sub_Torpedo", "SM_Sub_Missile", "SM_Sub_TargetShip", "SM_Sub_Decoy", "SM_Sub_Mine"]


def say(*a):
    unreal.log_warning("P20 " + " ".join(str(x) for x in a))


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
        # anechoic tiles: almost black, very rough; the two colours stay close (a strong contrast reads as a
        # checkerboard from the sail top), the tile seams come from the normal map
        "Sub_Hull": mi("MI_Sub_Hull", "MI_Luxury_Stone", (0.014, 0.015, 0.017), (0.017, 0.018, 0.021), "Tile",
                       {"Roughness": 0.92, "Metallic": 0.0, "NormalStrength": 0.45, "Tiling": 2.0, "CavityAO": 0.3}),
        "Sub_HullLow": mi("MI_Sub_HullLow", "MI_Luxury_Stone", (0.036, 0.033, 0.033), (0.042, 0.039, 0.039), "Tile",
                          {"Roughness": 0.9, "Metallic": 0.0, "NormalStrength": 0.35, "Tiling": 2.0}),
        "Sub_Sonar": mi("MI_Sub_Sonar", "MI_Luxury_Stone", (0.03, 0.045, 0.045), (0.05, 0.07, 0.07), "Plaster",
                        {"Roughness": 0.6, "Metallic": 0.0, "NormalStrength": 0.2}),
        "Sub_Metal": mi("MI_Sub_Metal", "MI_Luxury_Trim", (0.18, 0.17, 0.16), (0.32, 0.3, 0.28), None,
                        {"Roughness": 0.35, "Metallic": 1.0}),
        "Sub_Glass": mi("MI_Sub_Glass", "MI_Luxury_Trim", (0.05, 0.08, 0.1), (0.08, 0.12, 0.15), None,
                        {"Roughness": 0.05, "Metallic": 0.6}),
        "Sub_Light": mi("MI_Sub_Light", "MI_Luxury_Light", (1.0, 0.85, 0.6), (1.0, 0.85, 0.6), None, {"Emissive": 20.0}),
        "Sub_Weapon": mi("MI_Sub_Weapon", "MI_Luxury_Stone", (0.22, 0.24, 0.2), (0.3, 0.32, 0.28), "Plaster",
                         {"Roughness": 0.55, "Metallic": 0.2, "NormalStrength": 0.2}),
        "Sub_Target": mi("MI_Sub_Target", "MI_Luxury_Stone", (0.55, 0.12, 0.02), (0.75, 0.2, 0.04), "Plaster",
                         {"Roughness": 0.6, "Metallic": 0.0, "NormalStrength": 0.2}),
        "Sub_Mark": mi("MI_Sub_Mark", "MI_Luxury_Stone", (0.7, 0.7, 0.66), (0.8, 0.8, 0.76), "Plaster",
                       {"Roughness": 0.5, "Metallic": 0.0, "NormalStrength": 0.1}),
    }
    # the film-look hull master (p20_look_materials.py) replaces the interior-based hull instances when it exists
    for slot, name in (("Sub_Hull", "MI_SubHull_Top"), ("Sub_HullLow", "MI_SubHull_Low")):
        if EAL.does_asset_exist("%s/%s" % (DST, name)):
            mats[slot] = unreal.load_asset("%s/%s" % (DST, name))
    tasks = []
    for n in MESHES:
        o = unreal.FbxImportUI()
        o.import_mesh = True
        o.import_materials = False
        o.import_textures = False
        o.import_as_skeletal = False
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        o.static_mesh_import_data.combine_meshes = True
        o.static_mesh_import_data.auto_generate_collision = n in ("SM_Sub_Hull", "SM_Sub_TargetShip")
        t = unreal.AssetImportTask()
        t.filename = SRC + n + ".fbx"
        t.destination_path = DST
        t.destination_name = n
        t.replace_existing = True
        t.replace_existing_settings = False
        t.automated = True
        t.save = False
        t.options = o
        tasks.append(t)
    AT.import_asset_tasks(tasks)
    for n in MESHES:
        sm = unreal.load_asset("%s/%s" % (DST, n))
        if not sm:
            raise RuntimeError("import failed: " + n)
        for i, s in enumerate(sm.get_editor_property("static_materials")):
            k = str(s.material_slot_name)
            if k in mats:
                sm.set_material(i, mats[k])
        EAL.save_loaded_asset(sm)
        bb = sm.get_bounding_box()
        say("mesh", n, "size cm", round(bb.max.x - bb.min.x), round(bb.max.y - bb.min.y), round(bb.max.z - bb.min.z))
    say("done")


main()
