UM = "UMGToolSet.UMGToolSet."
WPATH = "/Game/CruiseShip/UI/WBP_ShipHUD.WBP_ShipHUD"
WB = ref(WPATH)
T = WPATH + ":WidgetTree."
OPS["(SETTEXT "] = "(ウィジェット|SetText(Text) "
OPS["(TXT "] = "(ユーティリティ|テキスト|ToText(String) "
VARMAP = [("WBP_ShipHUD", ["OrderText", "InstrText"])]
CODE = '''
(fn UpdateBridgeHUD (Order Instr)
  (SETTEXT :self OrderText :InText (TXT Order))
  (SETTEXT :self InstrText :InText (TXT Instr)))
'''
def run():
    out = {}
    names = [x["widgetName"] if isinstance(x, dict) else dict(x)["widgetName"] for x in dict(call(UM + "GetWidgets", widgetBlueprint=WB)["returnValue"])["widgets"]]
    def setp(obj, values):
        return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
    for nm, size, col, ax, ay, left, top, just in [("OrderText", 20, {"r": 1.0, "g": 0.85, "b": 0.45, "a": 1}, 0.5, 1.0, 0, -190, "Center"),
                                                  ("InstrText", 15, {"r": 0.75, "g": 0.95, "b": 0.85, "a": 1}, 0.5, 1.0, 0, -30, "Center")]:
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
                                "anchors": {"minimum": {"x": ax, "y": ay}, "maximum": {"x": ax, "y": ay}}, "alignment": {"x": 0.5, "y": 1.0}}, "bAutoSize": True})
        call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + nm), bIsVariable=True)
    setp(ref(T + "HelpText"), {"text": "W/S TELEGRAPH  A/D RUDDER  X MIDSHIPS  Q/E THRUSTER  G TWIN SHAFTS (I/K STBD)  C CAMERA  T TIME  Y WEATHER  R REALISM  F ENGINE ROOM  SPACE START"})
    call(BP + "compile_blueprint", blueprint=WB)
    try:
        out["fn"] = rewrite_fn(WPATH, "UpdateBridgeHUD", [("Order", "string"), ("Instr", "string")], CODE, VARMAP)
    except Exception as e:
        out["err"] = str(e)[:1500]
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
