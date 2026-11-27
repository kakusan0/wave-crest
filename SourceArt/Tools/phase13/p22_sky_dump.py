import unreal
EAS = unreal.EditorLevelLibrary
unreal.EditorLoadingAndSavingUtils.load_map("/Game/CruiseShip/Maps/L_Harbor")
out = []
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    c = a.get_class().get_name()
    if any(k in c for k in ("Cloud", "Sky", "Fog", "Light", "Weather", "PostProcess", "Exponential")):
        line = "%s : %s" % (a.get_name(), c)
        if c == "VolumetricCloud":
            comp = a.get_component_by_class(unreal.VolumetricCloudComponent)
            mat = comp.get_editor_property("material")
            line += " mat=%s layer_bottom=%s height=%s" % (mat.get_path_name() if mat else None, comp.get_editor_property("layer_bottom_altitude"), comp.get_editor_property("layer_height"))
        out.append(line)
open("C:/UnrealProjects/MyProject/Saved/p22_sky.log", "w").write("\n".join(out))
