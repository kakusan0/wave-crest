
# ---- Phase 9 (realism) additions; appended after ship_fns.py ----
OPS["(FICONST "] = "(演算|インタポレーション|FInterptoConstant "
OPS["(FINTERP "] = "(演算|インタポレーション|FInterpTo "
OPS["(SDIV "] = "(演算|Float|SafeDivide "
OPS["(MINF "] = "(演算|Float|Min(Float) "
OPS["(DOT "] = "(演算|ベクター|DotProduct "
OPS["(VLENXY "] = "(演算|ベクター|VectorLengthXY "

REALV = ["RLevel", "RName", "RInertia", "RRpmTime", "RRevDelay", "RBrake", "RRepeat", "RHold", "RPivot", "RComfortW", "RBank", "RCurrent",
         "RTwinYaw", "OrderL", "OrderR", "ExecL", "ExecR", "RpmL", "RpmR", "HoldL", "HoldR", "DirL", "DirR", "TeleOrderTime",
         "RudOrderTime", "OrderRudder", "ExecRudder", "TwinMode", "LastOrderKind", "TmpFwd", "Comfort", "PrevSpd", "CurRoll",
         "InCurrent", "UFrac", "BankYawAdd", "ShaftFL", "ShaftFR", "RealismPresets"]
VARMAP.append(("Ship|Realism", REALV))
VARMAP[[v[0] for v in VARMAP].index("Ship|Tuning")][1].extend(
    ["MaxRudderAngle", "YawInertia", "SwellPeriod", "TurnHeelFactor", "PropellerRevsPerSec", "RadarDegPerSec",
     "PivotFwdCm", "PivotAsternCm", "OrderRudderRate", "BankRange", "BankSuctionCms", "BankYawRate", "ComfortRecover",
     "CurrentCenter", "CurrentVel"])
VARMAP[[v[0] for v in VARMAP].index("Ship|State")][1].extend(
    ["TelegraphStep", "RudderInput", "RudderAngle", "YawRate", "ThrusterInput", "SwellTime"])
VARMAP[[v[0] for v in VARMAP].index("Ship|Mission")][1].extend(["QuayA", "QuayB"])
VARMAP[[v[0] for v in VARMAP].index("デフォルト")][1].extend(["ShipBody", "Hull", "Radar"])

TELE = ["全速後進", "半速後進", "停止", "微速前進", "半速前進", "全速前進"]
DAF = {"RName": "RName", "RInertia": "Inertia", "RRpmTime": "RpmTime", "RRevDelay": "RevDelay", "RBrake": "Brake", "RRepeat": "Repeat",
       "RHold": "HoldRudder", "RPivot": "Pivot", "RComfortW": "ComfortW", "RBank": "Bank", "RCurrent": "Current", "RTwinYaw": "TwinYaw"}


def sr(var, e):
    return "  (変数|Ship|Realism|Set%s :%s %s)\n" % (var, var, e)


def sst(var, e):
    return "  (変数|Ship|State|Set%s :%s %s)\n" % (var, var, e)


def frac(s):
    return chain(["-1.0", "-0.5", "0.0", "0.25", "0.55", "1.0"], s, "f")


def tname(s):
    return chain(['"%s"' % t for t in TELE], s, "s")


def rname(a):
    return ss('"舵中央"', ss(app('"面舵 "', f0(a), '"°"'), app('"取舵 "', f0("(MUL %s -1.0)" % a), '"°"'), "(GT %s 0.0)" % a),
              "(LT (ABSF %s) 0.5)" % a)


def apply_realism():
    c = "(fn ApplyRealism ()\n"
    c += "  (bind (t0 d) (関数呼び出し|GetRealism :Idx (CLAMPI RLevel 0 2)))\n"
    for v, f in DAF.items():
        c += sr(v, "(クラス|PDARealism|%sを取得 :self d)" % f)
    return c + ")\n"


def init_realism():
    c = "(fn InitRealism ()\n"
    for v, e in [("OrderL", "2"), ("OrderR", "2"), ("ExecL", "2"), ("ExecR", "2"), ("DirL", "1.0"), ("DirR", "1.0"), ("Comfort", "100.0"),
                 ("TeleOrderTime", "-100.0"), ("RudOrderTime", "-100.0"), ("LastOrderKind", "6"), ("TwinMode", "false"),
                 ("RpmL", "0.0"), ("RpmR", "0.0"), ("OrderRudder", "0.0"), ("ExecRudder", "0.0")]:
        c += sr(v, e)
    c += "  (関数呼び出し|ApplyRealism)\n"
    return c + ")\n"


