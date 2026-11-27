"""Capture the Unreal level viewport to a PNG.
usage: cap.py <out.png> <x> <y> <z> <pitch> <yaw>
"""
import base64, json, sys, urllib.request

URL = "http://127.0.0.1:8000/mcp"
HDR = {"Content-Type": "application/json; charset=utf-8", "Accept": "application/json, text/event-stream"}


def post(body, sid=None):
    h = dict(HDR)
    if sid:
        h["Mcp-Session-Id"] = sid
    req = urllib.request.Request(URL, data=json.dumps(body).encode("utf-8"), headers=h, method="POST")
    with urllib.request.urlopen(req, timeout=300) as r:
        return r.headers.get("Mcp-Session-Id"), r.read().decode("utf-8", "replace")


sid, _ = post({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "cc", "version": "1"}}})
post({"jsonrpc": "2.0", "method": "notifications/initialized"}, sid)
out = sys.argv[1]
args = {}
if False:
    x, y, z, p, yw = map(float, sys.argv[2:7])
    args["captureTransform"] = {"location": {"x": x, "y": y, "z": z}, "rotation": {"pitch": p, "yaw": yw, "roll": 0}}
args.update({"annotations": {"gridSpacing": 0, "gridExtent": 0, "gridHeight": 0, "maxLabelDistance": 0,
                        "classFilter": {"refPath": "/Script/Engine.Actor"}, "maxLabels": 0}})
_, raw = post({"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "call_tool", "arguments": {"toolset_name": "SlateInspectorToolset.SlateInspectorToolset", "tool_name": "Screenshot", "arguments": {"ref": "sp4"}}}}, sid)
raw = raw.strip()
if raw.startswith("event:") or raw.startswith("data:"):
    raw = [l[5:] for l in raw.splitlines() if l.startswith("data:")][0]
res = json.loads(raw)
for c in res.get("result", {}).get("content", []):
    if c.get("type") == "image":
        open(out, "wb").write(base64.b64decode(c["data"])); print("saved", out); break
    if c.get("type") == "text":
        try:
            rv = json.loads(c["text"])["returnValue"]; rv = rv if "image" in rv else {"image": rv}
            open(out, "wb").write(base64.b64decode(rv["image"]["data"])); print("saved", out); break
        except Exception as e:
            print("text:", c["text"][:500])
