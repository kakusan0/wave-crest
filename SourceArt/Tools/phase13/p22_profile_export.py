import unreal
out = []
for n in ("T_Profile_08", "T_CloudPattern", "T_CloudMask", "CloudGradientTexture"):
    t = unreal.load_asset("/Engine/EngineSky/VolumetricClouds/" + n)
    out.append("%s %s %dx%d srgb=%s comp=%s" % (n, type(t).__name__, t.blueprint_get_size_x(), t.blueprint_get_size_y(), t.get_editor_property("srgb"), t.get_editor_property("compression_settings")))
    task = unreal.AssetExportTask()
    task.object = t
    task.filename = "C:/UnrealProjects/MyProject/Saved/cloudtex_%s.exr" % n
    task.automated = True
    task.replace_identical = True
    task.prompt = False
    out.append("  export %s" % unreal.Exporter.run_asset_export_task(task))
open("C:/UnrealProjects/MyProject/Saved/p22_prof.log", "w").write("\n".join(out))
