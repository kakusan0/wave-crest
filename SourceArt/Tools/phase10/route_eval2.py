
# ---- split evaluation (replaces evaluate(); appended after route_fns.py) ----
cat("Route|Eval", ["OD", "OB", "OT", "OF", "OM", "OTF", "OTM"])
NEWVARS += [("OD", "float"), ("OB", "float"), ("OT", "float"), ("OF", "int"), ("OM", "string"), ("OTF", "int"), ("OTM", "string")]
VARMAP = {}
for _n, _c in CATS.items():
    VARMAP.setdefault(_c, []).append(_n)
VARMAP = list(VARMAP.items())


def eval_seg():
    c = "(fn EvalSeg (AX AY BX BY Spd Act Idx)\n"
    c += "  (bind (tax tay taz) (演算|ベクター|BreakVector :InVec TssA))\n"
    c += "  (bind (fax fay faz) (演算|ベクター|BreakVector :InVec FMin))\n"
    c += "  (bind (fbx fby fbz) (演算|ベクター|BreakVector :InVec FMax))\n"
    c += "  (bind wplan (クラス|BPWeatherManager|Planを取得 :self %s))\n" % sg("Wx")
    c += "  (bind chg (クラス|BPWeatherManager|ChangeAfterを取得 :self %s))\n" % sg("Wx")
    c += sv("SDX", "(SUB BX AX)") + sv("SDY", "(SUB BY AY)")
    c += sv("OD", sel("(DIV (VLEN (MKV :X SDX :Y SDY :Z 0.0)) 100.0)", "0.0", "Act"))
    c += sv("OB", "(MODF (ADD (ATAN2 :Y SDY :X SDX) 360.0) 360.0)")
    c += sv("OT", sel("(SDIV :A OD :B (MUL (MAXF Spd 1.0) 0.5144))", "0.0", "Act"))
    c += sv("MinD", "99.0") + sv("HitF", "false") + sv("HitW", "false") + sv("HitS", "false")
    c += sv("SDot", "(ADD (MUL SDX TdX) (MUL SDY TdY))")
    for j in range(7):
        c += sv("PX", "(ADD AX (MUL SDX %.4f))" % (j / 6.0))
        c += sv("PY", "(ADD AY (MUL SDY %.4f))" % (j / 6.0))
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
    late = "(AND (EQ wplan 6) (GT (ADD Cum OT) chg))"
    shallow = "(LT MinD (ADD Draft UKC))"
    land = "(LT MinD 0.5)"
    danger = "(AND Act (OR %s HitF))" % shallow
    caution = "(AND Act (OR (OR HitW HitS) (OR %s %s)))" % (storm, late)
    c += sv("OF", seli("2", seli("1", "0", caution), danger))
    why = app(ss(ss('"陸地にかかる "', app('"浅瀬（最浅 "', f0("MinD"), '" m） "'), land), '""', shallow),
              ss('"進入禁止区域 "', '""', "HitF"), ss('"分離帯を逆走 "', '""', "HitW"), ss('"分離帯の中央 "', '""', "HitS"),
              ss('"嵐の中 "', '""', storm), ss('"途中で嵐の予報 "', '""', late))
    c += sv("OM", ss(app(ss('"✖ "', '"△ "', danger), '"区間 "', fi("Idx"), '"→"', fi("(ADD Idx 1)"), '"："', why, '"|"'), '""',
                     "(OR %s %s)" % (danger, caution)))
    c += sv("Cum", "(ADD Cum OT)")
    return c + ")\n"


def eval_turn():
    c = "(fn EvalTurn (PB NB PD ND R Act Idx)\n"
    dl = "(ABSF (SUB (MODF (ADD (SUB NB PB) 540.0) 360.0) 180.0))"
    lead = "(MUL R (TAND (MUL %s 0.5)))" % dl
    room = "(MUL (MINF PD ND) 0.5)"
    small = "(LT R Rmin)"
    tight = "(GT %s %s)" % (lead, room)
    uturn = "(GT %s 150.0)" % dl
    danger = "(AND Act %s)" % uturn
    caution = "(AND Act (OR %s %s))" % (small, tight)
    c += sv("OTF", seli("2", seli("1", "0", caution), danger))
    why = app(ss('"折り返しが急すぎる "', '""', uturn), ss(app('"旋回半径 "', f0("R"), '" m は小さすぎる（最小 "', f0("Rmin"), '" m） "'), '""', small),
              ss(app('"角が急で曲がりきれない（"', f0(dl), '"°） "'), '""', tight))
    c += sv("OTM", ss(app(ss('"✖ "', '"△ "', danger), '"WP"', fi("Idx"), '"："', why, '"|"'), '""', "(OR %s %s)" % (danger, caution)))
    return c + ")\n"


