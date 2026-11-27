import json, sys, time, re, base64
exec(open("pietest.py", encoding="utf-8").read().split("mode = sys.argv[1]")[0])
WK = PIE_SHIP + ".Walk"
def g(p, props):
    t = tool(OBJ, "get_properties", {"instance": {"refPath": p}, "properties": props})
    try: return json.loads(json.loads(t)["returnValue"])
    except Exception: return t[:300]
for step in sys.argv[1].split(","):
    if step.startswith("wait"):
        time.sleep(float(step[4:]))
    elif step.startswith("hold"):
        k, s = step[4:].split(":")
        tool(SLT, "PressKey", {"key": k, "holdSeconds": float(s)}) ; time.sleep(0.3)
    elif step:
        tool(SLT, "PressKey", {"key": step}); time.sleep(0.8)
print(g(WK, ["bWalking", "RoomsBuilt", "WalkerLocal", "Prompt"]))
if len(sys.argv) > 2:
    t = tool(APP, "CaptureEditorImage", {})
    m = re.search(r'([A-Za-z0-9+/=]{10000,})', t)
    if m: open(sys.argv[2], "wb").write(base64.b64decode(m.group(1))); print("shot")
