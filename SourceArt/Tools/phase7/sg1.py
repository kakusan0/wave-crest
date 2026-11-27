P = "/Game/CruiseShip/Blueprints/SG_ShipLoadout"
def run():
    out = {}
    if not call(AS + "exists", path=P)["returnValue"]:
        out["bp"] = call(BP + "create", folder_path="/Game/CruiseShip/Blueprints", asset_name="SG_ShipLoadout",
                         asset_type=ref("/Script/Engine.SaveGame"))["returnValue"]
    B = ref(P + ".SG_ShipLoadout")
    out["parent"] = call(BP + "get_parent", blueprint=B)["returnValue"]
    for n, t in [("Money", "int"), ("Owned", "string"), ("E0", "int"), ("E1", "int"), ("E2", "int"), ("E3", "int"), ("E4", "int"), ("E5", "int")]:
        call(BP + "add_variable", blueprint=B, name=n, type_name=t)
    call(BP + "compile_blueprint", blueprint=B)
    call(OB + "set_properties", instance=B, values=json.dumps({"Money": 30000, "Owned": "|ME0|TC0|PR0|RD0|BT0|GN0|"}))
    call(BP + "compile_blueprint", blueprint=B)
    out["cdo"] = call(OB + "get_properties", instance=B, properties=["Money", "Owned"])["returnValue"]
    G = {"refPath": "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip:EventGraph"}
    for f in ["SG_ShipLoadout", "SGShipLoadout", "Money", "SG"]:
        r = call(BP + "find_node_types", graph=G, type_id_filter=f, context_pins=[])["returnValue"]
        out[f] = [x if isinstance(x, str) else dict(x).get("type_id", x) for x in r][:14]
    return out
