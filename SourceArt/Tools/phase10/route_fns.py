ONLY = RONLY
RP = "/Game/CruiseShip/Blueprints/BP_Route.BP_Route"
RB = ref(RP)
N = 8
SGC = '"/Game/CruiseShip/Blueprints/SG_Route.SG_Route_C"'

CATS = {}
def cat(c, names):
    for n in names:
        CATS[n] = c
cat("Route|Data", ["Count", "Sel", "Drag"] + ["W%s%d" % (f, k) for k in range(N) for f in "XYSR"])
cat("Route|Tuning", ["Draft", "UKC", "OffWarn", "ArriveDist", "DefSpeed", "DefRadius", "TargetTime"])
cat("Route|Map", ["MapX1", "MapY0", "CmPerPx", "GridX0", "GridY0", "Cell", "GridNX", "GridNY", "FMin", "FMax", "TssA", "TssB", "TssHalf", "TssSep"])
cat("Route|View", ["Open", "Zoom", "PanX", "PanY", "OriginX", "OriginY", "Slot", "Kind", "Mode", "GuideOn", "Msg",
                   "ColOk", "ColWarn", "ColBad", "ColSel", "ColWp", "ColEnd", "TmpSX", "TmpSY", "TmpCU", "TmpCV"])
cat("Route|Eval", ["TotDist", "TotTime", "FuelEst", "Danger", "Caution", "Ack", "Rmin", "TmpDepth", "MinD", "HitF", "HitW", "HitS", "Cum",
                   "InfoStr", "CheckStr", "TmpMX", "TmpMY", "TmpAt", "TmpDo", "TmpSpd", "TdX", "TdY", "TL", "NearI", "NearD", "NearK", "NearKD",
                   "IgnoredC"] + ["U%d" % k for k in range(N)] + ["V%d" % k for k in range(N)] + ["SDX", "SDY", "SDot", "PX", "PY", "SAl", "SOf"] + ["%s%d" % (p, k) for k in range(N - 1) for p in ("SD", "SB", "ST", "SF", "SM")] +
    ["%s%d" % (p, k) for k in range(N) for p in ("TF", "TM")])
cat("Route|Nav", ["Leg", "XTE", "NextDist", "NextBrg", "NavStr", "Off", "StartT", "Started", "AckUsed", "RouteBonus", "ResultStr"])
cat("Route|Refs", ["DepthGrid", "ChartUI", "Ship"])
cat("Route|Suggest", ["SugHN", "SugFN"] + ["Sug%s%s%d" % (t, a, k) for t in "HF" for a in "XY" for k in range(N)])
cat("デフォルト", ["WpGuide%d" % k for k in range(N)] + ["SegGuide%d" % k for k in range(N - 1)])
NEWVARS = [("TmpSX", "float"), ("TmpSY", "float"), ("TmpCU", "float"), ("TmpCV", "float"), ("TdX", "float"), ("TdY", "float"), ("TL", "float"),
           ("NearI", "int"), ("NearD", "float"), ("NearK", "int"), ("NearKD", "float"), ("IgnoredC", "int"),
           ("ColOk", "LinearColor"), ("ColWarn", "LinearColor"), ("ColBad", "LinearColor"), ("ColSel", "LinearColor"),
           ("ColWp", "LinearColor"), ("ColEnd", "LinearColor")] + [(n, "float") for n in ("SDX", "SDY", "SDot", "PX", "PY", "SAl", "SOf")] + [("%s%d" % (a, k), "float") for a in "UV" for k in range(N)]
VARMAP = {}
for n, c in CATS.items():
    VARMAP.setdefault(c, []).append(n)
VARMAP = list(VARMAP.items())

for k, v in {"(LT ": "(ユーティリティ|オペレータ|小なり(<) ", "(LE ": "(ユーティリティ|オペレータ|以下(<=) ", "(GT ": "(ユーティリティ|オペレータ|大なり(>) ",
             "(GE ": "(ユーティリティ|オペレータ|以上(>=) ", "(NE ": "(ユーティリティ|オペレータ|等しくない(!=) ", "(AND ": "(演算|ブーリアン|ANDBoolean ",
             "(OR ": "(演算|ブーリアン|ORBoolean ", "(NOT ": "(演算|ブーリアン|NOTBoolean ", "(SELI ": "(演算|Integer|SelectInt ",
             "(SS ": "(ユーティリティ|ストリング|SelectString ", "(APP ": "(ユーティリティ|ストリング|Append ", "(MAXF ": "(演算|Float|Max(Float) ",
             "(MINF ": "(演算|Float|Min(Float) ", "(MKV ": "(演算|ベクター|MakeVector ", "(MKV2 ": "(演算|ベクター2D|MakeVector2D ",
             "(SDIV ": "(演算|Float|SafeDivide ", "(VLEN ": "(演算|ベクター|VectorLength ", "(SELC ": "(演算|カラー|SelectColor ",
             "(TRUNC ": "(演算|Float|Truncate ", "(CLAMPI ": "(演算|Integer|Clamp(Integer) ", "(ATAN2 ": "(演算|三角関数|Atan2(Degrees) ",
             "(TAND ": "(演算|三角関数|Tan(Degrees) ", "(SQRT ": "(演算|Float|Sqrt ", "(OPAC ": "(ウィジェット|SetRenderOpacity ",
             "(VIS ": "(レンダリング|SetVisibility ", "(SETTEXT ": "(ウィジェット|SetText(Text) ", "(TXT ": "(ユーティリティ|テキスト|ToText(String) ",
             "(REPL ": "(ユーティリティ|ストリング|Replace ", "(ROT ": "(演算|ローテータ|MakeRotator "}.items():
    OPS[k] = v


def sv(var, e):
    return "  (変数|%s|Set%s :%s %s)\n" % (CATS[var], var, var, e)


def w(f, k):
    return "W%s%d" % (f, k)


def f0(e):
    return "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 0 :MaximumFractionalDigits 0 :Value %s))" % e


