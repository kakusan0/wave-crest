"""Phase 22a: shared helpers for the F-35B builders (f35b_body / f35b_stovl / f35b_cockpit / f35b_stores).

The user's decision 2026-12-13: the real aircraft's name and shape; NO maker logo, unit badge or national marking.
Published dimensions: length 15.6 m, span 10.7 m, height 4.36 m (RAF / BAE). Frame (Blender, metres): +x = nose,
+y = left wing, +z = up; origin on the fuselage axis near the centre of gravity, the wheels touch z = -1.85.
Every moving part is its own FBX with its pivot at its origin; each builder writes its pivots to
Content/CruiseShip/Jet/Data/F35B_parts_<unit>.json (Unreal cm, Unreal frame: x fwd, y RIGHT, z up). AJetShowcaseActor reads them all.

UV: the airframe uses one 4K atlas (build_jet_textures.py draws the same layout):
  u = (7.8 - x) / 16                          (nose at the left of the image)
  top view    (faces looking up)    v = 0.00 .. 0.40  by y in [-5.5, 5.5]
  bottom view (faces looking down)  v = 0.40 .. 0.80  by y
  side view   (the rest)            v = 0.80 .. 1.00  by z in [-2.0, 2.6]
Cockpit, stores and the drone use box mapping, 1 UV = 0.5 m (tileable textures).

Material slots: only the names in SLOTS (the UE import gives each slot the instance MI_<slot> with "Jet_" -> "F35B_",
see phase22/p22_slots.py). A new slot needs a new MI in phase22/p22_materials.py.
"""
import bpy, bmesh, math, os, json
from mathutils import Vector, Matrix

OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Jet"))
os.makedirs(OUT, exist_ok=True)
# the pivots / motions the game reads at run time (staged with the game: DefaultGame.ini DirectoriesToAlwaysStageAsUFS)
DATA = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "CruiseShip", "Jet", "Data"))
os.makedirs(DATA, exist_ok=True)

MATS = {}


def mat(name, rgb, rough=0.5, metal=0.0):
    if name not in MATS:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        b = m.node_tree.nodes.get("Principled BSDF")
        b.inputs["Base Color"].default_value = (*rgb, 1.0)
        b.inputs["Roughness"].default_value = rough
        b.inputs["Metallic"].default_value = metal
        MATS[name] = m
    return MATS[name]


SKIN = "Jet_Skin"
DARK = "Jet_Dark"
GLASS = "Jet_Glass"
NOZZLE = "Jet_Nozzle"
TIRE = "Jet_Tire"
# every slot a builder may use (name, preview colour, roughness, metallic)
SLOTS = [(SKIN, (0.32, 0.34, 0.36), 0.6, 0.1), (DARK, (0.04, 0.04, 0.045), 0.5, 0.2), (GLASS, (0.5, 0.45, 0.25), 0.05, 0.3),
         (NOZZLE, (0.2, 0.17, 0.15), 0.45, 0.8), (TIRE, (0.03, 0.03, 0.03), 0.85, 0.0),
         ("Jet_Tape", (0.30, 0.32, 0.34), 0.5, 0.15),          # RAM tape / caulk seams (a little glossier)
         ("Jet_NozzleLiner", (0.35, 0.3, 0.26), 0.6, 0.2),    # the ceramic liner inside the nozzle (glows hot)
         ("Jet_Intake", (0.6, 0.6, 0.58), 0.5, 0.0),          # the light-grey duct deep inside the intakes / fan bay
         ("Cockpit_Plastic", (0.025, 0.025, 0.028), 0.7, 0.0), ("Cockpit_Seat", (0.09, 0.09, 0.08), 0.85, 0.0),
         ("Cockpit_Metal", (0.12, 0.12, 0.13), 0.45, 0.6), ("Cockpit_Screen", (0.005, 0.006, 0.008), 0.08, 0.0),
         ("Cockpit_Handle", (0.75, 0.6, 0.05), 0.5, 0.0),
         ("Cockpit_PcdBezel", (0.02, 0.02, 0.022), 0.55, 0.3),  # the panoramic display's frame
         ("Cockpit_PcdGlass", (0.004, 0.005, 0.007), 0.05, 0.0),  # its touch glass (the picture is drawn on it)
         ("Cockpit_Harness", (0.12, 0.13, 0.1), 0.85, 0.0),     # seat straps
         ("Cockpit_Warning", (0.8, 0.65, 0.05), 0.55, 0.0),     # yellow / black warning stripes
         ("Cockpit_Rubber", (0.02, 0.02, 0.02), 0.9, 0.0),      # grips, seals
         ("Wpn_Body", (0.55, 0.56, 0.56), 0.55, 0.1),
         ("Wpn_Dark", (0.08, 0.08, 0.08), 0.6, 0.2), ("Wpn_Band", (0.7, 0.55, 0.1), 0.6, 0.0),
         ("Drone_Orange", (0.9, 0.3, 0.03), 0.5, 0.0), ("Drone_White", (0.85, 0.85, 0.83), 0.5, 0.0)]