def shaft(X):
    c = "  (bind t%s %s)\n" % (X, frac("Exec" + X))
    c += "  (bind n%s (FICONST Rpm%s t%s dt (SDIV :A 1.0 :B RRpmTime)))\n" % (X, X, X)
    c += "  (bind cross%s (OR (AND (GT Rpm%s 0.001) (LT n%s 0.0)) (AND (LT Rpm%s -0.001) (GT n%s 0.0))))\n" % (X, X, X, X, X)
    c += "  (bind stop%s (LT (ABSF Rpm%s) 0.001))\n" % (X, X)
    c += "  (bind block%s (AND stop%s (AND (LT Hold%s RRevDelay) (LT (MUL t%s Dir%s) 0.0))))\n" % (X, X, X, X, X)
    c += sr("Rpm" + X, "(SEL :A 0.0 :B n%s :bPickA (OR cross%s block%s))" % (X, X, X))
    c += sr("Dir" + X, "(SEL :A (SEL :A 1.0 :B -1.0 :bPickA (GT Rpm%s 0.0)) :B Dir%s :bPickA (GT (ABSF Rpm%s) 0.05))" % (X, X, X))
    c += sr("Hold" + X, "(SEL :A (ADD Hold%s dt) :B 0.0 :bPickA (LT (ABSF Rpm%s) 0.001))" % (X, X))
    mag = "(ADD (MUL Rpm%s Rpm%s) (MUL (ABSF Rpm%s) 0.15))" % (X, X, X)
    astern = "(MUL (MUL AsternPower -1.0) (ADD (MUL (MAXF UFrac 0.0) (MUL RBrake -1.0)) 1.0))"
    c += sr("ShaftF" + X, "(MUL %s (SEL :A 1.0 :B %s :bPickA (GE Rpm%s 0.0)))" % (mag, astern, X))
    return c


