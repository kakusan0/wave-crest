OB = "editor_toolset.toolsets.object.ObjectTools."
W = "/Game/CruiseShip/Weather/"


def run():
    out = {}
    for n in ("Clear", "Cloudy", "Rain", "Fog", "Storm", "Snow"):
        d = ref(W + "DA_Weather_%s.DA_Weather_%s" % (n, n))
        out[n] = call(OB + "get_properties", instance=d, properties=["WindDir", "WindKn", "WaveSet", "WaveMul"])["returnValue"]
    return out
