OB = "editor_toolset.toolsets.object.ObjectTools."
W = "/Game/CruiseShip/Weather/"
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."


def run():
    out = {}
    d = ref(W + "DA_Weather_Storm.DA_Weather_Storm")
    out["list"] = call(OB + "list_properties", instance=d)["returnValue"][:1500]
    ship = ref(LV + "BP_CruiseShip_C_6")
    out["body"] = call(OB + "get_properties", instance=ref(LV + "BP_CruiseShip_C_6.ShipBody"), properties=["RelativeLocation", "RelativeRotation"])["returnValue"]
    out["ship"] = call(OB + "get_properties", instance=ship, properties=["RollAmplitude", "PitchAmplitude", "SwellPeriod", "TurnHeelFactor"])["returnValue"]
    return out
