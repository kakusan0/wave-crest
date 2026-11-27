MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
D = "/Game/CruiseShip/Materials/Decals/"
def run():
    for n in ("MI_Decal_Draft", "MI_Decal_Bulb"):
        call(MI + "set_vector_parameter", instance=ref(D + n + "." + n), name="Tint", value={"r": 0.02, "g": 0.035, "b": 0.08, "a": 1})
    call(AS + "save_assets", asset_paths=[D + "MI_Decal_Draft", D + "MI_Decal_Bulb"])
    return {"ok": 1}
