AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
R = "/Game/CruiseShip/Interior"


def F(n):
    return R + "/Furniture/SM_Furn_%s.SM_Furn_%s" % (n, n)


def M(n):
    return R + "/Modules/SM_Int_%s.SM_Int_%s" % (n, n)


# set: (display, placement, clearance, [(mesh, weight, tag)])
SETS = {
    "Dining": ("ダイニングテーブル", "Center", 55, [("DiningRound4", 1, ""), ("DiningRect6", 1, ""), ("LowTable", 1, "Japanese")]),
    "Cafe": ("カフェテーブル", "Center", 45, [("Cafe2", 1, ""), ("RattanSet", 1, "Tropical"), ("LowTable", 1, "Japanese")]),
    "Lounge": ("ソファの組", "Center", 80, [("SofaSet", 2, ""), ("SofaL", 1, ""), ("RattanSet", 1, "Tropical"), ("LowTable", 1, "Japanese")]),
    "Bed": ("ベッド", "AgainstWall", 50, [("BedDouble", 2, ""), ("BedTwin", 1, "")]),
    "Desk": ("机", "AgainstWall", 40, [("Desk", 1, "")]),
    "Wardrobe": ("洋服だんす", "AgainstWall", 30, [("Wardrobe", 1, "")]),
    "Bookshelf": ("本棚", "AgainstWall", 0, [("Bookshelf", 2, ""), ("BookshelfLow", 1, "")]),
    "Bar": ("バーカウンター", "AgainstWall", 60, [("BarCounter", 1, "")]),
    "Reading": ("読書コーナー", "Center", 60, [("ReadingNook", 1, "")]),
    "Plants": ("植物", "Corner", 10, [("Plant", 2, ""), ("Palm", 1, "Tropical")]),
    "Lamps": ("フロアランプ", "Corner", 10, [("FloorLamp", 1, "")]),
    "Paintings": ("絵画", "WallHang", 0, [("Painting", 2, ""), ("PaintingWide", 1, "")]),
    "Rugs": ("カーペット", "Rug", 0, [("Rug", 2, ""), ("RugRound", 1, "")]),
    "Chandelier": ("シャンデリア", "Ceiling", 0, [("Chandelier", 1, "")]),
    "CeilingLamp": ("天井灯", "Ceiling", 0, [("CeilingLamp", 1, "")]),
    "Planter": ("植え込みベンチ", "Center", 120, [("PlanterBench", 1, "")]),
}
# room: (display, W, D, floors, door, window, every, balcony, pillars, gallery, aisle, lightArea, [(set, min, max)])
ROOMS = {
    "CabinInside": ("内側客室", 4, 5, 1, 0, -1, 0, False, 0, 0, 100, 10,
                    [("Bed", 1, 1), ("Wardrobe", 1, 1), ("Desk", 0, 1), ("Plants", 0, 1), ("Paintings", 1, 2), ("CeilingLamp", 1, 1)]),
    "CabinOcean": ("海側客室", 4, 6, 1, 0, 2, 2, False, 0, 0, 100, 10,
                   [("Bed", 1, 1), ("Wardrobe", 1, 1), ("Desk", 1, 1), ("Reading", 0, 1), ("Rugs", 0, 1), ("Plants", 0, 1), ("Paintings", 1, 2), ("CeilingLamp", 1, 1)]),
    "CabinBalcony": ("バルコニー付き客室", 4, 6, 1, 0, 2, 0, True, 0, 0, 100, 10,
                     [("Bed", 1, 1), ("Wardrobe", 1, 1), ("Desk", 0, 1), ("Plants", 0, 1), ("Paintings", 1, 2), ("CeilingLamp", 1, 1)]),
    "Suite": ("スイート", 8, 7, 1, 0, 2, 2, False, 0, 0, 120, 14,
              [("Bed", 1, 1), ("Wardrobe", 1, 2), ("Desk", 1, 1), ("Lounge", 1, 1), ("Dining", 0, 1), ("Rugs", 1, 2), ("Plants", 1, 3),
               ("Lamps", 1, 2), ("Paintings", 2, 4), ("Chandelier", 1, 2)]),
    "Dining": ("メインダイニング", 16, 12, 1, 0, 2, 2, False, 4, 0, 160, 16,
               [("Dining", 8, 14), ("Plants", 2, 4), ("Paintings", 3, 6), ("Chandelier", 4, 6)]),
    "CafeBar": ("カフェ・バー", 10, 8, 1, 0, 2, 2, False, 0, 0, 140, 14,
                [("Bar", 1, 1), ("Cafe", 4, 8), ("Plants", 2, 3), ("Lamps", 0, 1), ("Paintings", 2, 3), ("CeilingLamp", 3, 5)]),
    "Library": ("図書室", 8, 8, 1, 0, 2, 3, False, 0, 0, 120, 14,
                [("Bookshelf", 5, 9), ("Desk", 1, 2), ("Reading", 2, 3), ("Rugs", 1, 2), ("Lamps", 1, 2), ("Plants", 0, 2), ("Paintings", 1, 2), ("Chandelier", 1, 1)]),
    "Atrium": ("アトリウム（吹き抜け）", 14, 14, 2, 0, 2, 2, False, 4, 2, 200, 18,
               [("Planter", 1, 1), ("Lounge", 2, 4), ("Plants", 3, 4), ("Paintings", 3, 5), ("Chandelier", 1, 3)]),
}
KIT = {"Floor": M("Floor"), "FloorMedallion": M("Floor_Medallion"), "Ceiling": M("Ceiling"), "CeilingCove": M("Ceiling_Cove"),
       "Wall": M("Wall"), "WallWindow": M("Wall_Window"), "WallGlass": M("Wall_Glass"), "Door": M("Wall_Door"), "Corner": M("Corner"),
       "Pillar": M("Pillar"), "Stair": M("Stair"), "Railing": M("Railing"), "BalconyDeck": M("BalconyDeck"), "BalconyFurniture": F("Cafe2")}