def f1(e):
    return "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 1 :MaximumFractionalDigits 1 :Value %s))" % e


def fi(e):
    return "(ユーティリティ|ストリング|ToString(Integer) %s)" % e


def ss(a, b, c):
    return "(SS :A %s :B %s :bPickA %s)" % (a, b, c)


def sel(a, b, c):
    return "(SEL :A %s :B %s :bPickA %s)" % (a, b, c)


def seli(a, b, c):
    return "(SELI :A %s :B %s :bPickA %s)" % (a, b, c)


def chainf(vals, idx):
    r = vals[-1]
    for k in range(len(vals) - 2, -1, -1):
        r = sel(vals[k], r, "(EQ %s %d)" % (idx, k))
    return r


def mmss(t):
    sec = "(MODF %s 60.0)" % t
    return app(f0("(DIV (SUB %s %s) 60.0)" % (t, sec)), '"分"', f0("(SUB %s (MODF %s 1.0))" % (sec, sec)), '"秒"')


def u_real(k):
    return "(DIV (SUB %s MapY0) CmPerPx)" % w("Y", k)


def v_real(k):
    return "(DIV (SUB MapX1 %s) CmPerPx)" % w("X", k)


def u_of(k):
    return "U%d" % k


def v_of(k):
    return "V%d" % k


def sg(field):
    return "(クラス|BPCruiseShip|%sを取得 :self Ship)" % field


