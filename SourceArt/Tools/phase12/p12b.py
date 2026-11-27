SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
R = "/Game/CruiseShip/Interior"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Interior/"
MODS = ["SM_Int_Wall", "SM_Int_Wall_Panel", "SM_Int_Wall_Shoji", "SM_Int_Wall_Window", "SM_Int_Wall_Glass", "SM_Int_Wall_Door",
        "SM_Int_Wall_DoorArch", "SM_Int_Corner", "SM_Int_Floor", "SM_Int_Floor_Medallion", "SM_Int_Ceiling", "SM_Int_Ceiling_Cove",
        "SM_Int_Pillar", "SM_Int_Pillar_Round", "SM_Int_Stair", "SM_Int_Railing", "SM_Int_BalconyDeck"]
FURN = ["SM_Furn_DiningRound4", "SM_Furn_DiningRect6", "SM_Furn_Cafe2", "SM_Furn_SofaSet", "SM_Furn_SofaL", "SM_Furn_BedDouble",
        "SM_Furn_BedTwin", "SM_Furn_Desk", "SM_Furn_Wardrobe", "SM_Furn_Bookshelf", "SM_Furn_BookshelfLow", "SM_Furn_BarCounter",
        "SM_Furn_ReadingNook", "SM_Furn_Plant", "SM_Furn_Palm", "SM_Furn_FloorLamp", "SM_Furn_Painting", "SM_Furn_PaintingWide",
        "SM_Furn_Rug", "SM_Furn_RugRound", "SM_Furn_Chandelier", "SM_Furn_CeilingLamp", "SM_Furn_LowTable", "SM_Furn_RattanSet",
        "SM_Furn_PlanterBench"]
def run():
    out = {"err": {}, "n": 0}
    for sub, names in (("Modules", MODS), ("Furniture", FURN)):
        for nm in names:
            p = R + "/" + sub + "/" + nm
            if call(AS + "exists", path=p)["returnValue"]:
                continue
            try:
                call(SM + "import_file", folder_path=R + "/" + sub, asset_name=nm, source_file=SRC + sub + "/" + nm + ".fbx",
                     import_materials=False, import_textures=False, combine_meshes=True)
                out["n"] += 1
            except Exception as e:
                out["err"][nm] = str(e)[:200]
    w = ref(R + "/Modules/SM_Int_Wall.SM_Int_Wall")
    out["wall_bounds"] = call(SM + "get_bounds", mesh=w)["returnValue"]
    out["wall_slots"] = call(SM + "get_material_slots", mesh=w)["returnValue"]
    out["floor_bounds"] = call(SM + "get_bounds", mesh=ref(R + "/Modules/SM_Int_Floor.SM_Int_Floor"))["returnValue"]
    out["bed_bounds"] = call(SM + "get_bounds", mesh=ref(R + "/Furniture/SM_Furn_BedDouble.SM_Furn_BedDouble"))["returnValue"]
    return out
