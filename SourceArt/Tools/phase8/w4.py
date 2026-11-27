MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
W = "/Game/CruiseShip/Weather/"
WAVES = {"WW_Calm": dict(maxAmplitude=45, minAmplitude=3, maxWavelength=5000, largeWaveSteepness=0.15),
         "WW_Moderate": dict(maxAmplitude=85, minAmplitude=4, maxWavelength=6000, largeWaveSteepness=0.2),
         "WW_Rough": dict(maxAmplitude=160, minAmplitude=6, maxWavelength=8000, largeWaveSteepness=0.28, smallWaveSteepness=0.18),
         "WW_Storm": dict(maxAmplitude=330, minAmplitude=10, maxWavelength=12000, minWavelength=700, largeWaveSteepness=0.38, smallWaveSteepness=0.3)}
def run():
    out = {}
    for n, vals in WAVES.items():
        p = W + n
        if not call(AS + "exists", path=p)["returnValue"]:
            call(AS + "duplicate", path="/Water/Waves/GerstnerWaves_Ocean", new_path=p)
        g = ref(p + "." + n + ":GerstnerWaterWaves_0.WaterWaves")
        try:
            out[n] = call(OB + "set_properties", instance=g, values=json.dumps(vals))["returnValue"]
            out[n + "_h"] = call(OB + "get_properties", instance=ref(p + "." + n + ":GerstnerWaterWaves_0"), properties=["maxWaveHeight"])["returnValue"]
        except Exception as e:
            out[n] = "ERR " + str(e)[:300]
    p = "/Game/CruiseShip/Materials/MI_Clouds"
    if not call(AS + "exists", path=p)["returnValue"]:
        call(AS + "duplicate", path="/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst", new_path=p)
    out["mi"] = call(OB + "get_properties", instance=ref(p + ".MI_Clouds"), properties=["Parent"])["returnValue"]
    cc = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.VolumetricCloud_0.VolumetricCloudComponent")
    out["setcloud"] = call(OB + "set_properties", instance=cc, values=json.dumps({"Material": p + ".MI_Clouds"}))["returnValue"]
    return out
