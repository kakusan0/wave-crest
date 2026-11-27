def run():
    G = {"refPath": "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip:EventGraph"}
    r = call(BP + "find_node_types", graph=G, type_id_filter="RewardMul", context_pins=[])["returnValue"]
    return {"ids": [x if isinstance(x, str) else dict(x).get("type_id", x) for x in r]}