# ------------------------------------------------------------------ evaluate
def evaluate():
    c = "(fn Evaluate ()\n"
    c += "  (bind (tax tay taz) (演算|ベクター|BreakVector :InVec TssA))\n"
    c += "  (bind (tbx tby tbz) (演算|ベクター|BreakVector :InVec TssB))\n"
    c += "  (bind (fax fay faz) (演算|ベクター|BreakVector :InVec FMin))\n"
    c += "  (bind (fbx fby fbz) (演算|ベクター|BreakVector :InVec FMax))\n"
    c += sv("TL", "(VLEN (MKV :X (SUB tbx tax) :Y (SUB tby tay) :Z 0.0))")
    c += sv("TdX", "(SDIV :A (SUB tbx tax) :B TL)") + sv("TdY", "(SDIV :A (SUB tby tay) :B TL)")
    c += sv("Rmin", "(DIV (SDIV :A (MUL %s 51.444) :B (MUL %s 0.017453)) 100.0)" % (sg("MaxSpeedKnots"), sg("MaxYawRate")))
    c += "  (bind wplan (クラス|BPWeatherManager|Planを取得 :self %s))\n" % sg("Wx")
    c += "  (bind chg (クラス|BPWeatherManager|ChangeAfterを取得 :self %s))\n" % sg("Wx")
    for k in range(N):
        c += sv("U%d" % k, u_real(k)) + sv("V%d" % k, v_real(k))
    for v, e in [("Danger", "0"), ("Caution", "0"), ("TotDist", "0.0"), ("TotTime", "0.0"), ("FuelEst", "0.0"), ("Cum", "0.0"), ("Ack", "false")]:
        c += sv(v, e)
    for k in range(N - 1):
        act = "(GT Count %d)" % (k + 1)
        dx = "(SUB %s %s)" % (w("X", k + 1), w("X", k)); dy = "(SUB %s %s)" % (w("Y", k + 1), w("Y", k))
        c += sv("SD%d" % k, sel("(DIV (VLEN (MKV :X %s :Y %s :Z 0.0)) 100.0)" % (dx, dy), "0.0", act))
        c += sv("SB%d" % k, "(MODF (ADD (ATAN2 :Y %s :X %s) 360.0) 360.0)" % (dy, dx))
        c += sv("ST%d" % k, sel("(SDIV :A SD%d :B (MUL (MAXF %s 1.0) 0.5144))" % (k, w("S", k)), "0.0", act))
        c += sv("MinD", "99.0") + sv("HitF", "false") + sv("HitW", "false") + sv("HitS", "false")
        c += sv("SDX", dx) + sv("SDY", dy)
        c += sv("SDot", "(ADD (MUL SDX TdX) (MUL SDY TdY))")
        for j in range(7):
            c += sv("PX", "(ADD %s (MUL SDX %.4f))" % (w("X", k), j / 6.0))
            c += sv("PY", "(ADD %s (MUL SDY %.4f))" % (w("Y", k), j / 6.0))
            c += "  (関数呼び出し|DepthAt :X PX :Y PY)\n"
            c += sv("MinD", "(MINF MinD TmpDepth)")
            c += sv("HitF", "(OR HitF (AND (AND (GE PX fax) (LE PX fbx)) (AND (GE PY fay) (LE PY fby))))")
            c += sv("SAl", "(ADD (MUL (SUB PX tax) TdX) (MUL (SUB PY tay) TdY))")
            c += sv("SOf", "(SUB (MUL (SUB PY tay) TdX) (MUL (SUB PX tax) TdY))")
            inl = "(AND (AND (GE SAl 0.0) (LE SAl TL)) (LE (ABSF SOf) (ADD TssSep TssHalf)))"
            wrong = "(AND (GT (ABSF SOf) TssSep) (OR (AND (GT SOf 0.0) (LT SDot 0.0)) (AND (LT SOf 0.0) (GT SDot 0.0))))"
            c += sv("HitW", "(OR HitW (AND %s %s))" % (inl, wrong))
            c += sv("HitS", "(OR HitS (AND %s (LE (ABSF SOf) TssSep)))" % inl)
        storm = "(EQ wplan 4)"
        late = "(AND (EQ wplan 6) (GT (ADD Cum ST%d) chg))" % k
        shallow = "(LT MinD (ADD Draft UKC))"
        land = "(LT MinD 0.5)"
        danger = "(AND %s (OR %s HitF))" % (act, shallow)
        caution = "(AND %s (OR (OR HitW HitS) (OR %s %s)))" % (act, storm, late)
        c += sv("SF%d" % k, seli("2", seli("1", "0", caution), danger))
        why = app(ss(ss('"陸地にかかる "', app('"浅瀬（最浅 "', f0("MinD"), '" m） "'), land), '""', shallow),
                  ss('"進入禁止区域 "', '""', "HitF"), ss('"分離帯を逆走 "', '""', "HitW"), ss('"分離帯の中央 "', '""', "HitS"),
                  ss('"嵐の中 "', '""', storm), ss('"途中で嵐の予報 "', '""', late))
        c += sv("SM%d" % k, ss(app(ss('"✖ "', '"△ "', danger), '"区間 %d→%d："' % (k, k + 1), why, '"|"'), '""', "(OR %s %s)" % (danger, caution)))
        c += sv("Danger", "(ADD Danger %s)" % seli("1", "0", danger))
        c += sv("Caution", "(ADD Caution %s)" % seli("1", "0", caution))
        c += sv("Cum", "(ADD Cum ST%d)" % k)
        c += sv("TotDist", "(ADD TotDist SD%d)" % k) + sv("TotTime", "(ADD TotTime ST%d)" % k)
        ratio = "(SDIV :A %s :B %s)" % (w("S", k), sg("MaxSpeedKnots"))
        c += sv("FuelEst", "(ADD FuelEst %s)" % sel("(MUL (MUL %s (MUL %s (MUL %s %s))) (DIV ST%d 60.0))" % (sg("FuelUsePerMin"), ratio, ratio, ratio, k), "0.0", act))
    for i in range(1, N - 1):
        act = "(GT Count %d)" % (i + 1)
        dl = "(ABSF (SUB (MODF (ADD (SUB SB%d SB%d) 540.0) 360.0) 180.0))" % (i, i - 1)
        lead = "(MUL %s (TAND (MUL %s 0.5)))" % (w("R", i), dl)
        room = "(MUL (MINF SD%d SD%d) 0.5)" % (i - 1, i)
        small = "(LT %s Rmin)" % w("R", i)
        tight = "(GT %s %s)" % (lead, room)
        uturn = "(GT %s 150.0)" % dl
        danger = "(AND %s %s)" % (act, uturn)
        caution = "(AND %s (OR %s %s))" % (act, small, tight)
        c += sv("TF%d" % i, seli("2", seli("1", "0", caution), danger))
        why = app(ss('"折り返しが急すぎる "', '""', uturn), ss(app('"旋回半径 "', f0(w("R", i)), '" m は小さすぎる（最小 "', f0("Rmin"), '" m） "'), '""', small),
                  ss(app('"角が急で曲がりきれない（"', f0(dl), '"°） "'), '""', tight))
        c += sv("TM%d" % i, ss(app(ss('"✖ "', '"△ "', danger), '"WP%d："' % i, why, '"|"'), '""', "(OR %s %s)" % (danger, caution)))
        c += sv("Danger", "(ADD Danger %s)" % seli("1", "0", danger))
        c += sv("Caution", "(ADD Caution %s)" % seli("1", "0", caution))
    # texts
    lines = []
    for k in range(N - 1):
        line = app('"WP%d→WP%d　"' % (k, k + 1), f1("(DIV SD%d 1000.0)" % k), '" km　"', f0("SB%d" % k), '"°　"', f0(w("S", k)), '" kn　"', mmss("ST%d" % k), '"|"')
        lines.append(ss(line, '""', "(GT Count %d)" % (k + 1)))
    mode = ss('"自由航海（ゲートなし・北東ターミナルへ）"', '"ハーバーラン（ゲート1〜3を通る）"', "(EQ Mode 1)")
    head = app('"ミッション："', mode, '"|保存先：航路"', fi("Slot"), '"　"', "Msg", '"||"')
    tot = app('"|合計 "', f1("(DIV TotDist 1000.0)"), '" km　所要 "', mmss("TotTime"), '"（到着予定：出港の "', mmss("TotTime"), '"後）|燃料の見込み 約 "',
              f0("FuelEst"), '"%　この船の最小旋回半径 "', f0("Rmin"), '" m"')
    selt = ss(app('"||選択中 WP"', fi("Sel"), '"：速度 "', f0(chainf([w("S", k) for k in range(N)], "Sel")), '" kn・旋回半径 "',
                  f0(chainf([w("R", k) for k in range(N)], "Sel")), '" m"'), '""', "(GE Sel 0)")
    c += sv("InfoStr", app(head, *(lines + [tot, selt])))
    probs = [("SM%d" % k) for k in range(N - 1)] + [("TM%d" % i) for i in range(1, N - 1)]
    status = ss('"◎ 問題はありません。出港できます"', ss('"✖ 危険があります。直すまで出港できません"', '"△ 注意があります。Space をもう一度押すと出港します"', "(GT Danger 0)"),
                "(AND (EQ Danger 0) (EQ Caution 0))")
    c += sv("CheckStr", app('"安全チェック（喫水 "', f0("Draft"), '" m＋余裕 "', f0("UKC"), '" m）|"', *(probs + [status])))
    c += "  (関数呼び出し|RefreshChart)\n"
    c += "  (関数呼び出し|RefreshGuides)\n"
    return c + ")\n"


def depth_at():
    c = "(fn DepthAt (X Y)\n"
    c += "  (bind col (CLAMPI (TRUNC (DIV (SUB Y GridY0) Cell)) 0 (SUB GridNX 1)))\n"
    c += "  (bind row (CLAMPI (TRUNC (DIV (SUB X GridX0) Cell)) 0 (SUB GridNY 1)))\n"
    c += "  (bind (t1 d) (関数呼び出し|GetDepthIdx :Idx (ADD (MUL row GridNX) col)))\n"
    c += sv("TmpDepth", "d")
    return c + ")\n"


def wg(name):
    return "(クラス|WBPChart|%sを取得 :self ChartUI)" % name


def setpos(widget, x, y):
    return "  (レイアウト|カンバススロット|SetPosition :self (スロット|SlotasCanvasSlot :Widget %s) :InPosition (MKV2 :X %s :Y %s))\n" % (widget, x, y)