def update_ship():
    c = "(fn UpdateShip (DeltaSeconds)\n"
    c += "  (bind dt DeltaSeconds)\n"
    c += "  (bind maxCms (MUL MaxSpeedKnots 51.444))\n"
    c += sr("UFrac", "(SDIV :A CurrentSpeed :B maxCms)")
    # orders -> executed after the repeat-back delay
    c += "  (bind rdy (GE (SUB SwellTime TeleOrderTime) RRepeat))\n"
    c += sr("ExecL", "(SELI :A OrderL :B ExecL :bPickA rdy)")
    c += sr("ExecR", "(SELI :A (SELI :A OrderR :B OrderL :bPickA TwinMode) :B ExecR :bPickA rdy)")
    c += sst("TelegraphStep", "ExecL")
    c += shaft("L") + shaft("R")
    c += "  (bind fm (MUL (ADD ShaftFL ShaftFR) 0.5))\n"
    c += "  (bind a0c (MUL (SDIV :A 1.83 :B (MUL TimeToMaxSpeed RInertia)) maxCms))\n"
    c += "  (変数|Ship|State|SetCurrentSpeed :CurrentSpeed (ADD CurrentSpeed (MUL (MUL a0c (SUB (SUB fm (MUL UFrac (ABSF UFrac))) (MUL UFrac 0.15))) dt)))\n"
    c += sst("SpeedKnots", "(DIV CurrentSpeed 51.444)")
    # rudder orders
    c += sr("OrderRudder", "(SEL :A (CLAMPF (ADD OrderRudder (MUL RudderInput (MUL OrderRudderRate dt))) (MUL MaxRudderAngle -1.0) MaxRudderAngle)"
                           " :B (MUL RudderInput MaxRudderAngle) :bPickA RHold)")
    c += sr("RudOrderTime", "(SEL :A SwellTime :B RudOrderTime :bPickA (GT (ABSF RudderInput) 0.01))")
    c += sr("ExecRudder", "(SEL :A OrderRudder :B ExecRudder :bPickA (OR (NOT RHold) (GE (SUB SwellTime RudOrderTime) RRepeat)))")
    c += sst("RudderAngle", "(FICONST RudderAngle ExecRudder dt RudderTurnRate)")
    # yaw: rudder (needs flow: speed + propeller wash), thrusters, twin-screw split, bank effect
    c += "  (bind flow (ADD UFrac (MUL (MAXF fm 0.0) (MUL (ADD (MUL (CLAMPF UFrac 0.0 1.0) -1.0) 1.0) 0.3))))\n"
    c += "  (bind thrFactor (CLAMPF (MUL (SUB (DIV (ABSF SpeedKnots) ThrusterMaxSpeedKnots) 1.0) -1.0) 0.0 1.0))\n"
    c += "  (bind twin (MUL (MUL (SUB ShaftFL ShaftFR) 0.5) (MUL RTwinYaw (ADD (MUL (CLAMPF (ABSF UFrac) 0.0 1.0) -0.7) 1.0))))\n"
    c += ("  (bind targetYaw (ADD (ADD (MUL (MUL (DIV RudderAngle MaxRudderAngle) MaxYawRate) flow) "
          "(MUL (MUL ThrusterInput ThrusterYawRate) thrFactor)) (ADD twin BankYawAdd)))\n")
    c += sst("YawRate", "(FINTERP YawRate targetYaw dt YawInertia)")
    # turn about the pivot point (ahead of midships going ahead, aft going astern)
    c += sr("TmpFwd", "(Transformation|GetActorForwardVector)")
    c += "  (Transformation|AddActorWorldRotation :DeltaRotation (ROT 0.0 0.0 (MUL YawRate dt)))\n"
    c += ("  (bind piv (SEL :A (MUL PivotFwdCm (MUL RPivot (CLAMPF (MUL UFrac 5.0) 0.0 1.0))) "
          ":B (MUL PivotAsternCm (MUL RPivot (CLAMPF (MUL UFrac -5.0) 0.0 1.0))) :bPickA (GE UFrac 0.0)))\n")
    c += "  (Transformation|AddActorWorldOffset :DeltaLocation (MUL (SUB TmpFwd (Transformation|GetActorForwardVector)) piv))\n"
    c += "  (bind fwd (Transformation|GetActorForwardVector))\n"
    c += "  (bind right (Transformation|GetActorRightVector))\n"
    c += "  (bind side (MUL (MUL ThrusterInput ThrusterSideSpeed) thrFactor))\n"
    c += "  (Transformation|AddActorWorldOffset :DeltaLocation (ADD (MUL fwd (MUL CurrentSpeed dt)) (MUL right (MUL side dt))))\n"
    c += sst("SwellTime", "(ADD SwellTime dt)")
    c += "  (bind phase (DIV (MUL SwellTime 360.0) SwellPeriod))\n"
    c += sr("CurRoll", "(SUB (MUL RollAmplitude (SIND phase)) (MUL (MUL YawRate (CLAMPF UFrac -1.0 1.0)) TurnHeelFactor))")
    c += "  (bind pitch (MUL PitchAmplitude (SIND (MUL phase 0.73))))\n"
    c += "  (Transformation|SetRelativeRotation :self ShipBody :NewRotation (ROT CurRoll pitch 0.0))\n"
    c += "  (Transformation|SetRelativeRotation :self Rudder :NewRotation (ROT 0.0 0.0 (MUL RudderAngle -1.0)))\n"
    c += "  (Transformation|AddLocalRotation :self PropellerL :DeltaRotation (ROT (MUL (MUL RpmL PropellerRevsPerSec) (MUL dt 360.0)) 0.0 0.0))\n"
    c += "  (Transformation|AddLocalRotation :self PropellerR :DeltaRotation (ROT (MUL (MUL RpmR PropellerRevsPerSec) (MUL dt -360.0)) 0.0 0.0))\n"
    c += "  (Transformation|AddLocalRotation :self Radar :DeltaRotation (ROT 0.0 0.0 (MUL RadarDegPerSec dt)))\n"
    return c + ")\n"


def throttle(name, delta):
    c = "(fn %s ()\n" % name
    c += sr("OrderL", "(SELI :A (CLAMPI (ADD OrderL %d) 0 5) :B OrderL :bPickA (EQ MissionState 1))" % delta)
    c += sr("OrderR", "(SELI :A OrderL :B OrderR :bPickA (NOT TwinMode))")
    c += sr("TeleOrderTime", "SwellTime")
    c += sr("LastOrderKind", "(SELI :A 2 :B 0 :bPickA TwinMode)")
    return c + ")\n"


