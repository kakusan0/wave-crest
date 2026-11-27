"""Diagnose M_CloudsWeather: force a shader compile and print stats / errors to Saved/p22_diag.log."""
import unreal
m = unreal.load_asset("/Game/CruiseShip/Materials/M_CloudsWeather")
log = ["domain=%s blend=%s" % (m.get_editor_property("material_domain"), m.get_editor_property("blend_mode"))]
unreal.MaterialEditingLibrary.recompile_material(m)
try:
    unreal.SystemLibrary.execute_console_command(None, "FinishShaderCompilation")
except Exception as e:
    log.append("fsc: %s" % e)
s = unreal.MaterialEditingLibrary.get_statistics(m)
for k in ["num_vertex_shader_instructions", "num_pixel_shader_instructions", "num_samplers", "num_vertex_texture_samples", "num_pixel_texture_samples", "num_virtual_texture_samples", "num_uv_scalars", "num_interpolator_scalars"]:
    try: log.append("%s=%s" % (k, s.get_editor_property(k)))
    except Exception as e: log.append("%s err %s" % (k, e))
open("C:/UnrealProjects/MyProject/Saved/p22_diag.log", "w").write("\n".join(log))