for n, c, r, mtl in SLOTS:
    mat(n, c, r, mtl)


class Part:
    """one exported mesh, built in aircraft coordinates and moved so that pivot is at its origin"""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.slots = []
        self.uvl = self.bm.loops.layers.uv.new("UVMap")

    def slot(self, m):
        if m not in self.slots:
            self.slots.append(m)
        return self.slots.index(m)

    def face(self, pts, m, flip=False):
        vs = [self.bm.verts.new(p) for p in pts]
        if flip:
            vs.reverse()
        try:
            f = self.bm.faces.new(vs)
            f.material_index = self.slot(m)
            return f
        except ValueError:
            return None

    def box(self, c, s, m, inward=False, rot=None):
        cx, cy, cz = c
        hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
        P = [(-hx, -hy, -hz), (hx, -hy, -hz), (hx, hy, -hz), (-hx, hy, -hz), (-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz)]
        R = rot if rot is not None else Matrix.Identity(3)
        P = [tuple(Vector((cx, cy, cz)) + R @ Vector(p)) for p in P]
        for f in [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (0, 4, 7, 3), (1, 2, 6, 5)]:
            self.face([P[i] for i in f], m, flip=inward)

    def cyl(self, a, b, r1, r2, seg, m, caps=True, inward=False):
        """cylinder / cone from point a to point b"""
        a, b = Vector(a), Vector(b)
        axis = (b - a).normalized()
        up = Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((1, 0, 0))
        u = axis.cross(up).normalized()
        w = axis.cross(u)
        ra, rb = [], []
        for i in range(seg):
            t = 2 * math.pi * i / seg
            d = u * math.cos(t) + w * math.sin(t)
            ra.append(a + d * r1)
            rb.append(b + d * r2)
        for i in range(seg):
            j = (i + 1) % seg
            self.face([ra[i], ra[j], rb[j], rb[i]], m, flip=not inward)
        if caps:
            self.face(list(reversed(ra)), m, flip=not inward)
            self.face(rb, m, flip=not inward)

    def finish(self, pivot=(0, 0, 0), uv="atlas", uvscale=0.5, sharp_deg=38.0, rot_back=None, recalc=True):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        if recalc:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.normal_update()
        for f in bm.faces:
            n = f.normal
            for l in f.loops:
                p = l.vert.co
                if uv == "atlas":
                    u = (7.8 - p.x) / 16.0
                    if abs(n.z) > 0.55 and n.z > 0:
                        v = (p.y + 5.5) / 11.0 * 0.40
                    elif abs(n.z) > 0.55:
                        v = 0.40 + (p.y + 5.5) / 11.0 * 0.40
                    else:
                        v = 0.80 + (2.6 - p.z) / 4.6 * 0.20
                else:
                    ax = max(range(3), key=lambda k: abs(n[k]))
                    a, b = [(1, 2), (0, 2), (0, 1)][ax]
                    u, v = p[a] / (2 * uvscale) * 1.0, 1.0 - p[b] / (2 * uvscale)
                l[self.uvl].uv = (u, 1.0 - v)
        for e in bm.edges:
            if len(e.link_faces) == 2 and math.degrees(e.calc_face_angle(0)) > sharp_deg:
                e.smooth = False
        for f in bm.faces:
            f.smooth = True
        bmesh.ops.translate(bm, verts=bm.verts, vec=-Vector(pivot))
        if rot_back is not None:
            bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=rot_back)
        me = bpy.data.meshes.new(self.name)
        bm.to_mesh(me)
        bm.free()
        for m in self.slots:
            me.materials.append(MATS[m])
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.collection.objects.link(ob)
        bpy.ops.object.select_all(action="DESELECT")
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, self.name + ".fbx"), use_selection=True, axis_forward="-Z",
                                 axis_up="Y", apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="EDGE")
        print("exported %s (%d faces)" % (self.name, len(me.polygons)))
        return ob


