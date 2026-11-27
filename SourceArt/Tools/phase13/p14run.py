import json, sys, time, re, base64
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
L = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel."
def g(p, props):
    return json.loads(json.loads(tool(OBJ, "get_properties", {"instance": {"refPath": p}, "properties": props}))["returnValue"])
for k in sys.argv[1].split(","):
    tool(SLT, "PressKey", {"key": k}); time.sleep(0.6)
t0 = time.time()
while time.time() - t0 < float(sys.argv[2]):
    time.sleep(8)
    s = g(PIE_SHIP, ["SpeedKnots", "Comfort", "MissionState", "CurRoll"])
    w = g(PIE_SHIP + ".WaveMotion", ["WaveRoll", "WavePitch", "PeakRoll", "PeakPitch", "BowSprayIntensity"])
    d = g(L + "SeaStateDirector_0", ["WakeStrength", "Whitecaps", "MeasuredFps", "MinFps"])
    f = lambda o: {k: round(v, 2) if isinstance(v, float) else v for k, v in o.items()}
    print("+%ds" % (time.time() - t0), f(s), f(w), f(d)); sys.stdout.flush()
t = tool(APP, "CaptureEditorImage", {})
m = re.search(r'([A-Za-z0-9+/=]{10000,})', t)
if m: open(sys.argv[3], "wb").write(base64.b64decode(m.group(1))); print("shot")
