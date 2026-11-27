OB = "editor_toolset.toolsets.object.ObjectTools."
AC = "editor_toolset.toolsets.actor.ActorTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
LV = "/Game/CruiseShip/Maps/L_Harbor.L_Harbor:PersistentLevel."
def run():
    out = {}
    m = ref("/Game/CruiseShip/Materials/MI_Water_Ocean.MI_Water_Ocean")
    # editor defaults = moderate sea (14 kn); the SeaStateDirector drives these at runtime
    for k, v in {"Whitecap Amount": 0.35, "Whitecap Height": 145.0, "Whitecap Softness": 150.0, "Height Bias": -1.2, "Foam Boost": 0.8,
                 "Default Near Normal Strength": 0.36, "Default Distant Normal Strength": 0.34, "Water Roughness": 0.035}.items():
        call(MI + "set_scalar_parameter", instance=m, name=k, value=float(v))
    oc = ref(LV + "WaterBodyOcean_2.WaterBodyOceanComponent")
    call(OB + "set_properties", instance=oc, values=json.dumps({"TargetWaveMaskDepth": 300.0, "bReceivesDecals": False}))
    call(OB + "set_properties", instance=ref(LV + "WaterBodyOcean_2.OceanWaterWaves_1"), values=json.dumps({"WaterWavesAsset": "/Game/CruiseShip/Weather/WW_Moderate.WW_Moderate"}))
    call(OB + "set_properties", instance=ref(LV + "ExponentialHeightFog_0.HeightFogComponent0"), values=json.dumps({"SecondFogData": {"FogDensity": 0.0, "FogHeightFalloff": 0.6, "FogHeightOffset": 0}}))
    comps = call(AC + "get_components", actor=ref(LV + "BP_CruiseShip_C_6"), component_type=ref("/Script/Engine.DecalComponent"))["returnValue"]
    out["decals"] = [c["refPath"].split(".")[-1] for c in comps]
    for c in comps:
        out[c["refPath"].split(".")[-1]] = call(OB + "get_properties", instance=c, properties=["DecalMaterial", "DecalSize", "RelativeLocation", "RelativeRotation"])["returnValue"][:400]
    call(AS + "save_assets", asset_paths=["/Game/CruiseShip/Materials/MI_Water_Ocean", "/Game/CruiseShip/Maps/L_Harbor"])
    return out
