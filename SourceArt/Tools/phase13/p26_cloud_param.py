"""Set a scalar on MI_Clouds (test helper): -script="p26_cloud_param.py" with env CLOUD_PARAM=name=value"""
import os, unreal
n, v = os.environ.get("CLOUD_PARAM", "Cloud_Detail=0").split("=")
mi = unreal.load_asset("/Game/CruiseShip/Materials/MI_Clouds")
unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, n, float(v))
unreal.MaterialEditingLibrary.update_material_instance(mi)
unreal.EditorAssetLibrary.save_loaded_asset(mi)
open("C:/UnrealProjects/MyProject/Saved/p26_cloud_param.log", "w").write("%s=%s" % (n, v))
