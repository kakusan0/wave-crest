OB = "editor_toolset.toolsets.object.ObjectTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
A = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/state.json", "r").read())


def lerp(a, b, t):
    return a + (b - a) * t


def run():
    # mirrors ASeaStateDirector's curves so editor stills match what PIE shows
    s, wc, mist = A["sea"], A["white"], A["mist"]
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"),
         values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/%s.%s" % (A["ww"], A["ww"])}))
    oc = ref(LV + "WaterBodyOcean_2.WaterBodyOceanComponent")
    call(OB + "set_properties", instance=oc, values=json.dumps({"MaxWaveHeightOffset": 0.01}))
    call(OB + "set_properties", instance=oc, values=json.dumps({"MaxWaveHeightOffset": 0.0}))
    m = ref("/Game/CruiseShip/Materials/MI_Water_Ocean.MI_Water_Ocean")
    vals = {"Default Near Normal Strength": lerp(0.18, 0.75, s), "Default Distant Normal Strength": lerp(0.22, 0.6, s),
            "Water Roughness": lerp(0.02, 0.07, s), "Height Bias": lerp(A.get("hb0", -1.4), A.get("hb1", -0.35), wc),
            "Foam Boost": lerp(0.4, 3.0, wc), "Whitecap Amount": lerp(0.0, 2.5, wc), "Whitecap Height": lerp(50.0, 150.0, wc), "Whitecap Tile": 600.0}
    for k, v in vals.items():
        call(MI + "set_scalar_parameter", instance=m, name=k, value=float(v))
    fog = ref(LV + "ExponentialHeightFog_0.HeightFogComponent0")
    try:
        call(OB + "set_properties", instance=fog, values=json.dumps({"SecondFogData": {"FogDensity": 0.08 * mist, "FogHeightFalloff": 0.6, "FogHeightOffset": 0}}))
    except Exception as e:
        return {"fogerr": str(e)[:300]}
    return {"set": vals}
