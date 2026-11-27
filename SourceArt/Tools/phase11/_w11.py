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
ONLY = ["SetupWeather", "TickWeather"]
WP = "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager"
WB = ref(WP)
FL = ["Cloud", "CloudDen", "Storm", "Fog", "Sun", "Sky", "Rain", "Snow", "WindX", "WindY", "WaveMul", "SpeedLoss", "Wet", "SnowCover", "Light", "Reward", "Dock"]
TUN = ["StartPlan", "BlendTime", "PortBlendTime", "ChangeAfter", "LightningGapMin", "LightningGapMax", "FlashLux"]
ST = ["Plan", "TIdx", "NextIdx", "ChangeAt", "Clock", "Voyage", "BlendSpeed", "SinceChange", "WaveApplied", "NeedWaves", "DoChange", "Flash",
      "NextFlash", "ForecastStr", "TName", "TWaveSet", "TFogCol", "TSunCol", "CFogCol", "CSunCol", "TVis", "PlanSet", "TrigFlash"] + \
     ["T" + f for f in FL] + ["C" + f for f in FL]
VARMAP = [("Weather|Tuning", TUN), ("Weather|State", ST), ("Weather|Refs", ["SunActor", "FogActor", "SkyActor", "CloudActor", "Ocean", "Presets", "CloudMID", "ShipRef"]),
          ("デフォルト", ["RainFX", "SnowFX"])]
DAF = {"Cloud": "Cloud", "CloudDen": "CloudDensity", "Storm": "StormCloud", "Fog": "FogDensity", "Sun": "SunLux", "Sky": "SkyInt", "Rain": "Rain",
       "Snow": "Snow", "WaveMul": "WaveMul", "SpeedLoss": "SpeedLoss", "Wet": "Wet", "SnowCover": "SnowCover", "Light": "Lightning",
       "Reward": "RewardMul", "Dock": "DockEase"}
MPC = '"/Game/CruiseShip/Materials/MPC_World.MPC_World"'
NL = chr(10)


def sv(var, e):
    cat = "Weather|Tuning" if var in TUN else "Weather|State"
    return "  (変数|%s|Set%s :%s %s)\n" % (cat, var, var, e)


def dget(field, d="d"):
    return "(クラス|PDAWeather|%sを取得 :self %s)" % (field, d)


def load_target():
    c = "(fn LoadTarget (Idx)\n"
    c += "  (bind (t0 d) (関数呼び出し|GetPreset :Idx Idx))\n"
    c += sv("SinceChange", "(SEL :A 0.0 :B SinceChange :bPickA (NE Idx TIdx))")
    c += sv("TIdx", "Idx")
    for f, df in DAF.items():
        c += sv("T" + f, dget(df))
    c += sv("TName", dget("WName"))
    c += sv("TVis", dget("VisKm"))
    c += sv("TWaveSet", dget("WaveSet"))
    c += sv("TFogCol", dget("FogColor"))
    c += sv("TSunCol", dget("SunColor"))
    c += sv("TWindX", "(MUL (COSD (ADD %s 180.0)) %s)" % (dget("WindDir"), dget("WindKn")))
    c += sv("TWindY", "(MUL (SIND (ADD %s 180.0)) %s)" % (dget("WindDir"), dget("WindKn")))
    return c + ")\n"


def choose_plan():
    c = "(fn ChoosePlan (P)\n"
    c += sv("Plan", "P") + sv("PlanSet", "true")
    c += sv("NextIdx", "(SELI :A 4 :B -1 :bPickA (EQ P 6))")
    c += sv("BlendSpeed", "(SDIV :A 3.0 :B PortBlendTime)")
    c += "  (関数呼び出し|LoadTarget :Idx (SELI :A 0 :B P :bPickA (EQ P 6)))\n"
    return c + ")\n"


def snap():
    c = "(fn SnapWeather ()\n"
    for f in FL:
        c += sv("C" + f, "T" + f)
    c += sv("CFogCol", "TFogCol") + sv("CSunCol", "TSunCol")
    c += sv("SinceChange", "100.0")
    return c + ")\n"


def start_voyage():
    c = "(fn StartVoyage ()\n"
    c += sv("Voyage", "true") + sv("ChangeAt", "(ADD Clock ChangeAfter)") + sv("BlendSpeed", "(SDIV :A 3.0 :B BlendTime)")
    return c + ")\n"


