OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    z = ref(LV + "WaterZone_0")
    pl = json.loads(call(OB + "list_properties", instance=z)["returnValue"])
    names = [k[0].upper() + k[1:] for k in pl]
    return {"names": names, "vals": call(OB + "get_properties", instance=z, properties=[n for n in names if n not in ("WaterMesh",)][:30])["returnValue"][:2500]}
