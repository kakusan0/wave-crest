MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
R = "/Game/CruiseShip/Interior"
PAR = R + "/Materials/M_Interior.M_Interior"
GLS = R + "/Materials/M_InteriorGlass.M_InteriorGlass"


def lin(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]


# slot: (tex, A, B, rough, metal, emissive)
COMMON = {
    "Int_Glass": None,
    "Int_Linen": ("Fabric", "#D8D3C8", "#F2EFE8", 0.85, 0.0, 0.0),
    "Int_Deck": ("Planks", "#5A3C22", "#9A7048", 0.6, 0.0, 0.0),
    "Int_Plant": ("Plaster", "#1D4614", "#3A7426", 0.7, 0.0, 0.0),
}
THEMES = {
    "ArtDeco": dict(name="アールデコ", tag="", light=("#FFD08A", 70), decor="SM_Int_Wall_Panel", chance=0.6, door="SM_Int_Wall_DoorArch",
                    pillar="SM_Int_Pillar", cove=False, medal=True, slots={
                        "Int_Floor": ("Tile", "#141414", "#EDE6D6", 0.15, 0, 0), "Int_Wall": ("Plaster", "#24242A", "#34343C", 0.7, 0, 0),
                        "Int_WallAccent": ("Geo", "#101010", "#C9A04A", 0.35, 0.3, 0), "Int_Ceiling": ("Plaster", "#D9D2C0", "#EDE7D8", 0.8, 0, 0),
                        "Int_Trim": ("Plaster", "#A8802F", "#D9B55A", 0.25, 1, 0), "Int_Wood": ("Wood", "#120A06", "#2E1A10", 0.3, 0, 0),
                        "Int_Fabric": ("Fabric", "#0D3B2E", "#1C5A46", 0.8, 0, 0), "Int_Stone": ("Marble", "#1A1A1A", "#F2EFE8", 0.15, 0, 0)},
                    accents=[("Geo", "#0E0E0E", "#D4A94E", 0.4, 0.2), ("Carpet", "#5A0F1A", "#C79A45", 0.8, 0), ("Geo", "#1C3B33", "#E0C27A", 0.5, 0)]),
    "Modern": dict(name="モダン", tag="", light=("#FFF1E0", 60), decor="", chance=0.0, door="SM_Int_Wall_Door",
                   pillar="SM_Int_Pillar", cove=True, medal=False, slots={
                       "Int_Floor": ("Plaster", "#B4B4B1", "#D6D6D2", 0.25, 0, 0), "Int_Wall": ("Plaster", "#E8E8E6", "#F7F7F5", 0.8, 0, 0),
                       "Int_WallAccent": ("Plaster", "#8E9196", "#A9ACB0", 0.6, 0, 0), "Int_Ceiling": ("Plaster", "#EFEFED", "#FAFAF8", 0.9, 0, 0),
                       "Int_Trim": ("Plaster", "#8C9095", "#B9BDC2", 0.3, 1, 0), "Int_Wood": ("Wood", "#9C7A55", "#D2B48C", 0.5, 0, 0),
                       "Int_Fabric": ("Fabric", "#4A4E54", "#6E737A", 0.85, 0, 0), "Int_Stone": ("Marble", "#9A9A9A", "#F4F4F2", 0.2, 0, 0)},
                   accents=[("Carpet", "#2B2F36", "#8FA3B8", 0.85, 0), ("Geo", "#E9E9E9", "#4C7A99", 0.6, 0), ("Fabric", "#C46A3C", "#E39A62", 0.8, 0)]),
    "Nautical": dict(name="クラシック航海", tag="", light=("#FFD39A", 55), decor="SM_Int_Wall_Panel", chance=0.7, door="SM_Int_Wall_Door",
                     pillar="SM_Int_Pillar_Round", cove=False, medal=True, slots={
                         "Int_Floor": ("Carpet", "#0E1A3A", "#1D2F5E", 0.9, 0, 0), "Int_Wall": ("Plaster", "#E3D8BF", "#EFE6D0", 0.8, 0, 0),
                         "Int_WallAccent": ("Wood", "#3A1A0C", "#6B3519", 0.35, 0, 0), "Int_Ceiling": ("Plaster", "#ECE6D8", "#F6F2E8", 0.9, 0, 0),
                         "Int_Trim": ("Plaster", "#8A6A2A", "#C9A24C", 0.3, 1, 0), "Int_Wood": ("Wood", "#2E140A", "#5C2A14", 0.35, 0, 0),
                         "Int_Fabric": ("Fabric", "#12224A", "#23386E", 0.85, 0, 0), "Int_Stone": ("Marble", "#0C2A1E", "#3D6B55", 0.2, 0, 0)},
                     accents=[("Carpet", "#5C1118", "#C9A24C", 0.85, 0), ("Geo", "#12224A", "#E8DCC0", 0.6, 0), ("Fabric", "#8A1C1C", "#B03A2E", 0.85, 0)]),
    "Japanese": dict(name="和風", tag="Japanese", light=("#FFC98A", 40), decor="SM_Int_Wall_Shoji", chance=0.8, door="SM_Int_Wall_Door",
                     pillar="SM_Int_Pillar", cove=False, medal=False, slots={
                         "Int_Floor": ("Tatami", "#7E7A44", "#C2BC82", 0.8, 0, 0), "Int_Wall": ("Plaster", "#D2C4A6", "#E4D8BF", 0.9, 0, 0),
                         "Int_WallAccent": ("Fabric", "#E6E0CF", "#F7F3E8", 0.9, 0, 0.0), "Int_Ceiling": ("Wood", "#A8834F", "#CDAA7A", 0.6, 0, 0),
                         "Int_Trim": ("Wood", "#24160C", "#45291A", 0.5, 0, 0), "Int_Wood": ("Wood", "#B08A57", "#DABE8E", 0.55, 0, 0),
                         "Int_Fabric": ("Fabric", "#1C2A4A", "#2E4270", 0.85, 0, 0), "Int_Stone": ("Plaster", "#5C5A55", "#7E7B74", 0.8, 0, 0)},
                     accents=[("Carpet", "#1C2A4A", "#D9D2C0", 0.85, 0), ("Geo", "#A8321E", "#E8DCC0", 0.7, 0), ("Fabric", "#4E5E2E", "#7A8A4A", 0.85, 0)]),
    "Tropical": dict(name="トロピカル", tag="Tropical", light=("#FFE6C0", 65), decor="SM_Int_Wall_Panel", chance=0.3, door="SM_Int_Wall_DoorArch",
                     pillar="SM_Int_Pillar_Round", cove=False, medal=False, slots={
                         "Int_Floor": ("Planks", "#A07A4E", "#D9B98A", 0.55, 0, 0), "Int_Wall": ("Plaster", "#EADFC8", "#F6EEDC", 0.85, 0, 0),
                         "Int_WallAccent": ("Fabric", "#A88A5A", "#D2B47E", 0.8, 0, 0), "Int_Ceiling": ("Planks", "#E2D8C4", "#F5EFE2", 0.8, 0, 0),
                         "Int_Trim": ("Wood", "#C9A878", "#E2C79A", 0.5, 0, 0), "Int_Wood": ("Wood", "#8A6238", "#C49A66", 0.5, 0, 0),
                         "Int_Fabric": ("Fabric", "#1E7F7A", "#45B3A8", 0.85, 0, 0), "Int_Stone": ("Plaster", "#CFC6B4", "#E8E1D3", 0.7, 0, 0),
                         "Int_Plant": ("Plaster", "#1E5A14", "#3E8A26", 0.6, 0, 0)},
                     accents=[("Carpet", "#E06A4E", "#F6D3A0", 0.85, 0), ("Geo", "#1E7F7A", "#F2E6C8", 0.7, 0), ("Fabric", "#E8B23A", "#F5D27A", 0.85, 0)]),
    "Luxury": dict(name="ラグジュアリー", tag="", light=("#FFD9A8", 80), decor="SM_Int_Wall_Panel", chance=0.8, door="SM_Int_Wall_DoorArch",
                   pillar="SM_Int_Pillar_Round", cove=True, medal=True, slots={
                       "Int_Floor": ("Carpet", "#C7B894", "#E6DCC2", 0.9, 0, 0), "Int_Wall": ("Fabric", "#E2D6BC", "#EFE6D2", 0.8, 0, 0),
                       "Int_WallAccent": ("Plaster", "#E9DFC9", "#F5EEDF", 0.7, 0, 0), "Int_Ceiling": ("Plaster", "#F0EADC", "#F8F4EA", 0.9, 0, 0),
                       "Int_Trim": ("Plaster", "#A8802F", "#E0BE62", 0.2, 1, 0), "Int_Wood": ("Wood", "#2E1C12", "#5A3A24", 0.35, 0, 0),
                       "Int_Fabric": ("Fabric", "#4A0C16", "#7A1A28", 0.75, 0, 0), "Int_Stone": ("Marble", "#B8AE98", "#F7F3EA", 0.15, 0, 0)},
                   accents=[("Carpet", "#6A1222", "#D8B866", 0.85, 0), ("Geo", "#E8DCC0", "#B8913E", 0.5, 0.2), ("Fabric", "#2B1A3A", "#4E3466", 0.8, 0)]),
}
ONLY = None   # set to a theme key to rebuild just one


