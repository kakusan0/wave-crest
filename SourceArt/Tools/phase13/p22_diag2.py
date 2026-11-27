"""Compare M_CloudsWeather with the engine cloud material and dump MI_Clouds overrides."""
import unreal
out = []
def dump(path):
    m = unreal.load_asset(path)
    out.append("== " + path + " " + type(m).__name__)
    for k in ["material_domain", "blend_mode", "shading_model", "two_sided", "used_with_skeletal_mesh", "used_with_niagara_sprites",
              "is_sky", "used_with_static_lighting", "translucency_lighting_mode", "use_material_attributes", "tangent_space_normal",
              "allow_negative_emissive_color", "used_with_editor_compositing"]:
        try: out.append("  %s=%s" % (k, m.get_editor_property(k)))
        except Exception as e: pass
    if isinstance(m, unreal.MaterialInstance):
        out.append("  parent=%s" % m.get_editor_property("parent").get_path_name())
        bo = m.get_editor_property("base_property_overrides")
        out.append("  overrides=%s" % bo)
        sp = m.get_editor_property("static_parameters") if hasattr(m, "static_parameters") else None
        try:
            for p in unreal.MaterialEditingLibrary.get_static_switch_parameter_names(m): out.append("  staticswitch " + str(p))
        except Exception as e: out.append(" ss err %s" % e)
        for fn in ["get_scalar_parameter_names", "get_vector_parameter_names", "get_texture_parameter_names"]:
            try: out.append("  %s: %s" % (fn, [str(x) for x in getattr(unreal.MaterialEditingLibrary, fn)(m)]))
            except Exception as e: out.append("  %s err %s" % (fn, e))
        out.append("  scalar overrides: %s" % [(str(p.parameter_info.name), p.parameter_value) for p in m.get_editor_property("scalar_parameter_values")])
    else:
        try:
            out.append("  outputs: " + str([str(e.get_class().get_name()) for e in unreal.MaterialEditingLibrary.get_used_textures(m)]))
        except Exception as e: out.append(" tex err %s" % e)
        for prop in ["MP_BASE_COLOR", "MP_SUBSURFACE_COLOR", "MP_EMISSIVE_COLOR", "MP_AMBIENT_OCCLUSION", "MP_OPACITY"]:
            try:
                n = unreal.MaterialEditingLibrary.get_material_property_input_node(m, getattr(unreal.MaterialProperty, prop))
                out.append("  %s <- %s" % (prop, n.get_class().get_name() if n else None))
            except Exception as e: out.append("  %s err %s" % (prop, e))
        try:
            for e in unreal.MaterialEditingLibrary.get_material_expressions(m) if hasattr(unreal.MaterialEditingLibrary,"get_material_expressions") else []:
                if isinstance(e, unreal.MaterialExpressionTextureBase):
                    out.append("  tex %s %s sampler=%s mip=%s" % (e.get_name(), e.get_editor_property("texture").get_path_name() if e.get_editor_property("texture") else None, e.get_editor_property("sampler_type"), e.get_editor_property("mip_value_mode") if hasattr(e,"mip_value_mode") else "?"))
        except Exception as ex: out.append(" expr err %s" % ex)
for p in ["/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud", "/Game/CruiseShip/Materials/M_CloudsWeather", "/Game/CruiseShip/Materials/MI_Clouds"]:
    try: dump(p)
    except Exception as e: out.append("ERR %s %s" % (p, e))
open("C:/UnrealProjects/MyProject/Saved/p22_diag2.log", "w").write("\n".join(out))
