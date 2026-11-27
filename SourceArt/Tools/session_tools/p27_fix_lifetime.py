"""NS_Rain / NS_Snow 'Fall': the Random lifetime produced garbage (-50000 .. +10000 s), so some drops never died and
piled up to 150k particles (storm top view at 40 fps). Use a direct lifetime instead. (editor open, MCP)"""
import json, sys
from uelib import call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
NS = "NiagaraToolsets.NiagaraToolset_System"
ENUM = "/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"
LT = "/Niagara/Enums/ENiagara_LifetimeMode.ENiagara_LifetimeMode"
for name, life in (("NS_Rain", 1.1), ("NS_Snow", 5.0)):
    S = {"refPath": "/Game/CruiseShip/FX/%s.%s" % (name, name)}
    def r(inp):
        return {"system": S, "emitterName": "Fall", "scriptName": "ParticleSpawnScript", "moduleName": "InitializeParticle",
                "rendererIndex": -1, "inputNameStack": [inp]}
    call(NS, "SetStackInputData", {"stackInputRef": r("Lifetime Mode"), "inputData": {"struct": {"refPath": ENUM},
         "value": {"enum": {"refPath": LT}, "enumName": "ENiagara_LifetimeMode::NewEnumerator0"}}})
    call(NS, "SetStackInputData", {"stackInputRef": r("Lifetime"), "inputData": {"struct": {"refPath": "/Script/Niagara.NiagaraFloat"}, "value": {"value": life}}})
    got = call(NS, "GetStackInputData", {"stackInputRef": r("Lifetime Mode")})
    print(name, json.dumps(got, ensure_ascii=False)[:200])
print(call("editor_toolset.toolsets.asset.AssetTools", "save_assets", {"asset_paths": ["/Game/CruiseShip/FX/NS_Rain", "/Game/CruiseShip/FX/NS_Snow"]}))