def evaluate():
    c = "(fn Evaluate ()\n"
    c += "  (bind (tax tay taz) (演算|ベクター|BreakVector :InVec TssA))\n"
    c += "  (bind (tbx tby tbz) (演算|ベクター|BreakVector :InVec TssB))\n"
    c += sv("TL", "(VLEN (MKV :X (SUB tbx tax) :Y (SUB tby tay) :Z 0.0))")
    c += sv("TdX", "(SDIV :A (SUB tbx tax) :B TL)") + sv("TdY", "(SDIV :A (SUB tby tay) :B TL)")
    c += sv("Rmin", "(DIV (SDIV :A (MUL %s 51.444) :B (MUL %s 0.017453)) 100.0)" % (sg("MaxSpeedKnots"), sg("MaxYawRate")))
    for k in range(N):
        c += sv("U%d" % k, u_real(k)) + sv("V%d" % k, v_real(k))
    for v, e in [("Danger", "0"), ("Caution", "0"), ("TotDist", "0.0"), ("TotTime", "0.0"), ("FuelEst", "0.0"), ("Cum", "0.0"), ("Ack", "false")]:
        c += sv(v, e)
    for k in range(N - 1):
        act = "(GT Count %d)" % (k + 1)
        c += "  (関数呼び出し|EvalSeg :AX %s :AY %s :BX %s :BY %s :Spd %s :Act %s :Idx %d)\n" % (w("X", k), w("Y", k), w("X", k + 1), w("Y", k + 1), w("S", k), act, k)
        c += sv("SD%d" % k, "OD") + sv("SB%d" % k, "OB") + sv("ST%d" % k, "OT") + sv("SF%d" % k, "OF") + sv("SM%d" % k, "OM")
        c += sv("Danger", "(ADD Danger %s)" % seli("1", "0", "(EQ OF 2)"))
        c += sv("Caution", "(ADD Caution %s)" % seli("1", "0", "(EQ OF 1)"))
        c += sv("TotDist", "(ADD TotDist OD)") + sv("TotTime", "(ADD TotTime OT)")
        ratio = "(SDIV :A %s :B %s)" % (w("S", k), sg("MaxSpeedKnots"))
        c += sv("FuelEst", "(ADD FuelEst %s)" % sel("(MUL (MUL %s (MUL %s (MUL %s %s))) (DIV OT 60.0))" % (sg("FuelUsePerMin"), ratio, ratio, ratio), "0.0", act))
    for i in range(1, N - 1):
        c += "  (関数呼び出し|EvalTurn :PB SB%d :NB SB%d :PD SD%d :ND SD%d :R %s :Act (GT Count %d) :Idx %d)\n" % (i - 1, i, i - 1, i, w("R", i), i + 1, i)
        c += sv("TF%d" % i, "OTF") + sv("TM%d" % i, "OTM")
        c += sv("Danger", "(ADD Danger %s)" % seli("1", "0", "(EQ OTF 2)"))
        c += sv("Caution", "(ADD Caution %s)" % seli("1", "0", "(EQ OTF 1)"))
    c += "  (関数呼び出し|BuildTexts)\n"
    c += "  (関数呼び出し|RefreshChart)\n"
    c += "  (関数呼び出し|RefreshGuides)\n"
    return c + ")\n"


def build_texts():
    c = "(fn BuildTexts ()\n"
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
    c += sv("InfoStr", app(head, *lines))
    c += sv("InfoStr", app("InfoStr", tot, selt))
    probs = [("SM%d" % k) for k in range(N - 1)] + [("TM%d" % i) for i in range(1, N - 1)]
    status = ss('"◎ 問題はありません。出港できます"', ss('"✖ 危険があります。直すまで出港できません"', '"△ 注意があります。Space をもう一度押すと出港します"', "(GT Danger 0)"),
                "(AND (EQ Danger 0) (EQ Caution 0))")
    c += sv("CheckStr", app('"安全チェック（喫水 "', f0("Draft"), '" m＋余裕 "', f0("UKC"), '" m）|"', *(probs + [status])))
    return c + ")\n"


FNS = [x for x in FNS if x[0] != "Evaluate"]
FNS = [("EvalSeg", [("AX", "float"), ("AY", "float"), ("BX", "float"), ("BY", "float"), ("Spd", "float"), ("Act", "bool"), ("Idx", "int")], eval_seg),
       ("EvalTurn", [("PB", "float"), ("NB", "float"), ("PD", "float"), ("ND", "float"), ("R", "float"), ("Act", "bool"), ("Idx", "int")], eval_turn),
       ("BuildTexts", [], build_texts), ("Evaluate", [], evaluate)] + FNS
