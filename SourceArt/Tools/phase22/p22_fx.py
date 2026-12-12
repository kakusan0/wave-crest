"""Phase 22 (unit 7, effects): the F-35B's heat haze and hover downwash assets. Run with the editor closed:
  UnrealEditor-Cmd.exe <project>/WaveCrest.uproject -run=pythonscript -script=<project>/SourceArt/Tools/phase22/p22_fx.py -unattended -nosplash -nop4
(after `blender -b --factory-startup --python SourceArt/Tools/build_jet_fx.py`). Writes, all under /Game/CruiseShip/FX/:

  M_JetHeatHaze        translucent, refraction "2D Offset" (with Substrate the IOR mode only takes the IOR from F0, so the
                       offset is written directly): two flowing noises -> screen offset x / y, faded along the plume, at the
                       silhouette, with the distance and where the plume meets the ground; front material = Substrate
                       Unlit BSDF (no emission, transmittance 1: only the refraction shows). Scalar "Heat" 0..1.
  SM_Jet_HazeCone      the tube from build_jet_fx.py (SourceArt/Jet/FX/), material M_JetHeatHaze, no collision.
  NS_JetDownwashWater  copy of NS_BowSpray: Fountain = the spray ring blown out over the water, Spray = droplets,
                       Mist = the low spray cloud rolling outward. User.Intensity drives all rates.
  NS_JetDownwashDeck   copy of NS_BowSpray: Fountain = grit / dust kicked out along the deck, Spray off, Mist = thin
                       dust and steam rolling outward.
The existing NS_* / M_* are not changed (they are only read and duplicated). The Niagara stacks are edited through the
NiagaraToolsets toolset (unreal.ToolsetRegistry.execute_tool), which also works in the commandlet. Log: Saved/p22_fx.log.
"""
import json
import os

import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
FX = "/Game/CruiseShip/FX"
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")) if "__file__" in globals() else os.getcwd()
LOG = os.path.join(ROOT, "Saved", "p22_fx.log")
log = []


def say(*a):
    s = " ".join(str(x) for x in a)
    log.append(s)
    unreal.log_warning("P22FX " + s)


