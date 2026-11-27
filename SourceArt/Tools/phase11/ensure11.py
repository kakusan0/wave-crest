import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
A = PIE_SHIP + ".ShipAutopilot"


def st():
    a = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": A}, "properties": ["bRouteFollow", "bAutoDock", "TimeWarp"]}))["returnValue"])
    s = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": PIE_SHIP}, "properties": ["MissionState"]}))["returnValue"])
    return a, s["MissionState"]


def key(k):
    tool(SLT, "PressKey", {"key": k})
    time.sleep(1.2)


for _ in range(6):
    a, ms = st()
    if ms == 0:
        key("SpaceBar"); continue
    if not a["bRouteFollow"]:
        key("Three"); continue
    if not a["bAutoDock"]:
        key("Four"); continue
    if a["TimeWarp"] < 3.9 or a["TimeWarp"] > 4.1:
        key("Nine"); continue
    break
print("ensured", st())
