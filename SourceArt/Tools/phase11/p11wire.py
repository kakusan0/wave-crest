DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
F = "/Game/CruiseShip/Input/"
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
G = {"refPath": BPATH + ":EventGraph"}
RP = "/Game/CruiseShip/Blueprints/BP_Route.BP_Route"
RG = {"refPath": RP + ":EventGraph"}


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


AC = "editor_toolset.toolsets.actor.ActorTools."
NEW = [("IA_AutoHeading", "One", "ToggleHeadingHold"), ("IA_AutoSpeed", "Two", "ToggleSpeedHold"), ("IA_AutoRoute", "Three", "ToggleRouteFollow"),
       ("IA_AutoDock", "Four", "ToggleAutoDock"), ("IA_AutoOff", "Zero", "AllOff"), ("IA_AutoEta", "Seven", "ToggleEtaMode"),
       ("IA_AutoDebug", "Eight", "ToggleDebug"), ("IA_AutoWarp", "Nine", "CycleTimeWarp"), ("IA_AutoLevel", "P", "CycleAssistLevel")]


def run():
    out = {}
    comps = [c["refPath"].split(":")[-1] for c in call(AC + "get_components", actor=B)["returnValue"]] if False else []
    try:
        out["comp"] = call(AC + "add_component", owner=B, component_type=ref("/Script/MyProject.ShipAutopilotComponent"), name="ShipAutopilot")["returnValue"]
    except Exception as e:
        out["comp"] = str(e)[:200]
    call(BP + "compile_blueprint", blueprint=B)
    for name, key, fn in NEW:
        if not call(AS + "exists", path=F + name)["returnValue"]:
            a = call(DA + "create", folder_path="/Game/CruiseShip/Input", asset_name=name, asset_type=ref("/Script/EnhancedInput.InputAction"))["returnValue"]
            call(OB + "set_properties", instance=a, values=json.dumps({"ValueType": "Boolean"}))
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
    maps += [m(n, k) for n, k, f in NEW]
    call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": []}}))
    out["imc"] = call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": maps}}))["returnValue"]
    out["nmaps"] = len(maps)
    r = call(BP + "find_node_types", graph=G, type_id_filter="ShipAutopilot", context_pins=[])["returnValue"]
    ids = [x if isinstance(x, str) else dict(x).get("type_id", x) for x in r]
    getter = [i for i in ids if i.startswith("変数|") and i.endswith("ShipAutopilotを取得")]
    out["getter"] = getter
    r2 = call(BP + "find_node_types", graph=G, type_id_filter="ToggleHeadingHold", context_pins=[])["returnValue"]
    out["fn_ids"] = [x if isinstance(x, str) else dict(x).get("type_id", x) for x in r2]
    if not getter or not out["fn_ids"]:
        return out
    prefix = out["fn_ids"][0].rsplit("|", 1)[0] + "|"
    y = 9800
    for name, key, fn in NEW:
        ev = node(G, "インプット|EnhancedActionEvents|" + name, 0, y)
        f = node(G, prefix + fn, 450, y)
        g = node(G, getter[0], 250, y + 120)
        link(ev, "Started", f, "execute")
        gp = [k for k in pins(g) if k[0] == "o"][0][1]
        link(g, gp, f, "self")
        y += 220
    call(BP + "compile_blueprint", blueprint=B, warnings_as_errors=True)
    out["ok"] = True
    return out
