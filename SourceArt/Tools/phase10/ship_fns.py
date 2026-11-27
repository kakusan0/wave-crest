ONLY = ["SetupWeatherLink"]
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
OPS["(LT "] = "(ユーティリティ|オペレータ|小なり(<) "
OPS["(LE "] = "(ユーティリティ|オペレータ|以下(<=) "
OPS["(GT "] = "(ユーティリティ|オペレータ|大なり(>) "
OPS["(GE "] = "(ユーティリティ|オペレータ|以上(>=) "
OPS["(NE "] = "(ユーティリティ|オペレータ|等しくない(!=) "
OPS["(AND "] = "(演算|ブーリアン|ANDBoolean "
OPS["(OR "] = "(演算|ブーリアン|ORBoolean "
OPS["(NOT "] = "(演算|ブーリアン|NOTBoolean "
OPS["(SELV "] = "(演算|ベクター|SelectVector "
OPS["(SELI "] = "(演算|Integer|SelectInt "
OPS["(SELO "] = "(ユーティリティ|SelectObject "
OPS["(SS "] = "(ユーティリティ|ストリング|SelectString "
OPS["(APP "] = "(ユーティリティ|ストリング|Append "
OPS["(MAXF "] = "(演算|Float|Max(Float) "
OPS["(MAXI "] = "(演算|Integer|Max(Integer) "
OPS["(TRUNC "] = "(演算|Float|Truncate "
OPS["(CLAMPI "] = "(演算|Integer|Clamp(Integer) "
OPS["(VIS "] = "(レンダリング|SetVisibility "
OPS["(SETRL "] = "(Transformation|SetRelativeLocation "
OPS["(SETRR "] = "(Transformation|SetRelativeRotation "
OPS["(MKV "] = "(演算|ベクター|MakeVector "
OPS["(OPAC "] = "(ウィジェット|SetRenderOpacity "

PFX = ["ME", "TC", "PR", "RD", "BT", "GN"]
SLOTNAME = ["主機", "過給機", "推進器", "舵", "バウスラスター", "発電機"]
COUNT = [4, 3, 3, 2, 3, 3]
SLOTPOS = [(200, 0, 30), (1130, 0, 360), (-1400, 0, 30), (-1950, 0, 30), (200, 900, 30), (200, -1000, 30)]
ARMLEN = [1700.0, 900.0, 1200.0, 1000.0, 1000.0, 1500.0]
SLOTCOMP = ["SlotME", "SlotTC", "SlotPR", "SlotRD", "SlotBT", "SlotGN"]
STID = '"/Game/CruiseShip/Data/ST_EngineParts.ST_EngineParts"'
SGC = '"/Game/CruiseShip/Blueprints/SG_ShipLoadout.SG_ShipLoadout_C"'
STATS = [("CSpeed", 0), ("CAccel", 1), ("CTurn", 2), ("CFuelRate", 3), ("CFuelPct", 4), ("CPower", 5), ("CAstern", 8),
         ("CRudRate", 9), ("CThrYaw", 10), ("CThrSide", 11), ("CGenCap", 12), ("CThrMax", 13)]
PARTS = ["ER%s%d" % (p, i) for p, n in zip(PFX, COUNT) for i in range(n)]

ENGINE_VARS = ["Eq0", "Eq1", "Eq2", "Eq3", "Eq4", "Eq5", "SelSlot", "SelPart", "Money", "LastReward", "InWorkshop", "Rewarded",
               "RewardDue", "TmpOwned", "TmpBuy", "TmpEquip", "Owned", "WsAction", "Fuel", "FuelUsePerMin", "PowerUse", "PowerCap",
               "StatAcc", "TmpPrice", "CSpeed", "CAccel", "CTurn", "CFuelRate", "CFuelPct", "CPower", "CAstern", "CRudRate", "CThrYaw",
               "CThrSide", "CGenCap", "CThrMax", "CurSpeed", "CurAccelT", "CurYaw", "CurFuel", "CurPower", "CurCap", "PrevSpeed",
               "PrevAccelT", "PrevYaw", "PrevFuel", "PrevPower", "PrevCap", "Price0", "Price1", "Price2", "Price3", "PriceSel",
               "Lift0", "Lift1", "Lift2", "Lift3", "Lift4", "Lift5", "WsYaw", "WsPitch", "ArmLen", "ArmPos", "WPlan", "VoyageRewardMul"]
