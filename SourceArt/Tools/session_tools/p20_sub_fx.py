"""Phase 20 look (film shots): Niagara systems for the submarine's weapons. Run with the editor open (MCP):
  MSYS_NO_PATHCONV=1 uv run --no-project -q python p20_sub_fx.py [name ...]

Each system is a copy of NS_BowSpray (three sprite emitters: Fountain / Spray / Mist, rates from HLSL on
User.Intensity / User.Plunge) retuned and given the fire / smoke materials (phase20/p20_look_materials.py):
  NS_SubWaterColumn   underwater explosion: column (Fountain), droplet plumes (Spray), dome + base surge (Mist)
  NS_SubFireball      explosion in the air: fire (Fountain), sparks (Spray), black smoke (Mist)
  NS_SubShipFire      a burning ship (continuous): flames, embers, a leaning black smoke column
  NS_SubMissileTrail  booster flame (Fountain) and white smoke trail (Mist); moved along with the missile
  NS_SubLaunchSteam   vertical launch: water thrown up (Fountain / Spray) and a steam cloud (Mist)
The C++ (SubWeapons.cpp) spawns them and stops the one-shot ones after a fraction of a second, so a rate here is
"particles per second while the burst lasts". Growth over life comes from an added ScaleSpriteSize module.
"""
import json, sys
from uelib import call
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
NS = "NiagaraToolsets.NiagaraToolset_System"
AS = "editor_toolset.toolsets.asset.AssetTools"
FX = "/Game/CruiseShip/FX/"
FLT, COL, V3, V2 = "/Script/Niagara.NiagaraFloat", "/Script/CoreUObject.LinearColor", "/Script/CoreUObject.Vector3f", "/Script/CoreUObject.Vector2f"
HLSL = "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"
DI = "/Script/NiagaraEditor.NiagaraExt_StackInputData_DataInterface"
DYN = "/Script/NiagaraEditor.NiagaraExt_StackInputData_DynamicInput"
BUBBLE = FX + "M_BubbleParticle.M_BubbleParticle"
SPRAY, SMOKE, FIRE = FX + "M_SprayParticle.M_SprayParticle", FX + "M_SmokeParticle.M_SmokeParticle", FX + "M_FireParticle.M_FireParticle"
SCALE_MOD = "/Niagara/Modules/Update/Size/ScaleSpriteSize.ScaleSpriteSize"
log = []

