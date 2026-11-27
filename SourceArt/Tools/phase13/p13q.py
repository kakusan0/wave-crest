MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
def run():
    out = {}
    m = ref("/Game/CruiseShip/Materials/MI_Water_Ocean.MI_Water_Ocean")
    for n in ["UseFixedWaterDepth", "UseFixedZ", "UseFixedVelocity", "UseBakedSim", "UseWaterInfoTexture"]:
        try:
            out[n] = call(MI + "get_static_switch_parameter", instance=m, name=n)["returnValue"]
        except Exception as e:
            out[n] = "ERR " + str(e)[:150]
    return out
