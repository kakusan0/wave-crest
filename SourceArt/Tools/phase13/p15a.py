OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
BP = "editor_toolset.toolsets.blueprint.BlueprintTools."
D = "/Game/CruiseShip/Interior/Data/"
B = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
# new type: (source, values)
TYPES = {
    "DA_RoomType_ShipSuite": ("DA_RoomType_Suite", {"WidthM": 10, "DepthM": 6}),
    "DA_RoomType_ShipDining": ("DA_RoomType_Dining", {"WidthM": 16, "DepthM": 14, "WindowWall": -1}),
    "DA_RoomType_ShipCafeBar": ("DA_RoomType_CafeBar", {"WidthM": 10, "DepthM": 14, "WindowWall": -1}),
    "DA_RoomType_ShipLibrary": ("DA_RoomType_Library", {"WidthM": 8, "DepthM": 14, "WindowWall": -1}),
    "DA_RoomType_ShipLobby": ("DA_RoomType_Atrium", {"WidthM": 14, "DepthM": 14, "Floors": 1, "GalleryM": 0, "DoorWall": -1, "WindowWall": -1}),
    "DA_RoomType_ShipCorridor": ("DA_RoomType_CabinInside", {"WidthM": 50, "DepthM": 2, "DoorWall": -1, "WindowWall": -1, "Furniture": [], "LightAreaM2": 8.0, "AisleCm": 0.0}),
    "DA_RoomType_ShipCross": ("DA_RoomType_CabinInside", {"WidthM": 2, "DepthM": 14, "DoorWall": -1, "WindowWall": -1, "Furniture": [], "LightAreaM2": 8.0, "AisleCm": 0.0}),
}


def run():
    out = {}
    saves = []
    for n, (src, vals) in TYPES.items():
        if not call(AS + "exists", path=D + n)["returnValue"]:
            call(AS + "duplicate", path=D + src, new_path=D + n)
        a = ref(D + n + "." + n)
        call(OB + "set_properties", instance=a, values=json.dumps(vals))
        out[n] = call(OB + "get_properties", instance=a, properties=["WidthM", "DepthM", "DoorWall", "WindowWall", "Floors"])["returnValue"]
        saves.append(D + n)
    # walk component on the ship
    have = [c["refPath"].split(".")[-1] for c in call(AC + "get_components", actor=ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.BP_CruiseShip_C_6"), component_type=None)["returnValue"]]
    if "Walk" not in have:
        out["add"] = call(AC + "add_component", owner=ref(B), component_type=ref("/Script/MyProject.ShipWalkComponent"), name="Walk")["returnValue"]
        call(BP + "compile_blueprint", blueprint=ref(B))
        saves.append("/Game/CruiseShip/Blueprints/BP_CruiseShip")
    # collision against the real triangles: hull/superstructure, and the interior walls/doors (box collision would close the doorways)
    meshes = ["/Game/CruiseShip/Meshes/SM_CruiseShip_Exterior"]
    for m in ("Wall", "Wall_Panel", "Wall_Shoji", "Wall_Window", "Wall_Glass", "Wall_Door", "Wall_DoorArch", "Corner", "Floor", "Floor_Medallion",
              "Ceiling", "Ceiling_Cove", "Pillar", "Pillar_Round", "Stair", "Railing", "BalconyDeck"):
        meshes.append("/Game/CruiseShip/Interior/Modules/SM_Int_" + m)
    done = []
    for p in meshes:
        if not call(AS + "exists", path=p)["returnValue"]:
            continue
        n = p.split("/")[-1]
        bs = json.loads(call(OB + "get_properties", instance=ref(p + "." + n), properties=["BodySetup"])["returnValue"])["BodySetup"]
        if bs:
            call(OB + "set_properties", instance=ref(bs["refPath"]), values=json.dumps({"CollisionTraceFlag": "CTF_UseComplexAsSimple"}))
            done.append(n)
            saves.append(p)
    out["collision"] = done
    call(AS + "save_assets", asset_paths=saves)
    return out
