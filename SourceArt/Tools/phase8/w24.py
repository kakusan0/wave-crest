AC = "editor_toolset.toolsets.actor.ActorTools."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
C = BPATH + "_C:"
L = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_5."
def run():
    out = {}
    for n in ["RainGlass", "WiperL", "WiperR"]:
        call(AC + "set_parent_component", component=ref(C + n + "_GEN_VARIABLE"), parent=ref(C + "Hull_GEN_VARIABLE"))
    call(BP + "compile_blueprint", blueprint=ref(BPATH))
    for n in ["RainGlass", "WiperL", "WiperR"]:
        try:
            call(AC + "set_parent_component", component=ref(L + n), parent=ref(L + "Hull"))
        except Exception as e:
            out[n] = str(e)[:200]
        out[n + "_p"] = call(AC + "get_parent_component", component=ref(L + n))["returnValue"]
    return out