VARMAP = [
    ("Ship|Engine", ENGINE_VARS),
    ("Ship|Tuning", ["MaxSpeedKnots", "TimeToMaxSpeed", "AsternPower", "RudderTurnRate", "MaxYawRate", "ThrusterYawRate",
                     "ThrusterMaxSpeedKnots", "ThrusterSideSpeed", "RollAmplitude", "PitchAmplitude"]),
    ("Ship|State", ["CurrentSpeed", "SpeedKnots"]),
    ("Ship|Mission", ["MissionState", "Stars", "DockMaxSpeed", "DockMaxHeadingErr"]),
    ("Ship|Weather", ["Wx", "BaseRoll", "BasePitch", "BaseDockSpeed", "BaseDockHead", "DriftCms", "WxCanCycle"]),
    ("Weather|Tuning", ["WindDriftFactor", "LowSpeedDriftKn", "HeadSeaBeamShare"]),
    ("Ship|Camera", ["CameraMode", "BridgeYaw", "BridgePitch", "LookSensitivity"]),
    ("Ship|UI", ["HUD", "WorkshopUI"]),
    ("デフォルト", PARTS + SLOTCOMP + ["EngineRoom", "WorkshopArm", "WorkshopCamera", "PodL", "PodR", "PropCPPL", "PropCPPR", "PropellerL", "PropellerR",
                                    "Rudder", "BridgeCamera", "ChaseCamera", "TopCamera", "WiperL", "WiperR", "BowSpray", "RainGlass"]),
]
VARMAP[[v[0] for v in VARMAP].index("Ship|Weather")][1].append("WiperPhase")


def setv(var, expr):
    return "  (変数|Ship|Engine|Set%s :%s %s)\n" % (var, var, expr)


def i2s(e):
    return "(ユーティリティ|ストリング|ToString(Integer) %s)" % e


def app(*xs):
    r = xs[0]
    for x in xs[1:]:
        r = "(APP %s %s)" % (r, x)
    return r


def s2n(e):
    return "(ユーティリティ|ストリング|StringToName %s)" % e


def pname(e):
    return "(ユーティリティ|ストリングテーブル|GetStringTableEntrySourceString :TableId %s :Key %s)" % (STID, e)


def ss(a, b, c):
    return "(SS :A %s :B %s :bPickA %s)" % (a, b, c)


def seli(a, b, c):
    return "(SELI :A %s :B %s :bPickA %s)" % (a, b, c)


def chain(vals, sel, kind):
    """value chosen by an int selector: vals[0] when sel==0 ..."""
    f = {"i": seli, "s": ss, "f": lambda a, b, c: "(SEL :A %s :B %s :bPickA %s)" % (a, b, c),
         "v": lambda a, b, c: "(SELV :A %s :B %s :bPickA %s)" % (a, b, c)}[kind]
    r = vals[-1]
    for k in range(len(vals) - 2, -1, -1):
        r = f(vals[k], r, "(EQ %s %d)" % (sel, k))
    return r


def contains(s, sub):
    return "(ユーティリティ|ストリング|Contains :SearchIn %s :Substring %s)" % (s, sub)


def ig(e):
    return "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Integer) :Value %s))" % e


def f0(e):
    return "(ユーティリティ|ストリング|ToString(Text) (ユーティリティ|テキスト|ToText(Float) :MinimumFractionalDigits 0 :MaximumFractionalDigits 0 :Value %s))" % e


EQSEL = chain(["Eq%d" % k for k in range(6)], "SelSlot", "i")
PFXSEL = chain(['"%s"' % p for p in PFX], "SelSlot", "s")
COUNTSEL = seli("4", seli("2", "3", "(EQ SelSlot 3)"), "(EQ SelSlot 0)")
SELROW = app(PFXSEL, i2s("SelPart"))
AZRD = "(AND (EQ SelSlot 3) (EQ Eq2 2))"


def row_expr(k, idx):
    r = app('"%s"' % PFX[k], i2s(idx))
    if k == 3:
        r = ss('"NONE"', r, "(EQ I2 2)")
    return s2n(r)


def calc_stats():
    c = "(fn CalcStats (I0 I1 I2 I3 I4 I5)\n"
    for var, idx in STATS:
        c += setv("StatAcc", "0.0")
        for k in range(6):
            c += "  (関数呼び出し|AddStat :Row %s :Stat %d.0)\n" % (row_expr(k, "I%d" % k), idx)
        c += setv(var, "StatAcc")
    return c + ")\n"


def derived(prefix):
    return [(prefix + "Speed", "CSpeed"),
            (prefix + "AccelT", "(演算|Float|SafeDivide :A 60.0 :B (ADD CAccel 1.0))"),
            (prefix + "Yaw", "(MUL (ADD CTurn 1.0) 1.6)"),
            (prefix + "Fuel", "(MUL (MUL CFuelRate (ADD CFuelPct 1.0)) 1.1)"),
            (prefix + "Power", "(ADD CPower 10.0)"),
            (prefix + "Cap", "CGenCap")]


