SC = "editor_toolset.toolsets.scene.SceneTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    acts = call(SC + "find_actors", root=None, name="", actor_type=ref("/Script/Engine.StaticMeshActor"), tag="", bounds=None, collision_channels=[])["returnValue"]
    for a in acts:
        c = ref(a["refPath"] + ".StaticMeshComponent0")
        try:
            m = json.loads(call(OB + "get_properties", instance=c, properties=["StaticMesh"])["returnValue"])["StaticMesh"]
            out[a["refPath"].split(".")[-1]] = (m or {}).get("refPath", "").split(".")[-1] + " " + str(call(AC + "get_actor_bounds", actor=a)["returnValue"])[:160]
        except Exception as e:
            out[a["refPath"].split(".")[-1]] = "ERR"
    for n in ("EngineRoom", "ER_Room", "BridgeCamera", "WorkshopCamera"):
        out[n] = call(OB + "get_properties", instance=ref(LV + "BP_CruiseShip_C_6." + n), properties=["RelativeLocation"])["returnValue"]
    return out
