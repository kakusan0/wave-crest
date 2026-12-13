"""Phase 22a: import the F-35B / stores / drone / assault ship meshes (SourceArt/Jet/*.fbx) and give each material slot its
instance MI_<slot> (p22_slots.py). Run after p22_materials.py (the first time), with the editor closed:
  UnrealEditor-Cmd.exe <project>/WaveCrest.uproject -run=pythonscript -script=<project>/SourceArt/Tools/phase22/p22_import_jet.py -unattended -nosplash -nop4
Only some meshes: set the environment variable P22_ONLY=Body,StabL,SM_AssaultShip (a name matches SM_F35B_<name> or the
full asset name).
"""
import os, sys
import unreal

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.path.join(os.getcwd(), "SourceArt", "Tools", "phase22")
sys.path.insert(0, HERE)
from p22_slots import DST, ROOT, mi_name

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
from p22_slots import SRC_MESH, fallback_mi


def say(*a):
    unreal.log_warning("P22 " + " ".join(str(x) for x in a))


ONLY = [s.strip() for s in os.environ.get("P22_ONLY", "").split(",") if s.strip()]


def wanted(name):
    return not ONLY or any(name == o or name == "SM_F35B_" + o for o in ONLY)


def load_mi(slot):
    for n in (mi_name(slot), fallback_mi(slot)):
        a = unreal.load_asset("%s/%s" % (DST, n))
        if a:
            if n != mi_name(slot):
                say("no", mi_name(slot), "yet; using", n)
            return a
    return None


def import_mesh(fname):
    name = os.path.splitext(fname)[0]
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_materials = False
    o.import_textures = False
    o.import_as_skeletal = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = False
    o.static_mesh_import_data.generate_lightmap_u_vs = False
    t = unreal.AssetImportTask()
    t.filename = SRC_MESH + fname
    t.destination_path = DST
    t.destination_name = name
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.options = o
    AT.import_asset_tasks([t])
    sm = unreal.load_asset("%s/%s" % (DST, name))
    if not sm:
        say("FAILED", name)
        return
    for i, slot in enumerate(sm.static_materials):
        inst = load_mi(str(slot.material_slot_name))
        if inst:
            sm.set_material(i, inst)
        else:
            say("no MI for slot", slot.material_slot_name, "in", name)
    # These opaque parts overlap many virtual shadow map pages in cockpit view.
    if name in {"SM_F35B_Body", "SM_F35B_Cockpit", "SM_F35B_FanDoor", "SM_F35B_StovlWells"}:
        settings = sm.get_editor_property("nanite_settings")
        settings.set_editor_property("enabled", True)
        sm.set_editor_property("nanite_settings", settings)
    EAL.save_loaded_asset(sm)


n = 0
for f in sorted(os.listdir(SRC_MESH)):
    if f.endswith(".fbx") and wanted(os.path.splitext(f)[0]):
        import_mesh(f)
        n += 1
say("P22 import done:", n, "meshes", ("(only %s)" % ",".join(ONLY)) if ONLY else "")
