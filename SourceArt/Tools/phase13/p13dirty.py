AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    out = {}
    for p in ["/Game/CruiseShip/Maps/L_Harbor", "/Game/CruiseShip/Blueprints/BP_CruiseShip", "/Game/CruiseShip/Materials/M_ShipPBR", "/Game/CruiseShip/Weather/WW_SpecTest"]:
        out[p.split("/")[-1]] = call(AS + "is_dirty", asset_path=p)["returnValue"]
    return out
