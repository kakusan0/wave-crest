import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
WK = PIE_SHIP + ".Walk"
r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": WK}, "properties": ["Walker"]}))["returnValue"])
w = r["Walker"]["refPath"]; print(w)
print(tool(OBJ, "set_properties", {"instance": {"refPath": w}, "values": json.dumps({"TestMove": {"x": 0, "y": 1}})})[:200])
time.sleep(1.5)
print(tool(OBJ, "get_properties", {"instance": {"refPath": w}, "properties": ["TestMove", "TestTurnRate", "bActorEnableCollision"]})[:300])
print(tool(OBJ, "get_properties", {"instance": {"refPath": w + ".CharMoveComp"}, "properties": ["MovementMode", "Velocity", "MaxWalkSpeed", "CurrentFloor"]})[:800])
tool(OBJ, "set_properties", {"instance": {"refPath": w}, "values": json.dumps({"TestMove": {"x": 0, "y": 0}})})
