"""Phase 19a: import the casino furniture, make the Casino theme and the DA_RoomType_ShipCasino room.

Run with the editor closed (after `blender -b --factory-startup --python SourceArt/Tools/build_casino.py -- meshes`):
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase19/p19_import_casino.py -unattended -nosplash -nop4

Room layout (room-local cm; the room is 24 m (X, ship aft -> forward) x 28 m (Y, port -> starboard), door in the east wall
toward the deck-7 cross passage, the pool-deck exit in the middle of the west wall, a 3 m aisle along Y = 1400):
  tables  : blackjack / roulette south of the aisle, stud poker / baccarat north of it (players face the aisle)
  slots   : banks of three along the west wall and back-to-back islands between them and the tables
  east    : cashier cage (south) and a bar counter (north), either side of the door
"""
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
R = "/Game/CruiseShip/Interior"
CAS = R + "/Casino"
THEMES = R + "/Themes"
DATA = R + "/Data"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Casino/"
MESHES = ["SM_Casino_SlotBank", "SM_Casino_Roulette", "SM_Casino_RouletteRotor", "SM_Casino_Blackjack", "SM_Casino_Stud",
          "SM_Casino_Baccarat", "SM_Casino_Cage"]
W_CM, D_CM = 2400.0, 2800.0


def say(*a):
    unreal.log_warning("P19 " + " ".join(str(x) for x in a))


# ------------------------------------------------------------------ meshes
def import_meshes():
    tasks = []
    for n in MESHES:
        o = unreal.FbxImportUI()
        o.import_mesh = True
        o.import_materials = False
        o.import_textures = False
        o.import_as_skeletal = False
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        o.static_mesh_import_data.combine_meshes = True
        o.static_mesh_import_data.auto_generate_collision = n != "SM_Casino_RouletteRotor"
        t = unreal.AssetImportTask()
        t.filename = SRC + n + ".fbx"
        t.destination_path = CAS
        t.destination_name = n
        t.replace_existing = True
        t.replace_existing_settings = False
        t.automated = True
        t.save = False
        t.options = o
        tasks.append(t)
    AT.import_asset_tasks(tasks)
    out = {}
    for n in MESHES:
        sm = unreal.load_asset("%s/%s" % (CAS, n))
        if not sm:
            raise RuntimeError("import failed: " + n)
        out[n] = sm
        say("mesh", n, [str(m.material_slot_name) for m in sm.get_editor_property("static_materials")])
    return out


# ------------------------------------------------------------------ theme
def mi_from(src_name, dst_name, a=None, b=None, scalars=None, tex=None):
    dst = "%s/Casino/%s" % (THEMES, dst_name)
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset("%s/Luxury/%s" % (THEMES, src_name), dst)
    mi = unreal.load_asset(dst)
    if a:
        MEL.set_material_instance_vector_parameter_value(mi, "ColorA", unreal.LinearColor(*a, 1.0))
    if b:
        MEL.set_material_instance_vector_parameter_value(mi, "ColorB", unreal.LinearColor(*b, 1.0))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    if tex:
        MEL.set_material_instance_texture_parameter_value(mi, "Tex", unreal.load_asset(R + "/Materials/Textures/T_Int_%s" % tex))
        MEL.set_material_instance_texture_parameter_value(mi, "NormalTex", unreal.load_asset(R + "/Materials/Textures/T_Int_%s_N" % tex))
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi)
    return mi


def make_theme():
    # deep red and gold casino carpet, dark burgundy walls, dark ceiling, red upholstery, green / blue felt, glowing screens
    mats = {
        "Int_Floor": mi_from("MI_Luxury_Floor", "MI_Casino_Floor", (0.09, 0.006, 0.01), (0.42, 0.22, 0.04), {"Roughness": 0.92}),
        "Int_Wall": mi_from("MI_Luxury_Wall", "MI_Casino_Wall", (0.16, 0.03, 0.035), (0.32, 0.07, 0.07)),
        "Int_WallAccent": mi_from("MI_Luxury_WallAccent", "MI_Casino_WallAccent", (0.03, 0.012, 0.006), (0.09, 0.035, 0.015),
                                  {"Roughness": 0.4}, tex="Wood"),
        "Int_Ceiling": mi_from("MI_Luxury_Ceiling", "MI_Casino_Ceiling", (0.14, 0.10, 0.08), (0.24, 0.18, 0.14)),
        "Int_Fabric": mi_from("MI_Luxury_Fabric", "MI_Casino_Fabric", (0.09, 0.004, 0.01), (0.25, 0.012, 0.025)),
        "Cas_Felt": mi_from("MI_Luxury_Fabric", "MI_Casino_Felt", (0.008, 0.07, 0.025), (0.015, 0.13, 0.045), {"Roughness": 0.95}),
        "Cas_FeltBlue": mi_from("MI_Luxury_Fabric", "MI_Casino_FeltBlue", (0.006, 0.02, 0.08), (0.012, 0.04, 0.16), {"Roughness": 0.95}),
        "Cas_Screen": mi_from("MI_Luxury_Light", "MI_Casino_Screen", (0.15, 0.3, 1.0), (0.6, 0.2, 1.0), {"Emissive": 8.0}),
    }
    dst = THEMES + "/DA_Theme_Casino"
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset(THEMES + "/DA_Theme_Luxury", dst)
    th = unreal.load_asset(dst)
    sm = dict(th.get_editor_property("slot_materials"))
    for k, v in mats.items():
        sm[unreal.Name(k)] = v
    th.set_editor_property("slot_materials", sm)
    th.set_editor_property("display_name", unreal.Text("カジノ"))
    th.set_editor_property("light_color", unreal.LinearColor(1.0, 0.62, 0.32, 1.0))
    th.set_editor_property("light_intensity", 700.0)
    th.set_editor_property("floor_medallion", False)
    th.set_editor_property("decor_wall_chance", 0.7)
    EAL.save_loaded_asset(th)
    say("theme", dst, sorted(str(k) for k in sm.keys()))
    return mats


