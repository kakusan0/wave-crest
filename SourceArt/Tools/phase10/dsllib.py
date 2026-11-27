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