def end_voyage():
    return "(fn EndVoyage ()\n" + sv("Voyage", "false") + sv("BlendSpeed", "(SDIV :A 3.0 :B PortBlendTime)") + ")\n"


def setup():
    c = "(fn SetupWeather (MID)\n"
    c += "  (変数|Weather|Refs|SetCloudMID :CloudMID MID)\n"
    c += "  (レンダリング|SetMaterial :self (クラス|ボリュメトリッククラウド|VolumetricCloudComponentを取得 :self CloudActor) :NewValue MID)\n"
    c += '  (bind (t5 sa) (アクタ|GetActorOfClass :ActorClass "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C"))\n'
    c += "  (bind (c5 c6 shp) (ユーティリティ|Casting|CastToBP_CruiseShip :Object sa))\n"
    c += "  (変数|Weather|Refs|SetShipRef :ShipRef shp)\n"
    c += "  (関数呼び出し|ChoosePlan :P (SELI :A Plan :B StartPlan :bPickA PlanSet))\n"
    c += "  (関数呼び出し|SnapWeather)\n"
    return c + ")\n"


def scheduled():
    c = "(fn ScheduledChange ()\n"
    c += "  (関数呼び出し|LoadTarget :Idx NextIdx)\n"
    c += sv("NextIdx", "-1")
    return c + ")\n"


def wpath(n):
    return '"/Game/CruiseShip/Weather/%s.%s:GerstnerWaterWaves_0"' % (n, n)


def apply_waves():
    c = "(fn ApplyWaves ()\n"
    path = "(SS :A (SS :A %s :B %s :bPickA (EQ TWaveSet 0)) :B (SS :A %s :B %s :bPickA (EQ TWaveSet 2)) :bPickA (LT TWaveSet 2))" % (
        wpath("WW_Calm"), wpath("WW_Moderate"), wpath("WW_Rough"), wpath("WW_Storm"))
    c += "  (bind (t1 obj) (ユーティリティ|LoadAssetBlocking :Asset (ユーティリティ|ToSoftObjectReference :SoftObjectPath (ユーティリティ|MakeSoftObjectPath :PathString %s))))\n" % path
    c += "  (bind (c1 c2 ww) (ユーティリティ|Casting|CastToGerstnerWaterWaves :Object obj))\n"
    c += "  (波|SetWaterWaves :self Ocean :InWaterWaves ww)\n"
    c += sv("WaveApplied", "TWaveSet")
    return c + ")\n"


DIRS = ["北", "北東", "東", "南東", "南", "南西", "西", "北西"]


def dir_name(idx):
    e = '"%s"' % DIRS[7]
    for k in range(6, -1, -1):
        e = '(SS :A "%s" :B %s :bPickA (EQ %s %d))' % (DIRS[k], e, idx, k)
    return e


