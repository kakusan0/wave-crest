DA = "editor_toolset.toolsets.data_asset.DataAssetTools."
P = "/Game/CruiseShip/Weather/PDA_Weather"
FIELDS = [("WName", "string"), ("Cloud", "float"), ("CloudDensity", "float"), ("StormCloud", "float"), ("FogDensity", "float"),
          ("FogColor", "LinearColor"), ("SunLux", "float"), ("SunColor", "LinearColor"), ("SkyInt", "float"),
          ("Rain", "float"), ("Snow", "float"), ("WindDir", "float"), ("WindKn", "float"), ("WaveSet", "int"), ("WaveMul", "float"),
          ("SpeedLoss", "float"), ("Wet", "float"), ("SnowCover", "float"), ("Lightning", "float"), ("VisKm", "float"),
          ("RewardMul", "float"), ("DockEase", "float")]
def run():
    out = {}
    if not call(AS + "exists", path=P)["returnValue"]:
        out["bp"] = call(BP + "create", folder_path="/Game/CruiseShip/Weather", asset_name="PDA_Weather", asset_type=ref("/Script/Engine.PrimaryDataAsset"))["returnValue"]
    B = ref(P + ".PDA_Weather")
    have = json.dumps(call(BP + "list_variables", blueprint=B)["returnValue"])
    for n, t in FIELDS:
        if '"%s"' % n not in have:
            call(BP + "add_variable", blueprint=B, name=n, type_name=t)
        call(BP + "set_variable_instance_editable", blueprint=B, variable_name=n, instance_editable=True)
        call(BP + "set_variable_category", blueprint=B, variable_name=n, category="Weather")
    call(BP + "compile_blueprint", blueprint=B)
    try:
        out["da"] = call(DA + "create", folder_path="/Game/CruiseShip/Weather", asset_name="DA_Weather_Clear", asset_type=ref(P + ".PDA_Weather_C"))["returnValue"]
        out["daprops"] = call(OB + "list_properties", instance=out["da"])["returnValue"][:600]
    except Exception as e:
        out["err"] = str(e)[:800]
    return out
