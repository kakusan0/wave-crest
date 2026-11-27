WP = "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager"
WB = ref(WP)
def run():
    out = {}
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=WB)["returnValue"]]
    out["graphs"] = names
    for n in ["LoadTarget"]:
        if n in names:
            call(BP + "remove_function_graph", blueprint=WB, graph_name=n)
    try:
        call(BP + "compile_blueprint", blueprint=WB)
    except Exception as e:
        out["cerr"] = str(e)[:200]
    if "GetPreset" not in names:
        g = call(BP + "add_function_graph", blueprint=WB, graph_name="GetPreset")["returnValue"]
        call(BP + "add_function_param", graph=g, param_name="Idx", param_type="int", input_param=True)
        call(BP + "add_object_function_param", graph=g, param_name="D", object_class=ref("/Game/CruiseShip/Weather/PDA_Weather.PDA_Weather_C"), input_param=False)
        nodes = call(BP + "find_nodes", graph=g, title="")["returnValue"]
        infos = [dict(i) for i in call(BP + "get_node_infos", nodes=nodes)["returnValue"]]
        out["nodes"] = [(i["type_id"], [dict(p)["name"] for p in i["input_pins"]], [dict(p)["name"] for p in i["output_pins"]]) for i in infos]
        entry = [i for i in infos if "execute" not in [dict(p)["name"] for p in i["input_pins"]]][0]
        ret = [i for i in infos if "execute" in [dict(p)["name"] for p in i["input_pins"]]][0]
        eo = {dict(p)["name"]: dict(p)["pin_id"] for p in entry["output_pins"]}
        ri = {dict(p)["name"]: dict(p)["pin_id"] for p in ret["input_pins"]}
        gv = call(BP + "create_node", graph=g, type_id="変数|Weather|Refs|Presetsを取得", pos={"x": 100, "y": 200})["returnValue"]
        gvo = dict(dict(call(BP + "get_node_infos", nodes=[gv])["returnValue"][0])["output_pins"][0])
        ag = call(BP + "create_node", graph=g, type_id="ユーティリティ|配列|(コピー)を取得", pos={"x": 300, "y": 200})["returnValue"]
        call(BP + "connect_pins", output_pin=gvo["pin_id"], input_pin=dict(dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])["input_pins"][0])["pin_id"])
        a = dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])
        ai = {dict(p)["name"]: dict(p)["pin_id"] for p in a["input_pins"]}
        ao = {dict(p)["name"]: dict(p)["pin_id"] for p in a["output_pins"]}
        call(BP + "connect_pins", output_pin=eo["Idx"], input_pin=ai["Dimension 1"])
        call(BP + "connect_pins", output_pin=ao["Output"], input_pin=ri["D"])
        call(BP + "connect_pins", output_pin=eo["then"], input_pin=ri["execute"])
    try:
        call(BP + "compile_blueprint", blueprint=WB)
    except Exception as e:
        out["cerr"] = str(e)[:200]
    out["ok"] = True
    return out
