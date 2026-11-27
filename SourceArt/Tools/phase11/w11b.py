WP = "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager"
def run():
    out = {}
    out["graphs"] = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=ref(WP))["returnValue"]]
    for n in out["graphs"]:
        if n in ("EventGraph", "UserConstructionScript"):
            continue
        out[n] = call(BP + "read_graph_dsl", graph={"refPath": WP + ":" + n})["returnValue"][:300]
    return out
