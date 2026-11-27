OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
ARGS = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/sea.json", "r").read())


def run():
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"),
         values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/%s.%s" % (ARGS["ww"], ARGS["ww"])}))
    d = ref(LV + "SeaStateDirector_0")
    call(OB + "set_properties", instance=d, values=json.dumps({"bPreviewInEditor": ARGS.get("preview", True), "PreviewWindKn": ARGS["kn"],
                                                               "PreviewWindTowardDeg": ARGS.get("deg", 0)}))
    return {"state": call(OB + "get_properties", instance=d, properties=["WindKn", "SeaState", "Whitecaps", "Mist"])["returnValue"]}
