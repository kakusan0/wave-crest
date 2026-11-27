W = "/Game/CruiseShip/Weather/"
def c(r, g, b):
    return {"r": r, "g": g, "b": b, "a": 1}
def run():
    out = {}
    upd = {"Cloudy": {"sunLux": 420, "skyInt": 1.0, "fogColor": c(0.25, 0.27, 0.3)},
           "Rain": {"sunLux": 300, "skyInt": 1.0, "fogColor": c(0.3, 0.32, 0.36)},
           "Fog": {"sunLux": 380, "skyInt": 1.0, "fogColor": c(0.75, 0.78, 0.82), "fogDensity": 0.4},
           "Storm": {"sunLux": 170, "skyInt": 0.8, "fogColor": c(0.16, 0.17, 0.2)},
           "Snow": {"sunLux": 420, "skyInt": 1.0, "fogColor": c(0.7, 0.73, 0.8)}}
    for n, v in upd.items():
        out[n] = call(OB + "set_properties", instance=ref(W + "DA_Weather_%s.DA_Weather_%s" % (n, n)), values=json.dumps(v))["returnValue"]
    return out
