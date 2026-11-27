"""Put the engine cloud material back on MI_Clouds and the original layer (5 km, 10 km) - M_CloudsWeather crashed the game."""
import unreal
mi = unreal.load_asset("/Game/CruiseShip/Materials/MI_Clouds")
mi.set_editor_property("parent", unreal.load_asset("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud"))
unreal.MaterialEditingLibrary.update_material_instance(mi)
unreal.EditorAssetLibrary.save_loaded_asset(mi)
unreal.EditorLoadingAndSavingUtils.load_map("/Game/CruiseShip/Maps/L_Harbor")
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    if a.get_class().get_name() == "VolumetricCloud":
        c = a.get_component_by_class(unreal.VolumetricCloudComponent)
        c.set_editor_property("layer_bottom_altitude", 5.0)
        c.set_editor_property("layer_height", 10.0)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
open("C:/UnrealProjects/MyProject/Saved/p22_revert.log", "w").write("reverted")
