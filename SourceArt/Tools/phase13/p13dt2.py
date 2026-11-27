AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    out = {}
    cs = call(AC + "get_components", actor=ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]
    out["bp"] = [c["refPath"] for c in cs]
    for c in cs:
        out[c["refPath"].split(":")[-1]] = call(OB + "get_properties", instance=c, properties=["DecalSize", "RelativeLocation"])["returnValue"]
    cs2 = call(AC + "get_components", actor=ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"), component_type=ref("/Script/MyProject.ShipAutopilotComponent"))["returnValue"]
    out["ap"] = [c["refPath"] for c in cs2]
    return out
