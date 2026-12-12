"""Phase 22a: the fictional amphibious assault ship "LHA-01 オーシャンクレスト" (Ocean Crest), the F-35B's deck.
Size close to a 257 m x 32 m big-deck amphib (the user's choice); the shape, name and markings are fictional: no real
ship, navy or badge is copied.

Frame (Blender, metres): +x = bow, +y = port, +z = up; origin on the waterline at midships. The flight deck is at
z = DECK_Z (top). Starboard island. Two deck-edge elevators (port forward, starboard aft). Six landing spots along the
landing lane (y = LANE_Y), spot 1 forward; the take-off run starts aft on the same lane.
UV: the flight deck top uses its own atlas (4096 x 512 = 257 m x 32 m, build_jet_textures.py):
  u = (128.5 - x) / 257, v = (16 - y) / 32       (bow at the left, port at the top)
Everything else: box mapping, 1 UV = 8 m (tileable hull plates).

Run: D:\\software\\steamapps\\common\\Blender\\blender.exe -b --factory-startup --python SourceArt/Tools/build_assault_ship.py
"""
import bpy, bmesh, math, os, json
from mathutils import Vector, Matrix

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Jet"))
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
DECK_Z = 20.0
LANE_Y = 4.0
SPOTS_X = [88.0, 58.0, 28.0, -12.0, -52.0, -92.0]

MATS = {}
for n, c, r, mtl in [("Ship_Deck", (0.12, 0.12, 0.12), 0.85, 0.0), ("Ship_Hull", (0.36, 0.38, 0.40), 0.6, 0.15),
                     ("Ship_Boot", (0.15, 0.05, 0.04), 0.6, 0.0), ("Ship_Dark", (0.05, 0.05, 0.055), 0.6, 0.2),
                     ("Ship_Glass", (0.03, 0.05, 0.07), 0.1, 0.6), ("Ship_Light", (1.0, 0.85, 0.5), 0.5, 0.0)]:
    m = bpy.data.materials.new(n)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = (*c, 1)
    b.inputs["Roughness"].default_value = r
    b.inputs["Metallic"].default_value = mtl
    MATS[n] = m
SLOTS = list(MATS.keys())
bm = bmesh.new()
uvl = bm.loops.layers.uv.new("UVMap")


def face(pts, m, flip=False):
    vs = [bm.verts.new(p) for p in pts]
    if flip:
        vs.reverse()
    try:
        f = bm.faces.new(vs)
        f.material_index = SLOTS.index(m)
        return f
    except ValueError:
        return None


def box(c, s, m, top_scale=1.0):
    cx, cy, cz = c
    hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
    P = [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz),
         (-hx * top_scale, -hy * top_scale, hz), (hx * top_scale, -hy * top_scale, hz), (hx * top_scale, hy * top_scale, hz), (-hx * top_scale, hy * top_scale, hz)]
    P = [(cx + p[0], cy + p[1], cz + p[2]) for p in P]
    for f in [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (0, 4, 7, 3), (1, 2, 6, 5)]:
        face([P[i] for i in f], m)


def cyl(a, b, r1, r2, seg, m):
    ret = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r1, radius2=r2, depth=(Vector(b) - Vector(a)).length,
                                matrix=Matrix.Translation((Vector(a) + Vector(b)) / 2) @ (Vector(b) - Vector(a)).to_track_quat("Z", "Y").to_matrix().to_4x4())
    for f in {f for v in ret["verts"] for f in v.link_faces}:
        f.material_index = SLOTS.index(m)


# ---------------------------------------------------------------- hull: keel -> waterline -> flared side up to the hangar deck top
def half_beam(x):
    if x > 60:
        t = (128.0 - x) / 68.0
        return 16.0 * math.sin(max(t, 0) * math.pi / 2) ** 0.8
    if x < -110:
        return 14.5 + (x + 128.5) / 18.5 * 1.5
    return 16.0