def refresh_chart():
    c = "(fn RefreshChart ()\n"
    c += "  (ウィジェット|トランスフォーム|SetRenderScale :self %s :Scale (MKV2 :X Zoom :Y Zoom))\n" % wg("ChartRoot")
    c += "  (ウィジェット|トランスフォーム|SetRenderTranslation :self %s :Translation (MKV2 :X PanX :Y PanY))\n" % wg("ChartRoot")
    for k in range(N):
        m = wg("WpMark%d" % k)
        c += setpos(m, "(SUB %s 8.0)" % u_of(k), "(SUB %s 8.0)" % v_of(k))
        c += setpos(wg("WpLabel%d" % k), "(ADD %s 10.0)" % u_of(k), "(SUB %s 22.0)" % v_of(k))
        vis = "(SEL :A 1.0 :B 0.0 :bPickA (GT Count %d))" % k
        c += "  (OPAC :self %s :InOpacity %s)\n" % (m, vis)
        c += "  (OPAC :self %s :InOpacity %s)\n" % (wg("WpLabel%d" % k), vis)
        base = "(SELC :A ColBad :B (SELC :A ColWarn :B ColWp :bPickA (EQ TF%d 1)) :bPickA (EQ TF%d 2))" % (k, k)
        endc = "ColEnd" if k == 0 else "(SELC :A ColEnd :B %s :bPickA (EQ Count %d))" % (base, k + 1)
        col = "(SELC :A ColSel :B %s :bPickA (EQ Sel %d))" % (endc, k)
        c += "  (クラス|画像|SetColorandOpacity :self %s :ColorAndOpacity %s)\n" % (m, col)
    for k in range(N - 1):
        s = wg("SegLine%d" % k)
        du = "(SUB %s %s)" % (u_of(k + 1), u_of(k)); dv = "(SUB %s %s)" % (v_of(k + 1), v_of(k))
        c += setpos(s, u_of(k), "(SUB %s 2.5)" % v_of(k))
        c += "  (レイアウト|カンバススロット|SetSize :self (スロット|SlotasCanvasSlot :Widget %s) :InSize (MKV2 :X (VLEN (MKV :X %s :Y %s :Z 0.0)) :Y 5.0))\n" % (s, du, dv)
        c += "  (ウィジェット|トランスフォーム|SetRenderTransformAngle :self %s :Angle (ATAN2 :Y %s :X %s))\n" % (s, dv, du)
        c += "  (OPAC :self %s :InOpacity (SEL :A 1.0 :B 0.0 :bPickA (GT Count %d)))\n" % (s, k + 1)
        c += "  (クラス|画像|SetColorandOpacity :self %s :ColorAndOpacity (SELC :A ColBad :B (SELC :A ColWarn :B ColOk :bPickA (EQ SF%d 1)) :bPickA (EQ SF%d 2)))\n" % (s, k, k)
    c += "  (bind sl (Transformation|GetActorLocation :self Ship))\n"
    c += "  (bind (slx sly slz) (演算|ベクター|BreakVector :InVec sl))\n"
    c += setpos(wg("ShipMark"), "(SUB (DIV (SUB sly MapY0) CmPerPx) 7.0)", "(SUB (DIV (SUB MapX1 slx) CmPerPx) 11.0)")
    c += "  (bind (srr srp sry) (演算|ローテータ|BreakRotator :InRot (Transformation|GetActorRotation :self Ship)))\n"
    c += "  (ウィジェット|トランスフォーム|SetRenderTransformAngle :self %s :Angle sry)\n" % wg("ShipMark")
    c += '  (SETTEXT :self %s :InText (TXT (REPL :SourceString InfoStr :From "|" :To "\n")))\n' % wg("InfoText")
    c += '  (SETTEXT :self %s :InText (TXT (REPL :SourceString CheckStr :From "|" :To "\n")))\n' % wg("CheckText")
    return c + ")\n"


def refresh_guides():
    c = "(fn RefreshGuides ()\n"
    for k in range(N):
        g = "WpGuide%d" % k
        c += "  (Transformation|SetWorldLocation :self %s :NewLocation (MKV :X %s :Y %s :Z 0.0))\n" % (g, w("X", k), w("Y", k))
        c += "  (VIS :self %s :bNewVisibility (AND GuideOn (GT Count %d)) :bPropagateToChildren false)\n" % (g, k)
    for k in range(N - 1):
        g = "SegGuide%d" % k
        c += "  (Transformation|SetWorldLocation :self %s :NewLocation (MKV :X %s :Y %s :Z 40.0))\n" % (g, w("X", k), w("Y", k))
        c += "  (Transformation|SetWorldRotation :self %s :NewRotation (ROT 0.0 0.0 SB%d))\n" % (g, k)
        c += "  (Transformation|SetWorldScale3D :self %s :NewScale (MKV :X (MAXF SD%d 1.0) :Y 4.0 :Z 1.0))\n" % (g, k)
        c += "  (VIS :self %s :bNewVisibility (AND GuideOn (GT Count %d)) :bPropagateToChildren false)\n" % (g, k + 1)
    return c + ")\n"


def mouse_world():
    c = "(fn MouseWorld ()\n"
    c += "  (bind (tm m) (ビューポート|GetMousePositiononViewport))\n"
    c += "  (bind (mx my) (演算|ベクター2D|BreakVector2D :InVec m))\n"
    c += sv("TmpSX", "mx") + sv("TmpSY", "my")
    c += sv("TmpCU", "(SDIV :A (SUB (SUB mx OriginX) PanX) :B Zoom)")
    c += sv("TmpCV", "(SDIV :A (SUB (SUB my OriginY) PanY) :B Zoom)")
    c += sv("TmpMX", "(SUB MapX1 (MUL TmpCV CmPerPx))")
    c += sv("TmpMY", "(ADD MapY0 (MUL TmpCU CmPerPx))")
    return c + ")\n"


