MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
F = "/Game/CruiseShip/Materials"
TF = F + "/Textures"
PAR = F + "/M_ShipPBR.M_ShipPBR"
# slot: (MI name, texture set, tint, scalars)
SPEC = {
    "Hull_White": ("MI_Ship_HullWhite", "HullPlate", (1.08, 1.09, 1.10), {"TileM": 8, "WaterAmt": 1.0, "RustAmt": 0.35, "Macro": 0.05, "DetailNormal": 0.5}),
    "Hull_Red": ("MI_Ship_HullRed", "HullPlate", (0.64, 0.07, 0.057), {"TileM": 8, "WaterAmt": 1.0, "RustAmt": 0.0, "Macro": 0.08, "RoughMul": 1.6, "DetailNormal": 0.3}),
    "Deck_Wood": ("MI_Ship_DeckTeak", "DeckTeak", (1.0, 1.0, 1.0), {"TileM": 4, "DeckWear": 0.5, "Macro": 0.1, "DetailNormal": 0.0}),
    "Funnel": ("MI_Ship_Funnel", "PaintedMetal", (0.074, 0.147, 0.37), {"TileM": 4, "SootAmt": 1.0, "SootZ": 6200, "Macro": 0.05}),
    "Metal": ("MI_Ship_Metal", "PaintedMetal", (0.8, 0.8, 0.83), {"TileM": 4, "Metallic": 1.0, "RoughMul": 0.8, "Macro": 0.04}),
    "Lifeboat": ("MI_Ship_Lifeboat", "PaintedMetal", (1.4, 0.56, 0.06), {"TileM": 2, "Macro": 0.04}),
}


def run():
    out = {}
    ship = ref("/Game/CruiseShip/Meshes/SM_CruiseShip_Exterior.SM_CruiseShip_Exterior")
    saves = []
    for slot, (name, tset, tint, sc) in SPEC.items():
        p = F + "/" + name
        inst = ref(p + "." + name) if call(AS + "exists", path=p)["returnValue"] else \
            call(MI + "create", folder_path=F, asset_name=name, parent=ref(PAR))["returnValue"]
        for suf, param in (("BC", "BaseColorTex"), ("N", "NormalTex"), ("ORM", "ORMTex")):
            t = "T_%s_%s" % (tset, suf)
            call(MI + "set_texture_parameter", instance=inst, name=param, value=ref(TF + "/%s.%s" % (t, t)))
        call(MI + "set_vector_parameter", instance=inst, name="Tint", value={"r": tint[0], "g": tint[1], "b": tint[2], "a": 1})
        for k, v in sc.items():
            call(MI + "set_scalar_parameter", instance=inst, name=k, value=float(v))
        call(SM + "set_material", mesh=ship, slot_name=slot, material=inst)
        saves.append(p)
    saves.append("/Game/CruiseShip/Meshes/SM_CruiseShip_Exterior")
    call(AS + "save_assets", asset_paths=saves)
    out["done"] = saves
    return out
