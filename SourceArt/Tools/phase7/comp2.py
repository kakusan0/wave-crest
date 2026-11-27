AC = "editor_toolset.toolsets.actor.ActorTools."
BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
C = BPATH + "_C:"
def run():
    out = {}
    for side in "LR":
        c = call(AC + "add_component", owner=B, component_type=ref("/Script/Engine.StaticMeshComponent"), name="PropCPP" + side)["returnValue"]
        call(AC + "set_parent_component", component=c, parent=ref(C + "Propeller_" + side + "_GEN_VARIABLE"))
        call(OB + "set_properties", instance=ref(C + "PropCPP" + side + "_GEN_VARIABLE"), values=json.dumps(
            {"StaticMesh": "/Game/CruiseShip/Meshes/Engine/SM_Ext_PropCPP.SM_Ext_PropCPP", "bVisible": False}))
    call(BP + "compile_blueprint", blueprint=B)
    out["ok"] = call(BP + "find_node_types", graph={"refPath": BPATH + ":EventGraph"}, type_id_filter="PropCPP", context_pins=[])["returnValue"][:2]
    return out
