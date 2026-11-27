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
UM = "UMGToolSet.UMGToolSet."
WPATH = "/Game/CruiseShip/UI/WBP_ShipHUD.WBP_ShipHUD"
WB = ref(WPATH)
T = WPATH + ":WidgetTree."
OPS["(SETTEXT "] = "(ウィジェット|SetText(Text) "
OPS["(TXT "] = "(ユーティリティ|テキスト|ToText(String) "
VARMAP = [("WBP_ShipHUD", ["AutoText"])]
CODE = '''
(fn UpdateAutoHUD (Info)
  (SETTEXT :self AutoText :InText (TXT Info)))
'''
def run():
    out = {}
    names = [x["widgetName"] if isinstance(x, dict) else dict(x)["widgetName"] for x in dict(call(UM + "GetWidgets", widgetBlueprint=WB)["returnValue"])["widgets"]]
    def setp(obj, values):
        return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
    for nm, size, col, ax, ay, left, top, just in [("AutoText", 17, {"r": 0.6, "g": 0.9, "b": 1.0, "a": 1}, 0.5, 0.0, 0, 152, "Center")]:
        if nm in names:
            continue
        r = dict(call(UM + "AddWidget", widgetBlueprint=WB, widgetClass=ref("/Script/UMG.TextBlock"), widgetDisplayName=nm,
                      parentWidget=ref(T + "Root"), childIndex=-1)["returnValue"])
        w, s = r["widget"], r["slot"]
        f = json.loads(call(OB + "get_properties", instance=w, properties=["font"])["returnValue"])["font"]
        f["size"] = size; f["typefaceFontName"] = "Bold" if nm == "OrderText" else "Regular"
        setp(w, {"text": "", "font": f, "justification": just, "colorAndOpacity": {"specifiedColor": col, "colorUseRule": "UseColor_Specified"},
                 "shadowOffset": {"x": 1, "y": 1}, "shadowColorAndOpacity": {"r": 0, "g": 0, "b": 0, "a": 0.8}})
        setp(s, {"layoutData": {"offsets": {"left": left, "top": top, "right": 0, "bottom": 0},
                                "anchors": {"minimum": {"x": ax, "y": ay}, "maximum": {"x": ax, "y": ay}}, "alignment": {"x": 0.5, "y": 0.0}}, "bAutoSize": True})
        call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + nm), bIsVariable=True)
    setp(ref(T + "HelpText"), {"text": "W/S TELEGRAPH  A/D RUDDER  X MIDSHIPS  Q/E THRUSTER  G TWIN SHAFTS (I/K STBD)  C CAMERA  T TIME  Y WEATHER  R REALISM  M CHART  1-4 AUTOPILOT  0 AUTO OFF  F ENGINE ROOM  SPACE START"})
    call(BP + "compile_blueprint", blueprint=WB)
    try:
        out["fn"] = rewrite_fn(WPATH, "UpdateAutoHUD", [("Info", "string")], CODE, VARMAP)
    except Exception as e:
        out["err"] = str(e)[:1500]
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
