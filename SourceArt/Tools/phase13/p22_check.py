import unreal
m = unreal.load_asset("/Game/CruiseShip/Materials/M_CloudsWeather")
mi = unreal.load_asset("/Game/CruiseShip/Materials/MI_Clouds")
out = ["domain %s blend %s" % (m.get_editor_property("material_domain"), m.get_editor_property("blend_mode")),
       "mi parent %s" % mi.get_editor_property("parent").get_path_name()]
try:
    out.append("mi overrides %s" % mi.get_editor_property("base_property_overrides"))
except Exception as e:
    out.append(str(e))
open("C:/UnrealProjects/MyProject/Saved/p22_check.log", "w").write("\n".join(out))
