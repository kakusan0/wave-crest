"""Fine detail layer for the cruise ship (Phase 15): placed by ray casting onto the existing hull in CruiseShip.blend.

  blender -b SourceArt/CruiseShip.blend --python build_ship_detail.py -- [preview]

Output: SourceArt/SM_CruiseShip_Detail.fbx (+ SourceArt/CruiseShip_Detail.blend, Previews/ship_detail_*.png).
Same frame as SM_CruiseShip (origin at the waterline amidships, bow +x). In Unreal it is attached to ShipBody at run
time as a separate mesh with no collision, so the walkable collision of the ship is unchanged.
Material slots reuse the ship's: Hull_White, Glass, Metal, Deck_Wood, Hull_Red, Lifeboat.
"""
import bpy, bmesh, math, os, sys, random
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = "C:/UnrealProjects/MyProject/SourceArt"
PREV = ROOT + "/Previews"
DECK = 3.0                     # deck pitch (m)
BANDS = [15.1 + DECK * i for i in range(10)]   # bottoms of the superstructure glass bands (z0); each is 1.9 m high
BAND_H = 1.9
LIFEBOAT_X = (-42.0, 66.0)     # promenade with lifeboats: no balconies on the two lowest bands here
CABIN_W = 4.0                  # balcony width
BALC_D = 1.5                   # balcony depth
rng = random.Random(15)


# ------------------------------------------------------------------ scene ray caster with material names
dg = bpy.context.evaluated_depsgraph_get()
def build_tree(names):
    bm = bmesh.new()
    mats = []
    for n in names:
        o = bpy.data.objects.get(n)
        if not o:
            continue
        me = o.evaluated_get(dg).to_mesh()
        tmp = bmesh.new()
        tmp.from_mesh(me)
        tmp.transform(o.matrix_world)
        base = len(mats)
        mats += [m.name if m else "-" for m in o.data.materials] or ["-"]
        for f in tmp.faces:
            f.material_index += base
        tmp.to_mesh(me)
        bm.from_mesh(me)
        tmp.free()
        o.evaluated_get(dg).to_mesh_clear()
    bm.faces.ensure_lookup_table()
    return BVHTree.FromBMesh(bm), bm, mats

TREE, TBM, TMATS = build_tree(["Hull", "Superstructure", "Bridge", "Funnel_Crest", "Railings", "Pool", "Lifeboats", "Mast", "BowDetails"])

def cast(o, d, dist=200.0):
    """-> (point, normal, material name) or None"""
    p, n, i, _ = TREE.ray_cast(Vector(o), Vector(d).normalized(), dist)
    if p is None:
        return None
    return p, n, TMATS[TBM.faces[i].material_index]


# ------------------------------------------------------------------ geometry accumulator
class Part:
    def __init__(self, name):
        self.name, self.bm, self.mats = name, bmesh.new(), []

    def mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag(self, verts, m, smooth=False):
        i = self.mi(m)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = i
            f.smooth = smooth and len(f.verts) <= 4

    def box(self, c, s, m, rz=0.0):
        M = Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ Matrix.Diagonal((*s, 1))
        self._tag(bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)["verts"], m)

    def boxm(self, M, m):
        self._tag(bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)["verts"], m)

    def cyl(self, c, r, h, m, seg=10, r2=None, axis="Z"):
        A = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(math.pi / 2, 4, "X")}[axis]
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h,
                                    matrix=Matrix.Translation(Vector(c)) @ A)
        self._tag(res["verts"], m, smooth=True)

    def seg(self, a, b, r, m, seg=6):
        """cylinder between two points"""
        a, b = Vector(a), Vector(b)
        d = b - a
        L = d.length
        if L < 1e-4:
            return
        q = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        res = bmesh.ops.create_cone(self.bm, cap_ends=False, segments=seg, radius1=r, radius2=r, depth=L,
                                    matrix=Matrix.Translation((a + b) / 2) @ q)
        self._tag(res["verts"], m, smooth=True)

    def ball(self, c, r, m, sub=2):
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=sub, radius=r, matrix=Matrix.Translation(Vector(c)))
        self._tag(res["verts"], m, smooth=True)

    def build(self):
        bm = self.bm
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv = bm.loops.layers.uv.new("UVMap")
        for f in bm.faces:
            ax = max(range(3), key=lambda k: abs(f.normal[k]))
            for lp in f.loops:
                co = lp.vert.co
                lp[uv].uv = (co.x, co.y) if ax == 2 else ((co.y, co.z) if ax == 0 else (co.x, co.z))
        me = bpy.data.meshes.new(self.name)
        bm.to_mesh(me)
        bm.free()
        for m in self.mats:
            me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
        ob = bpy.data.objects.new(self.name, me)
        return ob


