"""Dump the sky / light / fog / exposure setup of L_Harbor to Saved/p26_sky.log (commandlet, editor closed)."""
import unreal
out = []
unreal.EditorLoadingAndSavingUtils.load_map("/Game/CruiseShip/Maps/L_Harbor")
WANT = {
    "DirectionalLightComponent": ["intensity", "light_color", "temperature", "use_temperature", "atmosphere_sun_light", "cast_cloud_shadows",
                                  "mobility", "light_source_angle"],
    "SkyLightComponent": ["intensity", "real_time_capture", "source_type", "lower_hemisphere_is_black", "mobility"],
    "SkyAtmosphereComponent": ["rayleigh_scattering_scale", "mie_scattering_scale", "mie_anisotropy", "multi_scattering_factor",
                               "sky_luminance_factor", "aerial_pespective_view_distance_scale", "height_fog_contribution"],
    "ExponentialHeightFogComponent": ["fog_density", "fog_height_falloff", "fog_inscattering_luminance", "volumetric_fog",
                                      "volumetric_fog_scattering_distribution", "volumetric_fog_extinction_scale", "start_distance"],
    "VolumetricCloudComponent": ["layer_bottom_altitude", "layer_height", "view_sample_count_scale", "shadow_view_sample_count_scale",
                                 "reflection_view_sample_count_scale", "stop_tracing_transmittance_threshold"],
}
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    cls = a.get_class().get_name()
    for c in a.get_components_by_class(unreal.ActorComponent):
        cn = c.get_class().get_name()
        if cn in WANT:
            vals = []
            for p in WANT[cn]:
                try:
                    vals.append("%s=%s" % (p, c.get_editor_property(p)))
                except Exception as e:
                    vals.append("%s=?" % p)
            out.append("%s (%s) %s: %s" % (a.get_actor_label(), cls, cn, ", ".join(vals)))
    if cls == "PostProcessVolume":
        s = a.get_editor_property("settings")
        vals = []
        for p in ["auto_exposure_method", "auto_exposure_min_brightness", "auto_exposure_max_brightness", "auto_exposure_bias",
                  "auto_exposure_apply_physical_camera_exposure", "bloom_intensity"]:
            try:
                vals.append("%s=%s ov=%s" % (p, s.get_editor_property(p), s.get_editor_property("override_" + p)))
            except Exception:
                vals.append(p + "=?")
        out.append("%s PPV unbound=%s: %s" % (a.get_actor_label(), a.get_editor_property("unbound"), ", ".join(vals)))
    if "Weather" in cls or "Sky" in cls or "Time" in cls or "DayNight" in cls:
        out.append("ACTOR %s %s" % (a.get_actor_label(), cls))
open("C:/UnrealProjects/MyProject/Saved/p26_sky.log", "w").write("\n".join(out))
