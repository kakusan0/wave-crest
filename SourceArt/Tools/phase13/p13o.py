MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
F = "/Game/CruiseShip/Materials"
NAME = "MI_Water_Ocean"
PARENT = "/Water/Materials/WaterSurface/Water_Material_Ocean.Water_Material_Ocean"
OCEAN = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.WaterBodyOcean_2.WaterBodyOceanComponent"
ARGS = json.loads(open("C:/UnrealProjects/MyProject/Saved/p13/args.json", "r").read())


def run():
    p = F + "/" + NAME
    inst = ref(p + "." + NAME) if call(AS + "exists", path=p)["returnValue"] else \
        call(MI + "create", folder_path=F, asset_name=NAME, parent=ref(PARENT))["returnValue"]
    for k, v in ARGS.get("s", {}).items():
        call(MI + "set_scalar_parameter", instance=inst, name=k, value=float(v))
    for k, v in ARGS.get("v", {}).items():
        call(MI + "set_vector_parameter", instance=inst, name=k, value={"r": v[0], "g": v[1], "b": v[2], "a": v[3]})
    oc = ref(OCEAN)
    cur = json.loads(call(OB + "get_properties", instance=oc, properties=["WaterMaterial"])["returnValue"])["WaterMaterial"]
    if NAME not in (cur or {}).get("refPath", ""):
        call(OB + "set_properties", instance=oc, values=json.dumps({"WaterMaterial": p + "." + NAME}))
    if ARGS.get("save"):
        call(AS + "save_assets", asset_paths=[p, "/Game/CruiseShip/Maps/L_Harbor"])
    return {"mat": call(OB + "get_properties", instance=oc, properties=["WaterMaterial"])["returnValue"]}
