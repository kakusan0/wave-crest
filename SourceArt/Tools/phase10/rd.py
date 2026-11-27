def run():
    out = {}
    for p in ["/Game/CruiseShip/Meshes/Port/SM_Seabed", "/Game/CruiseShip/UI/T_Chart", "/Game/CruiseShip/UI/WBP_Chart", "/Game/CruiseShip/Maps/L_Harbor"]:
        out[p.split("/")[-1]] = call(AS + "is_dirty", asset_path=p)["returnValue"]
    return out