P = Part("SM_CruiseShip_Detail")
stats = {}
def count(k):
    stats[k] = stats.get(k, 0) + 1


# ------------------------------------------------------------------ 1. balconies on every cabin band
def side_y(x, z, s):
    """outer surface of the superstructure side at (x, z) on side s (+1 = Blender +y). -> (y, normal, mat)"""
    h = cast((x, s * 40.0, z), (0, -s, 0), 60)
    if not h:
        return None
    return h[0].y, h[1], h[2]

def balconies():
    for z0 in BANDS:
        zm = z0 + BAND_H * 0.5
        for s in (1, -1):
            x = -126.0
            while x < 110.0:
                xa, xb = x, x + CABIN_W
                x = xb
                if z0 < 21.0 and LIFEBOAT_X[0] < (xa + xb) / 2 < LIFEBOAT_X[1]:
                    continue
                pts = [side_y(xx, zm, s) for xx in (xa + 0.05, (xa + xb) / 2, xb - 0.05)]
                if any(p is None or p[2] != "Glass" or abs(p[1].y) < 0.85 for p in pts):
                    continue
                ys = [p[0] for p in pts]
                if max(ys) - min(ys) > 0.5:
                    continue
                # the floor of the next deck must also be the ship's side (not open air) and the space outside free
                if side_y((xa + xb) / 2, z0 + 2.4, s) is None:
                    continue
                y0 = sum(ys) / 3.0
                if cast((xa + xb) / 2, ) if False else None:
                    pass
                out = s
                yo = y0 + out * BALC_D
                # free space outside (lifeboats, davits, other blocks)
                if cast(((xa + xb) / 2, yo + out * 0.3, zm), (0, -out, 0), BALC_D + 0.25) and \
                   cast(((xa + xb) / 2, yo + out * 0.3, zm), (0, -out, 0), BALC_D + 0.25)[0].y * out > (y0 + 0.2) * out:
                    continue
                cx, w = (xa + xb) / 2, xb - xa
                # floor slab (white soffit underneath), teak decking on top
                P.box((cx, y0 + out * BALC_D / 2, z0 - 0.14), (w, BALC_D, 0.24), "Hull_White")
                P.box((cx, y0 + out * BALC_D / 2, z0 - 0.005), (w - 0.1, BALC_D - 0.1, 0.03), "Deck_Wood")
                # partition wall at the aft end of each balcony (the next one closes the other side)
                for px in (xa, xb):
                    P.box((px, y0 + out * BALC_D / 2, z0 + 1.32), (0.12, BALC_D, 2.9), "Hull_White")
                # glass balustrade with a handrail and a bottom rail
                P.box((cx, yo - out * 0.03, z0 + 0.6), (w - 0.14, 0.03, 1.0), "Glass")
                P.box((cx, yo - out * 0.03, z0 + 1.12), (w - 0.1, 0.1, 0.06), "Metal")
                P.box((cx, yo - out * 0.03, z0 + 0.08), (w - 0.1, 0.06, 0.06), "Metal")
                # sliding doors: frames on the glass band
                for k in range(5):
                    fx = xa + 0.15 + k * (w - 0.3) / 4
                    P.box((fx, y0 + out * 0.03, zm), (0.07, 0.06, BAND_H), "Metal")
                P.box((cx, y0 + out * 0.03, z0 + BAND_H - 0.04), (w, 0.06, 0.08), "Metal")
                # two chairs and a small table on some balconies
                if rng.random() < 0.8:
                    for cxx in (cx - 0.7, cx + 0.7):
                        P.box((cxx, y0 + out * 0.75, z0 + 0.22), (0.5, 0.5, 0.06), "Hull_White")
                        P.box((cxx, y0 + out * 0.97, z0 + 0.45), (0.5, 0.05, 0.5), "Hull_White")
                        for lx in (-0.2, 0.2):
                            P.box((cxx + lx, y0 + out * 0.75, z0 + 0.1), (0.04, 0.45, 0.2), "Metal")
                    P.cyl((cx, y0 + out * 0.8, z0 + 0.25), 0.25, 0.04, "Glass", seg=12)
                    P.cyl((cx, y0 + out * 0.8, z0 + 0.12), 0.03, 0.24, "Metal", seg=6)
                count("balcony")


