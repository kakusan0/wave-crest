"""Call Unreal MCP over HTTP.
usage: ue.py describe <toolset>
       ue.py list
       ue.py call <toolset> <tool> <args-json-file or inline json>
"""
import json, sys, urllib.request

URL = "http://127.0.0.1:8000/mcp"
HDR = {"Content-Type": "application/json; charset=utf-8", "Accept": "application/json, text/event-stream"}


def post(body, sid=None, timeout=600):
    h = dict(HDR)
    if sid:
        h["Mcp-Session-Id"] = sid
    req = urllib.request.Request(URL, data=json.dumps(body, ensure_ascii=False).encode("utf-8"), headers=h, method="POST")
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.headers.get("Mcp-Session-Id"), r.read().decode("utf-8", "replace")


def parse(raw):
    raw = raw.strip()
    if raw.startswith("event:") or raw.startswith("data:"):
        for line in raw.splitlines():
            if line.startswith("data:"):
                raw = line[5:].strip()
    return json.loads(raw) if raw else {}


sid, _ = post({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "cc", "version": "1"}}})
post({"jsonrpc": "2.0", "method": "notifications/initialized"}, sid)

cmd = sys.argv[1]
if cmd == "list":
    params = {"name": "list_toolsets", "arguments": {}}
elif cmd == "describe":
    params = {"name": "describe_toolset", "arguments": {"toolset_name": sys.argv[2]}}
else:
    a = sys.argv[4] if len(sys.argv) > 4 else "{}"
    if not a.lstrip().startswith("{"):
        a = open(a, encoding="utf-8").read()
    params = {"name": "call_tool", "arguments": {"toolset_name": sys.argv[2], "tool_name": sys.argv[3], "arguments": json.loads(a)}}
_, raw = post({"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": params}, sid)
res = parse(raw)
out = []
if "error" in res:
    out.append("ERROR: " + json.dumps(res["error"], ensure_ascii=False))
for c in res.get("result", {}).get("content", []):
    out.append(c.get("text", json.dumps(c, ensure_ascii=False)))
if res.get("result", {}).get("isError"):
    out.insert(0, "IS_ERROR")
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
print("\n".join(out))
