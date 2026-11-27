SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."


def run():
    out = {}
    ws = call(SC + "find_actors", root=None, name="", actor_type=ref("/Script/Engine.WorldSettings"), tag="", bounds=None, collision_channels=[])["returnValue"]
    if ws:
        call(OB + "set_properties", instance=ws[0], values=json.dumps({"DefaultGameMode": "/Script/Engine.GameModeBase"}))
        out["gm"] = call(OB + "get_properties", instance=ws[0], properties=["DefaultGameMode"])["returnValue"]
    ps = call(SC + "find_actors", root=None, name="", actor_type=ref("/Script/Engine.PlayerStart"), tag="", bounds=None, collision_channels=[])["returnValue"]
    if ps:
        call(AC + "set_actor_transform", actor=ps[0], xform={"location": {"x": 6000, "y": -4350, "z": 170}, "rotation": {"pitch": 0, "yaw": 90, "roll": 0},
                                                         "scale": {"x": 1, "y": 1, "z": 1}}, worldspace=True)
    rb = call(SC + "find_actors", root=None, name="", actor_type=ref("/Script/MyProject.RoomBuilder"), tag="", bounds=None, collision_channels=[])["returnValue"]
    for a in rb:
        if call(AC + "get_label", actor=a)["returnValue"] == "Type_Dining":
            call(OB + "set_properties", instance=a, values=json.dumps({"bMeasureFps": True}))
            out["probe"] = a["refPath"]
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_InteriorLab"])
    return out