def nearest():
    c = sv("NearI", "-1") + sv("NearD", "1000000.0")
    for k in range(N):
        d = sel("(VLEN (MKV :X (SUB %s TmpCU) :Y (SUB %s TmpCV) :Z 0.0))" % (u_of(k), v_of(k)), "1000000.0", "(GT Count %d)" % k)
        c += sv("NearI", seli(str(k), "NearI", "(LT %s NearD)" % d))
        c += sv("NearD", "(MINF %s NearD)" % d)
    return c


def nearest_seg():
    c = sv("NearK", "-1") + sv("NearKD", "1000000.0")
    for k in range(N - 1):
        au, av, bu, bv = u_of(k), v_of(k), u_of(k + 1), v_of(k + 1)
        du = "(SUB %s %s)" % (bu, au); dv = "(SUB %s %s)" % (bv, av)
        t = "(CLAMPF (SDIV :A (ADD (MUL (SUB TmpCU %s) %s) (MUL (SUB TmpCV %s) %s)) :B (ADD (MUL %s %s) (MUL %s %s))) 0.0 1.0)" % (au, du, av, dv, du, du, dv, dv)
        d = sel("(VLEN (MKV :X (SUB (ADD %s (MUL %s %s)) TmpCU) :Y (SUB (ADD %s (MUL %s %s)) TmpCV) :Z 0.0))" % (au, du, t, av, dv, t), "1000000.0",
                "(GT Count %d)" % (k + 1))
        c += sv("NearK", seli(str(k), "NearK", "(LT %s NearKD)" % d))
        c += sv("NearKD", "(MINF %s NearKD)" % d)
    return c


def chart_press():
    c = "(fn ChartPress ()\n  (関数呼び出し|MouseWorld)\n" + nearest() + nearest_seg()
    hitwp = "(AND Open (LT NearD (SDIV :A 14.0 :B Zoom)))"
    hitseg = "(LT NearKD (SDIV :A 10.0 :B Zoom))"
    c += sv("TmpDo", "(AND (AND Open (NOT %s)) (LT Count %d))" % (hitwp, N))
    c += sv("TmpAt", seli("(ADD NearK 1)", "(SUB Count 1)", hitseg))
    c += sv("TmpSpd", chainf([w("S", k) for k in range(N)], "(SUB TmpAt 1)"))
    c += sv("Sel", seli("NearI", seli("TmpAt", "Sel", "TmpDo"), hitwp))
    c += sv("Drag", "(OR (AND %s (AND (GT NearI 0) (LT NearI (SUB Count 1)))) TmpDo)" % hitwp)
    for i in range(N - 1, 0, -1):
        for f in "XYSR":
            c += sv(w(f, i), sel(w(f, i - 1), w(f, i), "(AND TmpDo (LT TmpAt %d))" % i))
    for i in range(1, N):
        for f, e in (("X", "TmpMX"), ("Y", "TmpMY"), ("S", "TmpSpd"), ("R", "DefRadius")):
            c += sv(w(f, i), sel(e, w(f, i), "(AND TmpDo (EQ TmpAt %d))" % i))
    c += sv("Count", "(ADD Count %s)" % seli("1", "0", "TmpDo"))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def chart_hold():
    c = "(fn ChartHold ()\n  (関数呼び出し|MouseWorld)\n"
    for i in range(1, N - 1):
        cond = "(AND (AND Drag Open) (EQ Sel %d))" % i
        c += sv(w("X", i), sel("TmpMX", w("X", i), cond)) + sv(w("Y", i), sel("TmpMY", w("Y", i), cond))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def chart_release():
    return "(fn ChartRelease ()\n" + sv("Drag", "false") + ")\n"


def chart_delete():
    c = "(fn ChartDelete ()\n  (関数呼び出し|MouseWorld)\n" + nearest()
    c += sv("TmpDo", "(AND (AND Open (LT NearD (SDIV :A 14.0 :B Zoom))) (AND (GT NearI 0) (LT NearI (SUB Count 1))))")
    c += sv("TmpAt", "NearI")
    for i in range(1, N - 1):
        for f in "XYSR":
            c += sv(w(f, i), sel(w(f, i + 1), w(f, i), "(AND TmpDo (LE TmpAt %d))" % i))
    c += sv("Count", "(SUB Count %s)" % seli("1", "0", "TmpDo"))
    c += sv("Sel", seli("-1", "Sel", "TmpDo"))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def chart_zoom():
    c = "(fn ChartZoom (Value)\n  (関数呼び出し|MouseWorld)\n"
    nz = "(CLAMPF (MUL Zoom (ADD (MUL Value 0.12) 1.0)) 0.35 2.5)"
    c += sv("PanX", sel("(SUB (SUB TmpSX OriginX) (MUL TmpCU %s))" % nz, "PanX", "Open"))
    c += sv("PanY", sel("(SUB (SUB TmpSY OriginY) (MUL TmpCV %s))" % nz, "PanY", "Open"))
    c += sv("Zoom", sel(nz, "Zoom", "Open"))
    c += "  (関数呼び出し|RefreshChart)\n"
    return c + ")\n"


def chart_pan():
    c = "(fn ChartPan (DX DY)\n"
    c += sv("PanX", sel("(SUB PanX (MUL DX 80.0))", "PanX", "Open"))
    c += sv("PanY", sel("(ADD PanY (MUL DY 80.0))", "PanY", "Open"))
    c += "  (関数呼び出し|RefreshChart)\n"
    return c + ")\n"


