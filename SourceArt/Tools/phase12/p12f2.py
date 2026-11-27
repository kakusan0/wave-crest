AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
R = "/Game/CruiseShip/Interior"
LAB = "/Game/CruiseShip/Maps/L_InteriorLab"
P = LAB + ".L_InteriorLab:PersistentLevel."
# label: (room, theme, seed, x, y, cutaway)
ROOMS = {
 "Suite_ArtDeco": ("Suite", "ArtDeco", 1, 0, 0), "Suite_Nautical": ("Suite", "Nautical", 1, 1200, 0),
 "Var1_Modern": ("Suite", "Modern", 2, 0, -2000), "Var2_Japanese": ("Suite", "Japanese", 3, 1200, -2000),
 "Var3_Tropical": ("Suite", "Tropical", 4, 2400, -2000), "Var4_Luxury": ("Suite", "Luxury", 5, 3600, -2000),
 "Var5_ArtDeco": ("Suite", "ArtDeco", 6, 4800, -2000),
 "Type_CabinInside": ("CabinInside", "Modern", 1, 0, -4500), "Type_CabinOcean": ("CabinOcean", "Nautical", 1, 800, -4500),
 "Type_CabinBalcony": ("CabinBalcony", "Tropical", 1, 1600, -4500), "Type_Library": ("Library", "Nautical", 1, 2600, -4500),
 "Type_CafeBar": ("CafeBar", "Tropical", 2, 3800, -4500), "Type_Dining": ("Dining", "ArtDeco", 1, 5200, -4500),
 "Type_Atrium": ("Atrium", "Luxury", 1, 7200, -4500),
}
DELETE = ["StaticMeshActor_0", "Floor_0"]


def place(label, room, theme, seed, x, y, cut=True, ceiling=False, lock=False):
    path = P + label
    found = call(SC + "find_actors", root=None, name=label, actor_type=ref("/Script/MyProject.RoomBuilder"), tag="", bounds=None, collision_channels=[])["returnValue"]
    if found:
        a = found[0]
    else:
        a = call(SC + "add_to_scene_from_class", actor_type=ref("/Script/MyProject.RoomBuilder"), name=label,
                 xform={"location": {"x": x, "y": y, "z": 0}, "rotation": {"pitch": 0, "yaw": 0, "roll": 0}, "scale": {"x": 1, "y": 1, "z": 1}},
                 parent=None, snap_to_ground=False)["returnValue"]
    call(OB + "set_properties", instance=a, values=json.dumps({
        "Kit": R + "/Data/DA_InteriorKit.DA_InteriorKit",
        "RoomType": R + "/Data/DA_RoomType_%s.DA_RoomType_%s" % (room, room),
        "Theme": R + "/Themes/DA_Theme_%s.DA_Theme_%s" % (theme, theme),
        "Seed": seed, "bCutaway": cut, "bShowCeiling": ceiling, "bLockFurniture": lock}))
    return json.loads(call(OB + "get_properties", instance=a, properties=["InstanceCount", "ComponentCount", "SkippedFurniture"])["returnValue"]), a


def run():
    out = {}
    for d in DELETE:
        try:
            f = call(SC + "find_actors", root=None, name=d, actor_type=None, tag="", bounds=None, collision_channels=[])["returnValue"]
            for x in f:
                call(SC + "remove_from_scene", actor=x)
            out["del_" + d] = len(f)
        except Exception as e:
            out["del_" + d] = str(e)[:80]
    for label, args in ROOMS.items():
        out[label] = place(label, *args)[0]
    call(AS + "save_assets", asset_paths=[LAB])
    return out
