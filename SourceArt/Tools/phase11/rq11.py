import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
A = PIE_SHIP + ".ShipAutopilot"
R = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.RoutePlanner_0"
dur, step = float(sys.argv[1]), float(sys.argv[2])
t0 = time.time()
while True:
    s = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": PIE_SHIP}, "properties": [
        "MissionState", "SpeedKnots", "NextGate", "Stars", "BerthDist", "HeadingErr", "OrderL", "RudderAngle", "Contacts", "ElapsedTime"]}))["returnValue"])
    a = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": A}, "properties": [
        "DockStage", "TargetSpeedKn", "TimeWarp", "StatusText", "bRouteFollow"]}))["returnValue"])
    r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": R}, "properties": ["CrossTrackM", "ActiveLeg"]}))["returnValue"])
    tr = json.loads(tool(ACT, "get_actor_transform", {"actor": {"refPath": PIE_SHIP}}))["returnValue"]
    print("%5.0f" % (time.time() - t0), "pos(%.0f,%.0f) hdg %.1f" % (tr["location"]["x"] / 100, tr["location"]["y"] / 100, tr["rotation"]["yaw"] % 360),
          "kn %.1f ord %d rud %.0f st %d gate %d stars %d berth %.0f herr %.1f cont %d t %.0f" % (
              s["SpeedKnots"], s["OrderL"], s["RudderAngle"], s["MissionState"], s["NextGate"], s["Stars"], s["BerthDist"] / 100, s["HeadingErr"], s["Contacts"], s["ElapsedTime"]),
          "| dock %d tgt %.1f warp %.0f xte %.0f leg %d |" % (a["DockStage"], a["TargetSpeedKn"], a["TimeWarp"], r["CrossTrackM"], r["ActiveLeg"]),
          a["StatusText"].replace("\n", " / ")[:120], flush=True)
    if time.time() - t0 > dur or (s["MissionState"] == 2 and a["DockStage"] == 4):
        break
    time.sleep(step)
