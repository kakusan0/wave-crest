SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."


def run():
    out = {}
    acts = call(SC + "find_actors", root=None, name="", actor_type=ref("/Script/MyProject.RoomBuilder"), tag="", bounds=None, collision_channels=[])["returnValue"]
    for a in acts:
        lab = call(AC + "get_label", actor=a)["returnValue"]
        p = json.loads(call(OB + "get_properties", instance=a, properties=["InstanceCount", "ComponentCount", "Seed"])["returnValue"])
        loc = call(AC + "get_actor_transform", actor=a)["returnValue"]["location"]
        out[lab] = "%s @ (%.0f, %.0f)" % (p, loc["x"], loc["y"])
    return out
