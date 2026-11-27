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
