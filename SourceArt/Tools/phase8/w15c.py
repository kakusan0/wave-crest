BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
SG = ref("/Game/CruiseShip/Blueprints/SG_ShipLoadout.SG_ShipLoadout")
def run():
    out = {}
    if '"WPlan"' not in json.dumps(call(BP + "list_variables", blueprint=SG)["returnValue"]):
        call(BP + "add_variable", blueprint=SG, name="WPlan", type_name="int")
    call(BP + "compile_blueprint", blueprint=SG)
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    V = [("WPlan", "int", "Ship|Engine", None), ("VoyageRewardMul", "float", "Ship|Engine", 1.0),
         ("BaseRoll", "float", "Ship|Weather", None), ("BasePitch", "float", "Ship|Weather", None), ("BaseDockSpeed", "float", "Ship|Weather", None),
         ("BaseDockHead", "float", "Ship|Weather", None), ("DriftCms", "float", "Ship|Weather", None), ("WxCanCycle", "bool", "Ship|Weather", None),
         ("WindDriftFactor", "float", "Weather|Tuning", 0.035), ("LowSpeedDriftKn", "float", "Weather|Tuning", 8.0), ("HeadSeaBeamShare", "float", "Weather|Tuning", 0.3)]
    vals = {}
    for n, t, cat, d in V:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=B, name=n, type_name=t)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category=cat)
        if d is not None:
            vals[n] = d
        if cat == "Weather|Tuning" or n in ("WPlan", "DriftCms", "VoyageRewardMul"):
            call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
    call(BP + "compile_blueprint", blueprint=B)
    call(OB + "set_properties", instance=B, values=json.dumps(vals))
    out["cdo"] = call(OB + "get_properties", instance=B, properties=list(vals.keys()))["returnValue"]
    return out