def shaft_r():
    c = "(fn ShaftR (Value)\n"
    c += sr("OrderR", "(SELI :A (CLAMPI (ADD OrderR (SELI :A 1 :B -1 :bPickA (GT Value 0.0))) 0 5) :B OrderR :bPickA (AND TwinMode (EQ MissionState 1)))")
    c += sr("TeleOrderTime", "(SEL :A SwellTime :B TeleOrderTime :bPickA TwinMode)")
    c += sr("LastOrderKind", "(SELI :A 3 :B LastOrderKind :bPickA TwinMode)")
    return c + ")\n"


def toggle_twin():
    c = "(fn ToggleTwin ()\n"
    c += sr("TwinMode", "(NOT TwinMode)")
    c += sr("OrderR", "OrderL")
    c += sr("LastOrderKind", "4")
    return c + ")\n"


def midships():
    c = "(fn Midships ()\n"
    c += sr("OrderRudder", "0.0") + sr("RudOrderTime", "SwellTime") + sr("LastOrderKind", "1")
    return c + ")\n"


def set_rudder():
    c = "(fn SetRudderValue (Value)\n"
    c += sst("RudderInput", "Value")
    c += sr("LastOrderKind", "(SELI :A 1 :B LastOrderKind :bPickA (GT (ABSF Value) 0.01))")
    return c + ")\n"


def cycle_realism():
    c = "(fn CycleRealism ()\n"
    c += sr("RLevel", "(MODI (ADD RLevel 1) 3)")
    c += "  (関数呼び出し|ApplyRealism)\n"
    c += sr("LastOrderKind", "5")
    c += "  (関数呼び出し|SaveLoadout)\n"
    return c + ")\n"


def update_comfort():
    c = "(fn UpdateComfort (DeltaSeconds)\n"
    c += "  (bind longA (DIV (SDIV :A (ABSF (SUB CurrentSpeed PrevSpd)) :B DeltaSeconds) 100.0))\n"
    c += "  (bind latA (DIV (ABSF (MUL (MUL YawRate 0.017453) CurrentSpeed)) 100.0))\n"
    c += ("  (bind disc (MUL RComfortW (ADD (MUL (MAXF (SUB (ABSF CurRoll) 1.2) 0.0) 0.8) "
          "(ADD (MUL (MAXF (SUB latA 0.15) 0.0) 8.0) (MUL (MAXF (SUB longA 0.25) 0.0) 10.0)))))\n")
    c += ("  (bind nc (CLAMPF (ADD Comfort (MUL (SUB (SEL :A ComfortRecover :B 0.0 :bPickA (LT disc 0.01)) disc) DeltaSeconds)) 0.0 100.0))\n")
    c += sr("Comfort", "(SEL :A nc :B Comfort :bPickA (EQ MissionState 1))")
    c += sr("PrevSpd", "CurrentSpeed")
    return c + ")\n"


def bank(q):
    c = "  (bind (%sx %sy %sl) (演算|ベクター|BreakVector :InVec %s))\n" % (q, q, q, "QuayA" if q == "qa" else "QuayB")
    c += "  (bind %sdy (SUB ly %sy))\n" % (q, q)
    c += "  (bind %sad (ABSF %sdy))\n" % (q, q)
    c += "  (bind %snear (AND (LE (ABSF (SUB lx %sx)) (ADD %sl 15000.0)) (LT %sad BankRange)))\n" % (q, q, q, q)
    c += ("  (bind %ss (MUL (MUL (MUL RBank (MUL UFrac UFrac)) (SEL :A 1.0 :B 0.0 :bPickA %snear)) "
          "(MUL (CLAMPF (DIV (SUB %sad 2000.0) 500.0) 0.0 1.0) (CLAMPF (ADD (MUL (DIV (SUB %sad 2000.0) (SUB BankRange 2000.0)) -1.0) 1.0) 0.0 1.0))))\n") % (q, q, q, q)
    c += "  (bind %ssg (SEL :A -1.0 :B 1.0 :bPickA (GT %sdy 0.0)))\n" % (q, q)  # wall direction in world Y
    c += "  (bind %sside (DOT :A (Transformation|GetActorRightVector) :B (MKV :X 0.0 :Y %ssg :Z 0.0)))\n" % (q, q)
    return c


