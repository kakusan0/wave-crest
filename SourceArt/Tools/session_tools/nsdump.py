"""Compact dump of a Niagara system's emitter stacks: nsdump.py <system path> <emitter>..."""
import json, sys
from uelib import call as _call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
def call(tool, args):
    return _call("NiagaraToolsets.NiagaraToolset_System", tool, args)
def _unused(tool, args):
    r = subprocess.run(["sh", "ue.sh", "call", "NiagaraToolsets.NiagaraToolset_System", tool, json.dumps(args)], capture_output=True, text=True, encoding="utf-8")
    return json.loads(r.stdout)["returnValue"]
def short(v):
    s = v["struct"]["refPath"].split(".")[-1]
    x = v["value"]
    if "Unsupported" in s: return None
    if "Enum" in s: return x.get("displayName")
    if "Linked" in s: return "->" + x["linkedVariable"]["name"]
    if "Hlsl" in s: return "hlsl:" + x.get("hlslExpression", "")
    if "DynamicInput" in s: return "DI:" + x["dynamicInputAsset"]["refPath"].split(".")[-1]
    if set(x) == {"value"}: return x["value"]
    return x
sysp = sys.argv[1]
for em in sys.argv[2:]:
    print("=====", em)
    for sc in ["EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript"]:
        ref = {"system": {"refPath": sysp}, "emitterName": em, "scriptName": sc, "moduleName": "", "rendererIndex": -1, "inputNameStack": []}
        for m in call("GetScriptStackInputValues", {"scriptRef": ref}):
            if m["moduleName"] == "EmitterState": continue
            vals = {i["name"]: short(i["value"]) for i in m["inputs"]}
            vals = {k: v for k, v in vals.items() if v is not None}
            print(" ", sc[:-6], m["moduleName"], json.dumps(vals, ensure_ascii=False)[:700])
    rr = {"system": {"refPath": sysp}, "emitterName": em, "scriptName": "", "moduleName": "", "rendererIndex": 0, "inputNameStack": []}
    try:
        d = call("GetRendererData", {"rendererRef": rr})
        p = json.loads(d["propertyValues"]) if isinstance(d, dict) and "propertyValues" in d else d
        keys = ["Material", "Alignment", "FacingMode", "SubImageSize", "SortMode", "bCastShadows"]
        print("  renderer", {k: p.get(k) for k in keys} if isinstance(p, dict) else str(p)[:500])
    except Exception as e:
        print("  renderer err", str(e)[:300])
