# Phase 20i: fictional modern escort destroyer SM_Sub_Escort (145 m LOA, 17 m beam).
# No real ship, navy, logo or hull number is reproduced.
# Run: D:\software\steamapps\common\Blender\blender.exe -b --factory-startup --python SourceArt/Tools/build_escort_ship.py
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

OUT_DIR = r"C:\UnrealProjects\MyProject\SourceArt\Submarine"
os.makedirs(OUT_DIR, exist_ok=True)
FBX_PATH = os.path.join(OUT_DIR, "SM_Sub_Escort.fbx")

bpy.ops.wm.read_factory_settings(use_empty=True)

def make_mat(name, rgba, rough=0.55, metal=0.15):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = rgba
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
    return m

m_hull = make_mat("Escort_Hull", (0.28, 0.31, 0.34, 1.0), 0.55, 0.15)
m_deck = make_mat("Escort_Deck", (0.14, 0.16, 0.18, 1.0), 0.72, 0.08)
m_dark = make_mat("Escort_Dark", (0.06, 0.07, 0.08, 1.0), 0.45, 0.35)
m_glass = make_mat("Escort_Glass", (0.03, 0.05, 0.08, 1.0), 0.12, 0.65)
m_boot = make_mat("Escort_Boot", (0.18, 0.06, 0.06, 1.0), 0.60, 0.10)
mats = [m_hull, m_deck, m_dark, m_glass, m_boot]

bm = bmesh.new()

def add_box(cx, cy, cz, sx, sy, sz, mat_idx, top_scale_x=1.0, top_scale_y=1.0):
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    v = [
        bm.verts.new((cx - hx, cy - hy, cz - hz)),
        bm.verts.new((cx + hx, cy - hy, cz - hz)),
        bm.verts.new((cx + hx, cy + hy, cz - hz)),
        bm.verts.new((cx - hx, cy + hy, cz - hz)),
        bm.verts.new((cx - hx * top_scale_x, cy - hy * top_scale_y, cz + hz)),
        bm.verts.new((cx + hx * top_scale_x, cy - hy * top_scale_y, cz + hz)),
        bm.verts.new((cx + hx * top_scale_x, cy + hy * top_scale_y, cz + hz)),
        bm.verts.new((cx - hx * top_scale_x, cy + hy * top_scale_y, cz + hz)),
    ]
    faces = [
        (0, 3, 2, 1), (4, 5, 6, 7),
        (0, 1, 5, 4), (2, 3, 7, 6),
        (0, 4, 7, 3), (1, 2, 6, 5),
    ]
    for f in faces:
        try:
            bf = bm.faces.new([v[i] for i in f])
            bf.material_index = mat_idx
        except ValueError:
            pass

def add_cyl(cx, cy, cz, r1, r2, h, seg, mat_idx, rot_y=0.0):
    M = Matrix.Translation((cx, cy, cz)) @ Matrix.Rotation(math.radians(rot_y), 4, 'Y')
    ret = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r1, radius2=r2, depth=h, matrix=M)
    for v in ret["verts"]:
        for f in v.link_faces:
            f.material_index = mat_idx

# 1. Lofted stealth hull (X = -72.5 m stern to +72.5 m bow; Z = 0 is waterline)
# Each station: (x, half_beam_keel, half_beam_wl, half_beam_deck, z_keel, z_deck)
stations = [
    (-72.0, 4.2, 5.8, 6.2, -3.2, 4.6),
    (-62.0, 5.2, 7.2, 7.6, -4.5, 4.8),
    (-40.0, 6.4, 8.4, 8.5, -5.2, 5.1),
    (  0.0, 6.8, 8.6, 8.6, -5.4, 5.4),
    ( 32.0, 5.2, 7.2, 7.6, -5.2, 5.8),
    ( 54.0, 2.0, 3.8, 4.6, -4.6, 6.6),
    ( 67.0, 0.4, 1.2, 2.0, -3.5, 7.5),
    ( 72.5, 0.05, 0.15, 0.25, -2.0, 8.2),
]
rings = []
for (x, bk, bw, bd, zk, zd) in stations:
    pts = [
        (x, 0.0, zk),
        (x, bk, zk + 0.8),
        (x, bw, 0.0),
        (x, bd, zd),
        (x, -bd, zd),
        (x, -bw, 0.0),
        (x, -bk, zk + 0.8),
    ]
    rings.append([bm.verts.new(p) for p in pts])

