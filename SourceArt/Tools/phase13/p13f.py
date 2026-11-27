OB = "editor_toolset.toolsets.object.ObjectTools."
W = "/Game/CruiseShip/Weather/"


def run():
    out = {}
    for n in ("WW_Calm", "WW_Moderate", "WW_Rough", "WW_Storm", "WW_SpecTest"):
        sub = ref(W + "%s.%s:GerstnerWaterWaves_0" % (n, n))
        try:
            g = json.loads(call(OB + "get_properties", instance=sub, properties=["GerstnerWaveGenerator"])["returnValue"])
            out[n] = g
            gp = g.get("GerstnerWaveGenerator")
            if isinstance(gp, dict) and gp.get("refPath"):
                gr = ref(gp["refPath"])
                out[n + "_list"] = call(OB + "list_properties", instance=gr)["returnValue"][:1500]
                names = [p["name"] if isinstance(p, dict) else p for p in json.loads(out[n + "_list"])] if out[n + "_list"].startswith("[") else []
                if names:
                    out[n + "_vals"] = call(OB + "get_properties", instance=gr, properties=names)["returnValue"][:1500]
        except Exception as e:
            out[n] = "ERR " + str(e)[:300]
    return out
