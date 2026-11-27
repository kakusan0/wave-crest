"""Drive a PIE play test over Unreal MCP HTTP.
usage: pietest.py <script-name>
"""
import json, sys, time, urllib.request, base64

URL = "http://127.0.0.1:8000/mcp"
HDR = {"Content-Type": "application/json; charset=utf-8", "Accept": "application/json, text/event-stream"}
sys.stdout.reconfigure(encoding="utf-8", errors="replace")


def post(body, sid=None):
    h = dict(HDR)
    if sid:
        h["Mcp-Session-Id"] = sid
    req = urllib.request.Request(URL, data=json.dumps(body).encode("utf-8"), headers=h, method="POST")
    with urllib.request.urlopen(req, timeout=300) as r:
        return r.headers.get("Mcp-Session-Id"), r.read().decode("utf-8", "replace")


sid, _ = post({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "cc", "version": "1"}}})
post({"jsonrpc": "2.0", "method": "notifications/initialized"}, sid)
_id = [10]


def tool(toolset, name, args=None):
    _id[0] += 1
    _, raw = post({"jsonrpc": "2.0", "id": _id[0], "method": "tools/call", "params": {"name": "call_tool", "arguments": {"toolset_name": toolset, "tool_name": name, "arguments": args or {}}}}, sid)
    raw = raw.strip()
    if raw.startswith("event:") or raw.startswith("data:"):
        raw = [l[5:] for l in raw.splitlines() if l.startswith("data:")][0]
    res = json.loads(raw)
    txt = "".join(c.get("text", "") for c in res.get("result", {}).get("content", []) if c.get("type") == "text")
    if res.get("result", {}).get("isError"):
        return "ERROR: " + txt[:600]
    return txt


APP = "EditorToolset.EditorAppToolset"
OBJ = "editor_toolset.toolsets.object.ObjectTools"
ACT = "editor_toolset.toolsets.actor.ActorTools"
SLT = "SlateInspectorToolset.SlateInspectorToolset"
PIE_SHIP = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_5"
PROPS = ["MissionState", "InWorkshop", "SelSlot", "SelPart", "Money", "Owned", "Eq0", "Eq1", "Eq2", "Eq3", "Eq4", "Eq5", "MaxSpeedKnots", "TimeToMaxSpeed", "MaxYawRate", "PowerUse", "PowerCap", "PrevPower", "PrevCap", "Fuel", "SpeedKnots", "WsAction", "LastReward", "Stars"]


def state(tag):
    p = tool(OBJ, "get_properties", {"instance": {"refPath": PIE_SHIP}, "properties": PROPS})
    t = tool(ACT, "get_actor_transform", {"actor": {"refPath": PIE_SHIP}})
    print(f"[{tag}] {p} | {t}")


def setp(values):
    print("set", values, tool(OBJ, "set_properties", {"instance": {"refPath": PIE_SHIP}, "values": json.dumps(values)}))


mode = sys.argv[1]
if mode == "start":
    print(tool(APP, "StartPIE", {"options": {"warmupSeconds": 2.0}}))
    print(tool(APP, "IsPIERunning"))
    state("t0")
elif mode == "keys":
    for k in sys.argv[2:]:
        print("press", k, tool(SLT, "PressKey", {"key": k}))
        time.sleep(0.3)
    state("after keys")
elif mode == "watch":
    secs, step = float(sys.argv[2]), float(sys.argv[3])
    t0 = time.time()
    while time.time() - t0 < secs:
        time.sleep(step)
        state(f"+{time.time() - t0:.0f}s")
elif mode == "set":
    setp(json.loads(sys.argv[2]))
elif mode == "stop":
    print(tool(APP, "StopPIE"))
elif mode == "shot":
    print(tool(APP, "CaptureViewport", {"annotations": {"gridSpacing": 0, "gridExtent": 0, "gridHeight": 0, "maxLabelDistance": 0, "classFilter": {"refPath": "/Script/Engine.Actor"}, "maxLabels": 0}})[:200])
elif mode == "save":
    print(tool(SLT, "Click", {"ref": "sp4"}))
    time.sleep(0.5)
    print(tool(SLT, "PressKey", {"key": "Ctrl+Shift+S"}))
elif mode == "wx":
    WX = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.BP_WeatherManager_C_0"
    props = sys.argv[2].split(",") if len(sys.argv) > 2 else ["Plan", "TIdx", "NextIdx", "Clock", "Voyage", "CFog", "CSun", "CRain", "CWaveMul", "WaveApplied", "ForecastStr", "CWindX", "CWindY", "Flash"]
    print(tool(OBJ, "get_properties", {"instance": {"refPath": WX}, "properties": props}))
elif mode == "setw":
    WX = "/Game/CruiseShip/Maps/UEDPIE_0_L_Harbor.L_Harbor:PersistentLevel.BP_WeatherManager_C_0"
    print(tool(OBJ, "set_properties", {"instance": {"refPath": WX}, "values": sys.argv[2]}))
