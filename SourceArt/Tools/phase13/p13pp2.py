OB = "editor_toolset.toolsets.object.ObjectTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
def run():
    pp = ref("/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel.PostProcessVolume_0")
    st = {"bOverride_AutoExposureMinBrightness": True, "AutoExposureMinBrightness": 6.5,
          "bOverride_AutoExposureMaxBrightness": True, "AutoExposureMaxBrightness": 14.5,
          "bOverride_AutoExposureSpeedUp": True, "AutoExposureSpeedUp": 1.2,
          "bOverride_AutoExposureSpeedDown": True, "AutoExposureSpeedDown": 0.8,
          "bOverride_BloomIntensity": True, "BloomIntensity": 0.4,
          "bOverride_VignetteIntensity": True, "VignetteIntensity": 0.25,
          "bOverride_ColorContrast": True, "ColorContrast": {"x": 1.04, "y": 1.04, "z": 1.04, "w": 1.0},
          "bOverride_ColorSaturation": True, "ColorSaturation": {"x": 1.04, "y": 1.04, "z": 1.04, "w": 1.0},
          "bOverride_LocalExposureHighlightContrastScale": True, "LocalExposureHighlightContrastScale": 0.85,
          "bOverride_LocalExposureShadowContrastScale": True, "LocalExposureShadowContrastScale": 0.85}
    call(OB + "set_properties", instance=pp, values=json.dumps({"Settings": st}))
    s = json.loads(call(OB + "get_properties", instance=pp, properties=["Settings"])["returnValue"])["Settings"]
    chk = {k: s.get(k[0].lower() + k[1:], s.get(k)) for k in ["AutoExposureMinBrightness", "AutoExposureMaxBrightness", "AutoExposureSpeedUp", "BloomIntensity", "VignetteIntensity", "ColorContrast", "ColorSaturation", "LocalExposureHighlightContrastScale"]}
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Maps/L_Harbor"])
    return {"chk": chk}
