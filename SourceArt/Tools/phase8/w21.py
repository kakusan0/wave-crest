AC = "editor_toolset.toolsets.actor.ActorTools."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
C = BPATH + "_C:"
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
    M = "/Game/CruiseShip/Meshes/Weather/"
    out["bi_parent"] = call(OB + "get_properties", instance=gen("BridgeInterior"), properties=["AttachParent"])["returnValue"] if False else ""
    add("RainGlass", SMC, "ShipBody", {"StaticMesh": M + "SM_Bridge_RainGlass.SM_Bridge_RainGlass", "RelativeLocation": loc(0, 0, 0),
                                        "CastShadow": False, "BodyInstance": {"CollisionEnabled": "NoCollision"}})
    for nm, y in (("WiperL", -300.0), ("WiperR", 300.0)):
        add(nm, SMC, "ShipBody", {"StaticMesh": M + "SM_CruiseShip_Wiper.SM_CruiseShip_Wiper", "RelativeLocation": loc(9007.0, y, 4200.0),
                                  "CastShadow": False, "BodyInstance": {"CollisionEnabled": "NoCollision"}})
    call(BP + "compile_blueprint", blueprint=B)
    out["vals"] = call(OB + "get_properties", instance=gen("WiperL"), properties=["StaticMesh", "RelativeLocation"])["returnValue"]
    return out
