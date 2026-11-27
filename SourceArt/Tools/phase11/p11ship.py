
# ---- Phase 10 (route planning) ship-side additions; appended after ship_fns.py + p9fns.py ----
VARMAP.append(("Ship|Route", ["Rt", "StartIdle", "StartOK"]))
VARMAP[[v[0] for v in VARMAP].index("Ship|Mission")][1].extend(["NextGate"])


def rget(f):
    return "(クラス|RoutePlanner|%sを取得 :self Rt)" % f


def sroute(var, e):
    return "  (変数|Ship|Route|Set%s :%s %s)\n" % (var, var, e)


def start_mission2():
    c = "(fn StartMission ()\n"
    c += sroute("StartIdle", "(AND (EQ MissionState 0) (NOT InWorkshop))")
    c += sroute("StartOK", "(AND StartIdle (Route|CanDepart :self Rt))")
    c += "  (Route|NoteStart :self Rt :bTried StartIdle :bBegan StartOK)\n"
    c += setv("Fuel", "(SEL :A 100.0 :B Fuel :bPickA StartOK)")
    c += setv("VoyageRewardMul", "(SEL :A 1.0 :B VoyageRewardMul :bPickA StartOK)")
    c += "  (変数|Ship|Realism|SetComfort :Comfort (SEL :A 100.0 :B Comfort :bPickA StartOK))\n"
    c += "  (変数|Ship|Mission|SetNextGate :NextGate (SELI :A 3 :B NextGate :bPickA (AND StartOK (EQ %s 1))))\n" % rget("Mode")
    c += "  (変数|Ship|Mission|SetMissionState :MissionState (SELI :A 1 :B MissionState :bPickA StartOK))\n"
    return c + ")\n"


def grant_reward2():
    c = "(fn GrantReward ()\n"
    c += "  (Route|FinishVoyage :self Rt)\n"
    base = "(SEL :A 125000.0 :B (SEL :A 100000.0 :B (SEL :A 75000.0 :B 50000.0 :bPickA (EQ Stars 1)) :bPickA (EQ Stars 2)) :bPickA (EQ Stars 3))"
    c += setv("LastReward", "(MAXI (TRUNC (ADD (MUL (MUL (MUL %s VoyageRewardMul) (ADD (MUL Comfort 0.004) 0.6)) (MUL %s (クラス|ShipAutopilotComponent|RewardMulを取得 :self ShipAutopilot))) (MUL (SUB Fuel 100.0) 300.0))) 0)"
              % (base, rget("RouteBonus")))
    c += setv("Money", "(ADD Money LastReward)")
    c += setv("Rewarded", "true")
    c += "  (関数呼び出し|SaveLoadout)\n"
    return c + ")\n"


def route_link():
    c = "(fn SetupRouteLink ()\n"
    c += '  (bind (t1 ra) (アクタ|GetActorOfClass :ActorClass "/Script/MyProject.RoutePlanner"))\n'
    c += "  (bind (c1 c2 rr) (ユーティリティ|Casting|CastToRoutePlanner :Object ra))\n"
    c += sroute("Rt", "rr")
    return c + ")\n"


FNS = [x for x in FNS if x[0] not in ("StartMission", "GrantReward")] + [
    ("StartMission", None, start_mission2), ("GrantReward", None, grant_reward2), ("SetupRouteLink", [], route_link)]
VARMAP[[v[0] for v in VARMAP].index("デフォルト")][1].append("ShipAutopilot")
ONLY = P10ONLY