# per system, per emitter: rate (HLSL), life, size, colour (HDR allowed for fire), shape radius, speed, cone,
# gravity (x, y, z), drag, material, alignment, grow (sprite size multiplier at the end of life)
W = (0.95, 0.97, 1.0)
SYSTEMS = {
    "NS_SubWaterColumn": {
        "Fountain": dict(rate="User.Plunge * 2600.0", life=(2.6, 4.6), size=(450, 1300), color=(1.6, 1.65, 1.7, 1.0), radius=500, speed=(1200, 4800), cone=6,
                         gravity=(0, 0, -980), drag=0.05, mat=SPRAY, align="Automatic", grow=2.0),
        "Spray": dict(rate="User.Plunge * 1500.0", life=(2.0, 4.0), size=(40, 160), color=(1.6, 1.6, 1.6, 1.0), radius=500, speed=(1500, 4000), cone=25,
                      gravity=(0, 0, -980), drag=0.3, mat=SPRAY, align="VelocityAligned", grow=1.0),
        "Mist": dict(rate="User.Intensity * 110.0", life=(5.0, 9.0), size=(1500, 3500), color=(1.3, 1.32, 1.36, 0.45), radius=1500,
                     speed=1800, cone=88, gravity=(0, 0, -100), drag=0.7, mat=SPRAY, align="Automatic", grow=3.0),
    },
    "NS_SubFireball": {
        "Fountain": dict(rate="User.Plunge * 800.0", life=(0.6, 1.4), size=(600, 1500), color=(40.0, 20.0, 8.0, 1.0), radius=400, speed=(300, 1800),
                         cone=90, gravity=(0, 0, 300), drag=1.5, mat=FIRE, align="Automatic", grow=2.5),
        "Spray": dict(rate="User.Plunge * 1500.0", life=(0.8, 2.0), size=(20, 60), color=(30.0, 14.0, 4.0, 1.0), radius=200, speed=4000,
                      cone=70, gravity=(0, 0, -980), drag=0.2, mat=FIRE, align="VelocityAligned", grow=1.0),
        "Mist": dict(rate="User.Intensity * 300.0", life=(10.0, 18.0), size=(1200, 2500), color=(0.04, 0.035, 0.03, 0.85), radius=800,
                     speed=600, cone=60, gravity=(0, 0, 150), drag=0.6, mat=SMOKE, align="Automatic", grow=3.5),
    },
    "NS_SubShipFire": {
        "Fountain": dict(rate="User.Intensity * 60.0", life=(0.7, 1.4), size=(300, 800), color=(25.0, 12.0, 4.0, 1.0), radius=400, speed=300,
                         cone=15, gravity=(0, 0, 400), drag=1.0, mat=FIRE, align="Automatic", grow=1.8),
        "Spray": dict(rate="User.Intensity * 20.0", life=(2.0, 4.0), size=(15, 40), color=(20.0, 8.0, 2.0, 1.0), radius=300, speed=600,
                      cone=30, gravity=(0, 0, 100), drag=0.5, mat=FIRE, align="Automatic", grow=1.0),
        "Mist": dict(rate="User.Intensity * 20.0", life=(18.0, 28.0), size=(1200, 2500), color=(0.03, 0.028, 0.025, 0.9), radius=300,
                     speed=400, cone=10, gravity=(150, 80, 60), drag=0.15, mat=SMOKE, align="Automatic", grow=5.0),
    },
    "NS_SubMissileTrail": {
        "Fountain": dict(rate="400.0", life=(0.06, 0.12), size=(150, 300), color=(60.0, 35.0, 15.0, 1.0), radius=30, speed=50, cone=10,
                         gravity=(0, 0, 0), drag=0.0, mat=FIRE, align="Automatic", grow=0.6),
        "Spray": dict(rate="0.0", life=(0.5, 1.0), size=(10, 20), color=(1, 1, 1, 0.0), radius=10, speed=10, cone=10,
                      gravity=(0, 0, 0), drag=0.0, mat=SPRAY, align="Automatic", grow=1.0),
        "Mist": dict(rate="400.0", life=(6.0, 10.0), size=(400, 700), color=(0.85, 0.85, 0.83, 0.7), radius=50, speed=100, cone=90,
                     gravity=(0, 0, 20), drag=1.0, mat=SMOKE, align="Automatic", grow=4.0),
    },
    "NS_SubBubbles": {
        # torpedo propulsor wake under the sea: fine bubbles that rise, and a faint cloud of churned water
        "Fountain": dict(rate="User.Intensity * 350.0", life=(1.5, 3.0), size=(8, 30), color=(1.0, 1.0, 1.0, 0.8), radius=20, speed=40, cone=180,
                         gravity=(0, 0, 160), drag=1.5, mat=BUBBLE, align="Automatic", grow=1.4),
        "Spray": dict(rate="0.0", life=(0.5, 1.0), size=(5, 10), color=(1, 1, 1, 0.0), radius=10, speed=10, cone=10,
                      gravity=(0, 0, 0), drag=0.0, mat=BUBBLE, align="Automatic", grow=1.0),
        "Mist": dict(rate="User.Intensity * 40.0", life=(2.0, 4.0), size=(80, 200), color=(0.9, 0.95, 1.0, 0.18), radius=30,
                     speed=20, cone=180, gravity=(0, 0, 40), drag=1.0, mat=BUBBLE, align="Automatic", grow=2.5),
    },
    "NS_SubLaunchSteam": {
        "Fountain": dict(rate="User.Plunge * 150.0", life=(0.8, 1.4), size=(80, 200), color=W + (0.9,), radius=150, speed=1200, cone=10,
                         gravity=(0, 0, -980), drag=0.1, mat=SPRAY, align="Automatic", grow=1.5),
        "Spray": dict(rate="User.Plunge * 800.0", life=(1.0, 2.0), size=(20, 60), color=W + (0.8,), radius=150, speed=2000, cone=20,
                      gravity=(0, 0, -980), drag=0.3, mat=SPRAY, align="VelocityAligned", grow=1.0),
        "Mist": dict(rate="User.Intensity * 50.0", life=(2.5, 4.0), size=(200, 450), color=(0.95, 0.95, 0.95, 0.25), radius=300,
                     speed=300, cone=25, gravity=(0, 0, 80), drag=1.0, mat=SMOKE, align="Automatic", grow=2.5),
    },
}


def ref(S, em, script="", module="", inputs=(), renderer=-1):
    return {"system": S, "emitterName": em, "scriptName": script, "moduleName": module, "rendererIndex": renderer, "inputNameStack": list(inputs)}


def setin(S, em, script, module, inp, struct, value):
    try:
        call(NS, "SetStackInputData", {"stackInputRef": ref(S, em, script, module, [inp]), "inputData": {"struct": {"refPath": struct}, "value": value}})
    except Exception as e:
        log.append("ERR %s %s.%s: %s" % (em, module, inp, str(e)[:200]))


def f(v):
    return {"value": float(v)}