def adj_sel():
    c = "(fn AdjSel (DS DR)\n"
    for i in range(N):
        cond = "(AND Open (EQ Sel %d))" % i
        c += sv(w("S", i), sel("(CLAMPF (ADD %s DS) 3.0 24.0)" % w("S", i), w("S", i), cond))
        c += sv(w("R", i), sel("(CLAMPF (ADD %s (MUL DR 100.0)) 200.0 2000.0)" % w("R", i), w("R", i), cond))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def toggle_chart():
    c = "(fn ToggleChart ()\n"
    c += sv("Open", "(NOT Open)")
    c += "  (OPAC :self ChartUI :InOpacity (SEL :A 1.0 :B 0.0 :bPickA Open))\n"
    c += "  (クラス|プレイヤーコントローラー|SetShowMouseCursor :self (ゲーム|GetPlayerController :PlayerIndex 0) :bShowMouseCursor Open)\n"
    c += sv("Msg", '""')
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def setup():
    c = "(fn Setup ()\n"
    c += '  (bind (t1 sa) (アクタ|GetActorOfClass :ActorClass "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C"))\n'
    c += "  (bind (c1 c2 shp) (ユーティリティ|Casting|CastToBP_CruiseShip :Object sa))\n"
    c += sv("Ship", "shp")
    c += "  (bind pc (ゲーム|GetPlayerController :PlayerIndex 0))\n"
    c += '  (bind (t9 wdg) (ユーザーインターフェース|ウィジェットを作成 :Class "/Game/CruiseShip/UI/WBP_Chart.WBP_Chart_C" :OwningPlayer pc))\n'
    c += sv("ChartUI", "wdg")
    c += "  (UI|ビューポート|AddtoViewport :self ChartUI :ZOrder 5)\n"
    c += '  (ウィジェット|SetVisibility :self ChartUI :InVisibility "HitTestInvisible")\n'
    c += "  (OPAC :self ChartUI :InOpacity 0.0)\n"
    c += '  (入力|SetInputModeGameAndUI :PlayerController pc :InMouseLockMode "DoNotLock" :bHideCursorDuringCapture false)\n'
    c += sv("Kind", "0")
    c += "  (関数呼び出し|Suggest)\n"
    c += sv("Msg", '""')
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def suggest():
    c = "(fn Suggest ()\n"
    c += "  (bind fm (EQ Mode 1))\n"
    c += sv("Count", seli("SugFN", "SugHN", "fm"))
    for k in range(N):
        c += sv(w("X", k), sel("SugFX%d" % k, "SugHX%d" % k, "fm")) + sv(w("Y", k), sel("SugFY%d" % k, "SugHY%d" % k, "fm"))
    base = chainf(["18.0", "12.0", "11.0", "15.0"], "Kind")
    rad = sel("900.0", "DefRadius", "(EQ Kind 2)")
    for k in range(N):
        c += sv(w("S", k), "(MINF %s 10.0)" % base if k == 0 else sel("6.0", base, "(EQ Count %d)" % (k + 2)))
        c += sv(w("R", k), rad)
    c += sv("Sel", "-1")
    c += "  (関数呼び出し|Evaluate)\n"
    eta = "(CLAMPF (SDIV :A (SDIV :A TotDist :B TargetTime) :B 0.5144) 5.0 21.0)"
    for k in range(1, N):
        c += sv(w("S", k), sel(eta, w("S", k), "(AND (EQ Kind 3) (GT Count %d))" % (k + 2)))
    c += sv("Msg", app('"自動提案："', chainf(['"最短"', '"燃料節約"', '"揺れが少ない"', '"到着時刻に合わせる"'], "Kind")))
    c += sv("Kind", "(MODI (ADD Kind 1) 4)")
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def toggle_mode():
    c = "(fn ToggleMode ()\n"
    c += sv("Mode", seli("(SUB 1 Mode)", "Mode", "(AND Open (NOT Started))"))
    c += sv("Kind", "0")
    c += "  (関数呼び出し|Suggest)\n"
    return c + ")\n"


def cycle_slot():
    return "(fn CycleSlot ()\n" + sv("Slot", "(ADD (MODI Slot 3) 1)") + sv("Msg", app('"保存先を 航路"', fi("Slot"), '" にしました"')) + "  (関数呼び出し|Evaluate)\n)\n"


def save_route():
    c = "(fn SaveRoute ()\n"
    c += "  (bind (t1 obj) (ゲームセーブ|CreateSaveGameObject :SaveGameClass %s))\n" % SGC
    c += "  (bind (c1 c2 s) (ユーティリティ|Casting|CastToSG_Route :Object obj))\n"
    c += "  (クラス|SGRoute|SetCount :self s :Count Count)\n  (クラス|SGRoute|SetMode :self s :Mode Mode)\n"
    for k in range(N):
        for f in "XYSR":
            c += "  (クラス|SGRoute|SetW%s%d :self s :W%s%d %s)\n" % (f, k, f, k, w(f, k))
    c += '  (ゲームセーブ|SaveGametoSlot :SaveGameObject obj :SlotName (APP "Route" %s) :UserIndex 0)\n' % fi("Slot")
    c += sv("Msg", app('"航路"', fi("Slot"), '" に保存しました"'))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def load_route():
    c = "(fn LoadRoute ()\n"
    c += sv("Msg", app('"航路"', fi("Slot"), '" には保存がありません"'))
    c += "  (関数呼び出し|Evaluate)\n"
    c += '  (bind (t2 ld) (ゲームセーブ|LoadGamefromSlot :SlotName (APP "Route" %s) :UserIndex 0))\n' % fi("Slot")
    c += "  (bind (c1 c2 s) (ユーティリティ|Casting|CastToSG_Route :Object ld))\n"
    c += sv("Count", "(クラス|SGRoute|Countを取得 :self s)") + sv("Mode", "(クラス|SGRoute|Modeを取得 :self s)")
    for k in range(N):
        for f in "XYSR":
            c += sv(w(f, k), "(クラス|SGRoute|W%s%dを取得 :self s)" % (f, k))
    c += sv("Sel", "-1")
    c += sv("Msg", app('"航路"', fi("Slot"), '" を読み込みました"'))
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def replan():
    c = "(fn Replan ()\n"
    c += "  (bind sl (Transformation|GetActorLocation :self Ship))\n"
    c += "  (bind (slx sly slz) (演算|ベクター|BreakVector :InVec sl))\n"
    c += sv("TmpAt", seli("(SUB Leg 1)", "0", "Started"))
    for i in range(1, N):
        for f in "XYSR":
            vals = [w(f, min(i + s, N - 1)) for s in range(N)]
            c += sv(w(f, i), chainf(vals, "TmpAt"))
    c += sv("WX0", "slx") + sv("WY0", "sly")
    c += sv("Count", "(SUB Count TmpAt)")
    c += sv("Leg", "1")
    c += sv("Msg", '"今の位置から航路を引き直しました"')
    c += "  (関数呼び出し|Evaluate)\n"
    return c + ")\n"


