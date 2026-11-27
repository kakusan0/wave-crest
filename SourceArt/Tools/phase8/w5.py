DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
W = "/Game/CruiseShip/Weather/"
def col(r, g, b):
    return {"r": r, "g": g, "b": b, "a": 1}
K = ["WName", "Cloud", "CloudDensity", "StormCloud", "FogDensity", "FogColor", "SunLux", "SunColor", "SkyInt", "Rain", "Snow",
     "WindDir", "WindKn", "WaveSet", "WaveMul", "SpeedLoss", "Wet", "SnowCover", "Lightning", "VisKm", "RewardMul", "DockEase"]
PRE = {
 "Clear":  ["快晴", -0.4, 0.008, 0.0, 0.005, col(0, 0, 0), 600, col(1, 1, 1), 1.0, 0, 0, 225, 6, 0, 0.6, 0.0, 0, 0, 0, 20, 1.0, 1.0],
 "Cloudy": ["曇り", 0.25, 0.02, 0.2, 0.008, col(0.05, 0.055, 0.06), 260, col(0.85, 0.88, 0.95), 0.8, 0, 0, 200, 14, 1, 1.0, 0.02, 0, 0, 0, 12, 1.1, 1.0],
 "Rain":   ["雨", 0.5, 0.04, 0.5, 0.015, col(0.08, 0.085, 0.1), 130, col(0.75, 0.8, 0.9), 0.6, 0.6, 0, 180, 22, 2, 1.7, 0.05, 0.85, 0, 0, 5, 1.3, 1.1],
 "Fog":    ["霧", 0.2, 0.02, 0.0, 0.1, col(0.3, 0.32, 0.35), 220, col(0.9, 0.92, 0.95), 0.7, 0, 0, 90, 3, 0, 0.5, 0.0, 0.35, 0, 0, 0.3, 1.4, 1.0],
 "Storm":  ["嵐", 0.8, 0.06, 1.0, 0.03, col(0.03, 0.035, 0.045), 45, col(0.6, 0.65, 0.8), 0.35, 1.0, 0, 150, 45, 3, 3.5, 0.15, 1.0, 0, 1.0, 1.5, 1.8, 1.5],
 "Snow":   ["雪", 0.6, 0.03, 0.2, 0.03, col(0.35, 0.37, 0.42), 160, col(0.8, 0.88, 1.0), 0.85, 0, 0.8, 250, 12, 1, 1.0, 0.03, 0, 1.0, 0, 3, 1.4, 1.1],
}
def run():
    out = {}
    for n, vals in PRE.items():
        p = W + "DA_Weather_" + n
        if not call(AS + "exists", path=p)["returnValue"]:
            call(DA + "create", folder_path="/Game/CruiseShip/Weather", asset_name="DA_Weather_" + n, asset_type=ref(W + "PDA_Weather.PDA_Weather_C"))
        d = dict(zip([k[0].lower() + k[1:] for k in K], vals))
        out[n] = call(OB + "set_properties", instance=ref(p + ".DA_Weather_" + n), values=json.dumps(d, ensure_ascii=False))["returnValue"]
    out["check"] = call(OB + "get_properties", instance=ref(W + "DA_Weather_Storm.DA_Weather_Storm"), properties=["wName", "windKn", "fogColor", "waveSet"])["returnValue"]
    return out
