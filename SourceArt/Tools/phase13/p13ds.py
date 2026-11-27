OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    c = ref(LV + "BP_CruiseShip_C_6.DecalNameS")
    out["a"] = call(OB + "set_properties", instance=c, values=json.dumps({"DecalSize": "(X=500,Y=800,Z=200)"}))["returnValue"]
    out["a2"] = call(OB + "get_properties", instance=c, properties=["DecalSize"])["returnValue"]
    out["b"] = call(OB + "set_properties", instance=c, values=json.dumps({"RelativeLocation": {"X": 11800, "Y": 1209, "Z": 950}}))["returnValue"]
    out["b2"] = call(OB + "get_properties", instance=c, properties=["RelativeLocation"])["returnValue"]
    return out
