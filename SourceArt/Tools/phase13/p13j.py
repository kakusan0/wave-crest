OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
W = "/Game/CruiseShip/Weather/"
# wind sea travels toward WindDir+180 of the weather that mainly uses the set (Phase 8 convention)
SEA = {
    "WW_Calm":     dict(WindSpeedKn=6,  WindAngleDeg=45,  FetchKm=60,  WindSpreadDeg=50, SwellHeightM=0.7, SwellPeriodS=10, SwellAngleDeg=15,  Choppiness=0.35),
    "WW_Moderate": dict(WindSpeedKn=14, WindAngleDeg=30,  FetchKm=150, WindSpreadDeg=45, SwellHeightM=1.2, SwellPeriodS=11, SwellAngleDeg=0,   Choppiness=0.50),
    "WW_Rough":    dict(WindSpeedKn=22, WindAngleDeg=0,   FetchKm=250, WindSpreadDeg=40, SwellHeightM=2.0, SwellPeriodS=12, SwellAngleDeg=-30, Choppiness=0.62),
    "WW_Storm":    dict(WindSpeedKn=45, WindAngleDeg=-30, FetchKm=400, WindSpreadDeg=35, SwellHeightM=3.0, SwellPeriodS=14, SwellAngleDeg=-5,  Choppiness=0.75),
}


def run():
    out = {}
    for n, vals in SEA.items():
        sub = ref(W + "%s.%s:GerstnerWaterWaves_0" % (n, n))
        g = json.loads(call(OB + "get_properties", instance=sub, properties=["GerstnerWaveGenerator"])["returnValue"])["GerstnerWaveGenerator"]
        if "Jonswap" not in g["refPath"]:
            call(OB + "set_properties", instance=sub, values=json.dumps({"GerstnerWaveGenerator": "/Script/MyProject.JonswapWaveGenerator"}))
            g = json.loads(call(OB + "get_properties", instance=sub, properties=["GerstnerWaveGenerator"])["returnValue"])["GerstnerWaveGenerator"]
        gen = ref(g["refPath"])
        v = dict(vals)
        v.update(NumWindWaves=20, NumSwellWaves=6, MinWavelengthM=6, Gamma=3.3, SwellSpreadDeg=10, HeightScale=1.0, Seed=7)
        call(OB + "set_properties", instance=gen, values=json.dumps(v))
        # touching a property on the waves object runs PostEditChangeProperty -> RecomputeWaves
        call(OB + "set_properties", instance=sub, values=json.dumps({"MaxWaveHeight": 0}))
        info = json.loads(call(OB + "get_properties", instance=sub, properties=["MaxWaveHeight", "GerstnerWaves"])["returnValue"])
        ws = info.get("GerstnerWaves", [])
        out[n + "_raw"] = str(ws[:1])[:300]
        out[n] = {"gen": g["refPath"].split(".")[-1], "max": info.get("MaxWaveHeight"), "count": len(ws),
                  "first": [(round(w.get("WaveLength", w.get("waveLength", 0))), round(w.get("Amplitude", w.get("amplitude", 0)), 1), round(w.get("Steepness", w.get("steepness", 0)), 3)) for w in ws[:3]],
                  "last": [(round(w.get("WaveLength", w.get("waveLength", 0))), round(w.get("Amplitude", w.get("amplitude", 0)), 1)) for w in ws[-2:]]}
        out[n + "_desc"] = call("editor_toolset.toolsets.object.ObjectTools.get_properties", instance=gen, properties=["WindSpeedKn", "FetchKm"])["returnValue"]
    call(AS + "save_assets", asset_paths=[W + n for n in SEA])
    return out