def apply_loadout():
    c = "(fn ApplyLoadout ()\n"
    c += "  (関数呼び出し|CalcStats %s)\n" % " ".join(":I%d Eq%d" % (k, k) for k in range(6))
    for var, e in derived("Cur"):
        c += setv(var, e)
    for var, e in [("MaxSpeedKnots", "CurSpeed"), ("TimeToMaxSpeed", "CurAccelT"), ("MaxYawRate", "CurYaw"),
                   ("RudderTurnRate", "CRudRate"), ("AsternPower", "CAstern"), ("ThrusterYawRate", "CThrYaw"),
                   ("ThrusterSideSpeed", "CThrSide"), ("ThrusterMaxSpeedKnots", "CThrMax")]:
        c += "  (変数|Ship|Tuning|Set%s :%s %s)\n" % (var, var, e)
    c += setv("FuelUsePerMin", "CurFuel") + setv("PowerUse", "CurPower") + setv("PowerCap", "CurCap")
    for side in "LR":
        c += "  (VIS :self Propeller%s :bNewVisibility (EQ Eq2 0) :bPropagateToChildren false)\n" % side
        c += "  (VIS :self PropCPP%s :bNewVisibility (EQ Eq2 1) :bPropagateToChildren false)\n" % side
        c += "  (VIS :self Pod%s :bNewVisibility (EQ Eq2 2) :bPropagateToChildren false)\n" % side
    c += "  (VIS :self Rudder :bNewVisibility (NE Eq2 2) :bPropagateToChildren false)\n"
    return c + ")\n"


def calc_preview():
    c = "(fn CalcPreview ()\n"
    c += "  (関数呼び出し|CalcStats %s)\n" % " ".join(":I%d %s" % (k, seli("SelPart", "Eq%d" % k, "(EQ SelSlot %d)" % k)) for k in range(6))
    for var, e in derived("Prev"):
        c += setv(var, e)
    for j in range(4):
        c += setv("StatAcc", "0.0")
        c += "  (関数呼び出し|AddStat :Row %s :Stat 6.0)\n" % s2n(app(PFXSEL, i2s(str(j))))
        c += setv("Price%d" % j, "StatAcc")
    c += setv("StatAcc", "0.0")
    c += "  (関数呼び出し|AddStat :Row %s :Stat 6.0)\n" % s2n(SELROW)
    c += setv("PriceSel", "StatAcc")
    return c + ")\n"


def refresh_workshop():
    c = "(fn RefreshWorkshop ()\n"
    for k, p in enumerate(PFX):
        shown = seli("SelPart", "Eq%d" % k, "(EQ SelSlot %d)" % k)
        for i in range(COUNT[k]):
            c += "  (VIS :self ER%s%d :bNewVisibility (AND InWorkshop (EQ %s %d)) :bPropagateToChildren false)\n" % (p, i, shown, i)
    lines = []
    for k in range(6):
        nm = pname(app('"%s"' % PFX[k], i2s("Eq%d" % k)))
        if k == 3:
            nm = ss('"（アジポッドでは使いません）"', nm, "(EQ Eq2 2)")
        lines.append(app(ss('"▶ "', '"　 "', "(EQ SelSlot %d)" % k), '"%s："' % SLOTNAME[k], nm))
    parts = []
    for j in range(4):
        rowj = app(PFXSEL, i2s(str(j)))
        status = ss('"   ［装着中］"', ss('"   所持"', app('"   ¥"', ig("(TRUNC Price%d)" % j)), contains("Owned", app('"|"', rowj, '"|"'))),
                    "(EQ %s %d)" % (EQSEL, j))
        line = app(ss('"▶ "', '"　 "', "(EQ SelPart %d)" % j), pname(rowj), status)
        parts.append(ss(line, '""', "(GT %s %d)" % (COUNTSEL, j)))
    price = "(TRUNC PriceSel)"
    msg = ss('"アジポッド装備中は舵を使いません（向きを変えられる推進器が舵の代わりです）"',
             ss('"装着中の部品です"',
                ss(app('"電力が足りません：必要 "', f0("PrevPower"), '" MW ／ 発電機 "', f0("PrevCap"), '" MW。組み立てできません（先に発電機を強化）"'),
                   ss('"B キーで装着します"',
                      ss(app('"B キーで購入して装着します（¥"', ig(price), '"）"'),
                         app('"所持金が足りません（あと ¥"', ig("(SUB %s Money)" % price), '"）"'),
                         "(GE Money %s)" % price),
                      contains("Owned", app('"|"', SELROW, '"|"'))),
                   "(GT PrevPower PrevCap)"),
                "(EQ %s SelPart)" % EQSEL),
             AZRD)
    c += "  (クラス|WBPEngineWorkshop|UpdateWorkshop :self WorkshopUI %s %s :Sel SelSlot :PSel SelPart :Money Money :Msg %s :Act WsAction" % (
        " ".join(":S%d %s" % (k, l) for k, l in enumerate(lines)), " ".join(":P%d %s" % (j, l) for j, l in enumerate(parts)), msg)
    c += " :CS CurSpeed :PS PrevSpeed :CA CurAccelT :PA PrevAccelT :CY CurYaw :PY PrevYaw :CF CurFuel :PF PrevFuel :CP CurPower :PP PrevPower :CC CurCap :PC PrevCap)\n"
    return c + ")\n"


