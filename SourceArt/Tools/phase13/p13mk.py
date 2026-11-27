AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
B = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6"
def run():
    out = {}
    have = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=ref(LV), component_type=None)["returnValue"]]
    if "Markings" not in have:
        out["add"] = call(AC + "add_component", owner=ref(B), component_type=ref("/Script/MyProject.ShipMarkingsComponent"), name="Markings")["returnValue"]
        call(BP + "compile_blueprint", blueprint=ref(B))
    out["n"] = call(OB + "get_properties", instance=ref(LV + ".Markings"), properties=["NumDecals"])["returnValue"]
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Blueprints/BP_CruiseShip", "/Game/CruiseShip/Maps/L_Harbor"])
    return out