PIVOTS = {}


def pivot(name, p):
    PIVOTS[name] = [round(p[0] * 100, 1), round(-p[1] * 100, 1), round(p[2] * 100, 1)]
    return p


MOTION = {}
STATIC = []


def static_part(name):
    """a part fixed to the airframe with its origin at the aircraft's origin (no pivot of its own)"""
    if name not in STATIC:
        STATIC.append(name)


def motion(name, rot, group, parent=None):
    """How a part moves, for UJetStovlRigComponent: its relative rotation (Unreal degrees [pitch, yaw, roll]) when the
    group is fully deployed (STOVL_Blend / gear / bay / canopy = 1). Pitch + raises the part's +x end, roll + lowers its
    +y (right) side. "parent": the part it rides on (its pivot then is relative to the parent's, key <name>_on<parent>)."""
    MOTION[name] = {"rot": [float(r) for r in rot], "group": group}
    if parent:
        MOTION[name]["parent"] = parent


def lerp_tab(xs, vs, x):
    if x >= xs[0]:
        return vs[0]
    for i in range(len(xs) - 1):
        if xs[i] >= x >= xs[i + 1]:
            t = (xs[i] - x) / (xs[i] - xs[i + 1])
            t = t * t * (3 - 2 * t) * 0.5 + t * 0.5   # soften the corners
            return vs[i] + (vs[i + 1] - vs[i]) * t
    return vs[-1]


# ---------------------------------------------------------------- fuselage cross-sections (nose -> tail)
# The section at x: a top curve from the chine (y = +-w, z = zc) up to (0, ht) and a bottom curve from the chine down
# to (0, hb). With the angle t around the section (c = cos t, s = sin t):
#   top     y = w |c|^(2/a)          z = zc + (ht - zc) |s|^(2/b)
#   bottom  y = 0.985 w |c|^(2/a')   z = zc - (zc - hb) |s|^(2/b')
# a: how flat the top (bottom) is; b = a gives a smooth side, b = 1 a sharp corner (the chine) at y = +-w.
# B model features: the lift fan hump (x -1.1 .. 0.8: the spine behind the canopy high and flat), the short weapon bay
# bulges (x -0.4 .. -2.8: the bottom a little lower and flatter), the chine from the nose running into the wing's
# leading edge (sharp ahead of the wing, softer aft of it).
XS = [7.65, 7.3, 6.8, 6.0, 5.2, 4.4, 3.6, 2.8, 2.3, 1.6, 0.8, 0.0, -1.0, -2.0, -3.0, -4.0, -5.0, -5.8, -6.5, -7.0]
WS = [0.03, 0.35, 0.75, 1.15, 1.40, 1.55, 1.65, 2.45, 3.25, 3.65, 3.85, 3.95, 3.90, 3.70, 3.40, 3.00, 2.50, 2.00, 1.55, 1.30]
HT = [-0.12, 0.05, 0.22, 0.40, 0.52, 0.60, 0.62, 0.62, 0.66, 0.80, 0.97, 1.02, 1.01, 0.90, 0.82, 0.75, 0.66, 0.58, 0.55, 0.55]
HB = [-0.18, -0.32, -0.45, -0.58, -0.66, -0.72, -0.76, -0.80, -0.86, -0.92, -0.95, -0.97, -1.00, -1.00, -0.94, -0.86, -0.78, -0.70, -0.62, -0.58]
ZC = [-0.15, -0.16, -0.16, -0.15, -0.12, -0.10, -0.08, -0.09, -0.10, -0.10, -0.10, -0.10, -0.10, -0.10, -0.10, -0.09, -0.07, -0.05, -0.02, 0.0]
# flatness a of the top (2.4 round .. 3.4 flat: the hump) and of the bottom (3.6 .. 4.4: the bay bulges)
TA = [2.4, 2.4, 2.4, 2.4, 2.4, 2.4, 2.4, 2.4, 2.5, 2.8, 3.3, 3.4, 3.3, 2.8, 2.5, 2.4, 2.4, 2.4, 2.4, 2.4]
BA = [3.6, 3.6, 3.6, 3.6, 3.6, 3.6, 3.6, 3.6, 3.6, 3.6, 3.8, 4.2, 4.4, 4.4, 4.0, 3.6, 3.6, 3.6, 3.6, 3.6]
# chine sharpness k (1 = a corner, 0 = smooth) above and below the chine
CKT = [1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.85, 0.6, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5]
CKB = [1.0, 1.0, 1.0, 1.0, 1.0, 0.9, 0.7, 0.45, 0.4, 0.4, 0.35, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3, 0.3]
PT, PB = 2.4, 3.6   # the older single exponents (top, bottom), kept for readers


