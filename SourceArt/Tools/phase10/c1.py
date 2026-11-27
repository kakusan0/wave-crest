UM = "UMGToolSet.UMGToolSet."
P = "/Game/CruiseShip/UI/WBP_Chart"
T = P + ".WBP_Chart:WidgetTree."
GOLD = {"r": 1.0, "g": 0.72, "b": 0.25, "a": 1.0}
PALE = {"r": 0.85, "g": 0.92, "b": 1.0, "a": 1.0}
NAVY = {"r": 0.01, "g": 0.03, "b": 0.09, "a": 0.85}
KEYS = ("左クリック：変針点を追加（線の上なら途中に挿入）／ドラッグで移動　右クリック：削除\n"
        "ホイール：拡大・縮小　矢印キー：移動　[ ]：選んだ点の速度　, .：旋回半径\n"
        "U：自動提案（最短→燃料節約→揺れが少ない→到着時刻）　V：ハーバーラン／自由航海\n"
        "Z：保存先の切り替え　O：保存　L：読み込み（複製は読み込んでから別の番号に保存）\n"
        "J：今の位置から引き直す　N：海面のガイド表示　M：海図を閉じる")


def run():
    out = {}
    if call(AS + "exists", path=P)["returnValue"]:
        WB = ref(P + ".WBP_Chart")
    else:
        WB = call(UM + "CreateWidgetBlueprint", folderPath="/Game/CruiseShip/UI", assetName="WBP_Chart",
                  parentClass=ref("/Script/UMG.UserWidget"))["returnValue"]
    names = [x["widgetName"] if isinstance(x, dict) else dict(x)["widgetName"] for x in dict(call(UM + "GetWidgets", widgetBlueprint=WB)["returnValue"])["widgets"]]
    if "Root" in names:
        return {"exists": names[:5]}

    def add(cls, name, parent):
        d = dict(call(UM + "AddWidget", widgetBlueprint=WB, widgetClass=ref("/Script/UMG." + cls), widgetDisplayName=name,
                      parentWidget=parent, childIndex=-1)["returnValue"])
        return d["widget"], d["slot"]

    def setp(obj, values):
        try:
            return call(OB + "set_properties", instance=obj, values=json.dumps(values))["returnValue"]
        except Exception as e:
            out.setdefault("err", []).append(str(e)[:200])

    def text(wd, s, size, color, typeface="Regular"):
        f = json.loads(call(OB + "get_properties", instance=wd, properties=["font"])["returnValue"])["font"]
        f["size"] = size; f["typefaceFontName"] = typeface
        setp(wd, {"text": s, "font": f, "colorAndOpacity": {"specifiedColor": color, "colorUseRule": "UseColor_Specified"},
                  "shadowOffset": {"x": 1, "y": 1}, "shadowColorAndOpacity": {"r": 0, "g": 0, "b": 0, "a": 0.7}})

    def place(sl, left, top, w=None, h=None):
        setp(sl, {"layoutData": {"offsets": {"left": left, "top": top, "right": w or 0, "bottom": h or 0},
                                 "anchors": {"minimum": {"x": 0, "y": 0}, "maximum": {"x": 0, "y": 0}}, "alignment": {"x": 0, "y": 0}},
                  "bAutoSize": w is None})

    def img(name, parent, w, h, col, left=0, top=0, pivot=(0.5, 0.5)):
        i, s = add("Image", name, parent)
        setp(i, {"colorAndOpacity": col, "renderTransformPivot": {"x": pivot[0], "y": pivot[1]}})
        place(s, left, top, w, h)
        return i, s

    V = []
    root = add("CanvasPanel", "Root", None)[0]
    bg, s = add("Border", "ChartFrame", root)
    setp(bg, {"brushColor": {"r": 0.0, "g": 0.0, "b": 0.0, "a": 0.9}, "padding": {"left": 0, "top": 0, "right": 0, "bottom": 0}})
    place(s, 26, 56, 828, 998)
    clip, s = add("CanvasPanel", "ChartClip", root)
    setp(clip, {"clipping": "ClipToBounds"})
    place(s, 30, 60, 820, 990)
    croot, s = add("CanvasPanel", "ChartRoot", clip)
    setp(croot, {"renderTransformPivot": {"x": 0, "y": 0}})
    place(s, 0, 0, 1080, 1200)
    V.append("ChartRoot")
    ci, s = add("Image", "ChartImg", croot)
    setp(ci, {"brush": {"resourceObject": "/Game/CruiseShip/UI/T_Chart.T_Chart", "imageSize": {"x": 1080, "y": 1200}}})
    place(s, 0, 0, 1080, 1200)
    for k in range(7):
        img("SegLine%d" % k, croot, 100, 5, {"r": 0.2, "g": 1.0, "b": 0.4, "a": 1}, 0, 0, (0.0, 0.5)); V.append("SegLine%d" % k)
    for k in range(8):
        img("WpMark%d" % k, croot, 16, 16, {"r": 1, "g": 1, "b": 1, "a": 1}); V.append("WpMark%d" % k)
        t, s = add("TextBlock", "WpLabel%d" % k, croot); text(t, "WP%d" % k, 14, {"r": 1, "g": 1, "b": 1, "a": 1}, "Bold")
        place(s, 0, 0); V.append("WpLabel%d" % k)
    img("ShipMark", croot, 14, 22, {"r": 1.0, "g": 0.5, "b": 0.05, "a": 1}); V.append("ShipMark")
    panel, s = add("Border", "InfoPanel", root)
    setp(panel, {"brushColor": NAVY, "padding": {"left": 22, "top": 16, "right": 22, "bottom": 16}})
    place(s, 880, 56)
    vb = add("VerticalBox", "InfoBox", panel)[0]
    for nm, txt, size, col, face in [("ChartTitle", "電子海図・航路計画", 24, GOLD, "Bold"), ("InfoText", "", 16, PALE, "Regular"),
                                     ("CheckText", "", 16, PALE, "Regular"), ("CursorText", "", 15, {"r": 0.7, "g": 1, "b": 0.85, "a": 1}, "Regular"),
                                     ("KeysText", KEYS, 13, {"r": 0.75, "g": 0.8, "b": 0.9, "a": 1}, "Regular")]:
        t, s = add("TextBlock", nm, vb); text(t, txt, size, col, face)
        setp(s, {"padding": {"left": 0, "top": 6, "right": 0, "bottom": 8}})
        if nm != "ChartTitle" and nm != "KeysText":
            V.append(nm)
    for n in V:
        call(UM + "ToggleWidgetAsVariable", widgetBlueprint=WB, widget=ref(T + n), bIsVariable=True)
    out["compile"] = call(UM + "CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
