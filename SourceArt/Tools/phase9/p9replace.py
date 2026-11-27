SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    out["removed"] = call(SC + "remove_from_scene", actor=ref(LV + "BP_CruiseShip_C_5"))["returnValue"]
    ship = call(SC + "add_to_scene_from_asset", asset_path="/Game/CruiseShip/Blueprints/BP_CruiseShip", name="CruiseShip",
                xform={"location": {"x": 0, "y": 0, "z": 0}})["returnValue"]
    call(AC + "set_label", actor=ship, label="CruiseShip")
    call(OB + "set_properties", instance=ship, values=json.dumps({"AutoPossessPlayer": "Player0"}))
    out["ship"] = ship
    out["vals"] = call(OB + "get_properties", instance=ship, properties=["DestinationLocation", "TelegraphStep", "LookSensitivity", "BridgeEyeLocation", "Gate2", "QuayB", "BerthLocation", "OrderL", "RLevel", "LowSpeedDriftKn", "CurrentCenter", "RealismPresets"])["returnValue"]
    p = ship["refPath"] + "."
    out["bridge"] = call(OB + "get_properties", instance=ref(p + "BridgeCamera"), properties=["RelativeLocation", "bAutoActivate"])["returnValue"]
    out["fx"] = call(OB + "get_properties", instance=ref(p + "FunnelSmoke"), properties=["Asset", "RelativeLocation"])["returnValue"]
    out["saved"] = call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])["returnValue"]
    return out
