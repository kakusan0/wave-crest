AS = "editor_toolset.toolsets.asset.AssetTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
def run():
    out = {}
    p = "/Game/CruiseShip/Weather/WW_SpecTest"
    out["refs"] = call(AS + "get_referencers", asset_path=p)["returnValue"]
    if not out["refs"]:
        out["del"] = call(AS + "delete", path=p)["returnValue"]
    m = ref("/Game/CruiseShip/Materials/MI_Water_Ocean.MI_Water_Ocean")
    call(MI + "set_scalar_parameter", instance=m, name="Whitecap Tile", value=600.0)
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Materials/MI_Water_Ocean", "/Game/CruiseShip/Maps/L_Harbor"])
    return out
