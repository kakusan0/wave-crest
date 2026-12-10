"""Phase 19c: import the casino's people (SourceArt/CasinoNpc, made by build_casino_npc.py) into /Game/CruiseShip/Interior/Casino/Npc.
One skeleton (from SK_Npc_DealerM), six skeletal meshes, twelve motions, and M_NpcColor (one colour parameter; the game
makes a dynamic instance per slot and person). Run with the editor closed:
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase19/p19_import_npc.py -unattended -nosplash -nop4
"""
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "..", "CasinoNpc")).replace("\\", "/") + "/"
DST = "/Game/CruiseShip/Interior/Casino/Npc"
PEOPLE = ["SK_Npc_DealerM", "SK_Npc_DealerF", "SK_Npc_SuitM", "SK_Npc_ResortM", "SK_Npc_DressF", "SK_Npc_ResortF"]
MOTIONS = ["StandIdle", "Walk", "SitStool", "SitStoolPlay", "SitChair", "SitChairCheer", "SitChairSad", "StandDrink",
           "DealerIdle", "DealerDeal", "DealerSpin", "Bow"]
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def say(*a):
    unreal.log_warning("P19N " + " ".join(str(x) for x in a))


def task(fn, name, opts):
    t = unreal.AssetImportTask()
    t.filename = SRC + fn
    t.destination_path = DST
    t.destination_name = name
    t.replace_existing = True
    t.replace_existing_settings = True
    t.automated = True
    t.save = True
    t.options = opts
    return t


def mesh_opts(skeleton):
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = True
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    o.import_materials = False
    o.import_textures = False
    o.import_animations = False
    o.create_physics_asset = False
    if skeleton:
        o.skeleton = skeleton
    o.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
    o.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
    return o


def anim_opts(skeleton):
    o = unreal.FbxImportUI()
    o.import_mesh = False
    o.import_as_skeletal = True
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    o.import_animations = True
    o.import_materials = False
    o.import_textures = False
    o.skeleton = skeleton
    o.anim_sequence_import_data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    o.anim_sequence_import_data.set_editor_property("remove_redundant_keys", False)
    return o


def color_material():
    path = DST + "/M_NpcColor"
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    m = AT.create_asset("M_NpcColor", DST, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    col = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -400, 0)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.6, 0.6, 0.6, 1))
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 200)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.7)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


def main():
    mat = color_material()
    AT.import_asset_tasks([task(PEOPLE[0] + ".fbx", PEOPLE[0], mesh_opts(None))])
    first = unreal.load_asset(DST + "/" + PEOPLE[0])
    if not first:
        raise RuntimeError("import failed: " + PEOPLE[0])
    skel = first.get_editor_property("skeleton")
    say("skeleton", skel.get_path_name())
    AT.import_asset_tasks([task(n + ".fbx", n, mesh_opts(skel)) for n in PEOPLE[1:]])
    AT.import_asset_tasks([task("A_Npc_%s.fbx" % n, "A_Npc_" + n, anim_opts(skel)) for n in MOTIONS])
    for n in PEOPLE:
        sk = unreal.load_asset(DST + "/" + n)
        mats = []
        for m in sk.get_editor_property("materials"):   # the array holds copies: build a new one
            mats.append(unreal.SkeletalMaterial(material_interface=mat, material_slot_name=m.get_editor_property("material_slot_name")))
        sk.set_editor_property("materials", mats)
        b = sk.get_bounds()
        say("mesh", n, [str(m.get_editor_property("material_slot_name")) for m in mats], "bounds", b.origin, b.box_extent)
        EAL.save_loaded_asset(sk)
    for n in MOTIONS:
        a = unreal.load_asset(DST + "/A_Npc_" + n)
        say("anim", n, a.get_editor_property("sequence_length") if a else "MISSING")
    say("done")


main()
