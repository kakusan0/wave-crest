OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    d = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.SeaStateDirector_0")
    call(OB + "set_properties", instance=d, values=json.dumps({"WhitecapAmount": "(X=0.0,Y=2.5)", "WhitecapHeightCm": "(X=50.0,Y=150.0)"}))
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])
    return {"v": call(OB + "get_properties", instance=d, properties=["WhitecapAmount", "WhitecapHeightCm", "StormSprayFX"])["returnValue"]}
