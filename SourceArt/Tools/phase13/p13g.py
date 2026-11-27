OB = "editor_toolset.toolsets.object.ObjectTools."
W = "/Game/CruiseShip/Weather/"
SIMPLE = ["NumWaves", "Seed", "Randomness", "MinWavelength", "MaxWavelength", "WavelengthFalloff", "MinAmplitude", "MaxAmplitude",
          "AmplitudeFalloff", "WindAngleDeg", "DirectionAngularSpreadDeg", "SmallWaveSteepness", "LargeWaveSteepness", "SteepnessFalloff"]


def run():
    out = {}
    for n in ("WW_Calm", "WW_Moderate", "WW_Rough", "WW_Storm"):
        g = ref(W + "%s.%s:GerstnerWaterWaves_0.WaterWaves" % (n, n))
        out[n] = call(OB + "get_properties", instance=g, properties=SIMPLE)["returnValue"]
    g = ref(W + "WW_SpecTest.WW_SpecTest:GerstnerWaterWaves_0.GerstnerWaterWaveGeneratorSpectrum_0")
    out["spec"] = call(OB + "get_properties", instance=g, properties=["SpectrumType", "Octaves"])["returnValue"]
    ww = ref(W + "WW_Moderate.WW_Moderate:GerstnerWaterWaves_0")
    out["wwsub_props"] = call(OB + "list_properties", instance=ww)["returnValue"][:800]
    return out
