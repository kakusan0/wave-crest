SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
AS = "editor_toolset.toolsets.asset.AssetTools."


def run():
    out = {}
    acts = call(SC + "find_actors", root=None, name="", actor_type=None, tag="", bounds=None, collision_channels=[])["returnValue"]
    for a in acts:
        nm = a["refPath"].split(".")[-1]
        try:
            lab = call(AC + "get_label", actor=a)["returnValue"]
        except Exception:
            lab = "?"
        if nm.startswith(("DirectionalLight", "SkyLight", "PlayerStart", "SkyAtmosphere", "ExponentialHeightFog", "VolumetricCloud", "BuoyancyManager")):
            tr = call(AC + "get_actor_transform", actor=a)["returnValue"]
            tr["location"] = {"x": -4000, "y": 3000, "z": tr["location"]["z"]}
            call(AC + "set_actor_transform", actor=a, xform=tr, worldspace=True)
            out[nm] = "moved"
        elif nm.startswith(("StaticMeshActor", "Floor")) or lab in ("Floor", "Sphere"):
            call(SC + "remove_from_scene", actor=a)
            out[nm] = "deleted (" + lab + ")"
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_InteriorLab"])
    return out