def toggle_guide():
    return "(fn ToggleGuide ()\n" + sv("GuideOn", "(NOT GuideOn)") + "  (関数呼び出し|RefreshGuides)\n)\n"


def note_start():
    c = "(fn NoteStart (Tried Began)\n"
    c += sv("IgnoredC", seli("Caution", "IgnoredC", "Began"))
    c += sv("Ack", "(AND Tried (GT Caution 0))")
    c += sv("StartT", sel("(ユーティリティ|タイム|GetGameTimeinSeconds)", "StartT", "Began"))
    c += sv("Started", "(OR Started Began)")
    c += sv("Leg", seli("1", "Leg", "Began"))
    return c + ")\n"


def finish_voyage():
    c = "(fn FinishVoyage ()\n"
    c += "  (bind el (SUB (ユーティリティ|タイム|GetGameTimeinSeconds) StartT))\n"
    c += "  (bind err (SUB el TotTime))\n"
    c += sv("RouteBonus", ("(MAXF (SUB (ADD 1.0 (SEL :A 0.1 :B 0.0 :bPickA (LT (ABSF err) 60.0))) (MUL CHAINIGN 0.05)) 0.8)").replace("CHAINIGN", chainf(["%d.0" % n for n in range(8)], "IgnoredC")))
    c += sv("ResultStr", app('"到着予定との差 "', ss('"遅れ "', '"早着 "', "(GT err 0.0)"), mmss("(ABSF err)"), '"　燃料 "',
                             f0("(SUB 100.0 %s)" % sg("Fuel")), '"%（見込み "', f0("FuelEst"), '"%）　注意の無視 "', fi("IgnoredC"),
                             '" 件　→ 航路の評価 ×"', f1("RouteBonus")))
    return c + ")\n"


def nav_tick():
    c = "(fn NavTick (DeltaSeconds)\n"
    c += "  (bind sl (Transformation|GetActorLocation :self Ship))\n"
    c += "  (bind (px py pz) (演算|ベクター|BreakVector :InVec sl))\n"
    ax = chainf([w("X", k) for k in range(N)], "(SUB Leg 1)"); ay = chainf([w("Y", k) for k in range(N)], "(SUB Leg 1)")
    bx = chainf([w("X", k) for k in range(N)], "Leg"); by = chainf([w("Y", k) for k in range(N)], "Leg")
    c += "  (bind ax %s)\n  (bind ay %s)\n  (bind bx %s)\n  (bind by %s)\n" % (ax, ay, bx, by)
    c += "  (bind ln (MAXF (VLEN (MKV :X (SUB bx ax) :Y (SUB by ay) :Z 0.0)) 1.0))\n"
    c += "  (bind al (SDIV :A (ADD (MUL (SUB px ax) (SUB bx ax)) (MUL (SUB py ay) (SUB by ay))) :B ln))\n"
    c += sv("XTE", "(DIV (SDIV :A (SUB (MUL (SUB bx ax) (SUB py ay)) (MUL (SUB by ay) (SUB px ax))) :B ln) 100.0)")
    c += sv("NextDist", "(DIV (VLEN (MKV :X (SUB bx px) :Y (SUB by py) :Z 0.0)) 100.0)")
    c += sv("NextBrg", "(MODF (ADD (ATAN2 :Y (SUB by py) :X (SUB bx px)) 360.0) 360.0)")
    c += sv("Leg", seli("(ADD Leg 1)", "Leg", "(AND (AND Started (LT Leg (SUB Count 1))) (OR (LT NextDist ArriveDist) (GT al ln)))"))
    c += "  (bind ms %s)\n" % sg("MissionState")
    c += sv("Off", "(AND (EQ ms 1) (GT (ABSF XTE) OffWarn))")
    run = app('"航路：WP"', fi("Leg"), '" まで "', f1("(DIV NextDist 1000.0)"), '" km・針路 "', f0("NextBrg"), '"°・横ずれ "',
              ss('"右 "', '"左 "', "(GT XTE 0.0)"), f0("(ABSF XTE)"), '" m"',
              ss(app('"　⚠ 航路から "', f0("(ABSF XTE)"), '" m 外れています（このまま戻るか、M→J で今の位置から引き直す）"'), '""', "Off"))
    port = ss('"✖ 航路に危険があります：出港できません（M で海図を開いて直す）"',
              ss('"△ 航路に注意があります：Space をもう一度押すと出港します（M で海図）"', app('"航路：WP0→WP"', fi("(SUB Count 1)"), '"　"',
                 f1("(DIV TotDist 1000.0)"), '" km・所要 "', mmss("TotTime"), '"（M で海図を開いて航路を決める）"'), "(GT Caution 0)"), "(GT Danger 0)")
    c += sv("NavStr", ss(run, ss("ResultStr", "port", "(EQ ms 2)"), "(EQ ms 1)"))
    c += "  (クラス|WBPShipHUD|UpdateRouteHUD :self %s :Info NavStr)\n" % sg("HUD")
    c += "  (関数呼び出し|MouseWorld)\n"
    c += "  (関数呼び出し|DepthAt :X TmpMX :Y TmpMY)\n"
    c += ("  (SETTEXT :self %s :InText (TXT %s))\n" % (wg("CursorText"), app('"カーソル：北 "', f1("(DIV TmpMX 100000.0)"), '" km・東 "',
                                                                              f1("(DIV TmpMY 100000.0)"), '" km・水深 "',
                                                                              ss('"陸地"', app(f0("TmpDepth"), '" m"'), "(LT TmpDepth 0.0)"))))
    c += "  (bind (srr srp sry) (演算|ローテータ|BreakRotator :InRot (Transformation|GetActorRotation :self Ship)))\n"
    c += setpos(wg("ShipMark"), "(SUB (DIV (SUB py MapY0) CmPerPx) 7.0)", "(SUB (DIV (SUB MapX1 px) CmPerPx) 11.0)")
    c += "  (ウィジェット|トランスフォーム|SetRenderTransformAngle :self %s :Angle sry)\n" % wg("ShipMark")
    return c + ")\n"


