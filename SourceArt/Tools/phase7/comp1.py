AC = "editor_toolset.toolsets.actor.ActorTools."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
C = BPATH + "_C:"
MESH = "/Game/CruiseShip/Meshes/Engine/"
SLOTS = {"ME": (200, 0, 30), "TC": (1130, 0, 360), "PR": (-1400, 0, 30), "RD": (-1950, 0, 30), "BT": (200, 900, 30), "GN": (200, -1000, 30)}
COUNT = {"ME": 4, "TC": 3, "PR": 3, "RD": 2, "BT": 3, "GN": 3}

def gen(n):
    return ref(C + n + "_GEN_VARIABLE")

def setp(name, vals):
    call(OB + "set_properties", instance=gen(name), values=json.dumps(vals))

def add(name, cls, parent, vals):
    c = call(AC + "add_component", owner=B, component_type=ref(cls), name=name)["returnValue"]
    if parent:
        call(AC + "set_parent_component", component=c, parent=gen(parent))
    setp(name, vals)
    return c

def loc(x, y, z):
    return {"X": x, "Y": y, "Z": z}

def run():
    out = {}
    SMC = "/Script/Engine.StaticMeshComponent"
    SC = "/Script/Engine.SceneComponent"
    hid = {"bVisible": False}
    add("EngineRoom", SC, None, {"RelativeLocation": loc(0, 0, 200000), "bVisible": False})
    add("ER_Room", SMC, "EngineRoom", dict(hid, StaticMesh=MESH + "SM_ER_Room.SM_ER_Room"))
    for s, p in SLOTS.items():
        add("Slot" + s, SC, "EngineRoom", {"RelativeLocation": loc(*p), "bVisible": False})
        for i in range(COUNT[s]):
            nm = "ER_%s%d" % (s, i)
            add(nm, SMC, "Slot" + s, dict(hid, StaticMesh=MESH + "SM_" + nm + "." + "SM_" + nm))
    for i, (x, y) in enumerate([(-1500, 0), (0, 0), (1500, 0), (0, 800), (0, -800), (-1500, 800)]):
        add("ER_Light%d" % i, "/Script/Engine.PointLightComponent", "EngineRoom",
            dict(hid, RelativeLocation=loc(x, y, 980), Intensity=60000.0, IntensityUnits="Lumens",
                 AttenuationRadius=3200.0, CastShadows=(i < 3), SourceRadius=40.0,
                 LightColor={"R": 255, "G": 244, "B": 225, "A": 255}))
    add("WorkshopArm", "/Script/Engine.SpringArmComponent", "EngineRoom",
        {"RelativeLocation": loc(200, 0, 300), "RelativeRotation": {"Pitch": -22.0, "Yaw": 140.0, "Roll": 0.0},
         "TargetArmLength": 2400.0, "bDoCollisionTest": False, "bEnableCameraLag": False, "bVisible": False})
    add("WorkshopCamera", "/Script/Engine.CameraComponent", "WorkshopArm", {"bAutoActivate": False, "FieldOfView": 80.0})
    for side, y in (("L", -700), ("R", 700)):
        add("Pod" + side, SMC, "Hull", {"StaticMesh": MESH + "SM_Ext_Azipod.SM_Ext_Azipod",
                                        "RelativeLocation": loc(-13600, y, -550), "bVisible": False})
    call(BP + "compile_blueprint", blueprint=B)
    out["arm_cam"] = call(OB + "get_properties", instance=gen("WorkshopCamera"), properties=["bAutoActivate"])["returnValue"]
    return out