def toggle_workshop():
    c = "(fn ToggleWorkshop ()\n"
    c += setv("InWorkshop", "(AND (NE MissionState 1) (NOT InWorkshop))")
    c += setv("SelSlot", "0") + setv("SelPart", "Eq0") + setv("WsAction", '""')
    for k in range(6):
        c += setv("Lift%d" % k, "(SEL :A %d.0 :B 0.0 :bPickA InWorkshop)" % (300 + 60 * k))
    c += "  (SETACTIVE :self WorkshopCamera :bNewActive InWorkshop)\n"
    for m, cam in enumerate(["ChaseCamera", "BridgeCamera", "TopCamera"]):
        c += "  (SETACTIVE :self %s :bNewActive (AND (NOT InWorkshop) (EQ CameraMode %d)))\n" % (cam, m)
    c += "  (VIS :self EngineRoom :bNewVisibility InWorkshop :bPropagateToChildren true)\n"
    c += "  (OPAC :self HUD :InOpacity (SEL :A 0.0 :B 1.0 :bPickA InWorkshop))\n"
    c += "  (OPAC :self WorkshopUI :InOpacity (SEL :A 1.0 :B 0.0 :bPickA InWorkshop))\n"
    c += "  (関数呼び出し|CalcPreview)\n  (関数呼び出し|RefreshWorkshop)\n"
    return c + ")\n"


def ws_slot():
    c = "(fn WsSlot (Value)\n"
    c += setv("SelSlot", seli("(CLAMPI %s 0 5)" % seli("(SUB SelSlot 1)", "(ADD SelSlot 1)", "(GT Value 0.0)"), "SelSlot", "InWorkshop"))
    c += setv("SelPart", EQSEL) + setv("WsAction", '""')
    c += "  (関数呼び出し|CalcPreview)\n  (関数呼び出し|RefreshWorkshop)\n"
    return c + ")\n"


def ws_part():
    c = "(fn WsPart (Value)\n"
    nxt = "(MODI (ADD (ADD SelPart %s) %s) %s)" % (seli("1", "-1", "(GT Value 0.0)"), COUNTSEL, COUNTSEL)
    c += setv("SelPart", seli(nxt, "SelPart", "InWorkshop"))
    for k in range(6):
        c += setv("Lift%d" % k, "(SEL :A 260.0 :B Lift%d :bPickA (AND InWorkshop (EQ SelSlot %d)))" % (k, k))
    c += setv("WsAction", '""')
    c += "  (関数呼び出し|CalcPreview)\n  (関数呼び出し|RefreshWorkshop)\n"
    return c + ")\n"


def ws_buy():
    c = "(fn WsBuy ()\n"
    c += setv("StatAcc", "0.0")
    c += "  (関数呼び出し|AddStat :Row %s :Stat 6.0)\n" % s2n(SELROW)
    c += setv("TmpPrice", "StatAcc")
    c += setv("TmpOwned", contains("Owned", app('"|"', SELROW, '"|"')))
    c += setv("TmpBuy", "(AND InWorkshop (AND (NOT TmpOwned) (AND (NOT %s) (GE Money (TRUNC TmpPrice)))))" % AZRD)
    c += setv("TmpEquip", "(AND InWorkshop (AND (OR TmpOwned TmpBuy) (AND (NOT %s) (AND (LE PrevPower PrevCap) (NE %s SelPart)))))" % (AZRD, EQSEL))
    c += setv("Money", seli("(SUB Money (TRUNC TmpPrice))", "Money", "TmpBuy"))
    c += setv("Owned", ss(app("Owned", SELROW, '"|"'), "Owned", "TmpBuy"))
    for k in range(6):
        c += setv("Eq%d" % k, seli("SelPart", "Eq%d" % k, "(AND TmpEquip (EQ SelSlot %d))" % k))
        c += setv("Lift%d" % k, "(SEL :A 420.0 :B Lift%d :bPickA (AND TmpEquip (EQ SelSlot %d)))" % (k, k))
    act = ss(app(ss('"購入して装着しました："', '"装着しました："', "TmpBuy"), pname(SELROW)),
             ss(app('"購入しました（電力不足のため未装着）："', pname(SELROW)), '""', "TmpBuy"), "TmpEquip")
    c += setv("WsAction", act)
    c += "  (関数呼び出し|ApplyLoadout)\n  (関数呼び出し|CalcPreview)\n  (関数呼び出し|RefreshWorkshop)\n  (関数呼び出し|SaveLoadout)\n"
    return c + ")\n"


