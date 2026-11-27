DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
F = "/Game/CruiseShip/Input/"
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
G = {"refPath": BPATH + ":EventGraph"}
RP = "/Game/CruiseShip/Blueprints/BP_Route.BP_Route"
RG = {"refPath": RP + ":EventGraph"}
MODE = MODE_SEL  # "vars" or "wire"


def m(action, key, negate=False):
    return {"action": {"refPath": F + action + "." + action}, "key": {"keyName": key},
            "modifiers": ([{"refPath": "/Script/EnhancedInput.InputModifierNegate"}] if negate else []),
            "triggers": [], "settingBehavior": "InheritSettingsFromAction"}


def node(g, tid, x, y):
    return call(BP + "create_node", graph=g, type_id=tid, pos={"x": x, "y": y})["returnValue"]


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


def find_one(g, suffix):
    for n in call(BP + "find_nodes", graph=g, title="")["returnValue"]:
        d = dict(call(BP + "get_node_infos", nodes=[n])["returnValue"][0])
        if d["type_id"].endswith(suffix):
            return n


ACTIONS = [("IA_Chart", "Boolean"), ("IA_ChartClick", "Boolean"), ("IA_ChartDel", "Boolean"), ("IA_ChartZoom", "Axis1D"), ("IA_PanV", "Axis1D"),
           ("IA_PanH", "Axis1D"), ("IA_WpSpeed", "Axis1D"), ("IA_WpRadius", "Axis1D"), ("IA_RouteSlot", "Boolean"), ("IA_RouteSave", "Boolean"),
           ("IA_RouteLoad", "Boolean"), ("IA_RouteSuggest", "Boolean"), ("IA_RouteMode", "Boolean"), ("IA_Replan", "Boolean"), ("IA_Guide", "Boolean")]


def run():
    out = {}
    if MODE == "vars":
        have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
        if '"Rt"' not in have:
            call(BP + "add_object_variable", blueprint=B, name="Rt", object_class=ref(RP + "_C"))
        for n in ("StartIdle", "StartOK"):
            if '"%s"' % n not in have:
                call(BP + "add_variable", blueprint=B, name=n, type_name="bool")
        for n in ("Rt", "StartIdle", "StartOK"):
            call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Ship|Route")
        call(BP + "compile_blueprint", blueprint=B)
        return {"ok": True}
    for name, vt in ACTIONS:
        if not call(AS + "exists", path=F + name)["returnValue"]:
            a = call(DA + "create", folder_path="/Game/CruiseShip/Input", asset_name=name, asset_type=ref("/Script/EnhancedInput.InputAction"))["returnValue"]
            call(OB + "set_properties", instance=a, values=json.dumps({"ValueType": vt}))
    imc = ref(F + "IMC_Ship.IMC_Ship")
    maps = [m("IA_ThrottleUp", "W"), m("IA_ThrottleDown", "S"), m("IA_Rudder", "D"), m("IA_Rudder", "A", True),
            m("IA_Thruster", "E"), m("IA_Thruster", "Q", True), m("IA_CameraSwitch", "C"), m("IA_Look", "Mouse2D"),
            m("IA_Start", "Enter"), m("IA_Start", "SpaceBar"), m("IA_TimeOfDay", "T"),
            m("IA_Workshop", "F"), m("IA_WsSlot", "Up"), m("IA_WsSlot", "Down", True),
            m("IA_WsPart", "Right"), m("IA_WsPart", "Left", True), m("IA_WsBuy", "B"), m("IA_Weather", "Y"),
            m("IA_Midships", "X"), m("IA_Twin", "G"), m("IA_ShaftR", "I"), m("IA_ShaftR", "K", True), m("IA_Realism", "R"),
            m("IA_Chart", "M"), m("IA_ChartClick", "LeftMouseButton"), m("IA_ChartDel", "RightMouseButton"), m("IA_ChartZoom", "MouseWheelAxis"),
            m("IA_PanV", "Up"), m("IA_PanV", "Down", True), m("IA_PanH", "Right"), m("IA_PanH", "Left", True),
            m("IA_WpSpeed", "RightBracket"), m("IA_WpSpeed", "LeftBracket", True), m("IA_WpRadius", "Period"), m("IA_WpRadius", "Comma", True),
            m("IA_RouteSlot", "Z"), m("IA_RouteSave", "O"), m("IA_RouteLoad", "L"), m("IA_RouteSuggest", "U"), m("IA_RouteMode", "V"),
            m("IA_Replan", "J"), m("IA_Guide", "N")]
    call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": []}}))
    out["imc"] = call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": maps}}))["returnValue"]
    call(BP + "compile_blueprint", blueprint=B)
    y = 5600
    simple = [("IA_Chart", "ToggleChart", "Started", None), ("IA_ChartClick", "ChartPress", "Started", None),
              ("IA_ChartClick", "ChartHold", "Triggered", None), ("IA_ChartClick", "ChartRelease", "Completed", None),
              ("IA_ChartDel", "ChartDelete", "Started", None), ("IA_ChartZoom", "ChartZoom", "Triggered", ("Value",)),
              ("IA_PanV", "ChartPan", "Started", ("DY",)), ("IA_PanH", "ChartPan", "Started", ("DX",)),
              ("IA_WpSpeed", "AdjSel", "Started", ("DS",)), ("IA_WpRadius", "AdjSel", "Started", ("DR",)),
              ("IA_RouteSlot", "CycleSlot", "Started", None), ("IA_RouteSave", "SaveRoute", "Started", None),
              ("IA_RouteLoad", "LoadRoute", "Started", None), ("IA_RouteSuggest", "Suggest", "Started", None),
              ("IA_RouteMode", "ToggleMode", "Started", None), ("IA_Replan", "Replan", "Started", None), ("IA_Guide", "ToggleGuide", "Started", None)]
    evs = {}
    for ia, fn, pin, val in simple:
        if ia not in evs:
            evs[ia] = node(G, "インプット|EnhancedActionEvents|" + ia, 0, y)
        ev = evs[ia]
        f = node(G, "クラス|BPRoute|" + fn, 450, y)
        rg = node(G, "変数|Ship|Route|Rtを取得", 250, y + 120)
        link(ev, pin, f, "execute"); link(rg, "Rt", f, "self")
        if val:
            link(ev, "ActionValue", f, val[0])
        y += 220
    sw = find_one(G, "|SetupWeatherLink")
    sl = node(G, "関数呼び出し|SetupRouteLink", 1850, 250)
    link(sw, "then", sl, "execute")
    call(BP + "compile_blueprint", blueprint=B)
    # route actor event graph
    rbp = find_one(RG, "イベントBeginPlay"); rtk = find_one(RG, "イベントTick")
    s = node(RG, "関数呼び出し|Setup", 300, 0)
    link(rbp, "then", s, "execute")
    nt = node(RG, "関数呼び出し|NavTick", 300, 300)
    link(rtk, "then", nt, "execute"); link(rtk, "DeltaSeconds", nt, "DeltaSeconds")
    call(BP + "compile_blueprint", blueprint=ref(RP))
    call(BP + "compile_blueprint", blueprint=B, warnings_as_errors=True)
    out["ok"] = True
    return out
