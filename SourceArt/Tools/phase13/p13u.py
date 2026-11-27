OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
W = "/Game/CruiseShip/Weather/"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
CH = {"WW_Calm": 0.6, "WW_Moderate": 0.75, "WW_Rough": 0.9, "WW_Storm": 1.0}
def run():
    out = {}
    for n, c in CH.items():
        sub = ref(W + "%s.%s:GerstnerWaterWaves_0" % (n, n))
        gen = ref(W + "%s.%s:GerstnerWaterWaves_0.JonswapWaveGenerator_0" % (n, n))
        call(OB + "set_properties", instance=gen, values=json.dumps({"Choppiness": c}))
        call(OB + "set_properties", instance=sub, values=json.dumps({"MaxWaveHeight": 0}))
        ws = json.loads(call(OB + "get_properties", instance=sub, properties=["GerstnerWaves", "MaxWaveHeight"])["returnValue"])
        g = ws["GerstnerWaves"]
        out[n] = "n=%d sumA=%.0fcm steep max %.3f shortest %.1fm longest %.0fm maxHoriz/amp %.2f" % (
            len(g), ws["MaxWaveHeight"], max(w["steepness"] for w in g), min(w["waveLength"] for w in g) / 100, max(w["waveLength"] for w in g) / 100,
            max((w["steepness"] / (6.2832 / w["waveLength"])) / w["amplitude"] for w in g))
    call(AS + "save_assets", asset_paths=[W + n for n in CH])
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"), values=json.dumps({"WaterWavesAsset": W + "WW_Moderate.WW_Moderate"}))
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])
    return out