def save_loadout():
    c = "(fn SaveLoadout ()\n"
    c += "  (bind (t1 obj) (ゲームセーブ|CreateSaveGameObject :SaveGameClass %s))\n" % SGC
    c += "  (bind (c1 c2 sg) (ユーティリティ|Casting|CastToSG_ShipLoadout :Object obj))\n"
    c += "  (クラス|SGShipLoadout|SetMoney :self sg :Money Money)\n"
    c += "  (クラス|SGShipLoadout|SetOwned :self sg :Owned Owned)\n"
    for k in range(6):
        c += "  (クラス|SGShipLoadout|SetE%d :self sg :E%d Eq%d)\n" % (k, k, k)
    c += "  (クラス|SGShipLoadout|SetWPlan :self sg :WPlan WPlan)\n"
    c += "  (クラス|SGShipLoadout|SetRLevel :self sg :RLevel RLevel)\n"
    c += '  (ゲームセーブ|SaveGametoSlot :SaveGameObject obj :SlotName "ShipLoadout" :UserIndex 0)\n'
    return c + ")\n"


def load_loadout():
    c = "(fn LoadLoadout ()\n"
    c += '  (bind (t1 ex) (ゲームセーブ|DoesSaveGameExist :SlotName "ShipLoadout" :UserIndex 0))\n'
    c += '  (bind (t2 ld) (ゲームセーブ|LoadGamefromSlot :SlotName "ShipLoadout" :UserIndex 0))\n'
    c += "  (bind (t3 nw) (ゲームセーブ|CreateSaveGameObject :SaveGameClass %s))\n" % SGC
    c += "  (bind (c1 c2 sg) (ユーティリティ|Casting|CastToSG_ShipLoadout :Object (SELO :A ld :B nw :bSelectA ex)))\n"
    c += setv("Money", "(クラス|SGShipLoadout|Moneyを取得 :self sg)")
    c += setv("Owned", "(クラス|SGShipLoadout|Ownedを取得 :self sg)")
    for k in range(6):
        c += setv("Eq%d" % k, "(クラス|SGShipLoadout|E%dを取得 :self sg)" % k)
    c += setv("WPlan", "(クラス|SGShipLoadout|WPlanを取得 :self sg)")
    c += "  (変数|Ship|Realism|SetRLevel :RLevel (クラス|SGShipLoadout|RLevelを取得 :self sg))\n"
    c += "  (関数呼び出し|InitRealism)\n"
    c += "  (関数呼び出し|ApplyLoadout)\n"
    return c + ")\n"


def update_fuel():
    c = "(fn UpdateFuel (DeltaSeconds)\n"
    c += "  (bind maxc (MUL MaxSpeedKnots 51.444))\n"
    c += "  (bind ratio (CLAMPF (DIV (ABSF CurrentSpeed) maxc) 0.0 1.0))\n"
    c += setv("Fuel", "(MAXF (SUB Fuel (SEL :A (MUL (MUL (DIV FuelUsePerMin 60.0) DeltaSeconds) (MUL ratio (MUL ratio ratio))) :B 0.0 :bPickA (EQ MissionState 1))) 0.0)")
    c += "  (bind cap (MUL maxc (SEL :A 1.0 :B (SEL :A 0.79 :B 0.46 :bPickA (GT Fuel 0.0)) :bPickA (GT Fuel 15.0))))\n"
    c += "  (変数|Ship|State|SetCurrentSpeed :CurrentSpeed (CLAMPF CurrentSpeed (MUL cap -1.0) cap))\n"
    c += setv("RewardDue", "(AND (EQ MissionState 2) (NOT Rewarded))")
    c += "  (クラス|WBPShipHUD|UpdateFuelHUD :self HUD :Fuel Fuel :Money Money :Reward LastReward :Cleared (AND (EQ MissionState 2) Rewarded) :State MissionState)\n"
    return c + ")\n"


def grant_reward():
    c = "(fn GrantReward ()\n"
    base = "(SEL :A 125000.0 :B (SEL :A 100000.0 :B (SEL :A 75000.0 :B 50000.0 :bPickA (EQ Stars 1)) :bPickA (EQ Stars 2)) :bPickA (EQ Stars 3))"
    c += setv("LastReward", "(MAXI (TRUNC (ADD (MUL (MUL %s VoyageRewardMul) (ADD (MUL Comfort 0.004) 0.6)) (MUL (SUB Fuel 100.0) 300.0))) 0)" % base)
    c += setv("Money", "(ADD Money LastReward)")
    c += setv("Rewarded", "true")
    c += "  (関数呼び出し|SaveLoadout)\n"
    return c + ")\n"


