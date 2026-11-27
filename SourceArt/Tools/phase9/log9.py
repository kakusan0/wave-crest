import json, sys, time, urllib.request
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
P = PIE_SHIP
props = sys.argv[3].split(",")
t0 = time.time()
while time.time() - t0 < float(sys.argv[1]):
    r = json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": P}, "properties": props}))["returnValue"])
    tr = json.loads(tool(ACT, "get_actor_transform", {"actor": {"refPath": P}}))["returnValue"]
    loc = tr["location"]
    print("%5.1f" % (time.time() - t0), " ".join("%s=%s" % (k, round(v, 2) if isinstance(v, float) else v) for k, v in r.items()),
          "x=%.0f y=%.0f yaw=%.1f" % (loc["x"], loc["y"], tr["rotation"]["yaw"]), flush=True)
    time.sleep(float(sys.argv[2]))
