def run():
    out = {}
    B = ref("/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager")
    L = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_WeatherManager_C_0")
    for o in (B, L):
        call(OB + "set_properties", instance=o, values=json.dumps({"FlashLux": 8000.0, "StartPlan": 0}))
    out["l"] = call(OB + "get_properties", instance=L, properties=["FlashLux", "StartPlan", "BlendTime", "ChangeAfter"])["returnValue"]
    return out
