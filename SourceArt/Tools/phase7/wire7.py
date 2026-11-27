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
    for name, vt in (("IA_Workshop", "Boolean"), ("IA_WsSlot", "Axis1D"), ("IA_WsPart", "Axis1D"), ("IA_WsBuy", "Boolean")):
        if not call(AS + "exists", path=F + name)["returnValue"]:
            a = call(DA + "create", folder_path="/Game/CruiseShip/Input", asset_name=name, asset_type=ref("/Script/EnhancedInput.InputAction"))["returnValue"]
            call(OB + "set_properties", instance=a, values=json.dumps({"ValueType": vt}))
    imc = ref(F + "IMC_Ship.IMC_Ship")
    maps = [m("IA_ThrottleUp", "W"), m("IA_ThrottleDown", "S"), m("IA_Rudder", "D"), m("IA_Rudder", "A", True),
            m("IA_Thruster", "E"), m("IA_Thruster", "Q", True), m("IA_CameraSwitch", "C"), m("IA_Look", "Mouse2D"),
            m("IA_Start", "Enter"), m("IA_Start", "SpaceBar"), m("IA_TimeOfDay", "T"),
            m("IA_Workshop", "F"), m("IA_WsSlot", "Up"), m("IA_WsSlot", "Down", True),
            m("IA_WsPart", "Right"), m("IA_WsPart", "Left", True), m("IA_WsBuy", "B")]
    call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": []}}))
    out["imc"] = call(OB + "set_properties", instance=imc, values=json.dumps({"defaultKeyMappings": {"mappings": maps}}))["returnValue"]
    call(BP + "compile_blueprint", blueprint=B)
    y = 3000
    for ia, fn, val in (("IA_Workshop", "ToggleWorkshop", False), ("IA_WsSlot", "WsSlot", True), ("IA_WsPart", "WsPart", True), ("IA_WsBuy", "WsBuy", False)):
        ev = node("インプット|EnhancedActionEvents|" + ia, 0, y)
        f = node("関数呼び出し|" + fn, 400, y)
        link(ev, "Started", f, "execute")
        if val:
            link(ev, "ActionValue", f, "Value")
        y += 250
    tick = find_one("イベントTick")
    fps = find_one("|UpdateFps")
    uf = node("関数呼び出し|UpdateFuel", 2450, 0)
    ua = node("関数呼び出し|UpdateWorkshopAnim", 2750, 0)
    br = node("ユーティリティ|フロー制御|ブランチ", 3050, 0)
    rd = node("変数|Ship|Engine|RewardDueを取得", 2900, 200)
    gr = node("関数呼び出し|GrantReward", 3300, 0)
    link(fps, "then", uf, "execute"); link(tick, "DeltaSeconds", uf, "DeltaSeconds")
    link(uf, "then", ua, "execute"); link(tick, "DeltaSeconds", ua, "DeltaSeconds")
    link(ua, "then", br, "execute"); link(rd, "RewardDue", br, "Condition"); link(br, "then", gr, "execute")
    ic = find_one("|InitCameras")
    su = node("関数呼び出し|SetupWorkshopUI", 1250, 250)
    link(ic, "then", su, "execute")
    call(BP + "compile_blueprint", blueprint=B, warnings_as_errors=True)
    out["ok"] = True
    return out