def mk(name, cls):
    p = R + "/Data/" + name
    if not call(AS + "exists", path=p)["returnValue"]:
        call(DA + "create", folder_path=R + "/Data", asset_name=name, asset_type=ref("/Script/MyProject." + cls))
    return ref(p + "." + name), p


def run():
    out = {}
    saves = []
    kit, kp = mk("DA_InteriorKit", "InteriorKitData")
    call(OB + "set_properties", instance=kit, values=json.dumps(KIT))
    saves.append(kp)
    sp = {}
    for k, (disp, plc, clr, items) in SETS.items():
        o, p = mk("DA_FurnitureSet_" + k, "InteriorFurnitureSet")
        call(OB + "set_properties", instance=o, values=json.dumps({
            "DisplayName": disp, "Placement": plc, "ClearanceCm": float(clr),
            "Items": [{"Mesh": F(m), "Weight": float(w), "ThemeTag": t or "None"} for m, w, t in items]}))
        sp[k] = p + "." + p.split("/")[-1]
        saves.append(p)
    for k, (disp, w, d, fl, door, win, every, balc, pil, gal, aisle, la, rules) in ROOMS.items():
        o, p = mk("DA_RoomType_" + k, "RoomTypeData")
        call(OB + "set_properties", instance=o, values=json.dumps({
            "DisplayName": disp, "WidthM": w, "DepthM": d, "Floors": fl, "DoorWall": door, "WindowWall": win, "WindowEvery": every,
            "bBalcony": balc, "BalconyDepthM": 2, "PillarSpacingM": pil, "GalleryM": gal, "AisleCm": float(aisle), "LightAreaM2": float(la),
            "Furniture": [{"Set": sp[s], "Min": a, "Max": b} for s, a, b in rules]}))
        saves.append(p)
    out["check_set"] = call(OB + "get_properties", instance=ref(sp["Dining"]), properties=["Placement", "Items"])["returnValue"][:500]
    out["check_room"] = call(OB + "get_properties", instance=ref(R + "/Data/DA_RoomType_Suite.DA_RoomType_Suite"), properties=["WidthM", "Furniture"])["returnValue"][:400]
    out["check_kit"] = call(OB + "get_properties", instance=kit, properties=["Wall", "BalconyFurniture"])["returnValue"][:300]
    call(AS + "save_assets", asset_paths=saves)
    out["saved"] = len(saves)
    return out