# ------------------------------------------------------------------ 2. hull window bands: piers between windows
def hull_windows():
    for z0, z1 in ((5.6, 6.6), (9.4, 10.4)):
        for s in (1, -1):
            x = -140.0
            while x < 128.0:
                h = side_y(x, (z0 + z1) / 2, s)
                x += 1.6
                if not h or h[2] != "Glass" or abs(h[1].y) < 0.7:
                    continue
                y, n = h[0], h[1]
                rz = math.degrees(math.atan2(n.y, n.x)) - 90 * s
                P.box((x - 1.6 + 0.8, y + s * 0.02, (z0 + z1) / 2), (0.45, 0.06, z1 - z0 + 0.02), "Hull_White", rz=0)
                # window frame line (thin dark sill)
                P.box((x - 1.6 + 0.8 + 0.8, y + s * 0.025, z0 + 0.02), (1.1, 0.05, 0.04), "Metal")
                count("hull_window")


# ------------------------------------------------------------------ 3. railings: posts and handrails on every glass panel
def railings():
    o = bpy.data.objects["Railings"]
    me = o.data
    for poly in me.polygons:
        vs = [o.matrix_world @ me.vertices[i].co for i in poly.vertices]
        if len(vs) < 4:
            continue
        top = sorted(vs, key=lambda v: v.z)[-2:]
        bot = sorted(vs, key=lambda v: v.z)[:2]
        a, b = top
        if (b - a).length < 0.5:
            continue
        P.seg(a + Vector((0, 0, 0.04)), b + Vector((0, 0, 0.04)), 0.04, "Metal", seg=6)
        L = (b - a).length
        n = max(1, int(L / 1.5))
        zb = min(v.z for v in bot)
        for k in range(n + 1):
            p = a.lerp(b, k / n)
            P.box((p.x, p.y, (zb + p.z) / 2), (0.05, 0.05, p.z - zb + 0.04), "Metal")
        count("railing_panel")