def workshop_anim():
    c = "(fn UpdateWorkshopAnim (DeltaSeconds)\n"
    for k in range(6):
        x, y, z = SLOTPOS[k]
        c += setv("Lift%d" % k, "(FINTERP Lift%d 0.0 DeltaSeconds 6.0)" % k)
        c += "  (SETRL :self %s :NewLocation (MKV :X %d.0 :Y %d.0 :Z (ADD Lift%d %d.0)))\n" % (SLOTCOMP[k], x, y, k, z)
    tgt = chain(["(MKV :X %d.0 :Y %d.0 :Z %d.0)" % (x, y, z + 220) for (x, y, z) in SLOTPOS], "SelSlot", "v")
    c += setv("ArmPos", "(演算|インタポレーション|VInterpTo :Current ArmPos :Target %s :DeltaTime DeltaSeconds :InterpSpeed 3.0)" % tgt)
    c += "  (SETRL :self WorkshopArm :NewLocation ArmPos)\n"
    c += setv("ArmLen", "(FINTERP ArmLen %s DeltaSeconds 3.0)" % chain(["%.1f" % a for a in ARMLEN], "SelSlot", "f"))
    c += "  (クラス|スプリングアームコンポーネント|SetTargetArmLength :self WorkshopArm :TargetArmLength ArmLen)\n"
    return c + ")\n"


def setup_ui():
    c = "(fn SetupWorkshopUI ()\n"
    c += "  (bind pc (ゲーム|GetPlayerController :PlayerIndex 0))\n"
    c += '  (bind (t9 w) (ユーザーインターフェース|ウィジェットを作成 :Class "/Game/CruiseShip/UI/WBP_EngineWorkshop.WBP_EngineWorkshop_C" :OwningPlayer pc))\n'
    c += "  (変数|Ship|UI|SetWorkshopUI :WorkshopUI w)\n"
    c += "  (UI|ビューポート|AddtoViewport :self WorkshopUI :ZOrder 1)\n"
    c += "  (OPAC :self WorkshopUI :InOpacity 0.0)\n"
    c += "  (関数呼び出し|LoadLoadout)\n"
    return c + ")\n"


def look_camera():
    c = "(fn LookCamera (Value)\n"
    c += "  (bind (lx ly) (演算|ベクター2D|BreakVector2D :InVec Value))\n"
    c += "  (変数|Ship|Camera|SetBridgeYaw :BridgeYaw (SEL :A BridgeYaw :B (CLAMPF (ADD BridgeYaw (MUL lx LookSensitivity)) -150.0 150.0) :bPickA InWorkshop))\n"
    c += "  (変数|Ship|Camera|SetBridgePitch :BridgePitch (SEL :A BridgePitch :B (CLAMPF (ADD BridgePitch (MUL ly LookSensitivity)) -40.0 30.0) :bPickA InWorkshop))\n"
    c += "  (SETRR :self BridgeCamera :NewRotation (ROT 0.0 BridgePitch BridgeYaw))\n"
    c += setv("WsYaw", "(SEL :A (ADD WsYaw (MUL lx LookSensitivity)) :B WsYaw :bPickA InWorkshop)")
    c += setv("WsPitch", "(SEL :A (CLAMPF (ADD WsPitch (MUL ly LookSensitivity)) -70.0 -3.0) :B WsPitch :bPickA InWorkshop)")
    c += "  (SETRR :self WorkshopArm :NewRotation (ROT 0.0 WsPitch WsYaw))\n"
    return c + ")\n"


def cycle_camera():
    c = "(fn CycleCamera ()\n"
    c += "  (変数|Ship|Camera|SetCameraMode :CameraMode (SELI :A CameraMode :B (MODI (ADD CameraMode 1) 3) :bPickA InWorkshop))\n"
    for m, cam in enumerate(["ChaseCamera", "BridgeCamera", "TopCamera"]):
        c += "  (SETACTIVE :self %s :bNewActive (AND (NOT InWorkshop) (EQ CameraMode %d)))\n" % (cam, m)
    return c + ")\n"


def start_mission():
    c = "(fn StartMission ()\n"
    c += setv("Fuel", "(SEL :A 100.0 :B Fuel :bPickA (AND (EQ MissionState 0) (NOT InWorkshop)))")
    c += setv("VoyageRewardMul", "(SEL :A 1.0 :B VoyageRewardMul :bPickA (AND (EQ MissionState 0) (NOT InWorkshop)))")
    c += "  (変数|Ship|Realism|SetComfort :Comfort (SEL :A 100.0 :B Comfort :bPickA (AND (EQ MissionState 0) (NOT InWorkshop))))\n"
    c += "  (変数|Ship|Mission|SetMissionState :MissionState (SELI :A 1 :B MissionState :bPickA (AND (EQ MissionState 0) (NOT InWorkshop))))\n"
    return c + ")\n"