def wl_beam(x):
    return half_beam(x) * 0.93


xs = [128.4] + [128.0 - 4.0 * i for i in range(65)] + [-128.5]
rows = []
for x in xs:
    hb = half_beam(x)
    wb = wl_beam(x)
    kb = wb * (0.55 if x > 60 else 0.8)
    keel = -8.0 if x > -100 else -8.0 + (-100 - x) / 28.5 * 5.0
    sec = [(0.0, keel), (kb, keel), (wb, -3.0), (wb, 0.0), (hb * 0.99, 8.0), (hb, 18.0)]
    rows.append([(x, y, z) for y, z in sec])
for a, b in zip(rows[:-1], rows[1:]):
    for side in (1, -1):
        for i in range(len(a) - 1):
            m = "Ship_Boot" if a[i][2] < 0.0 and a[i + 1][2] <= 0.01 else "Ship_Hull"
            pa, pb, pc, pd = [(p[0], side * p[1], p[2]) for p in (a[i], b[i], b[i + 1], a[i + 1])]
            face([pa, pb, pc, pd], m, flip=(side < 0))
# transom
tr = rows[-1]
face([(p[0], p[1], p[2]) for p in tr] + [(p[0], -p[1], p[2]) for p in reversed(tr)], "Ship_Hull")

# ---------------------------------------------------------------- the gallery and flight deck (overhang to 32 m, rounded bow)
def deck_half(x):
    if x > 85:
        t = (x - 85) / 40.0
        return 16.0 * math.sqrt(max(1 - t * t, 0.04))
    return 16.0


outline = []
for i in range(41):
    x = 125.0 - i * (251.0 / 40)
    outline.append((x, deck_half(x)))
top = [(x, y, DECK_Z) for x, y in outline] + [(x, -y, DECK_Z) for x, y in reversed(outline)]
bot = [(x, y, DECK_Z - 2.2) for x, y, z in top]
deck_top = face(top, "Ship_Deck", flip=True)
face(bot, "Ship_Hull")
for i in range(len(top)):
    j = (i + 1) % len(top)
    face([top[i], bot[i], bot[j], top[j]], "Ship_Hull", flip=True)
# the hull's top up to the gallery deck, inside the deck overhang
box((0.0, 0.0, 19.0), (250.0, 30.0, 0.4), "Ship_Hull")
# deck-edge catwalks and safety nets (dark), CIWS / launcher sponsons
for x0, x1, s in ((-120, -60, 1), (40, 85, -1), (-120, -70, -1), (90, 110, 1)):
    box(((x0 + x1) / 2, s * 16.8, DECK_Z - 0.8), (x1 - x0, 1.6, 0.2), "Ship_Dark")
for x, s in ((105, 1), (-118, -1), (-118, 1), (60, -1)):
    box((x, s * 17.5, DECK_Z - 3.0), (6, 4, 4), "Ship_Hull")
    cyl((x, s * 17.5, DECK_Z - 1.0), (x, s * 17.5, DECK_Z + 1.2), 1.1, 0.9, 12, "Ship_Hull")
# ---------------------------------------------------------------- deck-edge elevators (port forward, starboard aft)
for x0, s in ((20.0, 1), (-62.0, -1)):
    box((x0, s * 22.0, DECK_Z - 0.4), (15.0, 12.0, 0.8), "Ship_Deck")
    box((x0, s * 16.2, 13.0), (16.0, 0.3, 9.0), "Ship_Dark")    # hangar door opening in the side
    box((x0, s * 27.8, DECK_Z - 1.5), (15.0, 0.3, 2.0), "Ship_Hull")
