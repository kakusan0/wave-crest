"""Dump the weather data assets (cloud coverage / density / storm) to Saved/p22_weather.log."""
import unreal
out = []
for n in ["Clear", "Cloudy", "Rain", "Fog", "Storm", "Snow"]:
    a = unreal.load_asset("/Game/CruiseShip/Weather/DA_Weather_" + n)
    vals = []
    for p in ["CloudCover", "Cloud", "Cover", "CloudDensity", "StormCloud", "StormClouds", "Storm", "FogDensity"]:
        try:
            vals.append("%s=%s" % (p, a.get_editor_property(p)))
        except Exception:
            pass
    out.append(n + ": " + ", ".join(vals))
open("C:/UnrealProjects/MyProject/Saved/p22_weather.log", "w").write("\n".join(out))