def tick():
    c = "(fn TickWeather (DeltaSeconds)\n"
    c += sv("Clock", "(ADD Clock DeltaSeconds)") + sv("SinceChange", "(ADD SinceChange DeltaSeconds)")
    c += "  (bind nv (EQ (クラス|BPCruiseShip|MissionStateを取得 :self ShipRef) 1))\n"
    c += sv("ChangeAt", "(SEL :A (ADD Clock ChangeAfter) :B ChangeAt :bPickA (AND nv (NOT Voyage)))")
    c += sv("BlendSpeed", "(SEL :A (SDIV :A 3.0 :B BlendTime) :B BlendSpeed :bPickA nv)")
    c += sv("Voyage", "nv")
    c += sv("DoChange", "(AND (AND Voyage (GE NextIdx 0)) (GT Clock ChangeAt))")
    for f in FL:
        sp = {"SnowCover": "(MUL BlendSpeed 0.25)", "Wet": "(MUL BlendSpeed 0.5)"}.get(f, "BlendSpeed")
        c += sv("C" + f, "(FINTERP C%s T%s DeltaSeconds %s)" % (f, f, sp))
    c += "  (bind al (CLAMPF (MUL DeltaSeconds BlendSpeed) 0.0 1.0))\n"
    c += sv("CFogCol", "(LERPC :A CFogCol :B TFogCol :Alpha al)") + sv("CSunCol", "(LERPC :A CSunCol :B TSunCol :Alpha al)")
    c += sv("NeedWaves", "(AND (NE WaveApplied TWaveSet) (GT SinceChange (SDIV :A 1.0 :B BlendSpeed)))")
    c += sv("TrigFlash", "(AND (GT CLight 0.5) (GT Clock NextFlash))")
    c += sv("Flash", "(SEL :A 1.0 :B (MAXF (SUB Flash (MUL DeltaSeconds 4.0)) 0.0) :bPickA TrigFlash)")
    c += sv("NextFlash", "(SEL :A (ADD Clock (演算|ランダム|RandomFloatinRange :Min LightningGapMin :Max LightningGapMax)) :B NextFlash :bPickA TrigFlash)")
    c += "  (bind fl (MUL Flash (MUL Flash (SEL :A 1.0 :B 0.0 :bPickA (GT CLight 0.5)))))\n"
    c += "  (bind sun (クラス|ライト|LightComponentを取得 :self SunActor))\n"
    c += "  (レンダリング|コンポーネント|ライト|SetIntensity :self sun :NewIntensity (ADD CSun (MUL fl FlashLux)))\n"
    c += "  (レンダリング|コンポーネント|ライト|SetLightColor :self sun :NewLightColor CSunCol :bSRGB true)\n"
    c += "  (レンダリング|コンポーネント|スカイライト|SetIntensity :self (クラス|スカイライト|LightComponentを取得 :self SkyActor) :NewIntensity (ADD CSky (MUL fl 2.0)))\n"
    c += "  (bind fog (クラス|ExponentialHeightFog|Componentを取得 :self FogActor))\n"
    c += "  (レンダー|コンポーネント|指数関数的高さフォグ|SetFogDensity :self fog :Value CFog)\n"
    c += "  (レンダー|コンポーネント|指数関数的高さフォグ|SetFogInscatteringColor :self fog :Value CFogCol)\n"
    c += "  (関数呼び出し|ApplyClouds :Cov CCloud :Den CCloudDen :Storm CStorm)\n"
    for p, e in [("Wet", "CWet"), ("SnowCover", "CSnowCover"), ("Fog", "(CLAMPF (MUL (SUB CFog 0.01) 12.0) 0.0 1.0)"), ("Rain", "CRain")]:
        c += '  (レンダリング|マテリアル|SetScalarParameterValue :Collection %s :ParameterName "%s" :ParameterValue %s)\n' % (MPC, p, e)
    c += '  (SETF :self RainFX :InVariableName "Intensity" :InValue CRain)\n'
    c += '  (SETF :self SnowFX :InVariableName "Intensity" :InValue CSnow)\n'
    c += "  (bind cam (ゲーム|GetPlayerCameraManager :PlayerIndex 0))\n"
    c += "  (bind fwd (演算|ベクター|GetForwardVector :InRot (カメラ|GetCameraRotation :self cam)))\n"
    c += "  (bind fxloc (ADD (ADD (カメラ|GetCameraLocation :self cam) (MUL fwd 2500.0)) (MKV :X 0.0 :Y 0.0 :Z 1200.0)))\n"
    c += "  (Transformation|SetWorldLocation :self RainFX :NewLocation fxloc)\n"
    c += "  (Transformation|SetWorldLocation :self SnowFX :NewLocation fxloc)\n"
    c += "  (bind wfrom (演算|三角関数|Atan2(Degrees) :Y (MUL CWindY -1.0) :X (MUL CWindX -1.0)))\n"
    c += "  (bind di (MODI (ADD (ROUND (DIV wfrom 45.0)) 8) 8))\n"
    c += "  (bind kn (VLEN (MKV :X CWindX :Y CWindY :Z 0.0)))\n"
    vis = '(SS :A %s :B %s :bPickA (LT TVis 1.0))' % (app("(F0 (MUL TVis 1000.0)))", '" m"'), app("(F0 TVis))", '" km"'))
    line1 = app('"天気 "', "TName", '"　風 "', dir_name("di"), '" "', "(F0 kn))", '" kn　視程 "', vis)
    c += "  (bind (t9 nd) (関数呼び出し|GetPreset :Idx (MAXI NextIdx 0)))\n"
    nd = "nd"
    nxt = app(dget("WName", nd), '"（風 "', "(F0 %s))" % dget("WindKn", nd), '" kn）"')
    when = '(SS :A %s :B %s :bPickA Voyage)' % (app('"約 "', "(F0 (MAXF (SUB ChangeAt Clock) 0.0)))", '" 秒後に "', nxt),
                                                 app('"出港の "', "(F0 ChangeAfter))", '" 秒後に "', nxt))
    line2 = app('"予報 "', '(SS :A %s :B "しばらくこの天気が続く" :bPickA (GE NextIdx 0))' % when)
    line3 = app('"報酬 ×"', "(F1 (MAXF TReward CReward)))")
    c += "  (bind nl (ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(String) :InString \"x\")))\n" if False else ""
    c += sv("ForecastStr", app(line1, '"|"', line2, '"|"', line3))
    return c + ")\n"


