WPATH = "/Game/CruiseShip/UI/WBP_EngineWorkshop.WBP_EngineWorkshop"
WB = ref(WPATH)
OPS["(GT "] = "(ユーティリティ|オペレータ|大なり(>) "
OPS["(LT "] = "(ユーティリティ|オペレータ|小なり(<) "
OPS["(AND "] = "(演算|ブーリアン|ANDBoolean "
OPS["(SS "] = "(ユーティリティ|ストリング|SelectString "
OPS["(APP "] = "(ユーティリティ|ストリング|Append "
OPS["(SETTEXT "] = "(ウィジェット|SetText(Text) "
OPS["(TXT "] = "(ユーティリティ|テキスト|ToText(String) "
OPS["(F1 "] = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 1 :MaximumFractionalDigits 1 :Value "
OPS["(F2 "] = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 2 :MaximumFractionalDigits 2 :Value "
OPS["(F0 "] = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 0 :MaximumFractionalDigits 0 :Value "
OPS["(I2S "] = "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Integer) :Value "
OPS["(OPAC "] = "(ウィジェット|SetRenderOpacity "
OPS["(SELC "] = "(演算|カラー|SelectColor "
OPS["(TCOL "] = "(クラス|テキスト|SetColorandOpacity "
OPS["(MSC "] = "(ユーティリティ|構造体|MakeSlateColor "
W = ["SlotLine%d" % k for k in range(6)] + ["PartLine%d" % k for k in range(4)] + ["MoneyText", "MsgText", "ActionText"] + \
    ["CurBar%d" % k for k in range(5)] + ["PrevBar%d" % k for k in range(5)] + ["StatVal%d" % k for k in range(5)]
VARMAP = [("WBP_EngineWorkshop", W), ("Workshop", ["ColGood", "ColBad", "ColSame"])]

def colorize(k, better, worse):
    return "  (TCOL :self StatVal%d :ColorAndOpacity (MSC :SpecifiedColor (SELC :A ColGood :B (SELC :A ColBad :B ColSame :bPickA %s) :bPickA %s)))\n" % (k, worse, better)

def code():
    c = "(fn UpdateWorkshop (S0 S1 S2 S3 S4 S5 P0 P1 P2 P3 Sel PSel Money Msg Act CS PS CA PA CY PY CF PF CP PP CC PC)\n"
    for k in range(6):
        c += "  (SETTEXT :self SlotLine%d :InText (TXT S%d))\n" % (k, k)
        c += "  (OPAC :self SlotLine%d :InOpacity (SEL :A 1.0 :B 0.5 :bPickA (EQ Sel %d)))\n" % (k, k)
    for k in range(4):
        c += "  (SETTEXT :self PartLine%d :InText (TXT P%d))\n" % (k, k)
        c += "  (OPAC :self PartLine%d :InOpacity (SEL :A 1.0 :B 0.5 :bPickA (EQ PSel %d)))\n" % (k, k)
    c += '  (SETTEXT :self MoneyText :InText (TXT (APP "所持金 ¥" (I2S Money)))))\n'
    c += "  (SETTEXT :self MsgText :InText (TXT Msg))\n"
    c += "  (SETTEXT :self ActionText :InText (TXT Act))\n"
    rows = [("CS", "PS", "(DIV %s 30.0)", "F1", " kn", "hi"), ("CA", "PA", "(演算|Float|SafeDivide :A 30.0 :B %s)", "F0", " 秒（0→最高速度）", "lo"),
            ("CY", "PY", "(DIV %s 3.0)", "F2", " °/秒", "hi"), ("CF", "PF", "(DIV %s 20.0)", "F1", " %/分（全速）", "lo")]
    for k, (cv, pv, norm, fmt, unit, sense) in enumerate(rows):
        c += "  (プログレス|SetPercent :self CurBar%d :InPercent (CLAMPF %s 0.0 1.0))\n" % (k, norm % cv)
        c += "  (プログレス|SetPercent :self PrevBar%d :InPercent (CLAMPF %s 0.0 1.0))\n" % (k, norm % pv)
        c += '  (SETTEXT :self StatVal%d :InText (TXT (APP (APP (APP (%s %s)) "  →  ") (%s %s))) "%s")))\n' % (k, fmt, cv, fmt, pv, unit)
        changed = "(GT (ABSF (SUB %s %s)) 0.01)" % (pv, cv)
        up = "(GT %s %s)" % (pv, cv)
        down = "(LT %s %s)" % (pv, cv)
        better, worse = (up, down) if sense == "hi" else (down, up)
        c += colorize(k, "(AND %s %s)" % (changed, better), "(AND %s %s)" % (changed, worse))
    c += "  (プログレス|SetPercent :self CurBar4 :InPercent (CLAMPF (DIV CP CC) 0.0 1.0))\n"
    c += "  (プログレス|SetPercent :self PrevBar4 :InPercent (CLAMPF (DIV PP PC) 0.0 1.0))\n"
    c += '  (SETTEXT :self StatVal4 :InText (TXT (APP (APP (APP (APP (APP (F0 CP)) " / ") (F0 CC))) " MW  →  ") (APP (APP (F0 PP)) " / ") (F0 PC)))) " MW")))\n'
    c += colorize(4, "(AND (LT PP PC) (GT PC (ADD CC 0.5)))", "(GT PP PC)")
    c += ")\n"
    return c

PARAMS = [("S%d" % k, "string") for k in range(6)] + [("P%d" % k, "string") for k in range(4)] + \
    [("Sel", "int"), ("PSel", "int"), ("Money", "int"), ("Msg", "string"), ("Act", "string")] + \
    [(n, "float") for n in ["CS", "PS", "CA", "PA", "CY", "PY", "CF", "PF", "CP", "PP", "CC", "PC"]]

def run():
    if "UpdateWorkshop" in [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=WB)["returnValue"]]:
        call(BP + "remove_function_graph", blueprint=WB, graph_name="UpdateWorkshop")
        call(BP + "compile_blueprint", blueprint=WB)
    out = {}
    have = json.dumps(call(BP + "list_variables", blueprint=WB)["returnValue"])
    for n, col in (("ColGood", (0.2, 1.0, 0.45)), ("ColBad", (1.0, 0.3, 0.25)), ("ColSame", (0.85, 0.9, 1.0))):
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=WB, name=n, type_name="LinearColor")
        call(BP + "set_variable_category", blueprint=WB, variable_name=n, category="Workshop")
    call(BP + "compile_blueprint", blueprint=WB)
    call(OB + "set_properties", instance=WB, values=json.dumps({"ColGood": {"R": 0.2, "G": 1.0, "B": 0.45, "A": 1}, "ColBad": {"R": 1.0, "G": 0.3, "B": 0.25, "A": 1}, "ColSame": {"R": 0.85, "G": 0.9, "B": 1.0, "A": 1}}))
    src = code()
    out["code_len"] = len(src)
    try:
        out["fn"] = write_fn(WPATH, "UpdateWorkshop", PARAMS, src, VARMAP)
    except Exception as e:
        out["err"] = str(e)[:2500]
    out["compile"] = call("UMGToolSet.UMGToolSet.CompileWidgetBlueprint", widgetBlueprint=WB)["returnValue"]
    return out
