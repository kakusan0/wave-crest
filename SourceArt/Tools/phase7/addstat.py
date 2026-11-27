BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
def pins(n):
    info = dict(call(BP + "get_node_infos", nodes=[n])["returnValue"][0])
    res = {}
    for side in ("input_pins", "output_pins"):
        for p in info[side]:
            d = dict(p)
            res[(side[0], d["name"])] = d
    return res
def link(a, an, b, bn):
    call(BP + "connect_pins", output_pin=pins(a)[("o", an)]["pin_id"], input_pin=pins(b)[("i", bn)]["pin_id"])
def run():
    out = {}
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=B)["returnValue"]]
    if "AddStat" in names:
        call(BP + "remove_function_graph", blueprint=B, graph_name="AddStat")
        call(BP + "compile_blueprint", blueprint=B)
    g = call(BP + "add_function_graph", blueprint=B, graph_name="AddStat")["returnValue"]
    call(BP + "add_function_param", graph=g, param_name="Row", param_type="name", input_param=True)
    call(BP + "add_function_param", graph=g, param_name="Stat", param_type="float", input_param=True)
    entry = call(BP + "find_nodes", graph=g, title="")["returnValue"][0]
    ev = call(BP + "create_node", graph=g, type_id="データテーブル|EvaluateCurveTableRow", pos={"x": 300, "y": 0})["returnValue"]
    ct = pins(ev)[("i", "CurveTable")]
    call(BP + "set_pin_value", pin=ct["pin_id"], value="/Game/CruiseShip/Data/CT_EngineParts.CT_EngineParts")
    get = call(BP + "create_node", graph=g, type_id="変数|Ship|Engine|StatAccを取得", pos={"x": 500, "y": 200})["returnValue"]
    add = call(BP + "create_node", graph=g, type_id="ユーティリティ|オペレータ|加算する", pos={"x": 700, "y": 150})["returnValue"]
    st = call(BP + "create_node", graph=g, type_id="変数|Ship|Engine|SetStatAcc", pos={"x": 900, "y": 0})["returnValue"]
    out["entry"] = list(k for k in pins(entry).keys())
    out["ev"] = list(k for k in pins(ev).keys())
    link(entry, "then", ev, "execute")
    link(entry, "Row", ev, "RowName")
    link(entry, "Stat", ev, "InXY")
    link(get, "StatAcc", add, "A")
    link(ev, "OutXY", add, "B")
    link(ev, "RowFound", st, "execute")
    link(add, "ReturnValue", st, "StatAcc")
    out["ct"] = call(BP + "get_pin_value", pin=pins(ev)[("i", "CurveTable")]["pin_id"])["returnValue"]
    out["compile"] = call(BP + "compile_blueprint", blueprint=B)["returnValue"]
    return out