# ------------------------------------------------------------------ room type
def fixed(mesh, x, y, yaw, z=0.0):
    f = unreal.RoomFixedFurniture()
    f.set_editor_property("mesh", mesh)
    f.set_editor_property("location", unreal.Vector(x, y, z))
    f.set_editor_property("yaw", yaw)
    return f


def against(mesh, wall, t, gap=5.0):
    """Centre of a piece standing with its back (mesh min Y) on a wall: wall 1 east (X=W, front -X), 3 west (X=0, front +X),
    0 south (Y=0, front +Y), 2 north (Y=D, front -Y); t = position along the wall (Y for east/west, X for south/north)."""
    bb = mesh.get_bounding_box()
    back = -bb.min.y + gap
    if wall == 3:
        return (back, t, -90.0)
    if wall == 1:
        return (W_CM - back, t, 90.0)
    if wall == 0:
        return (t, back, 0.0)
    return (t, D_CM - back, 180.0)


def make_room(meshes):
    path = DATA + "/DA_RoomType_ShipCasino"
    if EAL.does_asset_exist(path):
        ra = unreal.load_asset(path)
    else:
        fac = unreal.DataAssetFactory()
        fac.set_editor_property("data_asset_class", unreal.RoomTypeData)
        ra = AT.create_asset("DA_RoomType_ShipCasino", DATA, unreal.RoomTypeData, fac)
    props = dict(display_name=unreal.Text("カジノ"), width_m=24, depth_m=28, floors=1, door_wall=1, window_wall=-1,
                 window_every=0, balcony=False, pillar_spacing_m=0, gallery_m=0, aisle_cm=300.0, light_area_m2=42.0)
    for k, v in props.items():
        ra.set_editor_property(k, v)

    def rule(set_name, mn, mx):
        r = unreal.RoomFurnitureRule()
        r.set_editor_property("set", unreal.load_asset("%s/DA_FurnitureSet_%s" % (DATA, set_name)))
        r.set_editor_property("min", mn)
        r.set_editor_property("max", mx)
        return r

    # chandeliers go over the first fixed pieces (the four tables); plants in free corners
    ra.set_editor_property("furniture", [rule("Chandelier", 4, 4), rule("Plants", 2, 4)])

    m = meshes
    F = []
    # tables first (chandelier spots), players facing the aisle (Y = 1400)
    F.append(fixed(m["SM_Casino_Blackjack"], 900, 650, 0.0))
    F.append(fixed(m["SM_Casino_Roulette"], 1750, 650, 0.0))
    F.append(fixed(m["SM_Casino_Stud"], 900, 2150, 180.0))
    F.append(fixed(m["SM_Casino_Baccarat"], 1750, 2150, 180.0))
    F.append(fixed(m["SM_Casino_RouletteRotor"], 1750 + 100, 650, 0.0, z=96.0))       # the wheel's rotor (spins in 19d)
    # slot banks along the west wall (front +X), leaving the middle free for the pool-deck exit
    slot = m["SM_Casino_SlotBank"]
    for y in (250, 520, 790, 1060, 1740, 2010, 2280, 2550):
        x, yy, yaw = against(slot, 3, y)
        F.append(fixed(slot, x, yy, yaw))
    # back-to-back islands between the wall banks and the tables
    for y in (450, 750, 2050, 2350):
        F.append(fixed(slot, 367, y, 90.0))     # faces the west wall banks
        F.append(fixed(slot, 507, y, -90.0))    # faces the tables
    # east wall: cashier cage south of the door, bar north of it
    x, y, yaw = against(m["SM_Casino_Cage"], 1, 600)
    F.append(fixed(m["SM_Casino_Cage"], x, y, yaw))
    bar = unreal.load_asset(R + "/Furniture/SM_Furn_BarCounter")
    x, y, yaw = against(bar, 1, 2250)
    F.append(fixed(bar, x, y, yaw))
    ra.set_editor_property("fixed", F)
    EAL.save_loaded_asset(ra)
    for f in F:
        say("fixed", f.mesh.get_name(), f.location, f.yaw)
    say("room", path, "fixed", len(F))


def main():
    meshes = import_meshes()
    mats = make_theme()
    # the casino slots render with their own materials even without the theme
    for n, sm in meshes.items():
        sms = sm.get_editor_property("static_materials")
        for i, s in enumerate(sms):
            k = str(s.material_slot_name)
            if k in mats:
                sm.set_material(i, mats[k])
        EAL.save_loaded_asset(sm)
    make_room(meshes)
    say("done")


main()