def sect(x):
    return (lerp_tab(XS, WS, x) / 2, lerp_tab(XS, HT, x), lerp_tab(XS, HB, x), lerp_tab(XS, ZC, x))


def sect_exp(x):
    """(top a, top b, bottom a, bottom b): the exponents of the section at x"""
    at, ab = lerp_tab(XS, TA, x), lerp_tab(XS, BA, x)
    kt, kb = lerp_tab(XS, CKT, x), lerp_tab(XS, CKB, x)
    return at, at + (1.0 - at) * kt, ab, ab + (1.0 - ab) * kb


def top_z(x, y):
    w, ht, hb, zc = sect(x)
    at, bt, ab, bb = sect_exp(x)
    q = min(abs(y) / w, 0.999)
    return zc + (ht - zc) * (1 - q ** at) ** (1 / bt)


def bot_z(x, y):
    w, ht, hb, zc = sect(x)
    at, bt, ab, bb = sect_exp(x)
    q = min(abs(y) / (w * 0.985), 0.999)
    return zc - (zc - hb) * (1 - q ** ab) ** (1 / bb)


def ring(x, n=48, ts=None):
    """the section at x as points. ts: the angles t (0 = the +y chine, pi/2 = the top, pi = the -y chine, 3pi/2 = the
    keel); by default n even steps"""
    w, ht, hb, zc = sect(x)
    at, bt, ab, bb = sect_exp(x)
    if ts is None:
        ts = [2 * math.pi * i / n for i in range(n)]
    pts = []
    for t in ts:
        c, s = math.cos(t), math.sin(t)
        if abs(s) < 1e-9:
            s = 0.0
        if abs(c) < 1e-9:
            c = 0.0
        if s >= 0:
            y = w * math.copysign(abs(c) ** (2 / at), c)
            z = zc + (ht - zc) * abs(s) ** (2 / bt)
        else:
            y = w * 0.985 * math.copysign(abs(c) ** (2 / ab), c)
            z = zc - (zc - hb) * abs(s) ** (2 / bb)
        pts.append(Vector((x, y, z)))
    return pts


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MATS.clear()
    PIVOTS.clear()
    MOTION.clear()
    STATIC.clear()
    for n, c, r, mtl in SLOTS:
        mat(n, c, r, mtl)


def write_pivots(unit):
    """{"<part>": [x, y, z] pivot (Unreal cm), ..., "Static": ["<part>", ...], "Motion": {"<part>": {"rot": [p, y, r], "group": "...", "parent": "..."}}}
    groups: FanDoor, FanLow, Nozzle, RollPost, AuxInlet (STOVL_Blend), Gear (1 = retracted), Bay, Canopy"""
    data = dict(PIVOTS)
    if STATIC:
        data["Static"] = list(STATIC)
    if MOTION:
        data["Motion"] = dict(MOTION)
    path = os.path.join(DATA, "F35B_parts_%s.json" % unit)
    with open(path, "w") as f:
        json.dump(data, f, indent=1)
    print("PIVOTS", unit, json.dumps(data))
    PIVOTS.clear()
    MOTION.clear()
    STATIC.clear()
