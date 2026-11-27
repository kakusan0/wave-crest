OB = "editor_toolset.toolsets.object.ObjectTools."
ARGS = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/ww.json", "r").read())
def run():
    w = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.WaterBodyOcean_2.OceanWaterWaves_1")
    call(OB + "set_properties", instance=w, values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/%s.%s" % (ARGS["ww"], ARGS["ww"])}))
    return {"ok": ARGS["ww"]}
