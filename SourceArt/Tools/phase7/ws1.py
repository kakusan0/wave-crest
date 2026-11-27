UM = "UMGToolSet.UMGToolSet."
P = "/Game/CruiseShip/UI/WBP_EngineWorkshop"
T = P + ".WBP_EngineWorkshop:WidgetTree."
GOLD = {"r": 1.0, "g": 0.72, "b": 0.25, "a": 1.0}
PALE = {"r": 0.85, "g": 0.9, "b": 1.0, "a": 1.0}
NAVY = {"r": 0.01, "g": 0.03, "b": 0.09, "a": 0.72}
STATS = ["最高速度", "加速", "旋回", "燃料消費", "電力"]

def run():
    out = {}
    if call(AS + "exists", path=P)["returnValue"]:
        WB = ref(P + ".WBP_EngineWorkshop")
    else:
        WB = call(UM + "CreateWidgetBlueprint", folderPath="/Game/CruiseShip/UI", assetName="WBP_EngineWorkshop",
                  parentClass=ref("/Script/UMG.UserWidget"))["returnValue"]
    def add(cls, name, parent):
        r = call(UM + "AddWidget", widgetBlueprint=WB, widgetClass=ref("/Script/UMG." + cls), widgetDisplayName=name,
                 parentWidget=parent, childIndex=-1)["returnValue"]
        d = dict(r)
        return d["widget"], d["slot"]
    def setp(obj, values):
        return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
    def text(wd, s, size, color, typeface="Bold", just="Left"):
        f = json.loads(call(OB + "get_properties", instance=wd, properties=["font"])["returnValue"])["font"]
        f["size"] = size
        f["typefaceFontName"] = typeface
        setp(wd, {"text": s, "font": f, "justification": just,
                  "colorAndOpacity": {"specifiedColor": color, "colorUseRule": "UseColor_Specified"},
                  "shadowOffset": {"x": 1, "y": 1}, "shadowColorAndOpacity": {"r": 0, "g": 0, "b": 0, "a": 0.6}})
    def canvas(sl, ax, ay, left, top):
        setp(sl, {"layoutData": {"offsets": {"left": left, "top": top, "right": 0, "bottom": 0},
                                 "anchors": {"minimum": {"x": ax, "y": ay}, "maximum": {"x": ax, "y": ay}},
                                 "alignment": {"x": ax, "y": ay}}, "bAutoSize": True})
    def pad(sl, t=2, b=2, l=0, r=0):
        setp(sl, {"padding": {"left": l, "top": t, "right": r, "bottom": b}})
    V = []
    root = add("CanvasPanel", "Root", None)[0]
    t, s = add("TextBlock", "TitleText", root); text(t, "機関室  ENGINE ROOM", 26, GOLD); canvas(s, 0, 0, 30, 22)
    t, s = add("TextBlock", "MoneyText", root); text(t, "所持金 ¥0", 24, GOLD, just="Right"); canvas(s, 1, 0, -30, 22); V.append("MoneyText")
    # slots
    b, s = add("Border", "SlotPanel", root); setp(b, {"brushColor": NAVY, "padding": {"left": 20, "top": 14, "right": 24, "bottom": 16}}); canvas(s, 0, 0, 30, 80)
    vb = add("VerticalBox", "SlotBox", b)[0]
    t, s = add("TextBlock", "SlotHeader", vb); text(t, "スロット  [↑↓]", 15, GOLD); pad(s, 0, 8)
    for k in range(6):
        t, s = add("TextBlock", "SlotLine%d" % k, vb); text(t, "-", 19, PALE, "Regular"); pad(s, 3, 3); V.append("SlotLine%d" % k)
    # parts
    b, s = add("Border", "PartPanel", root); setp(b, {"brushColor": NAVY, "padding": {"left": 20, "top": 14, "right": 24, "bottom": 16}}); canvas(s, 1, 0, -30, 80)
    vb = add("VerticalBox", "PartBox", b)[0]
    t, s = add("TextBlock", "PartHeader", vb); text(t, "部品  [←→]   B: 購入・装着", 15, GOLD); pad(s, 0, 8)
    for k in range(4):
        t, s = add("TextBlock", "PartLine%d" % k, vb); text(t, "-", 19, PALE, "Regular"); pad(s, 3, 3); V.append("PartLine%d" % k)
    # stats
    b, s = add("Border", "StatPanel", root); setp(b, {"brushColor": NAVY, "padding": {"left": 22, "top": 16, "right": 24, "bottom": 18}}); canvas(s, 0, 1, 30, -30)
    vb = add("VerticalBox", "StatBox", b)[0]
    t, s = add("TextBlock", "MsgText", vb); text(t, "", 18, GOLD); pad(s, 0, 2); V.append("MsgText")
    t, s = add("TextBlock", "ActionText", vb); text(t, "", 15, PALE, "Regular"); pad(s, 0, 10); V.append("ActionText")
    for k, nm in enumerate(STATS):
        hb, hs = add("HorizontalBox", "StatRow%d" % k, vb); pad(hs, 4, 4)
        sb, ss = add("SizeBox", "StatLabelBox%d" % k, hb)
        setp(sb, {"widthOverride": 130, "bOverride_WidthOverride": True}); setp(ss, {"verticalAlignment": "VAlign_Center"})
        t, s2 = add("TextBlock", "StatLabel%d" % k, sb); text(t, nm, 16, PALE)
        sb, ss = add("SizeBox", "StatBarBox%d" % k, hb)
        setp(sb, {"widthOverride": 380, "bOverride_WidthOverride": True}); setp(ss, {"verticalAlignment": "VAlign_Center"})
        bv = add("VerticalBox", "StatBars%d" % k, sb)[0]
        for nmb, col in (("CurBar%d" % k, {"r": 0.55, "g": 0.6, "b": 0.68, "a": 1}), ("PrevBar%d" % k, {"r": 0.1, "g": 0.8, "b": 1.0, "a": 1})):
            pb, ps = add("ProgressBar", nmb, bv)
            setp(pb, {"barFillType": "LeftToRight", "fillColorAndOpacity": col, "percent": 0.5})
            pad(ps, 1, 1); V.append(nmb)
        t, s2 = add("TextBlock", "StatVal%d" % k, hb); text(t, "-", 16, PALE, "Regular"); pad(s2, 0, 0, 18); setp(s2, {"verticalAlignment": "VAlign_Center"}); V.append("StatVal%d" % k)
    t, s = add("TextBlock", "WsHelp", root)
    text(t, "↑↓ スロット   ←→ 部品   B 購入・装着   マウス 視点   F 機関室を出る", 15, PALE, "Regular", "Right"); canvas(s, 1, 1, -30, -30)
    for n in V:
        call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + n), bIsVariable=True)
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
