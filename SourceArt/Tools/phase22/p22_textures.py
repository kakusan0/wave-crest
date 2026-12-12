"""Phase 22a': import the F-35B / assault ship textures (SourceArt/Textures/Jet/*.png from build_jet_textures.py).

Run with the editor closed: UnrealEditor-Cmd.exe <project>/WaveCrest.uproject -run=pythonscript -script=<project>/SourceArt/Tools/phase22/p22_textures.py -unattended -nosplash -nop4
"""
import os, sys
import unreal

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else os.path.join(os.getcwd(), "SourceArt", "Tools", "phase22")
sys.path.insert(0, HERE)
from p22_slots import DST, ROOT, mi_name

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
from p22_slots import SRC_TEX, TEXTURES


def say(*a):
    unreal.log_warning("P22 " + " ".join(str(x) for x in a))


def import_tex(name, kind):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", SRC_TEX + name + ".png")
    t.set_editor_property("destination_path", DST)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    AT.import_asset_tasks([t])
    tex = unreal.load_asset("%s/%s" % (DST, name))
    if kind == "n":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif kind == "m":
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    else:
        tex.set_editor_property("srgb", True)
    EAL.save_loaded_asset(tex)
    return tex


for n, k in TEXTURES:
    import_tex(n, k)
say("textures imported:", len(TEXTURES))