FNS = [("DepthAt", [("X", "float"), ("Y", "float")], depth_at), ("RefreshChart", [], refresh_chart), ("RefreshGuides", [], refresh_guides),
       ("MouseWorld", [], mouse_world), ("Evaluate", [], evaluate), ("ChartPress", [], chart_press), ("ChartHold", [], chart_hold),
       ("ChartRelease", [], chart_release), ("ChartDelete", [], chart_delete), ("ChartZoom", [("Value", "float")], chart_zoom),
       ("ChartPan", [("DX", "float"), ("DY", "float")], chart_pan), ("AdjSel", [("DS", "float"), ("DR", "float")], adj_sel),
       ("Suggest", [], suggest), ("ToggleChart", [], toggle_chart), ("ToggleMode", [], toggle_mode), ("CycleSlot", [], cycle_slot),
       ("SaveRoute", [], save_route), ("LoadRoute", [], load_route), ("Replan", [], replan), ("ToggleGuide", [], toggle_guide),
       ("NoteStart", [("Tried", "bool"), ("Began", "bool")], note_start), ("FinishVoyage", [], finish_voyage),
       ("NavTick", [("DeltaSeconds", "float")], nav_tick), ("Setup", [], setup)]


def build_getter():
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=RB)["returnValue"]]
    if "GetDepthIdx" in names:
        return "exists"
    g = call(BP + "add_function_graph", blueprint=RB, graph_name="GetDepthIdx")["returnValue"]
    call(BP + "add_function_param", graph=g, param_name="Idx", param_type="int", input_param=True)
    call(BP + "add_function_param", graph=g, param_name="D", param_type="float", input_param=False)
    nodes = call(BP + "find_nodes", graph=g, title="")["returnValue"]
    infos = [dict(i) for i in call(BP + "get_node_infos", nodes=nodes)["returnValue"]]
    entry = [i for i in infos if "execute" not in [dict(p)["name"] for p in i["input_pins"]]][0]
    ret = [i for i in infos if "execute" in [dict(p)["name"] for p in i["input_pins"]]][0]
    eo = {dict(p)["name"]: dict(p)["pin_id"] for p in entry["output_pins"]}
    ri = {dict(p)["name"]: dict(p)["pin_id"] for p in ret["input_pins"]}
    gv = call(BP + "create_node", graph=g, type_id="変数|Route|Refs|DepthGridを取得", pos={"x": 100, "y": 200})["returnValue"]
    gvo = dict(dict(call(BP + "get_node_infos", nodes=[gv])["returnValue"][0])["output_pins"][0])
    ag = call(BP + "create_node", graph=g, type_id="ユーティリティ|配列|(コピー)を取得", pos={"x": 300, "y": 200})["returnValue"]
    a = dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])
    call(BP + "connect_pins", output_pin=gvo["pin_id"], input_pin={dict(p)["name"]: dict(p)["pin_id"] for p in a["input_pins"]}["Array"])
    a = dict(call(BP + "get_node_infos", nodes=[ag])["returnValue"][0])
    ai = {dict(p)["name"]: dict(p)["pin_id"] for p in a["input_pins"]}
    ao = {dict(p)["name"]: dict(p)["pin_id"] for p in a["output_pins"]}
    call(BP + "connect_pins", output_pin=eo["Idx"], input_pin=ai["Dimension 1"])
    call(BP + "connect_pins", output_pin=ao["Output"], input_pin=ri["D"])
    call(BP + "connect_pins", output_pin=eo["then"], input_pin=ri["execute"])
    return "built"


def run():
    out = {}
    have = json.dumps(call(BP + "list_variables", blueprint=RB)["returnValue"])
    for n, t in NEWVARS:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=RB, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=RB, variable_name=n, category=CATS[n])
    try:
        call(BP + "compile_blueprint", blueprint=RB)
    except Exception:
        pass
    call(OB + "set_properties", instance=RB, values=json.dumps({
        "ColOk": {"R": 0.2, "G": 1.0, "B": 0.4, "A": 1}, "ColWarn": {"R": 1.0, "G": 0.8, "B": 0.1, "A": 1}, "ColBad": {"R": 1.0, "G": 0.15, "B": 0.1, "A": 1},
        "ColSel": {"R": 0.2, "G": 0.9, "B": 1.0, "A": 1}, "ColWp": {"R": 1.0, "G": 1.0, "B": 1.0, "A": 1}, "ColEnd": {"R": 1.0, "G": 0.6, "B": 0.1, "A": 1}}))
    if not ONLY or "GetDepthIdx" in ONLY:
        out["GetDepthIdx"] = build_getter()
    # create all graphs first so calls resolve regardless of order
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=RB)["returnValue"]]
    for name, params, gen in FNS:
        if name not in names:
            g = call(BP + "add_function_graph", blueprint=RB, graph_name=name)["returnValue"]
            for pn, pt in params:
                call(BP + "add_function_param", graph=g, param_name=pn, param_type=pt, input_param=True)
    for name, params, gen in FNS:
        if ONLY and name not in ONLY:
            continue
        try:
            out[name] = rewrite_fn(RP, name, params, gen(), VARMAP)
        except Exception as e:
            out[name] = "ERR " + str(e)[:900]
    try:
        call(BP + "compile_blueprint", blueprint=RB)
        out["compile"] = "ok"
    except Exception as e:
        out["compile"] = "ERR " + str(e)[:1500]
    return out
