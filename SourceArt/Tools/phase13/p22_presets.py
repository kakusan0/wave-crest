import unreal
out = []
for a in unreal.EditorAssetLibrary.list_assets("/Game/CruiseShip/Weather", recursive=False):
    o = unreal.load_asset(a)
    vals = []
    for p in ("Cloud", "CloudDensity", "StormCloud", "FogDensity", "SunLux", "Rain", "DisplayName", "Name"):
        try:
            vals.append("%s=%s" % (p, o.get_editor_property(p)))
        except Exception:
            pass
    out.append("%s %s %s" % (a.split("/")[-1], type(o).__name__, " ".join(vals)))
open("C:/UnrealProjects/MyProject/Saved/p22_presets.log", "w", encoding="utf-8").write("\n".join(out))
