MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
S = ["Foam Opacity", "Foam Roughness", "Foam Distance", "FoamContrast", "Foam MacroScale", "Foam powr", "Foam Boost", "Height Bias",
     "Front Foam Scale", "Front Height Bias", "Foam Scatter Bias", "Water Roughness", "Water Specular", "Refraction", "Water Fresnel Roughness",
     "Water Fresnel Specular", "Water Fresnel  Exponenth", "Anisotropy", "Default Near Normal Strength", "Default Distant Normal Strength",
     "Default Distant Water Scale", "Default Near Water Scale", "Caustics Brightness Adjust", "Water Depth to Mask Waves"]
V = ["Water Albedo", "Scattering", "Absorption", "Foam Scattering", "Foam Emissive"]
def run():
    m = ref("/Water/Materials/WaterSurface/Water_Material_Ocean.Water_Material_Ocean")
    out = {}
    s = {}
    for n in S:
        try:
            s[n] = round(call(MI + "get_scalar_parameter", instance=m, name=n)["returnValue"], 4)
        except Exception as e:
            s[n] = "?"
    out["s"] = s
    out["v"] = {n: call(MI + "get_vector_parameter", instance=m, name=n)["returnValue"] for n in V}
    return out
