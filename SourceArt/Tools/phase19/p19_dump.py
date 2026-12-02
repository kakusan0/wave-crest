"""Phase 19: dump M_Interior parameters and DA_Theme_Luxury / DA_RoomType_ShipDining for reference."""
import unreal
M = unreal.load_asset("/Game/CruiseShip/Interior/Materials/M_Interior")
mel = unreal.MaterialEditingLibrary
for f, n in ((mel.get_scalar_parameter_names, "scalar"), (mel.get_vector_parameter_names, "vector"), (mel.get_texture_parameter_names, "texture"), (mel.get_static_switch_parameter_names, "switch")):
    unreal.log_warning("P19DUMP %s %s" % (n, [str(x) for x in f(M)]))
T = unreal.load_asset("/Game/CruiseShip/Interior/Themes/DA_Theme_Luxury")
sm = T.get_editor_property("slot_materials")
for k in sm:
    mi = sm[k]
    unreal.log_warning("P19DUMP slot %s -> %s" % (k, mi.get_path_name() if mi else None))
    if isinstance(mi, unreal.MaterialInstanceConstant):
        for p in mi.get_editor_property("vector_parameter_values"):
            unreal.log_warning("P19DUMP   v %s %s" % (p.parameter_info.name, p.parameter_value))
        for p in mi.get_editor_property("scalar_parameter_values"):
            unreal.log_warning("P19DUMP   s %s %s" % (p.parameter_info.name, p.parameter_value))
        for p in mi.get_editor_property("texture_parameter_values"):
            unreal.log_warning("P19DUMP   t %s %s" % (p.parameter_info.name, p.parameter_value.get_path_name() if p.parameter_value else None))
for k in ("accent_materials", "light_color", "light_intensity", "theme_tag", "cove_ceiling", "floor_medallion", "decor_wall", "door_mesh", "pillar_mesh"):
    v = T.get_editor_property(k)
    unreal.log_warning("P19DUMP theme %s %s" % (k, [x.get_path_name() for x in v] if isinstance(v, unreal.Array) else v))
R = unreal.load_asset("/Game/CruiseShip/Interior/Data/DA_RoomType_ShipDining")
for k in ("width_m", "depth_m", "door_wall", "window_wall", "pillar_spacing_m", "aisle_cm", "light_area_m2"):
    unreal.log_warning("P19DUMP room %s %s" % (k, R.get_editor_property(k)))
C = unreal.load_asset("/Game/CruiseShip/Interior/Data/DA_RoomType_ShipCross")
for k in ("width_m", "depth_m", "door_wall", "window_wall"):
    unreal.log_warning("P19DUMP cross %s %s" % (k, C.get_editor_property(k)))
S = unreal.load_asset("/Game/CruiseShip/Interior/Furniture/SM_Furn_BarCounter")
for m in S.get_editor_property("static_materials"):
    unreal.log_warning("P19DUMP barmat %s %s" % (m.material_slot_name, m.material_interface.get_path_name() if m.material_interface else None))
