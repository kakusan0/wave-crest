OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    pp = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.PostProcessVolume_0")
    s = json.loads(call(OB + "get_properties", instance=pp, properties=["Settings", "bUnbound"])["returnValue"])
    st = s["Settings"]
    keys = [k for k in st if k.startswith("bOverride_") and st[k]]
    vals = {k[len("bOverride_"):]: st.get(k[len("bOverride_"):][0].lower() + k[len("bOverride_"):][1:], st.get(k[len("bOverride_"):])) for k in keys}
    return {"unbound": s.get("bUnbound"), "overrides": vals, "n": len(st)}
