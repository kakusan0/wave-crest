import json, sys, time
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
def st(tag):
    w = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": PIE_SHIP + ".Walk"}, "properties": ["bWalking", "RoomsBuilt", "TickCount", "LastTickMs"]}))["returnValue"])
    d = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.SeaStateDirector_0"}, "properties": ["MeasuredFps", "GameMs", "GpuMs"]}))["returnValue"])
    print(tag, w, {k: round(v, 1) for k, v in d.items()}); sys.stdout.flush()
for a in sys.argv[1].split(","):
    k, v = a.split("=")
    if k == "set":
        name, val = v.split(":")
        tool(OBJ, "set_properties", {"instance": {"refPath": PIE_SHIP + ".Walk"}, "values": json.dumps({name: json.loads(val)})})
    elif k == "wave":
        tool(OBJ, "set_properties", {"instance": {"refPath": PIE_SHIP + ".WaveMotion"}, "values": json.dumps({"bWaveDriven": v == "1"})})
    elif k == "wait":
        time.sleep(float(v))
    elif k == "st":
        st(v)