def wget(n):
    return "(クラス|BPWeatherManager|%sを取得 :self Wx)" % n


def sw(var, e):
    return "  (変数|Ship|Weather|Set%s :%s %s)\n" % (var, var, e)


def weather_link():
    c = "(fn SetupWeatherLink ()\n"
    c += '  (bind (t1 wa) (アクタ|GetActorOfClass :ActorClass "/Game/CruiseShip/Weather/BP_WeatherManager.BP_WeatherManager_C"))\n'
    c += "  (bind (c1 c2 wm) (ユーティリティ|Casting|CastToBP_WeatherManager :Object wa))\n"
    c += sw("Wx", "wm")
    c += sw("BaseRoll", "RollAmplitude") + sw("BasePitch", "PitchAmplitude")
    c += sw("BaseDockSpeed", "DockMaxSpeed") + sw("BaseDockHead", "DockMaxHeadingErr")
    c += setv("VoyageRewardMul", "1.0")
    c += "  (クラス|BPWeatherManager|ChoosePlan :self Wx :P WPlan)\n"
    c += "  (クラス|BPWeatherManager|SnapWeather :self Wx)\n"
    c += "  (SETRL :self RainGlass :NewLocation (MKV :X 0.0 :Y 0.0 :Z 0.0))\n"
    c += "  (SETRL :self WiperL :NewLocation (MKV :X 9013.0 :Y -150.0 :Z 4200.0))\n"
    c += "  (SETRL :self WiperR :NewLocation (MKV :X 9013.0 :Y 150.0 :Z 4200.0))\n"
    return c + ")\n"


def update_weather():
    c = "(fn UpdateWeather (DeltaSeconds)\n"
    c += "  (bind wx %s)\n" % wget("CWindX")
    c += "  (bind wy %s)\n" % wget("CWindY")
    c += "  (bind fwd (Transformation|GetActorForwardVector))\n"
    c += "  (bind wvec (MKV :X wx :Y wy :Z 0.0))\n"
    c += "  (bind wind (MUL wvec (MUL WindDriftFactor 51.444)))\n"
    c += "  (bind along (演算|ベクター|DotProduct :A wind :B fwd))\n"
    c += "  (bind lat (SUB wind (MUL fwd (MUL along 0.85))))\n"
    c += "  (bind fac (演算|Float|SafeDivide :A 1.0 :B (ADD (DIV (ABSF SpeedKnots) LowSpeedDriftKn) 1.0)))\n"
    c += "  (bind inm (EQ MissionState 1))\n"
    c += "  (bind drift (MUL lat (MUL fac (SEL :A 1.0 :B 0.0 :bPickA inm))))\n"
    c += "  (Transformation|AddActorWorldOffset :DeltaLocation (MUL drift DeltaSeconds) :bSweep false :bTeleport false)\n"
    c += sw("DriftCms", "(演算|ベクター|VectorLength :A drift)")
    c += "  (bind kn (演算|ベクター|VectorLength :A wvec))\n"
    c += "  (bind head (CLAMPF (演算|Float|SafeDivide :A (MUL (演算|ベクター|DotProduct :A fwd :B wvec) -1.0) :B (MAXF kn 0.01)) 0.0 1.0))\n"
    c += "  (bind share (ADD HeadSeaBeamShare (MUL head (MUL (SUB HeadSeaBeamShare 1.0) -1.0))))\n"
    c += "  (bind loss (演算|Float|SafeDivide :A (MUL %s share) :B (ADD (MUL CAccel 0.5) 1.0)))\n" % wget("CSpeedLoss")
    c += "  (bind cap (MUL (MUL MaxSpeedKnots 51.444) (ADD (MUL loss -1.0) 1.0)))\n"
    c += "  (変数|Ship|State|SetCurrentSpeed :CurrentSpeed (FINTERP CurrentSpeed (CLAMPF CurrentSpeed (MUL cap -1.0) cap) DeltaSeconds 0.6))\n"
    c += "  (bind beam (CLAMPF (演算|Float|SafeDivide :A (ABSF (演算|ベクター|DotProduct :A (Transformation|GetActorRightVector) :B wvec)) :B (MAXF kn 0.01)) 0.0 1.0))\n"
    c += "  (変数|Ship|Tuning|SetRollAmplitude :RollAmplitude (MUL (MUL BaseRoll %s) (ADD (MUL beam 0.9) 0.4)))\n" % wget("CWaveMul")
    c += "  (変数|Ship|Tuning|SetPitchAmplitude :PitchAmplitude (MUL (MUL BasePitch %s) (ADD (MUL head 0.8) 0.6)))\n" % wget("CWaveMul")
    c += "  (変数|Ship|Mission|SetDockMaxSpeed :DockMaxSpeed (MUL BaseDockSpeed %s))\n" % wget("CDock")
    c += "  (変数|Ship|Mission|SetDockMaxHeadingErr :DockMaxHeadingErr (MUL BaseDockHead %s))\n" % wget("CDock")
    c += setv("VoyageRewardMul", "(SEL :A (MAXF VoyageRewardMul %s) :B VoyageRewardMul :bPickA inm)" % wget("CReward"))
    c += sw("WxCanCycle", "(AND (EQ MissionState 0) (NOT InWorkshop))")
    c += "  (クラス|WBPShipHUD|UpdateWeatherHUD :self HUD :Info %s :State MissionState)\n" % wget("ForecastStr")
    c += sw("WiperPhase", "(ADD WiperPhase (MUL DeltaSeconds (SEL :A 150.0 :B 0.0 :bPickA (GT %s 0.15))))" % wget("CRain"))
    c += "  (bind wang (MUL (SIND WiperPhase) 42.0))\n"
    c += "  (SETRR :self WiperL :NewRotation (ROT wang 0.0 0.0))\n"
    c += "  (SETRR :self WiperR :NewRotation (ROT wang 0.0 0.0))\n"
    c += "  (bind ak (ABSF SpeedKnots))\n"
    c += ('  (Niagara|SetNiagaraVariable(Float) :self BowSpray :InVariableName "Intensity" :InValue (MAXF (CLAMPF (MUL (SUB ak 2.0) 0.05) 0.0 1.0)'
          ' (MUL (CLAMPF (MUL (SUB %s 1.2) 0.4) 0.0 1.0) (CLAMPF (DIV ak 6.0) 0.0 1.0))))\n') % wget("CWaveMul")
    return c + ")\n"


