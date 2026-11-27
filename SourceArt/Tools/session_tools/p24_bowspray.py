"""Bow spray in three layers (Phase 15, 2.): run with the editor open (MCP).
  Fountain = water masses thrown up when the stem buries into a crest (heavy, short)
  Spray    = fine droplets, velocity-aligned streaks
  Mist     = large faint sprites that hang and drift
User.Intensity (0..1, steady bow wave from speed) and User.Plunge (0..1, how hard the stem just dug in) are set by
ShipWaveMotionComponent. usage: MSYS_NO_PATHCONV=1 uv run --no-project -q python p24_bowspray.py
"""
import json, sys
from uelib import call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
NS = "NiagaraToolsets.NiagaraToolset_System"
S = {"refPath": "/Game/CruiseShip/FX/NS_BowSpray.NS_BowSpray"}
FLT, COL, V3 = "/Script/Niagara.NiagaraFloat", "/Script/CoreUObject.LinearColor", "/Script/CoreUObject.Vector3f"
HLSL = "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"
log = []


def ref(em, script="", module="", inputs=(), renderer=-1):
    return {"system": S, "emitterName": em, "scriptName": script, "moduleName": module, "rendererIndex": renderer, "inputNameStack": list(inputs)}


def setin(em, script, module, inp, struct, value):
    try:
        call(NS, "SetStackInputData", {"stackInputRef": ref(em, script, module, [inp]), "inputData": {"struct": {"refPath": struct}, "value": value}})
    except Exception as e:
        log.append("ERR %s %s.%s: %s" % (em, module, inp, str(e)[:200]))


def f(v):
    return {"value": float(v)}


try:
    call(NS, "AddUserVariables", {"system": S, "variablesToAdd": [{"name": "Plunge", "description": "0..1 stem burying into a crest",
                                                                     "type": {"classStructOrEnum": {"refPath": FLT}},
                                                                     "defaultValue": {"struct": {"refPath": FLT}, "value": {"value": 0.0}}}]})
except Exception as e:
    log.append("user var: " + str(e)[:120])

LAYERS = {
    "Fountain": dict(rate="User.Plunge * 260.0 + User.Intensity * 12.0", life=(1.6, 2.6), size=(120, 360), color=(0.95, 0.97, 1.0, 0.9),
                     radius=500, speed=1300, cone=35, gravity=-980, drag=0.15, align="Automatic"),
    "Spray": dict(rate="User.Intensity * 300.0 + User.Plunge * 900.0", life=(1.0, 2.0), size=(15, 60), color=(0.92, 0.96, 1.0, 0.75),
                  radius=400, speed=1100, cone=50, gravity=-980, drag=0.8, align="VelocityAligned"),
    "Mist": dict(rate="User.Intensity * 3.0 + User.Plunge * 60.0", life=(3.0, 5.0), size=(600, 1600), color=(0.9, 0.93, 0.97, 0.16),
                 radius=800, speed=250, cone=70, gravity=-60, drag=1.2, align="Automatic"),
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
    setin(em, "ParticleUpdateScript", "SolveForcesAndVelocity", "Speed Limit", FLT, f(3000))
    try:
        call(NS, "SetRendererData", {"renderer": ref(em, renderer=0), "rendererData": {"propertyValues": json.dumps({"Alignment": p["align"], "bCastShadows": False})}})
    except Exception as e:
        log.append("ERR renderer %s: %s" % (em, str(e)[:200]))
issues = call(NS, "GetStackIssues", {"system": S})
print("\n".join(log) or "all inputs set")
print("issues:", json.dumps(issues, ensure_ascii=False)[:1500])
try:
    print(call("editor_toolset.toolsets.asset.AssetTools", "save_assets", {"asset_paths": ["/Game/CruiseShip/FX/NS_BowSpray"]}))
except Exception as e:
    print("save:", str(e)[:300])
