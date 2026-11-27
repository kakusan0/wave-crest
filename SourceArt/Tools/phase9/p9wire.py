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
    for name, vt in (("IA_Midships", "Boolean"), ("IA_Twin", "Boolean"), ("IA_ShaftR", "Axis1D"), ("IA_Realism", "Boolean")):
        if not call(AS + "exists", path=F + name)["returnValue"]:
            a = call(DA + "create", folder_path="/Game/CruiseShip/Input", asset_name=name, asset_type=ref("/Script/EnhancedInput.InputAction"))["returnValue"]
            call(OB + "set_properties", instance=a, values=json.dumps({"ValueType": vt}))
    imc = ref(F + "IMC_Ship.IMC_Ship")
    maps = [m("IA_ThrottleUp", "W"), m("IA_ThrottleDown", "S"), m("IA_Rudder", "D"), m("IA_Rudder", "A", True),
            m("IA_Thruster", "E"), m("IA_Thruster", "Q", True), m("IA_CameraSwitch", "C"), m("IA_Look", "Mouse2D"),
            m("IA_Start", "Enter"), m("IA_Start", "SpaceBar"), m("IA_TimeOfDay", "T"),
            m("IA_Workshop", "F"), m("IA_WsSlot", "Up"), m("IA_WsSlot", "Down", True),
            m("IA_WsPart", "Right"), m("IA_WsPart", "Left", True), m("IA_WsBuy", "B"), m("IA_Weather", "Y"),
            m("IA_Midships", "X"), m("IA_Twin", "G"), m("IA_ShaftR", "I"), m("IA_ShaftR", "K", True), m("IA_Realism", "R")]
    call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": []}}))
    out["imc"] = call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": maps}}))["returnValue"]
    call(BP + "compile_blueprint", blueprint=B)
    y = 4400
    for ia, fn, val in (("IA_Midships", "Midships", False), ("IA_Twin", "ToggleTwin", False), ("IA_ShaftR", "ShaftR", True)):
        ev = node("インプット|EnhancedActionEvents|" + ia, 0, y)
        f = node("関数呼び出し|" + fn, 400, y)
        link(ev, "Started", f, "execute")
        if val:
            link(ev, "ActionValue", f, "Value")
        y += 250
    ev = node("インプット|EnhancedActionEvents|IA_Realism", 0, y)
    br = node("ユーティリティ|フロー制御|ブランチ", 350, y)
    cg = node("変数|Ship|Weather|WxCanCycleを取得", 200, y + 150)
    cr = node("関数呼び出し|CycleRealism", 650, y)
    link(ev, "Started", br, "execute"); link(cg, "WxCanCycle", br, "Condition"); link(br, "then", cr, "execute")
    tick = find_one("イベントTick")
    uw = find_one("|UpdateWeather")
    ua = find_one("|UpdateWorkshopAnim")
    call(BP + "break_pins", output_pin=pins(uw)[("o", "then")]["pin_id"], input_pin=pins(ua)[("i", "execute")]["pin_id"])
    ue = node("関数呼び出し|UpdateEnv", 2600, 450)
    uc = node("関数呼び出し|UpdateComfort", 2850, 450)
    ub = node("関数呼び出し|UpdateBridgeInfo", 3100, 450)
    link(uw, "then", ue, "execute"); link(tick, "DeltaSeconds", ue, "DeltaSeconds")
    link(ue, "then", uc, "execute"); link(tick, "DeltaSeconds", uc, "DeltaSeconds")
    link(uc, "then", ub, "execute"); link(ub, "then", ua, "execute")
    call(BP + "compile_blueprint", blueprint=B, warnings_as_errors=True)
    out["ok"] = True
    return out
