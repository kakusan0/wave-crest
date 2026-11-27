SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
SC = "editor_toolset.toolsets.scene.SceneTools."
TX = "editor_toolset.toolsets.texture.TextureTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    p = "/Game/CruiseShip/Meshes/Port/SM_Seabed"
    if not call(AS + "exists", path=p)["returnValue"]:
        out["imp"] = call(SM + "import_file", folder_path="/Game/CruiseShip/Meshes/Port", asset_name="SM_Seabed",
                          source_file="C:/UnrealProjects/MyProject/SourceArt/Port/SM_Seabed.fbx", import_materials=False,
                          import_textures=False, combine_meshes=True)["returnValue"]
    mr = ref(p + ".SM_Seabed")
    for slot in call(SM + "get_material_slots", mesh=mr)["returnValue"]:
        call(SM + "set_material", mesh=mr, slot_name=slot, material=ref("/Game/CruiseShip/Materials/MI_Seabed.MI_Seabed"))
    out["bounds"] = call(SM + "get_bounds", mesh=mr)["returnValue"]
    try:
        out["rm"] = call(SC + "remove_from_scene", actor=ref(LV + "StaticMeshActor_2"))["returnValue"]
    except Exception as e:
        out["rm"] = str(e)[:100]
    a = call(SC + "add_to_scene_from_asset", asset_path=p, name="Seabed", xform={"location": {"x": 0, "y": 0, "z": 0}})["returnValue"]
    call("editor_toolset.toolsets.actor.ActorTools.set_label", actor=a, label="Seabed")
    out["actor"] = a
    t = "/Game/CruiseShip/UI/T_Chart"
    if not call(AS + "exists", path=t)["returnValue"]:
        out["tex"] = call(TX + "import_file", folder_path="/Game/CruiseShip/UI", asset_name="T_Chart", source_file="C:/UnrealProjects/MyProject/SourceArt/Data/Chart.png")["returnValue"]
    out["size"] = call(TX + "get_size", texture=ref(t + ".T_Chart"))["returnValue"]
    call(OB + "set_properties", instance=ref(t + ".T_Chart"), values=json.dumps({"LODGroup": "TEXTUREGROUP_UI", "MipGenSettings": "TMGS_NoMipmaps", "NeverStream": True}))
    return out