def build(name):
    path = FX + name
    if not call(AS, "exists", {"path": path}):
        call(AS, "duplicate", {"path": FX + "NS_BowSpray", "new_path": path})
        log.append("duplicated " + name)
    S = {"refPath": "%s.%s" % (path, name)}
    for em, p in SYSTEMS[name].items():
        setin(S, em, "EmitterUpdateScript", "SpawnRate", "SpawnRate", HLSL, {"hlslExpression": p["rate"]})
        setin(S, em, "ParticleSpawnScript", "InitializeParticle", "Lifetime Min", FLT, f(p["life"][0]))
        setin(S, em, "ParticleSpawnScript", "InitializeParticle", "Lifetime Max", FLT, f(p["life"][1]))
        setin(S, em, "ParticleSpawnScript", "InitializeParticle", "Uniform Sprite Size Min", FLT, f(p["size"][0]))
        setin(S, em, "ParticleSpawnScript", "InitializeParticle", "Uniform Sprite Size Max", FLT, f(p["size"][1]))
        c = p["color"]
        setin(S, em, "ParticleSpawnScript", "InitializeParticle", "Color", COL, {"r": c[0], "g": c[1], "b": c[2], "a": c[3]})
        setin(S, em, "ParticleSpawnScript", "ShapeLocation", "Sphere Radius", FLT, f(p["radius"]))
        if isinstance(p["speed"], tuple):
            # a random initial speed per particle: a burst then spreads into a column instead of one travelling clump
            setin(S, em, "ParticleSpawnScript", "AddVelocity", "Velocity Speed", DYN,
                  {"dynamicInputAsset": {"refPath": "/Niagara/DynamicInputs/UniformRange/V2/RandomRangeFloat.RandomRangeFloat"}})
            call_in = lambda nm, v: call(NS, "SetStackInputData", {"stackInputRef": ref(S, em, "ParticleSpawnScript", "AddVelocity", ["Velocity Speed", nm]),
                                                                  "inputData": {"struct": {"refPath": FLT}, "value": f(v)}})
            try:
                call_in("Minimum", p["speed"][0])
                call_in("Maximum", p["speed"][1])
            except Exception as e:
                log.append("ERR speed range %s: %s" % (em, str(e)[:200]))
        else:
            setin(S, em, "ParticleSpawnScript", "AddVelocity", "Velocity Speed", FLT, f(p["speed"]))
        setin(S, em, "ParticleSpawnScript", "AddVelocity", "Cone Angle", FLT, f(p["cone"]))
        g = p["gravity"]
        setin(S, em, "ParticleUpdateScript", "GravityForce", "Gravity", V3, {"x": g[0], "y": g[1], "z": g[2]})
        setin(S, em, "ParticleUpdateScript", "Drag", "Drag", FLT, f(p["drag"]))
        try:
            call(NS, "SetRendererData", {"renderer": ref(S, em, renderer=0),
                                         "rendererData": {"propertyValues": json.dumps({"Material": {"refPath": p["mat"]},
                                                                                         "Alignment": p["align"], "bCastShadows": False})}})
        except Exception as e:
            log.append("ERR renderer %s: %s" % (em, str(e)[:300]))
        # growth over life
        if abs(p["grow"] - 1.0) > 0.01:
            mods = [m["moduleName"] for m in call(NS, "GetScriptStackInputValues", {"scriptRef": ref(S, em, "ParticleUpdateScript")})]
            if "ScaleSpriteSize" not in mods:
                try:
                    call(NS, "AddModule", {"moduleLocationRef": ref(S, em, "ParticleUpdateScript"), "moduleAsset": {"refPath": SCALE_MOD}})
                except Exception as e:
                    log.append("ERR add scale %s: %s" % (em, str(e)[:300]))
            # "Uniform Curve" mode: sprite scale over normalized age, 1 at birth -> grow at death
            key = lambda t, v: {"interpMode": "RCIM_Linear", "tangentMode": "RCTM_User", "tangentWeightMode": "RCTWM_WeightedNone",
                                "time": t, "value": v, "arriveTangent": 0, "arriveTangentWeight": 0, "leaveTangent": 0, "leaveTangentWeight": 0}
            curve = {"Curve": {"keys": [key(0, 1.0), key(1, p["grow"])], "preInfinityExtrap": "RCCE_Constant", "postInfinityExtrap": "RCCE_Constant"},
                     "bUseLUT": True}
            setin(S, em, "ParticleUpdateScript", "ScaleSpriteSize", "Uniform Curve Sprite Scale", DI, {"propertyValues": json.dumps(curve)})
    issues = call(NS, "GetStackIssues", {"system": S})
    log.append("%s issues: %s" % (name, json.dumps(issues, ensure_ascii=False)[:600]))
    call(AS, "save_assets", {"asset_paths": [path]})


for n in (sys.argv[1:] or list(SYSTEMS)):
    build(n)
print("\n".join(log))
