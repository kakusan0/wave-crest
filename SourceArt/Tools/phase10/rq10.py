import json, sys
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
R = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.RoutePlanner_0"
P = PIE_SHIP
r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": R}, "properties": [
    "Waypoints", "Danger", "Caution", "TotalDistM", "TotalTimeS", "Mode", "NavText", "ActiveLeg", "CrossTrackM", "FuelEstPct"]}))["returnValue"])
s = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": P}, "properties": ["MissionState", "NextGate", "SpeedKnots"]}))["returnValue"])
wp = [(round(w["pos"]["x"] / 100), round(w["pos"]["y"] / 100), round(w["speedKn"])) for w in r["Waypoints"]]
print(sys.argv[1] if len(sys.argv) > 1 else "", "n=%d" % len(wp), wp, "mode", r["Mode"], "danger", r["Danger"], "caution", r["Caution"],
      "dist", round(r["TotalDistM"]), "time", round(r["TotalTimeS"]), "fuel", round(r["FuelEstPct"]), "leg", r["ActiveLeg"],
      "xte", round(r["CrossTrackM"]), "| ship", s, "|", r["NavText"][:90])