# ---------------------------------------------------------------- the haze material
def build_haze_material():
    P = FX + "/M_JetHeatHaze"
    if EAL.does_asset_exist(P):
        m = unreal.load_asset(P)
        MEL.delete_all_material_expressions(m)
    else:
        m = AT.create_asset("M_JetHeatHaze", FX, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", False)
    m.set_editor_property("refraction_method", unreal.RefractionMode.RM_2D_OFFSET)
    try:
        m.set_editor_property("refraction_coverage_mode", unreal.RefractionCoverageMode.RCM_COVERAGE_IGNORED)
    except Exception as e:
        say("no refraction_coverage_mode:", e)
    m.set_editor_property("used_with_static_lighting", False)

    def node(cls, x, y, **p):
        e = MEL.create_material_expression(m, cls, x - 2000, y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        return e

    def con(a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi):
            say("FAILED", a.get_name(), ao, "->", b.get_name(), bi)

    def op(cls, a, b=None, x=0, y=0, ao="", bo="", cb=None, ca=None):
        e = node(cls, x, y)
        if a is not None:
            con(a, ao, e, "A")
        elif ca is not None:
            e.set_editor_property("const_a", ca)
        if b is not None:
            con(b, bo, e, "B")
        elif cb is not None:
            e.set_editor_property("const_b", cb)
        return e

    def param(name, v, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)

    M, A, D = unreal.MaterialExpressionMultiply, unreal.MaterialExpressionAdd, unreal.MaterialExpressionDivide
    heat = param("Heat", 1.0, 1400, 600)
    strength = param("Strength", 0.010, 1400, 700)
    nscale = param("NoiseScale", 0.018, 0, 0)        # per cm of the unscaled tube: ~55 cm cells
    flow = param("FlowSpeed", 2.5, 0, 150)           # noise cells per second along the plume (+X)
    ref_d = param("RefDistance", 1500.0, 900, 900)    # cm: full strength nearer than this, 1/d beyond
    # flowing noise position: local * scale - (t * flow, 0, 0)
    lp = node(unreal.MaterialExpressionLocalPosition, 0, -150)
    pos = op(M, lp, nscale, 200, -100)
    t = node(unreal.MaterialExpressionTime, 0, 300)
    tf = op(M, t, flow, 200, 200)
    shift = node(unreal.MaterialExpressionAppendVector, 400, 200)
    con(op(M, tf, None, 300, 200, cb=-1.0), "", shift, "A")
    con(node(unreal.MaterialExpressionConstant2Vector, 300, 300, r=0.0, g=0.0), "", shift, "B")
    p1 = op(A, pos, shift, 550, -50)
    p2 = op(A, p1, node(unreal.MaterialExpressionConstant3Vector, 450, 100, constant=unreal.LinearColor(17.3, 5.1, 9.7, 0)), 650, 100)

    def noise(at, x, y):
        n = node(unreal.MaterialExpressionNoise, x, y, scale=1.0, levels=2, output_min=-1.0, output_max=1.0, turbulence=False,
                 noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU)
        con(at, "", n, "")
        return n
    n1, n2 = noise(p1, 800, -50), noise(p2, 800, 120)
    off = node(unreal.MaterialExpressionAppendVector, 1000, 30)
    con(n1, "", off, "A")
    con(n2, "", off, "B")
    # along the plume: u = local x / 100 (0 at the nozzle, 1 at the end): fade in over the first 8 %, out as (1-u)^1.5
    u = node(unreal.MaterialExpressionComponentMask, 200, 450, r=True, g=False, b=False, a=False)
    con(lp, "", u, "")
    u = op(D, u, None, 300, 450, cb=100.0)
    sat_u = node(unreal.MaterialExpressionSaturate, 400, 450)
    con(u, "", sat_u, "")
    fade_in = node(unreal.MaterialExpressionSaturate, 600, 400)
    con(op(M, sat_u, None, 500, 400, cb=12.0), "", fade_in, "")
    om = node(unreal.MaterialExpressionOneMinus, 550, 560)
    con(sat_u, "", om, "")
    fade_out = node(unreal.MaterialExpressionPower, 650, 560, const_exponent=1.5)
    con(om, "", fade_out, "Base")
    along = op(M, fade_in, fade_out, 800, 450)
    # silhouette: |N . V|^1.5 (the tube's edges seen side-on vanish)
    ndv = node(unreal.MaterialExpressionDotProduct, 300, 700)
    con(node(unreal.MaterialExpressionVertexNormalWS, 150, 680), "", ndv, "A")
    con(node(unreal.MaterialExpressionCameraVectorWS, 150, 760), "", ndv, "B")
    absn = node(unreal.MaterialExpressionAbs, 450, 700)
    con(ndv, "", absn, "")
    edge = node(unreal.MaterialExpressionPower, 600, 700, const_exponent=1.5)
    con(absn, "", edge, "Base")
    # distance: the 2D offset is in screen units, so a far plume would bend as much as a near one -> RefDistance / max(d, RefDistance)
    depth = node(unreal.MaterialExpressionPixelDepth, 900, 1000)
    mx = node(unreal.MaterialExpressionMax, 1050, 950)
    con(depth, "", mx, "A")
    con(ref_d, "", mx, "B")
    dist = op(D, ref_d, mx, 1150, 950)
    # where it meets the deck / sea: soft
    dfade = node(unreal.MaterialExpressionDepthFade, 1150, 800, fade_distance_default=120.0, opacity_default=1.0)
    k = op(M, op(M, along, edge, 1000, 550), op(M, dist, dfade, 1250, 850), 1300, 650)
    k = op(M, k, op(M, heat, strength, 1500, 650), 1550, 600)
    refr = op(M, off, k, 1700, 300)
    MEL.connect_material_property(refr, "", unreal.MaterialProperty.MP_REFRACTION)
    # front material: nothing but transmittance 1 (the refraction is the only visible thing)
    try:
        unlit = node(unreal.MaterialExpressionSubstrateUnlitBSDF, 1700, 0)
        MEL.connect_material_property(unlit, "", unreal.MaterialProperty.MP_FRONT_MATERIAL)
        say("front material: Substrate Unlit BSDF")
    except Exception as e:
        say("Substrate Unlit BSDF unavailable (%s); legacy pins" % e)
        MEL.connect_material_property(node(unreal.MaterialExpressionConstant3Vector, 1700, 0), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        MEL.connect_material_property(node(unreal.MaterialExpressionConstant, 1700, 100, r=0.0), "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    say("M_JetHeatHaze built")
    return m


# ---------------------------------------------------------------- the haze mesh
def import_haze_mesh(mat):
    src = os.path.join(ROOT, "SourceArt", "Jet", "FX", "SM_Jet_HazeCone.fbx")
    if not os.path.exists(src):
        say("MISSING", src, "(run build_jet_fx.py first)")
        return
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_materials = False
    o.import_textures = False
    o.import_as_skeletal = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    o.static_mesh_import_data.combine_meshes = True
    o.static_mesh_import_data.auto_generate_collision = False
    o.static_mesh_import_data.generate_lightmap_u_vs = False
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = FX
    t.destination_name = "SM_Jet_HazeCone"
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.options = o
    AT.import_asset_tasks([t])
    sm = unreal.load_asset(FX + "/SM_Jet_HazeCone")
    if not sm:
        say("FAILED SM_Jet_HazeCone")
        return
    sm.set_material(0, mat)
    body = sm.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    EAL.save_loaded_asset(sm)
    say("SM_Jet_HazeCone imported, bounds", sm.get_bounds().box_extent)


# ---------------------------------------------------------------- Niagara (NiagaraToolsets through the registry)
NS = "NiagaraToolsets.NiagaraToolset_System"
FLT, COL, V3 = "/Script/Niagara.NiagaraFloat", "/Script/CoreUObject.LinearColor", "/Script/CoreUObject.Vector3f"
ENUM = "/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"
HLSL = "/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"
DYN = "/Script/NiagaraEditor.NiagaraExt_StackInputData_DynamicInput"
DI = "/Script/NiagaraEditor.NiagaraExt_StackInputData_DataInterface"
SPRAY, SMOKE = FX + "/M_SprayParticle.M_SprayParticle", FX + "/M_SmokeParticle.M_SmokeParticle"
SCALE_MOD = "/Niagara/Modules/Update/Size/ScaleSpriteSize.ScaleSpriteSize"


def tool(name, args):
    r = unreal.ToolsetRegistry.execute_tool(NS, name, json.dumps(args))
    err = r.get_editor_property("error")
    if err:
        raise RuntimeError(err)
    v = r.get_editor_property("value")
    return json.loads(v).get("returnValue") if v else None


def ref(S, em, script="", module="", inputs=(), renderer=-1):
    return {"system": S, "emitterName": em, "scriptName": script, "moduleName": module, "rendererIndex": renderer, "inputNameStack": list(inputs)}


def setenum(S, em, script, module, inp, enum_path, display):
    """Set an enum input by its display name. Niagara's enums are user-defined (NewEnumerator0..N) and the commandlet's
    Python cannot read their display names, so try each value and read back the toolset's displayName."""
    r = ref(S, em, script, module, [inp])
    ename = enum_path.split(".")[-1]
    seen = []
    for i in range(16):
        val = {"enum": {"refPath": enum_path}, "enumName": "%s::NewEnumerator%d" % (ename, i)}
        try:
            tool("SetStackInputData", {"stackInputRef": r, "inputData": {"struct": {"refPath": ENUM}, "value": val}})
            got = tool("GetStackInputData", {"stackInputRef": r})
        except Exception as e:
            seen.append("%d:ERR" % i)
            if len(seen) > 3 and all(s.endswith("ERR") for s in seen[-3:]):
                break
            continue
        dn = (got or {}).get("value", {}).get("displayName", "")
        seen.append("%d:%s" % (i, dn))
        if dn.lower() == display.lower():
            return True
    say("ERR enum %s %s.%s: no '%s' in %s" % (em, module, inp, display, seen))
    return False


def setin(S, em, script, module, inp, struct, value):
    try:
        tool("SetStackInputData", {"stackInputRef": ref(S, em, script, module, [inp]), "inputData": {"struct": {"refPath": struct}, "value": value}})
        return True
    except Exception as e:
        say("ERR %s %s.%s: %s" % (em, module, inp, str(e)[:200]))
        return False


def f(v):
    return {"value": float(v)}


LIFE_E = "/Niagara/Enums/ENiagara_LifetimeMode.ENiagara_LifetimeMode"
SHAPE_E = "/Niagara/Enums/Location/ENiagara_LocationShapes.ENiagara_LocationShapes"
VEL_E = "/Niagara/Enums/Utility/ENiagara_VelocityMode.ENiagara_VelocityMode"

W = (0.95, 0.97, 1.0)
# rate (HLSL on User.Intensity), life (direct set), sprite size min/max, colour, ring radius (cm, before the component's
# scale), radial speed (min, max), velocity origin depth below the ring (cm: > 0 tilts the radial push upward),
# gravity z, drag, material, alignment, growth over life
SYSTEMS = {
    "NS_JetDownwashWater": {
        "Fountain": dict(rate="User.Intensity * 420.0", life=1.6, size=(90, 260), color=W + (0.75,), ring=350, speed=(1300, 2300),
                         lift=220, gravity=-980, drag=0.5, mat=SPRAY, align="Automatic", grow=1.8),
        "Spray": dict(rate="User.Intensity * 520.0", life=1.1, size=(12, 40), color=W + (0.85,), ring=300, speed=(1800, 3000),
                      lift=180, gravity=-980, drag=0.3, mat=SPRAY, align="VelocityAligned", grow=1.0),
        "Mist": dict(rate="User.Intensity * 70.0", life=3.2, size=(500, 1000), color=(0.92, 0.94, 0.97, 0.22), ring=450, speed=(700, 1200),
                     lift=60, gravity=40, drag=0.9, mat=SPRAY, align="Automatic", grow=2.6),
    },
    "NS_JetDownwashDeck": {
        "Fountain": dict(rate="User.Intensity * 160.0", life=1.2, size=(20, 70), color=(0.30, 0.28, 0.25, 0.55), ring=250, speed=(1200, 2200),
                         lift=40, gravity=-400, drag=0.8, mat=SMOKE, align="Automatic", grow=2.0),
        "Spray": dict(rate="0.0", life=0.5, size=(5, 10), color=(1, 1, 1, 0.0), ring=100, speed=(10, 20),
                      lift=0, gravity=0, drag=0.0, mat=SMOKE, align="Automatic", grow=1.0),
        "Mist": dict(rate="User.Intensity * 55.0", life=2.6, size=(300, 700), color=(0.78, 0.77, 0.75, 0.20), ring=350, speed=(600, 1100),
                     lift=30, gravity=50, drag=1.0, mat=SMOKE, align="Automatic", grow=2.8),
    },
}


def build_ns(name):
    path = FX + "/" + name
    if not EAL.does_asset_exist(path):
        if not EAL.duplicate_asset(FX + "/NS_BowSpray", path):
            say("FAILED duplicate", name)
            return
        say("duplicated NS_BowSpray ->", name)
    S = {"refPath": "%s.%s" % (path, name)}
    PS, PU, EU = "ParticleSpawnScript", "ParticleUpdateScript", "EmitterUpdateScript"
    for em, p in SYSTEMS[name].items():
        setin(S, em, EU, "SpawnRate", "SpawnRate", HLSL, {"hlslExpression": p["rate"]})
        # lifetime: Direct Set (HANDOFF 4: Random lifetimes broke at run time once)
        setenum(S, em, PS, "InitializeParticle", "Lifetime Mode", LIFE_E, "Direct Set")
        setin(S, em, PS, "InitializeParticle", "Lifetime", FLT, f(p["life"]))
        setin(S, em, PS, "InitializeParticle", "Uniform Sprite Size Min", FLT, f(p["size"][0]))
        setin(S, em, PS, "InitializeParticle", "Uniform Sprite Size Max", FLT, f(p["size"][1]))
        c = p["color"]
        setin(S, em, PS, "InitializeParticle", "Color", COL, {"r": c[0], "g": c[1], "b": c[2], "a": c[3]})
        # a horizontal ring around the touch-down point (owner scale applies: the C++ widens it with height)
        setenum(S, em, PS, "ShapeLocation", "Shape Primitive", SHAPE_E, "Ring / Disc")
        setin(S, em, PS, "ShapeLocation", "Ring Radius", FLT, f(p["ring"]))
        # radial push from a point a little below the ring centre: outward and slightly up
        setenum(S, em, PS, "AddVelocity", "Velocity Mode", VEL_E, "From Point")
        setin(S, em, PS, "AddVelocity", "Velocity Origin", HLSL,
              {"hlslExpression": "Engine.Owner.Position - float3(0.0, 0.0, %.1f)" % p["lift"]})
        setin(S, em, PS, "AddVelocity", "Velocity Speed", DYN,
              {"dynamicInputAsset": {"refPath": "/Niagara/DynamicInputs/UniformRange/V2/RandomRangeFloat.RandomRangeFloat"}})
        for nm, v in (("Minimum", p["speed"][0]), ("Maximum", p["speed"][1])):
            try:
                tool("SetStackInputData", {"stackInputRef": ref(S, em, PS, "AddVelocity", ["Velocity Speed", nm]),
                                           "inputData": {"struct": {"refPath": FLT}, "value": f(v)}})
            except Exception as e:
                say("ERR speed %s %s: %s" % (em, nm, str(e)[:200]))
        setin(S, em, PU, "GravityForce", "Gravity", V3, {"x": 0, "y": 0, "z": p["gravity"]})
        setin(S, em, PU, "Drag", "Drag", FLT, f(p["drag"]))
        try:
            tool("SetRendererData", {"renderer": ref(S, em, renderer=0),
                                     "rendererData": {"propertyValues": json.dumps({"Material": {"refPath": p["mat"]},
                                                                                     "Alignment": p["align"], "bCastShadows": False})}})
        except Exception as e:
            say("ERR renderer %s: %s" % (em, str(e)[:300]))
        if abs(p["grow"] - 1.0) > 0.01:
            mods = [m["moduleName"] for m in tool("GetScriptStackInputValues", {"scriptRef": ref(S, em, PU)})]
            if "ScaleSpriteSize" not in mods:
                try:
                    tool("AddModule", {"moduleLocationRef": ref(S, em, PU), "moduleAsset": {"refPath": SCALE_MOD}})
                except Exception as e:
                    say("ERR add scale %s: %s" % (em, str(e)[:300]))
            key = lambda t, v: {"interpMode": "RCIM_Linear", "tangentMode": "RCTM_User", "tangentWeightMode": "RCTWM_WeightedNone",
                                "time": t, "value": v, "arriveTangent": 0, "arriveTangentWeight": 0, "leaveTangent": 0, "leaveTangentWeight": 0}
            curve = {"Curve": {"keys": [key(0, 1.0), key(1, p["grow"])], "preInfinityExtrap": "RCCE_Constant", "postInfinityExtrap": "RCCE_Constant"},
                     "bUseLUT": True}
            setin(S, em, PU, "ScaleSpriteSize", "Uniform Curve Sprite Scale", DI, {"propertyValues": json.dumps(curve)})
    try:
        issues = tool("GetStackIssues", {"system": S})
        say(name, "issues:", json.dumps(issues, ensure_ascii=False)[:800])
    except Exception as e:
        say(name, "issues: ERR", str(e)[:200])
    sysobj = unreal.load_asset(path)
    EAL.save_loaded_asset(sysobj)
    say(name, "saved")


try:
    mat = build_haze_material()
    import_haze_mesh(mat)
    for n in SYSTEMS:
        build_ns(n)
except Exception as ex:
    import traceback
    say("EXCEPTION", traceback.format_exc())
os.makedirs(os.path.dirname(LOG), exist_ok=True)
open(LOG, "w", encoding="utf-8").write("\n".join(log))
