"""NS_StormSpray (Phase 15, 2.): spray torn off breaking crests by a gale. Two layers (editor open, MCP):
  Spray    = sheets of spume, big soft sprites blown downwind
  Fountain = fine droplets, velocity-aligned streaks
User.Intensity = wind (28..45 kn) x how much the crest under the patch is breaking (ASeaStateDirector::UpdateSpray).
usage: MSYS_NO_PATHCONV=1 uv run --no-project -q python p24_stormspray.py"""
import json, sys
from uelib import call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
NS = "NiagaraToolsets.NiagaraToolset_System"
S = {"refPath": "/Game/CruiseShip/FX/NS_StormSpray.NS_StormSpray"}
FLT, COL, V3 = "/Script/Niagara.NiagaraFloat", "/Script/CoreUObject.LinearColor", "/Script/CoreUObject.Vector3f"
HLSL = "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"
log = []
def ref(em, script="", module="", inputs=(), renderer=-1):
    return {"system": S, "emitterName": em, "scriptName": script, "moduleName": module, "rendererIndex": renderer, "inputNameStack": list(inputs)}
def setin(em, script, module, inp, struct, value):
    try:
        call(NS, "SetStackInputData", {"stackInputRef": ref(em, script, module, [inp]), "inputData": {"struct": {"refPath": struct}, "value": value}})
    except Exception as e:
        log.append("ERR %s %s.%s: %s" % (em, module, inp, str(e)[:160]))
f = lambda v: {"value": float(v)}
LAYERS = {
    "Spray": dict(rate="User.Intensity * 60.0", life=(2.0, 3.5), size=(300, 900), color=(0.88, 0.92, 0.96, 0.45),
                  radius=1500, speed=500, cone=40, gravity=-150, drag=1.4, align="Automatic"),
    "Fountain": dict(rate="User.Intensity * 500.0", life=(0.8, 1.6), size=(20, 70), color=(0.92, 0.95, 1.0, 0.7),
                     radius=1500, speed=1200, cone=30, gravity=-800, drag=0.6, align="VelocityAligned"),
}
for em, p in LAYERS.items():
    setin(em, "EmitterUpdateScript", "SpawnRate", "SpawnRate", HLSL, {"hlslExpression": p["rate"]})
    setin(em, "ParticleSpawnScript", "InitializeParticle", "Lifetime Min", FLT, f(p["life"][0]))
    setin(em, "ParticleSpawnScript", "InitializeParticle", "Lifetime Max", FLT, f(p["life"][1]))
    setin(em, "ParticleSpawnScript", "InitializeParticle", "Uniform Sprite Size Min", FLT, f(p["size"][0]))
    setin(em, "ParticleSpawnScript", "InitializeParticle", "Uniform Sprite Size Max", FLT, f(p["size"][1]))
    c = p["color"]
    setin(em, "ParticleSpawnScript", "InitializeParticle", "Color", COL, {"r": c[0], "g": c[1], "b": c[2], "a": c[3]})
    setin(em, "ParticleSpawnScript", "ShapeLocation", "Sphere Radius", FLT, f(p["radius"]))
    setin(em, "ParticleSpawnScript", "AddVelocity", "Velocity Speed", FLT, f(p["speed"]))
    setin(em, "ParticleSpawnScript", "AddVelocity", "Cone Angle", FLT, f(p["cone"]))
    setin(em, "ParticleUpdateScript", "GravityForce", "Gravity", V3, {"x": 0, "y": 0, "z": p["gravity"]})
    setin(em, "ParticleUpdateScript", "Drag", "Drag", FLT, f(p["drag"]))
    try:
        call(NS, "SetRendererData", {"renderer": ref(em, renderer=0), "rendererData": {"propertyValues": json.dumps({"Alignment": p["align"], "bCastShadows": False})}})
    except Exception as e:
        log.append("ERR renderer %s: %s" % (em, str(e)[:160]))
print("\n".join(log) or "all inputs set")
print(call("editor_toolset.toolsets.asset.AssetTools", "save_assets", {"asset_paths": ["/Game/CruiseShip/FX/NS_StormSpray"]}))
