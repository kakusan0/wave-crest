AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
B = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
C = B + "_C:"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6."
def run():
    out = {}
    call(AC + "remove_component", component=ref(C + "DecalNameS_GEN_VARIABLE"))
    call(BP + "compile_blueprint", blueprint=ref(B))
    comp = call(AC + "add_component", owner=ref(B), component_type=ref("/Script/Engine.DecalComponent"), name="DecalNameS")["returnValue"]
    out["comp"] = comp
    out["set"] = call(OB + "set_properties", instance=comp, values=json.dumps({"DecalSize": {"x": 500, "y": 800, "z": 200}, "RelativeLocation": {"x": 11800, "y": 1209, "z": 950}}))["returnValue"]
    out["read"] = call(OB + "get_properties", instance=comp, properties=["DecalSize", "RelativeLocation"])["returnValue"]
    call(BP + "compile_blueprint", blueprint=ref(B))
    out["inst"] = call(OB + "get_properties", instance=ref(LV + "DecalNameS"), properties=["DecalSize", "RelativeLocation"])["returnValue"]
    return out
