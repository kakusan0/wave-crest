WP = "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager"
WB = ref(WP)
G = {"refPath": WP + ":EventGraph"}
def info(n):
    d = dict(call(BP + "get_node_infos", nodes=[n])["returnValue"][0])
    return d, {dict(p)["name"]: dict(p)["pin_id"] for p in d["input_pins"]}, {dict(p)["name"]: dict(p)["pin_id"] for p in d["output_pins"]}
def mk(t, x, y, dc=None):
    kw = dict(graph=G, type_id=t, pos={"x": x, "y": y})
    if dc:
        kw["declaring_class"] = ref(dc)
    return call(BP + "create_node", **kw)["returnValue"]
def con(a, b):
    call(BP + "connect_pins", output_pin=a, input_pin=b)
def run():
    out = {}
    nodes = call(BP + "find_nodes", graph=G, title="")["returnValue"]
    infos = [dict(i) for i in call(BP + "get_node_infos", nodes=nodes)["returnValue"]]
    out["existing"] = [i["type_id"] for i in infos]
    def find_ev(key):
        for n, i in zip(nodes, infos):
            if key in i["type_id"]:
                return n
        return None
    bp = find_ev("BeginPlay")
    tk = find_ev("Tick")
    out["bp_tk"] = [bp is not None, tk is not None]
    if bp is None:
        bp = mk("イベント|BeginPlay", 0, 0)
    if tk is None:
        tk = mk("イベント|Tick", 0, 400)
    _, _, bpo = info(bp)
    _, _, tko = info(tk)
    out["tko"] = list(tko.keys())
    cd = mk("レンダリング|マテリアル|CreateDynamicMaterialInstance", 300, 0, "/Script/Engine.KismetMaterialLibrary")
    _, cdi, cdo = info(cd)
    call(BP + "set_pin_value", pin=cdi["Parent"], value="/Game/CruiseShip/Materials/MI_Clouds.MI_Clouds")
    sw = mk("関数呼び出し|SetupWeather", 650, 0)
    _, swi, _ = info(sw)
    con(bpo["then"], cdi["execute"]); con(cdo["then"], swi["execute"]); con(cdo["ReturnValue"], swi["MID"])
    tw = mk("関数呼び出し|TickWeather", 300, 400)
    _, twi, two = info(tw)
    con(tko["then"], twi["execute"]); con(tko["DeltaSeconds"], twi["DeltaSeconds"])
    b1 = mk("ユーティリティ|フロー制御|ブランチ", 600, 400)
    _, b1i, b1o = info(b1)
    g1 = mk("変数|Weather|State|DoChangeを取得", 450, 550)
    _, _, g1o = info(g1)
    con(two["then"], b1i["execute"]); con(list(g1o.values())[0], b1i["Condition"])
    sc = mk("関数呼び出し|ScheduledChange", 850, 350)
    _, sci, sco = info(sc)
    b2 = mk("ユーティリティ|フロー制御|ブランチ", 1100, 400)
    _, b2i, b2o = info(b2)
    g2 = mk("変数|Weather|State|NeedWavesを取得", 950, 550)
    _, _, g2o = info(g2)
    con(b1o["then"], sci["execute"]); con(sco["then"], b2i["execute"]); con(b1o["else"], b2i["execute"]); con(list(g2o.values())[0], b2i["Condition"])
    aw = mk("関数呼び出し|ApplyWaves", 1350, 400)
    _, awi, _ = info(aw)
    con(b2o["then"], awi["execute"])
    try:
        call(BP + "compile_blueprint", blueprint=WB, warnings_as_errors=False)
        out["compile"] = "ok"
    except Exception as e:
        out["compile"] = "ERR " + str(e)[:800]
    return out