def cycle_weather():
    c = "(fn CycleWeather ()\n"
    c += setv("WPlan", "(MODI (ADD WPlan 1) 7)")
    c += "  (クラス|BPWeatherManager|ChoosePlan :self Wx :P WPlan)\n"
    c += "  (関数呼び出し|SaveLoadout)\n"
    return c + ")\n"


FNS = [
    ("CalcStats", [("I%d" % k, "int") for k in range(6)], calc_stats),
    ("ApplyLoadout", [], apply_loadout),
    ("CalcPreview", [], calc_preview),
    ("RefreshWorkshop", [], refresh_workshop),
    ("SaveLoadout", [], save_loadout),
    ("LoadLoadout", [], load_loadout),
    ("GrantReward", [], grant_reward),
    ("UpdateFuel", [("DeltaSeconds", "float")], update_fuel),
    ("UpdateWorkshopAnim", [("DeltaSeconds", "float")], workshop_anim),
    ("ToggleWorkshop", [], toggle_workshop),
    ("WsSlot", [("Value", "float")], ws_slot),
    ("WsPart", [("Value", "float")], ws_part),
    ("WsBuy", [], ws_buy),
    ("SetupWorkshopUI", [], setup_ui),
    ("LookCamera", None, look_camera),
    ("CycleCamera", None, cycle_camera),
    ("StartMission", None, start_mission),
    ("SetupWeatherLink", [], weather_link),
    ("UpdateWeather", [("DeltaSeconds", "float")], update_weather),
    ("CycleWeather", [], cycle_weather),
]


def rewrite(name, params, code):
    names = [g["refPath"].split(":")[-1] for g in call(BP + "list_graphs", blueprint=B)["returnValue"]]
    if name not in names:
        return write_fn(BPATH, name, params, code, VARMAP)
    g = {"refPath": BPATH + ":" + name}
    for nd in call(BP + "find_nodes", graph=g, title="")["returnValue"]:
        d = dict(call(BP + "get_node_infos", nodes=[nd])["returnValue"][0])
        if not d["type_id"].endswith("|" + name):
            call(BP + "delete_node", node=nd)
    call(BP + "write_graph_dsl", graph=g, code=loc(code, VARMAP))
    return chain_exec(BPATH, name)


def run():
    out = {}
    for name, params, gen in FNS:
        if ONLY and name not in ONLY:
            continue
        try:
            out[name] = rewrite(name, params or [], gen())
        except Exception as e:
            out[name] = "ERR " + str(e)[:900]
    try:
        call(BP + "compile_blueprint", blueprint=B)
        out["compile"] = "ok"
    except Exception as e:
        out["compile"] = "ERR " + str(e)[:1500]
    return out
