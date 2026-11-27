"""Minimal Unreal MCP client for scripts run outside the editor: from uelib import call."""
import json, urllib.request
URL = "http://127.0.0.1:8000/mcp"
HDR = {"Content-Type": "application/json; charset=utf-8", "Accept": "application/json, text/event-stream"}
_sid = None
def _post(body, sid=None):
    h = dict(HDR)
    if sid:
        h["Mcp-Session-Id"] = sid
    req = urllib.request.Request(URL, data=json.dumps(body, ensure_ascii=False).encode("utf-8"), headers=h, method="POST")
    with urllib.request.urlopen(req, timeout=600) as r:
        return r.headers.get("Mcp-Session-Id"), r.read().decode("utf-8", "replace")
def _parse(raw):
    raw = raw.strip()
    if raw.startswith("event:") or raw.startswith("data:"):
        for line in raw.splitlines():
            if line.startswith("data:"):
                raw = line[5:].strip()
    return json.loads(raw) if raw else {}
def call(toolset, tool, args):
    """Returns returnValue; raises RuntimeError with the server text on failure."""
    global _sid
    if not _sid:
        _sid, _ = _post({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "cc", "version": "1"}}})
        _post({"jsonrpc": "2.0", "method": "notifications/initialized"}, _sid)
    _, raw = _post({"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "call_tool", "arguments": {"toolset_name": toolset, "tool_name": tool, "arguments": args}}}, _sid)
    res = _parse(raw)
    text = "\n".join(c.get("text", "") for c in res.get("result", {}).get("content", []))
    if "error" in res or res.get("result", {}).get("isError"):
        raise RuntimeError((json.dumps(res.get("error")) if "error" in res else "") + text[:1500])
    try:
        return json.loads(text).get("returnValue")
    except Exception:
        return text
