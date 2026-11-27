AC = "editor_toolset.toolsets.actor.ActorTools."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
def run():
    out = {}
    out["rm"] = call(AC + "remove_component", component=ref(BPATH + "_C:ShipAutopilot1_GEN_VARIABLE"))["returnValue"]
    call(BP + "compile_blueprint", blueprint=ref(BPATH))
    out["comps"] = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6"))["returnValue"] if "Autopilot" in c["refPath"]]
    return out
