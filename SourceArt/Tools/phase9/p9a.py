DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
W = "/Game/CruiseShip/Data/"
PDA = W + "PDA_Realism"
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
SG = ref("/Game/CruiseShip/Blueprints/SG_ShipLoadout.SG_ShipLoadout")
FIELDS = [("RName", "string"), ("Inertia", "float"), ("RpmTime", "float"), ("RevDelay", "float"), ("Brake", "float"), ("Repeat", "float"),
          ("HoldRudder", "bool"), ("Pivot", "float"), ("ComfortW", "float"), ("Bank", "float"), ("Current", "float"), ("TwinYaw", "float")]
PRE = {"Casual": ["カジュアル", 1.0, 3.0, 0.0, 0.3, 0.0, False, 0.5, 0.5, 0.0, 0.0, 0.8],
       "Standard": ["標準", 2.2, 8.0, 8.0, 0.6, 1.0, True, 1.0, 1.0, 0.7, 0.7, 0.5],
       "Real": ["リアル", 4.0, 15.0, 20.0, 0.6, 1.8, True, 1.0, 1.3, 1.0, 1.0, 0.4]}
REAL = ["RLevel:int", "RName:string", "RInertia", "RRpmTime", "RRevDelay", "RBrake", "RRepeat", "RHold:bool", "RPivot", "RComfortW",
        "RBank", "RCurrent", "RTwinYaw", "OrderL:int", "OrderR:int", "ExecL:int", "ExecR:int", "RpmL", "RpmR", "HoldL", "HoldR",
        "DirL", "DirR", "TeleOrderTime", "RudOrderTime", "OrderRudder", "ExecRudder", "TwinMode:bool", "LastOrderKind:int",
        "TmpFwd:Vector", "Comfort", "PrevSpd", "CurRoll", "InCurrent", "UFrac", "BankYawAdd", "ShaftFL", "ShaftFR"]
TUNE = [("PivotFwdCm", "float", 5000.0), ("PivotAsternCm", "float", -7500.0), ("OrderRudderRate", "float", 15.0),
        ("BankRange", "float", 6000.0), ("BankSuctionCms", "float", 120.0), ("BankYawRate", "float", 1.0),
        ("ComfortRecover", "float", 0.3), ("CurrentCenter", "Vector", {"X": 120000.0, "Y": 15000.0, "Z": 25000.0}),
        ("CurrentVel", "Vector", {"X": 0.0, "Y": 80.0, "Z": 0.0})]


def build_getter(out):
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=B)["returnValue"]]
    if "GetRealism" in names:
        return "exists"
    g = call(BP + "add_function_graph", blueprint=B, graph_name="GetRealism")["returnValue"]
    call(BP + "add_function_param", graph=g, param_name="Idx", param_type="int", input_param=True)
    call(BP + "add_object_function_param", graph=g, param_name="D", object_class=ref(PDA + ".PDA_Realism_C"), input_param=False)
    nodes = call(BP + "find_nodes", graph=g, title="")["returnValue"]
    infos = [dict(i) for i in call(BP + "get_node_infos", nodes=nodes)["returnValue"]]
    entry = [i for i in infos if "execute" not in [dict(p)["name"] for p in i["input_pins"]]][0]
    ret = [i for i in infos if "execute" in [dict(p)["name"] for p in i["input_pins"]]][0]
    eo = {dict(p)["name"]: dict(p)["pin_id"] for p in entry["output_pins"]}
    ri = {dict(p)["name"]: dict(p)["pin_id"] for p in ret["input_pins"]}
    gv = call(BP + "create_node", graph=g, type_id="変数|Ship|Realism|RealismPresetsを取得", pos={"x": 100, "y": 200})["returnValue"]
    gvo = dict(dict(call(BP + "get_node_infos", nodes=[gv])["returnValue"][0])["output_pins"][0])
    ag = call(BP + "create_node", graph=g, type_id="ユーティリティ|配列|(コピー)を取得", pos={"x": 300, "y": 200})["returnValue"]
    a = dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])
    ai = {dict(p)["name"]: dict(p)["pin_id"] for p in a["input_pins"]}
    call(BP + "connect_pins", output_pin=gvo["pin_id"], input_pin=ai["Array"])
    a = dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])
    ai = {dict(p)["name"]: dict(p)["pin_id"] for p in a["input_pins"]}
    ao = {dict(p)["name"]: dict(p)["pin_id"] for p in a["output_pins"]}
    call(BP + "connect_pins", output_pin=eo["Idx"], input_pin=ai["Dimension 1"])
    call(BP + "connect_pins", output_pin=ao["Output"], input_pin=ri["D"])
    call(BP + "connect_pins", output_pin=eo["then"], input_pin=ri["execute"])
    return "built"


