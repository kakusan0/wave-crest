BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
G = {"refPath": BPATH + ":EventGraph"}
DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
F = "/Game/CruiseShip/Input/"

def m(action, key, negate=False):
    return {"action": {"refPath": F + action + "." + action}, "key": {"keyName": key},
            "modifiers": ([{"refPath": "/Script/EnhancedInput.InputModifierNegate"}] if negate else []),
            "triggers": [], "settingBehavior": "InheritSettingsFromAction"}

def node(tid, x, y):
    return call(BP + "create_node", graph=G, type_id=tid, pos={"x": x, "y": y})["returnValue"]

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

def find_one(suffix):
    for n in call(BP + "find_nodes", graph=G, title="")["returnValue"]:
        d = dict(call(BP + "get_node_infos", nodes=[n])["returnValue"][0])
        if d["type_id"].endswith(suffix):
            return n

def run():
    out = {}
    name = "IA_Weather"
    if not call(AS + "exists", path=F + name)["returnValue"]:
        a = call(DA + "create", folder_path="/Game/CruiseShip/Input", asset_name=name, asset_type=ref("/Script/EnhancedInput.InputAction"))["returnValue"]
        call(OB + "set_properties", instance=a, values=json.dumps({"ValueType": "Boolean"}))
    imc = ref(F + "IMC_Ship.IMC_Ship")
    maps = [m("IA_ThrottleUp", "W"), m("IA_ThrottleDown", "S"), m("IA_Rudder", "D"), m("IA_Rudder", "A", True),
            m("IA_Thruster", "E"), m("IA_Thruster", "Q", True), m("IA_CameraSwitch", "C"), m("IA_Look", "Mouse2D"),
            m("IA_Start", "Enter"), m("IA_Start", "SpaceBar"), m("IA_TimeOfDay", "T"),
            m("IA_Workshop", "F"), m("IA_WsSlot", "Up"), m("IA_WsSlot", "Down", True),
            m("IA_WsPart", "Right"), m("IA_WsPart", "Left", True), m("IA_WsBuy", "B"), m("IA_Weather", "Y")]
    call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": []}}))
    out["imc"] = call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": maps}}))["returnValue"]
    call(BP + "compile_blueprint", blueprint=B)
    ev = node("インプット|EnhancedActionEvents|IA_Weather", 0, 4100)
    br = node("ユーティリティ|フロー制御|ブランチ", 350, 4100)
    cg = node("変数|Ship|Weather|WxCanCycleを取得", 200, 4250)
    cw = node("関数呼び出し|CycleWeather", 650, 4100)
    link(ev, "Started", br, "execute"); link(cg, "WxCanCycle", br, "Condition"); link(br, "then", cw, "execute")
    tick = find_one("イベントTick")
    uf = find_one("|UpdateFuel")
    ua = find_one("|UpdateWorkshopAnim")
    p_then = pins(uf)[("o", "then")]["pin_id"]
    p_exec = pins(ua)[("i", "execute")]["pin_id"]
    call(BP + "break_pins", output_pin=p_then, input_pin=p_exec)
    uw = node("関数呼び出し|UpdateWeather", 2600, 250)
    link(uf, "then", uw, "execute"); link(tick, "DeltaSeconds", uw, "DeltaSeconds"); link(uw, "then", ua, "execute")
    su = find_one("|SetupWorkshopUI")
    sl = node("関数呼び出し|SetupWeatherLink", 1550, 250)
    link(su, "then", sl, "execute")
    call(BP + "compile_blueprint", blueprint=B, warnings_as_errors=True)
    out["ok"] = True
    return out
