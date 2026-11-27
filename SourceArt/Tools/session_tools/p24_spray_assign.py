"""Give every sprite renderer of the spray systems the lit M_SprayParticle (editor open, MCP).
usage: MSYS_NO_PATHCONV=1 uv run --no-project -q python p24_spray_assign.py"""
import json, sys
from uelib import call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
NS = "NiagaraToolsets.NiagaraToolset_System"
MAT = "/Game/CruiseShip/FX/M_SprayParticle.M_SprayParticle"
for name in ("NS_BowSpray", "NS_StormSpray"):
    S = {"refPath": "/Game/CruiseShip/FX/%s.%s" % (name, name)}
    for em in call(NS, "GetSystemSummary", {"system": S})["emitters"]:
        r = {"system": S, "emitterName": em["emitterName"], "scriptName": "", "moduleName": "", "rendererIndex": 0, "inputNameStack": []}
        try:
            call(NS, "SetRendererData", {"renderer": r, "rendererData": {"propertyValues": json.dumps({"Material": MAT, "bCastShadows": False})}})
            got = json.loads(call(NS, "GetRendererData", {"rendererRef": r})["propertyValues"]).get("Material")
            print(name, em["emitterName"], "->", got)
        except Exception as e:
            print(name, em["emitterName"], "ERR", str(e)[:300])
print(call("editor_toolset.toolsets.asset.AssetTools", "save_assets", {"asset_paths": ["/Game/CruiseShip/FX/NS_BowSpray", "/Game/CruiseShip/FX/NS_StormSpray"]}))