def update_env():
    c = "(fn UpdateEnv (DeltaSeconds)\n"
    c += "  (bind inm (SEL :A 1.0 :B 0.0 :bPickA (EQ MissionState 1)))\n"
    c += "  (bind loc (Transformation|GetActorLocation))\n"
    c += "  (bind (lx ly lz) (演算|ベクター|BreakVector :InVec loc))\n"
    c += bank("qa") + bank("qb")
    c += sr("BankYawAdd", "(MUL (MUL (ADD (MUL qaside qas) (MUL qbside qbs)) (MUL BankYawRate -1.0)) inm)")
    c += "  (bind suck (MUL (ADD (MUL qasg qas) (MUL qbsg qbs)) BankSuctionCms))\n"
    c += "  (bind (cx cy cr) (演算|ベクター|BreakVector :InVec CurrentCenter))\n"
    c += "  (bind cd (VLENXY :A (SUB loc (MKV :X cx :Y cy :Z lz))))\n"
    c += sr("InCurrent", "(MUL (MUL (CLAMPF (ADD (MUL (SDIV :A cd :B cr) -1.0) 1.0) 0.0 1.0) RCurrent) inm)")
    c += ("  (Transformation|AddActorWorldOffset :DeltaLocation (MUL (ADD (MUL CurrentVel InCurrent) (MKV :X 0.0 :Y (MUL suck inm) :Z 0.0)) DeltaSeconds)"
          " :bSweep false :bTeleport false)\n")
    return c + ")\n"


def bridge_info():
    c = "(fn UpdateBridgeInfo ()\n"
    c += "  (bind pt (LT (SUB SwellTime TeleOrderTime) RRepeat))\n"
    c += "  (bind pr (AND RHold (LT (SUB SwellTime RudOrderTime) RRepeat)))\n"
    wait = '"　…（復唱待ち）"'
    k0 = app('"号令：テレグラフ "', tname("OrderL"), ss(wait, app('"　→ 機関室「"', tname("ExecL"), '"、了解」"'), "pt"))
    k1 = app('"号令："', rname("OrderRudder"), ss(wait, app('"　→ 操舵手「"', rname("ExecRudder"), '"、ヨーソロー」"'), "pr"))
    k2 = app('"号令：左舷主機 "', tname("OrderL"), ss(wait, app('"　→ 機関室「左舷 "', tname("ExecL"), '"」"'), "pt"))
    k3 = app('"号令：右舷主機 "', tname("OrderR"), ss(wait, app('"　→ 機関室「右舷 "', tname("ExecR"), '"」"'), "pt"))
    k4 = ss('"2軸の個別操作：オン（W/S 左舷・I/K 右舷、G で戻す）"', '"2軸の個別操作：オフ（W/S で両舷）"', "TwinMode")
    k5 = app('"操船モード："', "RName", '"（R で切り替え。停止距離・号令の遅れなどが変わります）"')
    order = chain([k0, k1, k2, k3, k4, k5, '""'], "LastOrderKind", "s")
    instr = app('"回頭 "', f0("(MUL YawRate 60.0)"), '"°/分　舵 "', rname("RudderAngle"), '"　主機 左 "', f0("(MUL RpmL 100.0)"),
                '"% 右 "', f0("(MUL RpmR 100.0)"), '"%　快適度 "', f0("Comfort"), '"%　"', "RName",
                ss('"・2軸"', '""', "TwinMode"), ss('"　潮流あり"', '""', "(GT InCurrent 0.05)"))
    c += "  (クラス|WBPShipHUD|UpdateBridgeHUD :self HUD :Order %s :Instr %s)\n" % (order, instr)
    return c + ")\n"


FNS += [
    ("ApplyRealism", [], apply_realism), ("InitRealism", [], init_realism), ("UpdateShip", None, update_ship),
    ("ThrottleUp", None, lambda: throttle("ThrottleUp", 1)), ("ThrottleDown", None, lambda: throttle("ThrottleDown", -1)),
    ("ShaftR", [("Value", "float")], shaft_r), ("ToggleTwin", [], toggle_twin), ("Midships", [], midships),
    ("SetRudderValue", None, set_rudder), ("CycleRealism", [], cycle_realism), ("UpdateComfort", [("DeltaSeconds", "float")], update_comfort),
    ("UpdateEnv", [("DeltaSeconds", "float")], update_env), ("UpdateBridgeInfo", [], bridge_info),
]
ONLY = P9ONLY
