def run():
    B = ref("/Game/CruiseShip/Blueprints/BP_CruiseShip.BP_CruiseShip")
    names = call(BP + "list_variables", blueprint=B)["returnValue"]
    want = ["SpeedKnots", "CurrentSpeed", "YawRate", "Heading", "MaxSpeedKnots", "MaxYawRate", "MaxRudderAngle", "RHold", "UFrac", "ThrusterMaxSpeedKnots",
            "MissionState", "BerthLocation", "BerthHeading", "OrderL", "OrderR", "TwinMode", "OrderRudder", "RudderInput", "ThrusterInput", "Rt", "BerthRadius",
            "DockMaxSpeed", "DockMaxHeadingErr", "NextGate", "RudderAngle", "TeleOrderTime", "SwellTime"]
    return {"missing": [w for w in want if w not in json.dumps(names)]}
