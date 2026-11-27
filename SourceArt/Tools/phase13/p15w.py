import json, sys, time, re, base64
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
WK = PIE_SHIP + ".Walk"
def g(p, props):
    t = tool(OBJ, "get_properties", {"instance": {"refPath": p}, "properties": props})
    try: return json.loads(json.loads(t)["returnValue"])
    except Exception: return t[:300]
def W():
    base = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.ShipWalker_"
    for i in range(6):
        if not tool(OBJ, "get_properties", {"instance": {"refPath": base + str(i)}, "properties": ["TestMove"]}).startswith("ERROR"):
            return base + str(i)
    return None
for step in sys.argv[1].split(","):
    if not step: continue
    k, v = step.split("=")
    if k == "move":
        x, y, s = [float(a) for a in v.split(":")]
        tool(OBJ, "set_properties", {"instance": {"refPath": W()}, "values": json.dumps({"TestMove": {"x": x, "y": y}})}); time.sleep(s)
        tool(OBJ, "set_properties", {"instance": {"refPath": W()}, "values": json.dumps({"TestMove": {"x": 0, "y": 0}})})
    elif k == "turn":
        r, s = [float(a) for a in v.split(":")]
        tool(OBJ, "set_properties", {"instance": {"refPath": W()}, "values": json.dumps({"TestTurnRate": r})}); time.sleep(s)
        tool(OBJ, "set_properties", {"instance": {"refPath": W()}, "values": json.dumps({"TestTurnRate": 0})})
    elif k == "key":
        tool(SLT, "PressKey", {"key": v}); time.sleep(1.0)
    elif k == "toggle":
        tool(OBJ, "set_properties", {"instance": {"refPath": WK}, "values": json.dumps({"bTestToggle": True})}); time.sleep(float(v))
    elif k == "use":
        tool(OBJ, "set_properties", {"instance": {"refPath": WK}, "values": json.dumps({"bTestUse": True})}); time.sleep(float(v))
    elif k == "ship":
        print(tool(OBJ, "set_properties", {"instance": {"refPath": PIE_SHIP}, "values": v})[:120])
    elif k == "wait":
        time.sleep(float(v))
    elif k == "shot":
        t = tool(APP, "CaptureEditorImage", {})
        m = re.search(r'([A-Za-z0-9+/=]{10000,})', t)
        if m: open(v, "wb").write(base64.b64decode(m.group(1)))
    r = g(WK, ["bWalking", "WalkerLocal", "Prompt", "RoomsBuilt"])
    wl = r.get("WalkerLocal", {}) if isinstance(r, dict) else {}
    print(step, r.get("bWalking") if isinstance(r, dict) else r, r.get("RoomsBuilt") if isinstance(r, dict) else "", {a: round(b) for a, b in wl.items()}, r.get("Prompt") if isinstance(r, dict) else ""); sys.stdout.flush()
