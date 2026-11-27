"""Import the world map (SourceArt/Data/World/T_WorldMap.png) into /Game/CruiseShip/World (commandlet, editor closed)."""
import unreal
t = unreal.AssetImportTask()
t.set_editor_property("filename", "C:/UnrealProjects/MyProject/SourceArt/Data/World/T_WorldMap.png")
t.set_editor_property("destination_path", "/Game/CruiseShip/World")
t.set_editor_property("replace_existing", True)
t.set_editor_property("automated", True)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
tex = unreal.load_asset("/Game/CruiseShip/World/T_WorldMap")
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
tex.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(tex)
open("C:/UnrealProjects/MyProject/Saved/p16c.log", "w").write("ok %s" % tex.get_path_name())