# ---------------------------------------------------------------- island (starboard)
IX = 0.0
box((IX + 20, -12.6, DECK_Z + 6.0), (40.0, 6.6, 12.0), "Ship_Hull", top_scale=0.97)
box((IX + 26, -12.6, DECK_Z + 15.0), (22.0, 7.4, 6.0), "Ship_Hull")
box((IX + 37.2, -12.6, DECK_Z + 15.3), (0.4, 7.0, 1.6), "Ship_Glass")      # bridge windows, forward
for s in (1, -1):
    box((IX + 26, -12.6 + s * 3.72, DECK_Z + 15.3), (20.0, 0.1, 1.4), "Ship_Glass")
box((IX + 10, -12.6, DECK_Z + 14.0), (10.0, 6.0, 4.0), "Ship_Dark")      # uptakes
for k in range(2):
    box((IX + 7 + k * 6, -12.6, DECK_Z + 16.6), (3.6, 4.2, 1.2), "Ship_Dark")
cyl((IX + 24, -12.6, DECK_Z + 18.0), (IX + 24, -12.6, DECK_Z + 36.0), 0.8, 0.35, 10, "Ship_Hull")
for z, w in ((DECK_Z + 26.0, 9.0), (DECK_Z + 31.0, 6.0)):
    box((IX + 24, -12.6, z), (0.4, w, 0.3), "Ship_Hull")
cyl((IX + 24, -12.6, DECK_Z + 22.0), (IX + 24, -12.6, DECK_Z + 23.4), 1.6, 1.6, 16, "Ship_Hull")   # radar drum
cyl((IX + 31, -12.6, DECK_Z + 18.0), (IX + 31, -12.6, DECK_Z + 20.4), 1.1, 1.1, 14, "Ship_Hull")   # dome base
box((IX + 18, -12.6, DECK_Z + 24.0), (2.4, 2.4, 6.0), "Ship_Hull", top_scale=0.6)                   # flat panel mast
# flight deck lights along the lane edges (small studs) and the stern / bow lights
for i in range(40):
    x = -120.0 + i * 6.0
    for y in (LANE_Y - 7.5, LANE_Y + 7.5):
        box((x, y, DECK_Z + 0.03), (0.35, 0.35, 0.06), "Ship_Light")
for s in (1, -1):
    box((-128.4, s * 6, DECK_Z - 1.0), (0.2, 1.0, 0.5), "Ship_Light")
bm.normal_update()
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
for f in bm.faces:
    n = f.normal
    deck = f.material_index == SLOTS.index("Ship_Deck") and n.z > 0.9
    for l in f.loops:
        p = l.vert.co
        if deck:
            u, v = (128.5 - p.x) / 257.0, (16.0 - p.y) / 32.0
        else:
            ax = max(range(3), key=lambda k: abs(n[k]))
            a, b = [(1, 2), (0, 2), (0, 1)][ax]
            u, v = p[a] / 8.0, -p[b] / 8.0
        l[uvl].uv = (u, 1.0 - v)
for e in bm.edges:
    if len(e.link_faces) == 2 and math.degrees(e.calc_face_angle(0)) > 35:
        e.smooth = False
for f in bm.faces:
    f.smooth = True
me = bpy.data.meshes.new("SM_AssaultShip")
bm.to_mesh(me)
bm.free()
for m in SLOTS:
    me.materials.append(MATS[m])
ob = bpy.data.objects.new("SM_AssaultShip", me)
bpy.context.collection.objects.link(ob)
ob.select_set(True)
bpy.context.view_layer.objects.active = ob
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_AssaultShip.fbx"), use_selection=True, axis_forward="-Z", axis_up="Y",
                         apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="EDGE")
info = {"DeckZ_cm": DECK_Z * 100, "LaneY_cm": -LANE_Y * 100, "SpotsX_cm": [x * 100 for x in SPOTS_X], "DeckHalfWidth_cm": 1600,
        "DeckAft_cm": -12550, "DeckFwd_cm": 12500, "StartX_cm": -11200}
json.dump(info, open(os.path.join(OUT, "AssaultShip_deck.json"), "w"), indent=1)
print("exported SM_AssaultShip (%d faces)" % len(me.polygons), info)
