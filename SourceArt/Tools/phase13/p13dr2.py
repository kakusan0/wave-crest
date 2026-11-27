AC = "editor_toolset.toolsets.actor.ActorTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
C = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C:"
def run():
    r = call(AC + "remove_component", component=ref(C + "DecalNameS_GEN_VARIABLE"))["returnValue"]
    call(BP + "compile_blueprint", blueprint=ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"))
    return {"rm": r}
