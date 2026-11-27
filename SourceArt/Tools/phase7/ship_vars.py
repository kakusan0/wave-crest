BPATH = "/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip"
B = ref(BPATH)
G = {"refPath": BPATH + ":EventGraph"}
INTS = ["Eq0", "Eq1", "Eq2", "Eq3", "Eq4", "Eq5", "SelSlot", "SelPart", "Money", "LastReward"]
BOOLS = ["InWorkshop", "Rewarded", "RewardDue", "TmpOwned", "TmpBuy", "TmpEquip"]
STRS = ["Owned", "WsAction"]
FLOATS = ["Fuel", "FuelUsePerMin", "PowerUse", "PowerCap", "StatAcc", "TmpPrice",
          "CSpeed", "CAccel", "CTurn", "CFuelRate", "CFuelPct", "CPower", "CAstern", "CRudRate", "CThrYaw", "CThrSide", "CGenCap", "CThrMax",
          "CurSpeed", "CurAccelT", "CurYaw", "CurFuel", "CurPower", "CurCap",
          "PrevSpeed", "PrevAccelT", "PrevYaw", "PrevFuel", "PrevPower", "PrevCap",
          "Price0", "Price1", "Price2", "Price3", "PriceSel",
          "Lift0", "Lift1", "Lift2", "Lift3", "Lift4", "Lift5", "WsYaw", "WsPitch", "ArmLen"]
def run():
    out = {}
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    for names, t in ((INTS, "int"), (BOOLS, "bool"), (STRS, "string"), (FLOATS, "float")):
        for n in names:
            if '"%s"' % n not in have:
                call(BP + "add_variable", blueprint=B, name=n, type_name=t)
            call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Ship|Engine")
    if '"ArmPos"' not in have:
        call(BP + "add_variable", blueprint=B, name="ArmPos", type_name="Vector")
    call(BP + "set_variable_category", blueprint=B, variable_name="ArmPos", category="Ship|Engine")
    if '"WorkshopUI"' not in have:
        call(BP + "add_object_variable", blueprint=B, name="WorkshopUI", object_class=ref("/Game/CruiseShip/UI/WBP_EngineWorkshop.WBP_EngineWorkshop_C"))
    call(BP + "set_variable_category", blueprint=B, variable_name="WorkshopUI", category="Ship|UI")
    call(BP + "compile_blueprint", blueprint=B)
    call(OB + "set_properties", instance=B, values=json.dumps({"Fuel": 100.0, "Money": 30000, "Owned": "|ME0|TC0|PR0|RD0|BT0|GN0|",
                                                              "WsYaw": 140.0, "WsPitch": -22.0, "ArmLen": 2400.0, "FuelUsePerMin": 9.9,
                                                              "PowerUse": 15.0, "PowerCap": 20.0, "ArmPos": {"X": 200, "Y": 0, "Z": 300}}))
    for f in ["ER_ME0", "SlotME", "WorkshopArm", "PodL", "EngineRoom", "Propeller", "ER_Light0"]:
        out[f] = call(BP + "find_node_types", graph=G, type_id_filter=f, context_pins=[])["returnValue"][:4]
    return out
