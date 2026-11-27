# Shared helpers, prepended to graph-writing scripts (sandbox has no imports of local files).
import json, re
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."

def call(tool_, **kw):
    return execute_tool(tool_, json.dumps(kw))

def ref(p):
    return {"refPath": p}

OPS = {"(ADD ": "(ユーティリティ|オペレータ|加算する ", "(SUB ": "(ユーティリティ|オペレータ|減算する ",
       "(MUL ": "(ユーティリティ|オペレータ|乗算する ", "(DIV ": "(ユーティリティ|オペレータ|除算する ",
       "(EQ ": "(ユーティリティ|オペレータ|等しい(==) ", "(SEL ": "(演算|Float|SelectFloat ",
       "(CLAMPF ": "(演算|Float|Clamp(Float) ", "(ROT ": "(演算|ローテータ|MakeRotator ",
       "(FICONST ": "(演算|インタポレーション|FInterptoConstant ", "(FINTERP ": "(演算|インタポレーション|FInterpTo ",
       "(SIND ": "(演算|三角関数|Sin(Degrees) ", "(ABSF ": "(演算|Float|Absolute(Float) ",
       "(MODI ": "(演算|Integer|%(Integer) ", "(MODF ": "(演算|Float|%(Float) ",
       "(SETACTIVE ": "(コンポーネント|アクティベート|SetActive "}

def loc(code, varmap):
    for k, v in OPS.items():
        code = code.replace(k, v)
    for cat, names in varmap:
        for n in names:
            code = re.sub(r"(?<![\w:|])" + n + r"(?![\w|(])", "(変数|" + cat + "|" + n + "を取得)", code)
    return code

def chain_exec(bp_path, fn):
    G = {"refPath": bp_path + ":" + fn}
    nodes = call(BP + "find_nodes", graph=G, title="")["returnValue"]
    infos = call(BP + "get_node_infos", nodes=nodes)["returnValue"]
    chain = []
    for info in infos:
        d = dict(info)
        ins = {dict(p)["name"]: dict(p) for p in d["input_pins"]}
        outs = {dict(p)["name"]: dict(p) for p in d["output_pins"]}
        if not chain and "then" in outs and "execute" not in ins:
            chain.append((None, outs["then"]))
        elif "execute" in ins and "then" in outs:
            chain.append((ins["execute"], outs["then"]))
    links = 0
    for (_, then0), (exec1, _) in zip(chain, chain[1:]):
        if len(then0["connected_pins"]) == 0 and len(exec1["connected_pins"]) == 0:
            call(BP + "connect_pins", output_pin=then0["pin_id"], input_pin=exec1["pin_id"])
            links += 1
    return links

def write_fn(bp_path, name, params, code, varmap):
    B = ref(bp_path)
    existing = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=B)["returnValue"]]
    if name in existing:
        return "exists"
    g = call(BP + "add_function_graph", blueprint=B, graph_name=name)["returnValue"]
    for pn, pt in params:
        if pt.startswith("/"):
            call(BP + "add_object_function_param", graph=g, param_name=pn, object_class=ref(pt), input_param=True)
        else:
            call(BP + "add_function_param", graph=g, param_name=pn, param_type=pt, input_param=True)
    call(BP + "write_graph_dsl", graph=g, code=loc(code, varmap))
    return chain_exec(bp_path, name)
for k, v in {"(LT ": "(ユーティリティ|オペレータ|小なり(<) ", "(LE ": "(ユーティリティ|オペレータ|以下(<=) ", "(GT ": "(ユーティリティ|オペレータ|大なり(>) ",
             "(GE ": "(ユーティリティ|オペレータ|以上(>=) ", "(NE ": "(ユーティリティ|オペレータ|等しくない(!=) ", "(AND ": "(演算|ブーリアン|ANDBoolean ",
             "(OR ": "(演算|ブーリアン|ORBoolean ", "(NOT ": "(演算|ブーリアン|NOTBoolean ", "(SELI ": "(演算|Integer|SelectInt ",
             "(SS ": "(ユーティリティ|ストリング|SelectString ", "(APP ": "(ユーティリティ|ストリング|Append ", "(MAXF ": "(演算|Float|Max(Float) ",
             "(MINF ": "(演算|Float|Min(Float) ", "(MAXI ": "(演算|Integer|Max(Integer) ", "(MKV ": "(演算|ベクター|MakeVector ",
             "(COSD ": "(演算|三角関数|Cos(Degrees) ", "(SIND ": "(演算|三角関数|Sin(Degrees) ", "(SDIV ": "(演算|Float|SafeDivide ",
             "(F0 ": "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 0 :MaximumFractionalDigits 0 :Value ",
             "(F1 ": "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 1 :MaximumFractionalDigits 1 :Value ",
             "(LERPC ": "(演算|カラー|Lerp(LinearColor) ", "(SETF ": "(Niagara|SetNiagaraVariable(Float) ", "(VLEN ": "(演算|ベクター|VectorLength ",
             "(ROUND ": "(演算|Float|Round "}.items():
    OPS[k] = v

def app(*xs):
    e = xs[0]
    for x in xs[1:]:
        e = "(APP %s %s)" % (e, x)
    return e

def rewrite_fn(bpath, name, params, code, varmap):
    B_ = ref(bpath)
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=B_)["returnValue"]]
    if name not in names:
        return write_fn(bpath, name, params, code, varmap)
    g = {"refPath": bpath + ":" + name}
    for nd in call(BP + "find_nodes", graph=g, title="")["returnValue"]:
        d = dict(call(BP + "get_node_infos", nodes=[nd])["returnValue"][0])
        if not d["type_id"].endswith("|" + name):
            call(BP + "delete_node", node=nd)
    call(BP + "write_graph_dsl", graph=g, code=loc(code, varmap))
    return chain_exec(bpath, name)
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
