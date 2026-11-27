OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    w = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.WaterBodyOcean_2.OceanWaterWaves_1")
    call(OB + "set_properties", instance=w, values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/WW_Moderate.WW_Moderate"}))
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])
    return {"asset": call(OB + "get_properties", instance=w, properties=["WaterWavesAsset"])["returnValue"]}
