OB = "editor_toolset.toolsets.object.ObjectTools."
def run():
    mk = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap:MaterialExpressionMakeMaterialAttributes_0")
    l0 = ref("/Game/CruiseShip/Materials/Water/M_WaterWhitecap.M_WaterWhitecap:MaterialExpressionLinearInterpolate_1")
    return {"mk": call(OB + "get_properties", instance=mk, properties=["Specular", "Normal", "WorldPositionOffset", "ShadingModel", "Refraction"])["returnValue"][:1500],
            "lerpA": call(OB + "get_properties", instance=l0, properties=["A"])["returnValue"][:400]}