FNS = [("LoadTarget", [("Idx", "int")], load_target), ("ChoosePlan", [("P", "int")], choose_plan), ("SnapWeather", [], snap),
       ("StartVoyage", [], start_voyage), ("EndVoyage", [], end_voyage), ("ScheduledChange", [], scheduled), ("ApplyWaves", [], apply_waves),
       ("SetupWeather", [("MID", "/Script/Engine.MaterialInstanceDynamic")], setup), ("TickWeather", [("DeltaSeconds", "float")], tick)]


def apply_clouds():
    name = "ApplyClouds"
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=WB)["returnValue"]]
    if name in names:
        return "exists"
    g = call(BP + "add_function_graph", blueprint=WB, graph_name=name)["returnValue"]
    for pn in ["Cov", "Den", "Storm"]:
        call(BP + "add_function_param", graph=g, param_name=pn, param_type="float", input_param=True)
    nodes = call(BP + "find_nodes", graph=g, title="")["returnValue"]
    entry = dict(call(BP + "get_node_infos", nodes=nodes)["returnValue"][0])
    eo = {dict(p)["name"]: dict(p)["pin_id"] for p in entry["output_pins"]}
    gv = call(BP + "create_node", graph=g, type_id="変数|Weather|Refs|CloudMIDを取得", pos={"x": 200, "y": 300})["returnValue"]
    gvo = dict(dict(call(BP + "get_node_infos", nodes=[gv])["returnValue"][0])["output_pins"][0])
    prev = eo["then"]
    for i, (pn, par) in enumerate([("Cov", "Cloud_GlobalCoverage"), ("Den", "Cloud_GlobalDensity"), ("Storm", "StormClouds")]):
        n = call(BP + "create_node", graph=g, type_id="レンダリング|マテリアル|SetScalarParameterValue", pos={"x": 400 + 300 * i, "y": 0},
                 declaring_class=ref("/Script/Engine.MaterialInstanceDynamic"))["returnValue"]
        d = dict(call(BP + "get_node_infos", nodes=[n])["returnValue"][0])
        ip = {dict(p)["name"]: dict(p)["pin_id"] for p in d["input_pins"]}
        op = {dict(p)["name"]: dict(p)["pin_id"] for p in d["output_pins"]}
        call(BP + "connect_pins", output_pin=prev, input_pin=ip["execute"])
        call(BP + "connect_pins", output_pin=gvo["pin_id"], input_pin=ip["self"])
        call(BP + "connect_pins", output_pin=eo[pn], input_pin=ip["Value"])
        call(BP + "set_pin_value", pin=ip["ParameterName"], value=par)
        prev = op["then"]
    return "built"


def run():
    out = {}
    have = json.dumps(call(BP + "list_variables", blueprint=WB)["returnValue"])
    if '"ShipRef"' not in have:
        call(BP + "add_object_variable", blueprint=WB, name="ShipRef", object_class=ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C"))
        call(BP + "set_variable_category", blueprint=WB, variable_name="ShipRef", category="Weather|Refs")
    for n, t in [("PlanSet", "bool"), ("TrigFlash", "bool")]:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=WB, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=WB, variable_name=n, category="Weather|State")
    if not ONLY or "ApplyClouds" in ONLY:
        try:
            out["ApplyClouds"] = apply_clouds()
        except Exception as e:
            out["ApplyClouds"] = "ERR " + str(e)[:600]
    for name, params, gen in FNS:
        if ONLY and name not in ONLY:
            continue
        try:
            out[name] = rewrite_fn(WP, name, params, gen(), VARMAP)
        except Exception as e:
            out[name] = "ERR " + str(e)[:1200]
    for n in [f[0] for f in FNS] + ["ApplyClouds", "GetPreset"]:
        try:
            out["n_" + n] = len(call(BP + "find_nodes", graph={"refPath": WP + ":" + n}, title="")["returnValue"])
        except Exception as e:
            out["n_" + n] = "ERR"
    try:
        call(BP + "compile_blueprint", blueprint=WB)
        out["compile"] = "ok"
    except Exception as e:
        out["compile"] = "ERR " + str(e)[:1500]
    return out
