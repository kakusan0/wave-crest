AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
R = "/Game/CruiseShip/Interior"
LAB = "/Game/CruiseShip/Maps/L_InteriorLab"


def run():
    out = {}
    if not call(AS + "exists", path=LAB)["returnValue"]:
        call(AS + "duplicate", path="/Engine/Maps/Templates/Template_Default", new_path=LAB)
    call(AS + "save_assets", asset_paths=[LAB])
    call(SC + "load_level", level_path=LAB)
    out["level"] = call(SC + "get_current_level")["returnValue"]
    acts = call(SC + "find_actors", root=None, name="", actor_type=None, tag="", bounds=None, collision_channels=[])["returnValue"]
    out["actors"] = []
    for a in acts:
        lab = a["refPath"].split(".")[-1]
        out["actors"].append(lab)
    return out