def mk_mi(folder, name, spec):
    p = folder + "/" + name
    inst = ref(p + "." + name) if call(AS + "exists", path=p)["returnValue"] else \
        call(MI + "create", folder_path=folder, asset_name=name, parent=ref(GLS if spec is None else PAR))["returnValue"]
    if spec is not None:
        tex, a, b, rough, metal = spec[:5]
        em = spec[5] if len(spec) > 5 else 0.0
        ca, cb = lin(a), lin(b)
        call(MI + "set_texture_parameter", instance=inst, name="Tex", value=ref(R + "/Materials/Textures/T_Int_%s.T_Int_%s" % (tex, tex)))
        call(MI + "set_vector_parameter", instance=inst, name="ColorA", value={"r": ca[0], "g": ca[1], "b": ca[2], "a": 1})
        call(MI + "set_vector_parameter", instance=inst, name="ColorB", value={"r": cb[0], "g": cb[1], "b": cb[2], "a": 1})
        call(MI + "set_scalar_parameter", instance=inst, name="Roughness", value=float(rough))
        call(MI + "set_scalar_parameter", instance=inst, name="Metallic", value=float(metal))
        call(MI + "set_scalar_parameter", instance=inst, name="Emissive", value=float(em))
    return p + "." + name


def run():
    out = {}
    saves = []
    for key, T in THEMES.items():
        if ONLY and key != ONLY:
            continue
        folder = R + "/Themes/" + key
        if not call(AS + "exists", path=folder)["returnValue"]:
            call(AS + "create_folder", path=folder)
        slots = dict(COMMON)
        slots.update(T["slots"])
        lc = T["light"][0]
        slots["Int_Light"] = ("Plaster", lc, lc, 0.5, 0.0, 12.0)
        sm = {}
        for s, spec in slots.items():
            nm = "MI_%s_%s" % (key, s.replace("Int_", ""))
            sm[s] = mk_mi(folder, nm, spec)
            saves.append(folder + "/" + nm)
        acc = []
        for i, a in enumerate(T["accents"]):
            nm = "MI_%s_Accent%d" % (key, i + 1)
            acc.append(mk_mi(folder, nm, a))
            saves.append(folder + "/" + nm)
        dp = R + "/Themes/DA_Theme_" + key
        if not call(AS + "exists", path=dp)["returnValue"]:
            call(DA + "create", folder_path=R + "/Themes", asset_name="DA_Theme_" + key, asset_type=ref("/Script/MyProject.RoomThemeData"))
        da = ref(dp + ".DA_Theme_" + key)
        lcl = lin(lc)
        vals = {"DisplayName": T["name"], "ThemeTag": T["tag"] or "None", "SlotMaterials": sm, "AccentMaterials": acc,
                "DecorWall": (R + "/Modules/%s.%s" % (T["decor"], T["decor"])) if T["decor"] else "None",
                "DecorWallChance": T["chance"], "DoorMesh": R + "/Modules/%s.%s" % (T["door"], T["door"]),
                "PillarMesh": R + "/Modules/%s.%s" % (T["pillar"], T["pillar"]), "bCoveCeiling": T["cove"],
                "bFloorMedallion": T["medal"], "LightColor": {"R": lcl[0], "G": lcl[1], "B": lcl[2], "A": 1},
                "LightIntensity": float(T["light"][1])}
        call(OB + "set_properties", instance=da, values=json.dumps(vals))
        saves.append(dp)
        if key == "ArtDeco":
            out["check"] = call(OB + "get_properties", instance=da, properties=["DisplayName", "SlotMaterials", "DecorWall", "ThemeTag"])["returnValue"][:700]
    if not ONLY:
        # mesh default materials = Modern theme
        sm_t = ref("/Script/Engine.StaticMesh")
        mods = call(AS + "find_assets", folder_path=R + "/Modules", name="", asset_type=sm_t, recursive=False)["returnValue"]
        furn = call(AS + "find_assets", folder_path=R + "/Furniture", name="", asset_type=sm_t, recursive=False)["returnValue"]
        miss = set()
        for p in mods + furn:
            n = p.split("/")[-1]
            mr = ref(p + "." + n)
            for slot in call(SM + "get_material_slots", mesh=mr)["returnValue"]:
                key = "Accent1" if slot == "Int_Accent" else slot.replace("Int_", "")
                mp = R + "/Themes/Modern/MI_Modern_%s" % key
                if call(AS + "exists", path=mp)["returnValue"]:
                    call(SM + "set_material", mesh=mr, slot_name=slot, material=ref(mp + ".MI_Modern_" + key))
                else:
                    miss.add(slot)
            saves.append(p)
        out["missing_slots"] = sorted(miss)
    call(AS + "save_assets", asset_paths=saves)
    out["saved"] = len(saves)
    return out
