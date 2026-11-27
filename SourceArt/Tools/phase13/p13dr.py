OB = "editor_toolset.toolsets.object.ObjectTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
C = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C:"
def run():
    out = {}
    try:
        out["rm"] = call(AC + "remove_component", component=ref(C + "Decal_GEN_VARIABLE"))["returnValue"]
    except Exception as e:
        out["rm"] = str(e)[:200]
    call(BP + "compile_blueprint", blueprint=ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"))
    c = ref(LV + "BP_CruiseShip_C_6.DecalNameS")
    out["reset"] = call(OB + "reset_properties", instance=c, properties=["DecalSize", "RelativeLocation", "RelativeRotation", "FadeScreenSize", "DecalMaterial"])["returnValue"]
    out["now"] = call(OB + "get_properties", instance=c, properties=["DecalMaterial", "DecalSize", "RelativeLocation", "RelativeRotation"])["returnValue"]
    comps = call(AC + "get_components", actor=ref(LV + "BP_CruiseShip_C_6"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]
    out["decals"] = [x["refPath"].split(".")[-1] for x in comps]
    return out