for i in range(len(rings) - 1):
    r0, r1 = rings[i], rings[i + 1]
    n = len(r0)
    for j in range(n):
        jn = (j + 1) % n
        bf = bm.faces.new((r0[j], r1[j], r1[jn], r0[jn]))
        if j == 3:
            bf.material_index = 1   # deck
        elif j in (0, 1, 5, 6):
            bf.material_index = 4   # below waterline boot-top
        else:
            bf.material_index = 0   # hull side
# transom & bow caps
bf_stern = bm.faces.new(list(reversed(rings[0])))
bf_stern.material_index = 0
bf_bow = bm.faces.new(rings[-1])
bf_bow.material_index = 0

# 2. Forward deckhouse & bridge (tumblehome stealth profile)
add_box(18.0, 0.0, 8.2, 26.0, 12.6, 5.2, 0, top_scale_x=0.88, top_scale_y=0.84)
add_box(22.0, 0.0, 12.2, 13.0, 9.8, 3.2, 0, top_scale_x=0.86, top_scale_y=0.86)
# Bridge windows band
add_box(27.8, 0.0, 12.6, 1.6, 8.4, 1.1, 3, top_scale_x=0.95, top_scale_y=0.96)
# Main sloped mast & sensor dome
add_box(16.0, 0.0, 18.0, 5.5, 4.2, 9.0, 0, top_scale_x=0.45, top_scale_y=0.45)
add_cyl(16.0, 0.0, 23.2, 0.9, 0.5, 2.2, 12, 2)
add_cyl(16.0, 0.0, 26.0, 0.18, 0.08, 4.2, 8, 2)
# Radar panels on superstructure
for side in (-1.0, 1.0):
    add_box(25.0, side * 4.5, 10.6, 3.2, 0.35, 2.4, 2)

# 3. Funnels & aft hangar
add_box(2.0, 0.0, 10.2, 10.0, 7.6, 6.2, 0, top_scale_x=0.8, top_scale_y=0.78)
add_box(2.0, 0.0, 13.5, 5.5, 4.2, 0.9, 2)
add_box(-16.0, 0.0, 10.0, 8.5, 6.8, 5.6, 0, top_scale_x=0.82, top_scale_y=0.8)
add_box(-16.0, 0.0, 13.0, 4.8, 3.6, 0.8, 2)
# Aft mast
add_box(-10.0, 0.0, 16.5, 3.2, 2.6, 6.5, 0, top_scale_x=0.45, top_scale_y=0.45)
# Hangar & flight deck
add_box(-32.0, 0.0, 8.0, 22.0, 12.0, 5.2, 0, top_scale_x=0.92, top_scale_y=0.88)
add_box(-43.2, 0.0, 7.5, 0.5, 6.8, 3.8, 2)   # hangar door
add_box(-57.0, 0.0, 4.85, 26.0, 12.2, 0.3, 1)  # flight deck pad

# 4. Forward turret & VLS deck
add_box(42.0, 0.0, 6.4, 10.5, 7.2, 0.8, 2)     # VLS cell deck
add_box(53.0, 0.0, 7.8, 5.4, 3.4, 2.2, 0, top_scale_x=0.78, top_scale_y=0.82)  # gun turret
add_cyl(58.0, 0.0, 8.3, 0.22, 0.14, 7.0, 10, 2, rot_y=80.0)                   # gun barrel

# 5. Midships torpedo tubes (port & starboard)
for side in (-1.0, 1.0):
    add_box(-6.0, side * 5.8, 7.0, 3.2, 1.2, 1.1, 2)

bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
me = bpy.data.meshes.new("SM_Sub_Escort")
bm.to_mesh(me)
bm.free()
for m in mats:
    me.materials.append(m)

ob = bpy.data.objects.new("SM_Sub_Escort", me)
bpy.context.collection.objects.link(ob)
bpy.ops.object.select_all(action='DESELECT')
ob.select_set(True)
bpy.context.view_layer.objects.active = ob

bpy.ops.export_scene.fbx(
    filepath=FBX_PATH,
    use_selection=True,
    axis_forward='-Z',
    axis_up='Y',
    apply_scale_options='FBX_SCALE_NONE',
    mesh_smooth_type='FACE',
)
print(f"Exported {FBX_PATH} ({len(me.polygons)} polys)")