def run():
    out = {}
    if not call(AS + "exists", path=PDA)["returnValue"]:
        call(BP + "create", folder_path="/Game/CruiseShip/Data", asset_name="PDA_Realism", asset_type=ref("/Script/Engine.PrimaryDataAsset"))
    PB = ref(PDA + ".PDA_Realism")
    have = json.dumps(call(BP + "list_variables", blueprint=PB)["returnValue"])
    for n, t in FIELDS:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=PB, name=n, type_name=t)
        call(BP + "set_variable_instance_editable", blueprint=PB, variable_name=n, instance_editable=True)
        call(BP + "set_variable_category", blueprint=PB, variable_name=n, category="Realism")
    call(BP + "compile_blueprint", blueprint=PB)
    for n, vals in PRE.items():
        p = W + "DA_Realism_" + n
        if not call(AS + "exists", path=p)["returnValue"]:
            call(DA + "create", folder_path="/Game/CruiseShip/Data", asset_name="DA_Realism_" + n, asset_type=ref(PDA + ".PDA_Realism_C"))
        d = dict(zip([k[0].lower() + k[1:] for k, _ in FIELDS], vals))
        out[n] = call(OB + "set_properties", instance=ref(p + ".DA_Realism_" + n), values=json.dumps(d, ensure_ascii=False))["returnValue"]
    # save game
    if '"RLevel"' not in json.dumps(call(BP + "list_variables", blueprint=SG)["returnValue"]):
        call(BP + "add_variable", blueprint=SG, name="RLevel", type_name="int")
    call(BP + "compile_blueprint", blueprint=SG)
    call(OB + "set_properties", instance=SG, values=json.dumps({"RLevel": 1}))
    # ship vars
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    if '"RealismPresets"' not in have:
        call(BP + "add_object_variable", blueprint=B, name="RealismPresets", object_class=ref(PDA + ".PDA_Realism_C"), container_type="Array")
    call(BP + "set_variable_category", blueprint=B, variable_name="RealismPresets", category="Ship|Realism")
    for spec in REAL:
        n, t = (spec.split(":") + ["float"])[:2]
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=B, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Ship|Realism")
    for n, t, d in TUNE:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=B, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Ship|Tuning")
        call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
    call(BP + "set_variable_instance_editable", blueprint=B, variable_name="RLevel", instance_editable=True)
    call(BP + "compile_blueprint", blueprint=B)
    vals = {n: d for n, _, d in TUNE}
    vals.update({"OrderL": 2, "OrderR": 2, "ExecL": 2, "ExecR": 2, "DirL": 1.0, "DirR": 1.0, "Comfort": 100.0, "RLevel": 1,
                 "RInertia": 2.2, "RRpmTime": 8.0, "RRevDelay": 8.0, "RBrake": 0.6, "RRepeat": 1.0, "RHold": True, "RPivot": 1.0,
                 "RComfortW": 1.0, "RBank": 0.7, "RCurrent": 0.7, "RTwinYaw": 0.5, "RName": "標準", "TeleOrderTime": -100.0,
                 "RudOrderTime": -100.0, "LastOrderKind": 6,
                 "RealismPresets": [W + "DA_Realism_%s.DA_Realism_%s" % (n, n) for n in ["Casual", "Standard", "Real"]]})
    out["cdo"] = call(OB + "set_properties", instance=B, values=json.dumps(vals, ensure_ascii=False))["returnValue"]
    out["getter"] = build_getter(out)
    call(BP + "compile_blueprint", blueprint=B)
    out["chk"] = call(OB + "get_properties", instance=B, properties=["RealismPresets", "CurrentCenter", "OrderL"])["returnValue"]
    return out
