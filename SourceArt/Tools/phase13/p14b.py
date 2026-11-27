OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
A = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/ww.json", "r").read())
def run():
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"), values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/%s.%s" % (A["ww"], A["ww"])}))
    oc = ref(LV + "WaterBodyOcean_2.WaterBodyOceanComponent")
    call(OB + "set_properties", instance=oc, values=json.dumps({"MaxWaveHeightOffset": 0.01}))
    call(OB + "set_properties", instance=oc, values=json.dumps({"MaxWaveHeightOffset": 0.0}))
    return {"ok": A["ww"]}
