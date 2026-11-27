import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
D = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.SeaStateDirector_0"
WX = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.BP_WeatherManager_C_0"
want = sys.argv[1] if len(sys.argv) > 1 else ""
if want:
    for i in range(8):
        cur = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": WX}, "properties": ["TName"]}))["returnValue"])["TName"]
        if cur == want: break
        tool(SLT, "PressKey", {"key": "Y"}); time.sleep(1.5)
    time.sleep(10)
vals = []
for i in range(4):
    time.sleep(2.5)
    r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": D}, "properties": ["MeasuredFps", "MinFps", "WindKn"]}))["returnValue"])
    vals.append(r)
print(want, [ (round(v["MeasuredFps"],1), round(v["MinFps"],1), round(v["WindKn"])) for v in vals])
