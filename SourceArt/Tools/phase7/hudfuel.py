UM = "UMGToolSet.UMGToolSet."
WPATH = "/Game/CruiseShip/UI/WBP_ShipHUD.WBP_ShipHUD"
WB = ref(WPATH)
T = WPATH + ":WidgetTree."
GOLD = {"r": 1.0, "g": 0.72, "b": 0.25, "a": 1.0}
PALE = {"r": 0.85, "g": 0.9, "b": 1.0, "a": 1.0}
OPS["(GT "] = "(ユーティリティ|オペレータ|大なり(>) "
OPS["(SS "] = "(ユーティリティ|ストリング|SelectString "
OPS["(APP "] = "(ユーティリティ|ストリング|Append "
OPS["(SETTEXT "] = "(ウィジェット|SetText(Text) "
OPS["(TXT "] = "(ユーティリティ|テキスト|ToText(String) "
OPS["(OPAC "] = "(ウィジェット|SetRenderOpacity "
OPS["(SELC "] = "(演算|カラー|SelectColor "
OPS["(TCOL "] = "(クラス|テキスト|SetColorandOpacity "
OPS["(MSC "] = "(ユーティリティ|構造体|MakeSlateColor "
IG = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Integer) :Value %s))"
F0 = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 0 :MaximumFractionalDigits 0 :Value %s))"
VARMAP = [("WBP_ShipHUD", ["FuelText", "RewardText"]), ("HUD", ["FuelOk", "FuelLow"])]
CODE = r'''
(fn UpdateFuelHUD (Fuel Money Reward Cleared State)
  (SETTEXT :self FuelText :InText (TXT (APP (APP "FUEL " %(fuel)s) "%%")))
  (TCOL :self FuelText :ColorAndOpacity (MSC :SpecifiedColor (SELC :A FuelOk :B FuelLow :bPickA (GT Fuel 15.0))))
  (SETTEXT :self RewardText :InText (TXT (SS :A (APP (APP (APP "報酬 ¥" %(rew)s) "    所持金 ¥") %(mon)s)
                                             :B "F：機関室（港にいる間だけ部品を組み替えられます）" :bPickA Cleared)))
  (OPAC :self RewardText :InOpacity (SEL :A 1.0 :B (SEL :A 0.85 :B 0.0 :bPickA (EQ State 0)) :bPickA Cleared)))
''' % {"fuel": F0 % "Fuel", "rew": IG % "Reward", "mon": IG % "Money"}
PARAMS = [("Fuel", "float"), ("Money", "int"), ("Reward", "int"), ("Cleared", "bool"), ("State", "int")]

def run():
    out = {}
    names = [x["widgetName"] if isinstance(x, dict) else dict(x)["widgetName"] for x in dict(call(UM + "GetWidgets", widgetBlueprint=WB)["returnValue"])["widgets"]]
    def add(cls, name):
        r = dict(call(UM + "AddWidget", widgetBlueprint=WB, widgetClass=ref("/Script/UMG." + cls), widgetDisplayName=name,
                      parentWidget=ref(T + "Root"), childIndex=-1)["returnValue"])
        return r["widget"], r["slot"]
    def setp(obj, values):
        return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
    def text(wd, s, size, color, typeface="Bold", just="Left"):
        f = json.loads(call(OB + "get_properties", instance=wd, properties=["font"])["returnValue"])["font"]
        f["size"] = size; f["typefaceFontName"] = typeface
        setp(wd, {"text": s, "font": f, "justification": just, "colorAndOpacity": {"specifiedColor": color, "colorUseRule": "UseColor_Specified"},
                  "shadowOffset": {"x": 1, "y": 1}, "shadowColorAndOpacity": {"r": 0, "g": 0, "b": 0, "a": 0.6}})
    def canvas(sl, ax, ay, left, top):
        setp(sl, {"layoutData": {"offsets": {"left": left, "top": top, "right": 0, "bottom": 0},
                                 "anchors": {"minimum": {"x": ax, "y": ay}, "maximum": {"x": ax, "y": ay}},
                                 "alignment": {"x": ax, "y": ay}}, "bAutoSize": True})
    if "FuelText" not in names:
        w, s = add("TextBlock", "FuelText"); text(w, "FUEL 100%", 18, GOLD); canvas(s, 0, 0, 30, 52)
        w, s = add("TextBlock", "RewardText"); text(w, "", 22, GOLD, just="Center"); canvas(s, 0.5, 1, 0, -150)
        for n in ["FuelText", "RewardText"]:
            call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + n), bIsVariable=True)
    have = json.dumps(call(BP + "list_variables", blueprint=WB)["returnValue"])
    for n in ["FuelOk", "FuelLow"]:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=WB, name=n, type_name="LinearColor")
        call(BP + "set_variable_category", blueprint=WB, variable_name=n, category="HUD")
    call(BP + "compile_blueprint", blueprint=WB)
    call(OB + "set_properties", instance=WB, values=json.dumps({"FuelOk": {"R": 0.85, "G": 0.9, "B": 1.0, "A": 1}, "FuelLow": {"R": 1.0, "G": 0.25, "B": 0.2, "A": 1}}))
    h = ref(T + "HelpText")
    setp(h, {"text": "W/S TELEGRAPH   A/D RUDDER   Q/E THRUSTER   C CAMERA   T TIME OF DAY   F ENGINE ROOM (IN PORT)   MOUSE LOOK   SPACE START"})
    try:
        out["fn"] = write_fn(WPATH, "UpdateFuelHUD", PARAMS, CODE, VARMAP)
    except Exception as e:
        out["err"] = str(e)[:2000]
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
