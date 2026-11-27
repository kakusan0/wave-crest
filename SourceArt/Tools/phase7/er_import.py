SM = "editor_toolset.toolsets.static_mesh.StaticMeshTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
F = "/Game/CruiseShip/Materials"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Engine/"
DST = "/Game/CruiseShip/Meshes/Engine"
NAMES = ["SM_ER_Room"] + ["SM_ER_%s%d" % (s, i) for s, n in (("ME", 4), ("TC", 3), ("PR", 3), ("RD", 2), ("BT", 3), ("GN", 3)) for i in range(n)] + ["SM_Ext_PropCPP", "SM_Ext_Azipod"]
NEW = {
    "ER_Floor": ((0.12, 0.14, 0.13), 0.6, 0.3), "ER_Wall": ((0.55, 0.57, 0.58), 0.6, 0.0),
    "Machine_Grey": ((0.35, 0.38, 0.40), 0.45, 0.2), "Machine_Blue": ((0.08, 0.22, 0.45), 0.4, 0.1),
    "Machine_Green": ((0.18, 0.32, 0.22), 0.45, 0.1), "Bronze": ((0.72, 0.48, 0.20), 0.3, 1.0),
    "Steel_Dark": ((0.08, 0.08, 0.09), 0.5, 0.6), "Pipe_Red": ((0.55, 0.05, 0.04), 0.45, 0.0),
}
def run():
    out = {"imp": {}, "missing": []}
    BASE = ref(F + "/M_ShipBase.M_ShipBase")
    mis = {}
    for n, (rgb, rough, metal) in NEW.items():
        p = F + "/MI_" + n
        inst = ref(p + ".MI_" + n) if call(AS + "exists", path=p)["returnValue"] else \
            call(MI + "create", folder_path=F, asset_name="MI_" + n, parent=BASE)["returnValue"]
        call(MI + "set_vector_parameter", instance=inst, name="BaseColor", value={"r": rgb[0], "g": rgb[1], "b": rgb[2], "a": 1})
        call(MI + "set_scalar_parameter", instance=inst, name="Roughness", value=rough)
        call(MI + "set_scalar_parameter", instance=inst, name="Metallic", value=metal)
        mis[n] = inst
    for n in ["Metal", "Paint_Yellow", "Hull_Red", "Light_Panel", "Console_Dark", "Screen_Amber", "Ceiling_White"]:
        mis[n] = ref(F + "/MI_" + n + ".MI_" + n)
    for nm in NAMES:
        p = DST + "/" + nm
        if not call(AS + "exists", path=p)["returnValue"]:
            try:
                out["imp"][nm] = len(call(SM + "import_file", folder_path=DST, asset_name=nm, source_file=SRC + nm + ".fbx",
                                          import_materials=False, import_textures=False, combine_meshes=True)["returnValue"])
            except Exception as e:
                out["imp"][nm] = "ERR " + str(e)[:200]
                continue
        mr = ref(p + "." + nm)
        for slot in call(SM + "get_material_slots", mesh=mr)["returnValue"]:
            if slot in mis:
                call(SM + "set_material", mesh=mr, slot_name=slot, material=mis[slot])
            else:
                out["missing"].append(nm + ":" + slot)
    return out
