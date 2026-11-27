OB = "editor_toolset.toolsets.object.ObjectTools."
C = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip_C:"
def run():
    t = ref(C + "DecalNameS_GEN_VARIABLE")
    return {"tmpl": call(OB + "get_properties", instance=t, properties=["DecalMaterial", "DecalSize", "RelativeLocation", "RelativeRotation"])["returnValue"]}