# ------------------------------------------------------------------ 4. sunloungers on the open decks
def loungers():
    placed = []
    for xi in range(-125, 108, 2):
        for yi in range(-15, 16, 2):
            x, y = xi + 0.5, float(yi)
            h = cast((x, y, 90.0), (0, 0, -1), 100)
            if not h or h[2] != "Deck_Wood" or h[1].z < 0.95 or h[0].z < 24.0:
                continue
            z = h[0].z
            ok = True
            for dx, dy in ((-1.1, -0.5), (1.1, 0.5), (1.1, -0.5), (-1.1, 0.5)):
                g = cast((x + dx, y + dy, z + 3.0), (0, 0, -1), 3.4)
                if not g or abs(g[0].z - z) > 0.05 or g[2] != "Deck_Wood":
                    ok = False
                    break
            # walls, railings or other things right next to it
            for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0)):
                if cast((x, y, z + 0.6), d, 1.6):
                    ok = False
            if not ok or any((x - a) ** 2 + (y - b) ** 2 < 2.0 ** 2 for a, b in placed):
                continue
            placed.append((x, y))
            rz = 0 if (xi // 2) % 2 else 180
            P.box((x, y, z + 0.32), (1.9, 0.62, 0.06), "Hull_White", rz=rz)
            P.box((x, y, z + 0.37), (1.8, 0.56, 0.05), "Lifeboat" if rng.random() < 0.5 else "Deck_Wood", rz=rz)
            M = Matrix.Translation((x + (0.75 if rz == 0 else -0.75), y, z + 0.55)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ \
                Matrix.Rotation(math.radians(-35), 4, "Y") @ Matrix.Diagonal((0.55, 0.6, 0.05, 1))
            P.boxm(M, "Hull_White")
            for lx in (-0.8, 0.8):
                for ly in (-0.25, 0.25):
                    c = Matrix.Rotation(math.radians(rz), 4, "Z") @ Vector((lx, ly, 0))
                    P.box((x + c.x, y + c.y, z + 0.15), (0.04, 0.04, 0.3), "Metal")
            if rng.random() < 0.06:
                ux, uy = x, y + 1.0
                P.cyl((ux, uy, z + 1.2), 0.025, 2.4, "Metal", seg=6)
                P.cyl((ux, uy, z + 2.35), 1.0, 0.3, "Hull_Red", seg=12, r2=0.05)
            count("lounger")


# ------------------------------------------------------------------ 5. bridge roof: radomes, antennas, lights; bridge window mullions
def bridge_roof():
    roof = cast((86.0, 0.0, 80.0), (0, 0, -1), 60)
    zr = roof[0].z if roof else 45.6
    for x, y in ((83.0, 7.0), (83.0, -7.0)):
        P.cyl((x, y, zr + 0.6), 0.35, 1.2, "Metal", seg=10)
        P.ball((x, y, zr + 1.9), 1.0, "Hull_White")
        count("radome")
    P.cyl((90.0, 0.0, zr + 0.5), 0.4, 1.0, "Hull_White", seg=12)
    P.ball((90.0, 0.0, zr + 1.4), 0.7, "Hull_White")
    for x, y, h in ((81.0, 3.0, 6.0), (81.0, -3.0, 5.0), (87.0, 10.0, 4.0), (87.0, -10.0, 4.0), (79.0, 0.0, 9.0)):
        P.cyl((x, y, zr + h / 2), 0.04, h, "Metal", seg=6)
        count("antenna")
    for y, m in ((19.6, "Lifeboat"), (-19.6, "Hull_Red")):
        P.box((86.0, y, 44.6), (0.4, 0.3, 0.4), m)
    # mullions on the bridge front glass
    zs = [z / 10 for z in range(400, 470)]
    glass = [z for z in zs if (lambda h: h and h[2] == "Glass")(cast((130.0, 0.0, z), (-1, 0, 0), 60))]
    if glass:
        g0, g1 = min(glass), max(glass)
        y = -19.0
        while y <= 19.0:
            h = cast((130.0, y, (g0 + g1) / 2), (-1, 0, 0), 60)
            if h and h[2] == "Glass":
                P.box((h[0].x + 0.04, y, (g0 + g1) / 2), (0.12, 0.1, g1 - g0 + 0.1), "Metal")
                count("mullion")
            y += 1.25


# ------------------------------------------------------------------ 6. funnel: exhaust pipes and a top grille
def funnel():
    for x in (-46.0, -43.5, -41.0):
        h = cast((x, 0.0, 120.0), (0, 0, -1), 100)
        if not h:
            continue
        z = h[0].z
        for y in (-0.7, 0.7):
            P.cyl((x, y, z + 1.2), 0.45, 3.0, "Metal", seg=12)
            P.cyl((x, y, z + 2.75), 0.5, 0.15, "Hull_Red", seg=12)
        count("exhaust")


# ------------------------------------------------------------------ 7. hull: mooring openings and anchors near the bow and stern
def hull_fittings():
    for x in (118.0, 112.0, -128.0, -134.0):
        for s in (1, -1):
            h = side_y(x, 12.6, s)
            if not h:
                continue
            P.box((x, h[0] + s * 0.03, 12.6), (1.6, 0.08, 0.9), "Metal")
            P.box((x, h[0] + s * 0.05, 12.6), (1.3, 0.04, 0.6), "Glass")
            count("chock")
    for s in (1, -1):
        h = side_y(122.0, 9.0, s)
        if not h:
            continue
        y = h[0] + s * 0.3
        P.cyl((122.0, y, 9.6), 0.12, 2.4, "Metal", seg=8)                       # anchor shank
        P.box((122.0, y, 8.4), (1.6, 0.25, 0.25), "Metal")                       # crown
        for dx in (-0.7, 0.7):
            P.box((122.0 + dx, y, 8.8), (0.25, 0.22, 0.8), "Metal")              # flukes
        P.cyl((122.0, h[0] + s * 0.1, 10.9), 0.6, 0.25, "Metal", seg=16, axis="Y")   # hawse rim
        count("anchor")


balconies()
hull_windows()
railings()
loungers()
bridge_roof()
funnel()
hull_fittings()
ob = P.build()
col = bpy.data.collections.get("ShipDetail") or bpy.data.collections.new("ShipDetail")
if col.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(col)
col.objects.link(ob)
print("detail stats", stats, "faces", len(ob.data.polygons))

bpy.ops.object.select_all(action="DESELECT")
ob.select_set(True)
bpy.context.view_layer.objects.active = ob
bpy.ops.export_scene.fbx(filepath=ROOT + "/SM_CruiseShip_Detail.fbx", use_selection=True, apply_unit_scale=True,
                         apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="-Z", axis_up="Y",
                         object_types={"MESH"}, use_mesh_modifiers=True, mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)

if "preview" in sys.argv:
    sc = bpy.context.scene
    show = {"CruiseShip", "ShipDetail"}
    for o in bpy.data.objects:
        o.hide_render = not any(c.name in show for c in o.users_collection)
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 24
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = 1600, 900
    cam = bpy.data.objects.new("DCam", bpy.data.cameras.new("DCam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    sd = bpy.data.lights.new("DSun", "SUN"); sd.energy = 4
    sun = bpy.data.objects.new("DSun", sd); sun.rotation_euler = (math.radians(50), 0, math.radians(-40)); sc.collection.objects.link(sun)
    for name, loc, rot, lens in (("a", (180, -170, 60), (72, 0, 45), 28), ("b", (10, -45, 30), (80, 0, 15), 28),
                                 ("c", (-60, -20, 62), (55, 0, -30), 24), ("d", (105, -35, 52), (70, 0, 40), 30)):
        cam.location = loc
        cam.rotation_euler = [math.radians(a) for a in rot]
        cam.data.lens = lens
        sc.render.filepath = PREV + "/ship_detail_" + name + ".png"
        bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=ROOT + "/CruiseShip_Detail.blend", copy=True)
