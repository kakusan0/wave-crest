import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
v = []
for i in range(int(sys.argv[2]) if len(sys.argv) > 2 else 3):
    time.sleep(2.5)
    r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.SeaStateDirector_0"}, "properties": ["MeasuredFps", "MinFps", "GameMs", "DrawMs", "GpuMs"]}))["returnValue"])
    v.append(tuple(round(r[k], 1) for k in ("MeasuredFps", "GameMs", "DrawMs", "GpuMs")))
print(sys.argv[1], v)
