UM = "UMGToolSet.UMGToolSet."
WPATH = "/Game/CruiseShip/UI/WBP_ShipHUD.WBP_ShipHUD"
WB = ref(WPATH)
T = WPATH + ":WidgetTree."
PALE = {"r": 0.85, "g": 0.92, "b": 1.0, "a": 1.0}
OPS["(SETTEXT "] = "(ウィジェット|SetText(Text) "
OPS["(TXT "] = "(ユーティリティ|テキスト|ToText(String) "
OPS["(REPL "] = "(ユーティリティ|ストリング|Replace "
VARMAP = [("WBP_ShipHUD", ["WeatherText"])]
CODE = '''
(fn UpdateWeatherHUD (Info State)
  (SETTEXT :self WeatherText :InText (TXT (REPL :SourceString (SS :A (APP Info "|Y：天気を選ぶ（港にいる間）") :B Info :bPickA (EQ State 0)) :From "|" :To "
"))))
'''
def run():
    out = {}
    names = [x["widgetName"] if isinstance(x, dict) else dict(x)["widgetName"] for x in dict(call(UM + "GetWidgets", widgetBlueprint=WB)["returnValue"])["widgets"]]
    def setp(obj, values):
        return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
    if "WeatherText" not in names:
        r = dict(call(UM + "AddWidget", widgetBlueprint=WB, widgetClass=ref("/Script/UMG.TextBlock"), widgetDisplayName="WeatherText",
                      parentWidget=ref(T + "Root"), childIndex=-1)["returnValue"])
        w, s = r["widget"], r["slot"]
        f = json.loads(call(OB + "get_properties", instance=w, properties=["font"])["returnValue"])["font"]
        f["size"] = 15; f["typefaceFontName"] = "Regular"
        setp(w, {"text": "", "font": f, "justification": "Left", "colorAndOpacity": {"specifiedColor": PALE, "colorUseRule": "UseColor_Specified"},
                 "shadowOffset": {"x": 1, "y": 1}, "shadowColorAndOpacity": {"r": 0, "g": 0, "b": 0, "a": 0.7}})
        setp(s, {"layoutData": {"offsets": {"left": 30, "top": 86, "right": 0, "bottom": 0},
                                "anchors": {"minimum": {"x": 0, "y": 0}, "maximum": {"x": 0, "y": 0}}, "alignment": {"x": 0, "y": 0}}, "bAutoSize": True})
        call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + "WeatherText"), bIsVariable=True)
    setp(ref(T + "HelpText"), {"text": "W/S TELEGRAPH   A/D RUDDER   Q/E THRUSTER   C CAMERA   T TIME OF DAY   Y WEATHER (IN PORT)   F ENGINE ROOM (IN PORT)   MOUSE LOOK   SPACE START"})
    call(BP + "compile_blueprint", blueprint=WB)
    try:
        out["fn"] = rewrite_fn(WPATH, "UpdateWeatherHUD", [("Info", "string"), ("State", "int")], CODE, VARMAP)
    except Exception as e:
        out["err"] = str(e)[:2000]
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
