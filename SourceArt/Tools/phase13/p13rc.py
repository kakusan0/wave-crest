AC = "editor_toolset.toolsets.actor.ActorTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    a = ref(LV + "BP_CruiseShip_C_6")
    t = call(AC + "get_actor_transform", actor=a)["returnValue"]
    t2 = json.loads(json.dumps(t)); t2["location"]["z"] = t["location"]["z"] + 1
    call(AC + "set_actor_transform", actor=a, xform=t2)
    call(AC + "set_actor_transform", actor=a, xform=t)
    return {"t": t}
