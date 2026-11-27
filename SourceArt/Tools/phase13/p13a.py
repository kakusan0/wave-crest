SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."


def run():
    out = {}
    if "L_Harbor" not in call(SC + "get_current_level")["returnValue"]:
        call(SC + "load_level", level_path="/Game/CruiseShip/Maps/L_Harbor")
    out["level"] = call(SC + "get_current_level")["returnValue"]
    ship = ref("/Game/CruiseShip/Meshes/SM_CruiseShip_Exterior.SM_CruiseShip_Exterior")
    slots = call(SM + "get_material_slots", mesh=ship)["returnValue"]
    out["ship_slots"] = {s: call(SM + "get_material", mesh=ship, slot_name=s)["returnValue"]["refPath"].split(".")[-1] for s in slots}
    out["ship_bounds"] = call(SM + "get_bounds", mesh=ship)["returnValue"]
    out["ship_tris"] = call(SM + "get_triangle_count", mesh=ship, lod_index=0)["returnValue"]
    out["mats"] = call(AS + "find_assets", folder_path="/Game/CruiseShip/Materials", name="", asset_type=None, recursive=True)["returnValue"]
    acts = call(SC + "find_actors", root=None, name="", actor_type=None, tag="", bounds=None, collision_channels=[])["returnValue"]
    names = [a["refPath"].split(".")[-1] for a in acts]
    out["actors"] = [n for n in names if any(k in n for k in ("Water", "PostProcess", "Sky", "Light", "Fog", "Exclusion", "Ocean", "Cloud"))]
    return out
