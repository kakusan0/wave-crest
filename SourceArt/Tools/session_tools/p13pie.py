import json, sys, time, re, base64
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
LVP = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel."
WM = PIE_SHIP + ".WaveMotion"
DIR = LVP + "SeaStateDirector_0"
WX = LVP + "BP_WeatherManager_C_0"
def g(path, props):
    t = tool(OBJ, "get_properties", {"instance": {"refPath": path}, "properties": props})
    try: return json.loads(json.loads(t)["returnValue"])
    except Exception: return t[:300]
def shot(out):
    t = tool(APP, "CaptureEditorImage", {})
    m = re.search(r'([A-Za-z0-9+/=]{10000,})', t)
    if m: open(out, "wb").write(base64.b64decode(m.group(1))); print("shot", out)
    else: print("noshot", t[:200])
mode = sys.argv[1]
if mode == "watch":
    secs, step = float(sys.argv[2]), float(sys.argv[3])
    t0 = time.time()
    while time.time() - t0 < secs:
        w = g(WM, ["WaveRoll", "WavePitch", "WaveHeave", "SurfaceRoll", "SurfacePitch", "BowImmersion", "BowSprayIntensity", "PeakRoll", "PeakPitch", "bHasWater", "HullWaterDepth"])
        d = g(DIR, ["WindKn", "SeaState", "Whitecaps", "Mist", "Spray"])
        x = g(WX, ["CWaveMul", "WaveApplied", "TName"])
        f = lambda o: {k: (round(v, 2) if isinstance(v, float) else v) for k, v in o.items()} if isinstance(o, dict) else o
        print(f"+{time.time()-t0:.0f}s", f(w), f(d), f(x)); sys.stdout.flush()
        time.sleep(step)
elif mode == "weather":
    want = sys.argv[2]
    for i in range(8):
        cur = g(WX, ["TName"])
        if isinstance(cur, dict) and cur.get("TName") == want:
            print("weather", want, "after", i); break
        tool(SLT, "PressKey", {"key": "Y"}); time.sleep(1.5)
    time.sleep(float(sys.argv[3]) if len(sys.argv) > 3 else 8)
elif mode == "shot":
    shot(sys.argv[2])
elif mode == "fps":
    print(tool(OBJ, "get_properties", {"instance": {"refPath": "/Script/UnrealEd.Default__EditorPerformanceSettings"}, "properties": ["bThrottleCPUWhenNotForeground"]}))
