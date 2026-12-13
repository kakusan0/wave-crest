"""Phase 22a unit 'cockpit': the canopy, the cockpit tub, the panoramic display (bezel and glass apart), the ejection seat,
the side-stick and the throttle. Writes their FBX and F35B_parts_cockpit.json (also the pilot's eye and the screen centre).

Parts (SourceArt/Jet/SM_F35B_<name>.fbx; Prompts/Phase22/cockpit.md has the layout and how to rebuild them by hand):
  Canopy    pivot "Canopy" (the front hinge), Motion group Canopy: two skins 18 mm apart (glass), sill frame, bow, aft fairing
  Cockpit   static: tub, floor, side walls and consoles with switch panels, instrument-panel body, glare shield, ISD,
            gear handle, rear bulkhead, the deck patches that close the body's cockpit opening
  PedalL/R  separate meshes hinged below the panel
  PcdBezel  static: the frame of the 20 x 8 in panoramic display, its keys and knobs, the housing
  PcdGlass  pivot "PcdGlass" (= "Screen", the centre of the glass face): the touch glass, UV 0..1 over the picture area
  Seat      static: US16E-like ejection seat (no maker marks or text)
  Stick     pivot "Stick" (its root on the right console)
  Throttle  pivot "Throttle" (its carriage in the left console slot)
Frame: Blender metres, +x nose, +y LEFT, +z up (f35b_common.py). The pilot sits on the centre line.
Every piece is a closed shell (recalc_face_normals then points the faces outwards).
"""
import math, os
from mathutils import Vector, Matrix
import bmesh, bpy
from f35b_common import *

PL, ST, MT, SC = "Cockpit_Plastic", "Cockpit_Seat", "Cockpit_Metal", "Cockpit_Screen"
HD, WR, RB, HR = "Cockpit_Handle", "Cockpit_Warning", "Cockpit_Rubber", "Cockpit_Harness"
BZ, PG = "Cockpit_PcdBezel", "Cockpit_PcdGlass"

# ---------------------------------------------------------------- layout (metres)
EYE = Vector((1.50, 0.0, 0.95))            # the pilot's design eye
SRP = Vector((1.608, 0.0, 0.165))           # seat reference point: the back line meets the pan line
RB_ = Matrix.Rotation(math.radians(-18), 3, "Y")   # seat back frame: local z up the back (reclined 18 deg), local x its forward normal
RP_ = Matrix.Rotation(math.radians(-6), 3, "Y")    # seat pan frame: local x forward, the front of the pan 6 deg up
PCD_TILT = math.radians(19.5)               # the display leans back so that its normal points at the eye
PCD_C = Vector((2.34, 0.0, 0.655))          # centre of the glass face
PCD_W, PCD_H = 0.508, 0.203                 # 20 x 8 in
PCD_N = Vector((-math.cos(PCD_TILT), 0, math.sin(PCD_TILT)))   # towards the pilot
PCD_U = Vector((math.sin(PCD_TILT), 0, math.cos(PCD_TILT)))    # up along the glass
PCD_Y = Vector((0, 1, 0))                                       # across (to the pilot's left)
FLOOR_Z = -0.25
CONSOLE_Z = 0.42
WALL_Y = 0.48
LIP_X, LIP_Z = 2.40, 0.81                   # glare shield lip: the over-nose view from the eye is ~9 deg down
STICK_BASE = Vector((2.07, -0.40, CONSOLE_Z))
THROTTLE_BASE = Vector((1.99, 0.40, CONSOLE_Z))

# the canopy plan (also decides the deck patches): x stations, half width, height above its rim
CX = [3.95, 3.6, 3.1, 2.5, 1.9, 1.4, 1.1, 0.85]
CW = [0.06, 0.40, 0.55, 0.585, 0.585, 0.56, 0.48, 0.32]
CH = [0.04, 0.34, 0.52, 0.60, 0.61, 0.58, 0.50, 0.30]
GLASS_T = 0.018            # transparency thickness (outer skin -> inner skin)
BOW_X = 2.00               # the bow frame between the front and the main transparency
AFT_X = 1.08               # aft of this the canopy is an opaque fairing


def can_sec(x):
    w, h = lerp_tab(CX, CW, x), lerp_tab(CX, CH, x)
    return w, h, top_z(x, w) - 0.02


def V(*a):
    return Vector(a)


def lin(a, b, n):
    return [a + (b - a) * i / (n - 1) for i in range(n)]


# ---------------------------------------------------------------- geometry helpers (closed shells, quads where possible)
def put(P, bm, m, R=None, off=None):
    R = R if R is not None else Matrix.Identity(3)
    off = off if off is not None else Vector()
    for f in bm.faces:
        P.face([off + R @ v.co for v in f.verts], m)
    bm.free()


def rbox(P, c, s, m, r=0.01, seg=2, rot=None):
    """box of size s centred at c, its edges rounded with radius r (bmesh bevel), rotated by rot"""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * s[0], v.co.y * s[1], v.co.z * s[2]))
    r = min(r, 0.45 * min(s))
    if r > 2e-4 and seg > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=r, offset_type="OFFSET", segments=seg, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
    put(P, bm, m, rot, Vector(c))


def catmull(pts, k=4):
    """a smooth polyline through pts (k steps per span)"""
    pts = [Vector(p) for p in pts]
    if len(pts) < 3:
        return pts
    out = []
    for i in range(len(pts) - 1):
        p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
        for j in range(k):
            t = j / k
            t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    out.append(pts[-1])
    return out


def sweep(P, path, prof, mats, ups=None, caps=True):
    """sweep the closed 2-D profile prof [(side, up), ...] along path. ups: one reference 'up' or one per point;
    mats: one slot, or a list used span by span (cycled)"""
    path = [Vector(p) for p in path]
    n = len(path)
    if not isinstance(ups, list):
        ups = [Vector(ups) if ups is not None else Vector((0, 0, 1))] * n
    rings = []
    side_prev = None
    for i in range(n):
        t = (path[min(i + 1, n - 1)] - path[max(i - 1, 0)]).normalized()
        side = t.cross(Vector(ups[i]))
        if side.length < 1e-6:
            side = side_prev if side_prev is not None else t.orthogonal()
        side = side.normalized()
        side_prev = side
        nrm = side.cross(t).normalized()
        rings.append([path[i] + side * a + nrm * b for a, b in prof])
    k = len(prof)
    for i in range(n - 1):
        m = mats if isinstance(mats, str) else mats[i % len(mats)]
        for j in range(k):
            jj = (j + 1) % k
            P.face([rings[i][j], rings[i][jj], rings[i + 1][jj], rings[i + 1][j]], m)
    if caps:
        m0 = mats if isinstance(mats, str) else mats[0]
        m1 = mats if isinstance(mats, str) else mats[(n - 2) % len(mats)]
        P.face(list(reversed(rings[0])), m0)
        P.face(rings[-1], m1)


def circle(r, seg=8):
    return [(r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg)) for i in range(seg)]


def rrect(w, h, r, seg=2):
    """rounded-rectangle profile, w (side) x h (up)"""
    pts = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for k in range(seg + 1):
            a = math.radians(a0 + 90 * k / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def tube(P, path, r, m, seg=8, ups=None, smooth=True):
    sweep(P, catmull(path) if smooth else path, circle(r, seg), m, ups=ups)


def strap(P, path, ups, m=HR, w=0.045, t=0.004):
    """a flat webbing strap lying on a surface whose normals along the path are ups"""
    pts = catmull(path, 3)
    nu = len(pts)
    up_s = []
    for i in range(nu):
        f = i / max(nu - 1, 1) * (len(ups) - 1)
        a = int(min(f, len(ups) - 2))
        up_s.append(Vector(ups[a]).lerp(Vector(ups[a + 1]), f - a).normalized())
    sweep(P, pts, [(-w / 2, 0), (w / 2, 0), (w / 2, t), (-w / 2, t)], m, ups=up_s)


def rivets(P, pts, nrm, r=0.0032, m=MT):
    nrm = Vector(nrm).normalized()
    for p in pts:
        p = Vector(p)
        P.cyl(p - nrm * 0.001, p + nrm * 0.0018, r, r * 0.75, 6, m)


class Frame:
    """a local panel frame: p(u, v, w) = o + u*eu + v*ev + w*en"""

    def __init__(self, o, eu, ev, en):
        self.o, self.eu, self.ev, self.en = Vector(o), Vector(eu).normalized(), Vector(ev).normalized(), Vector(en).normalized()
        self.R = Matrix((self.eu, self.ev, self.en)).transposed()

    def p(self, u, v, w=0.0):
        return self.o + self.eu * u + self.ev * v + self.en * w

    def box(self, P, u, v, w, s, m, r=0.002, seg=1):
        rbox(P, self.p(u, v, w), s, m, r=r, seg=seg, rot=self.R)

    def knob(self, P, u, v, r=0.011, h=0.012, m=RB, seg=12):
        P.cyl(self.p(u, v, 0), self.p(u, v, h * 0.35), r * 1.15, r * 1.15, seg, MT)       # skirt
        P.cyl(self.p(u, v, h * 0.35), self.p(u, v, h), r, r * 0.92, seg, m)                # cap
        self.box(P, u + r * 0.5, v, h + 0.0005, (r * 0.8, 0.0018, 0.0012), MT, r=0)        # pointer line

    def toggle(self, P, u, v, guard=False, m=MT):
        P.cyl(self.p(u, v, 0), self.p(u, v, 0.005), 0.0055, 0.0055, 6, MT)                # hex nut
        P.cyl(self.p(u, v, 0.004), self.p(u + 0.006, v, 0.022), 0.0022, 0.0030, 6, m)      # bat
        if guard:
            for s in (-1, 1):
                self.box(P, u, v + s * 0.011, 0.011, (0.03, 0.0025, 0.022), PL, r=0.001)

    def button(self, P, u, v, s=0.012, m=RB):
        self.box(P, u, v, 0.003, (s, s, 0.006), m, r=0.0015, seg=1)

    def screws(self, P, w, h):
        for su in (-1, 1):
            for sv in (-1, 1):
                p = self.p(su * (w / 2 - 0.007), sv * (h / 2 - 0.007), 0.0)
                P.cyl(p, p + self.en * 0.0012, 0.0022, 0.0018, 6, MT)


def switch_panel(P, F, w, h, layout):
    """a raised panel (w along eu, h along ev) at frame F with a grid of controls; layout: one string per row of
    't' toggle, 'g' guarded toggle, 'k' knob, 'B' big knob, 'b' push button, '.' nothing"""
    F.box(P, 0, 0, 0.003, (w, h, 0.006), PL, r=0.002, seg=1)
    F2 = Frame(F.p(0, 0, 0.006), F.eu, F.ev, F.en)
    F2.screws(P, w, h)
    rows = len(layout)
    for ri, row in enumerate(layout):
        for ci, ch in enumerate(row):
            u = -w / 2 + w * (ri + 0.5) / rows
            v = -h / 2 + h * (ci + 0.5) / len(row)
            if ch == "t":
                F2.toggle(P, u, v)
            elif ch == "g":
                F2.toggle(P, u, v, guard=True)
            elif ch == "k":
                F2.knob(P, u, v)
            elif ch == "B":
                F2.knob(P, u, v, r=0.016, h=0.016)
            elif ch == "b":
                F2.button(P, u, v)


def grid_slab(P, xs, ys, ztop, thick, mat_of, skip=None, bot_mat=PL):
    """a closed slab over the grid xs x ys (top z = ztop(x, y), bottom thick lower), leaving out the cells where
    skip(x, y) is true; mat_of(x, y) gives the top face's slot"""
    nx, ny = len(xs), len(ys)
    T = [[Vector((x, y, ztop(x, y))) for y in ys] for x in xs]
    B = [[p - Vector((0, 0, thick)) for p in row] for row in T]

    def on(i, j):
        if i < 0 or j < 0 or i >= nx - 1 or j >= ny - 1:
            return False
        return not (skip and skip((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2))

    def side(a, b, m):
        P.face([T[a[0]][a[1]], T[b[0]][b[1]], B[b[0]][b[1]], B[a[0]][a[1]]], m)

    for i in range(nx - 1):
        for j in range(ny - 1):
            if not on(i, j):
                continue
            m = mat_of((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2)
            P.face([T[i][j], T[i + 1][j], T[i + 1][j + 1], T[i][j + 1]], m)
            P.face([B[i][j], B[i][j + 1], B[i + 1][j + 1], B[i + 1][j]], bot_mat)
            if not on(i - 1, j):
                side((i, j), (i, j + 1), m)
            if not on(i + 1, j):
                side((i + 1, j), (i + 1, j + 1), m)
            if not on(i, j - 1):
                side((i, j), (i + 1, j), m)
            if not on(i, j + 1):
                side((i, j + 1), (i + 1, j + 1), m)


def loft(P, rings, m, cap0=True, cap1=True):
    k = len(rings[0])
    for a, b in zip(rings[:-1], rings[1:]):
        for j in range(k):
            jj = (j + 1) % k
            P.face([a[j], a[jj], b[jj], b[j]], m)
    if cap0:
        P.face(list(reversed(rings[0])), m)
    if cap1:
        P.face(rings[-1], m)


class UVPart(Part):
    """a Part whose UVs come from uvfn(position) instead of the atlas / box mapping (the PCD glass: 0..1 over the picture)"""

    def __init__(self, name, uvfn):
        super().__init__(name)
        self.uvfn = uvfn

    def finish(self, pivot=(0, 0, 0), sharp_deg=38.0, **kw):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.normal_update()
        for f in bm.faces:
            for l in f.loops:
                l[self.uvl].uv = self.uvfn(l.vert.co)
        for e in bm.edges:
            if len(e.link_faces) == 2 and math.degrees(e.calc_face_angle(0)) > sharp_deg:
                e.smooth = False
        for f in bm.faces:
            f.smooth = True
        bmesh.ops.translate(bm, verts=bm.verts, vec=-Vector(pivot))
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


# ---------------------------------------------------------------- canopy
def arc_path(x, off=0.0, k=24):
    """the canopy section at x as a path from the right sill over the top to the left sill, with its outward normals"""
    w, h, b = can_sec(x)
    path, ups = [], []
    for i in range(k + 1):
        t = math.pi * i / k
        nrm = Vector((0, math.cos(t) / w, math.sin(t) / h)).normalized()
        path.append(Vector((x, w * math.cos(t), b + h * math.sin(t))) + nrm * off)
        ups.append(nrm)
    return path, ups


def build_canopy():
    P = Part("SM_F35B_Canopy")
    # x stations: dense at the ends
    xs = sorted(set([round(x, 4) for x in lin(3.95, 3.55, 6) + lin(3.5, 1.15, 26) + lin(1.12, 0.85, 5)] + [AFT_X]), reverse=True)
    tf = 0.10                                   # the sill frame band: t < tf (about 6 cm high)
    ts = [0.0, tf * 0.5] + lin(tf, math.pi - tf, 34) + [math.pi - tf * 0.5, math.pi]

    def outer(x, t):
        w, h, b = can_sec(x)
        return Vector((x, w * math.cos(t), b + h * math.sin(t)))

    def inner(x, t):
        w, h, b = can_sec(x)
        return Vector((x, max(w - GLASS_T, 0.01) * math.cos(t), b + max(h - GLASS_T, 0.01) * math.sin(t)))

    O = [[outer(x, t) for t in ts] for x in xs]
    I = [[inner(x, t) for t in ts] for x in xs]
    nt = len(ts)
    for i in range(len(xs) - 1):
        fair = (xs[i] + xs[i + 1]) / 2 < AFT_X
        for j in range(nt - 1):
            tm = (ts[j] + ts[j + 1]) / 2
            opaque = fair or tm < tf or tm > math.pi - tf
            P.face([O[i][j], O[i][j + 1], O[i + 1][j + 1], O[i + 1][j]], SKIN if opaque else GLASS)
            P.face([I[i][j], I[i + 1][j], I[i + 1][j + 1], I[i][j + 1]], PL if opaque else GLASS)
        for j in (0, nt - 1):                    # the rubber seal along both bottom edges
            P.face([O[i][j], O[i + 1][j], I[i + 1][j], I[i][j]], RB)
    for i in (0, len(xs) - 1):                   # front and aft edges close the shell
        for j in range(nt - 1):
            P.face([O[i][j], I[i][j], I[i][j + 1], O[i][j + 1]], SKIN)
    # the bow: a raised frame across the canopy (outer half skin, inner half dark)
    for lo, hi, m in ((-0.004, 0.006, SKIN), (-GLASS_T - 0.008, -GLASS_T + 0.002, PL)):
        path, ups = arc_path(BOW_X)
        sweep(P, path, [(-0.028, lo), (0.028, lo), (0.028, hi), (-0.028, hi)], m, ups=ups)
    # the arch at the front of the aft fairing
    path, ups = arc_path(AFT_X)
    sweep(P, path, [(-0.02, -GLASS_T - 0.01), (0.02, -GLASS_T - 0.01), (0.02, 0.004), (-0.02, 0.004)], SKIN, ups=ups)
    # inner sill rails and lock hooks (seen from inside)
    for s in (1, -1):
        rail = [Vector((x, s * (can_sec(x)[0] - GLASS_T - 0.014), can_sec(x)[2] + 0.022)) for x in lin(3.45, 1.12, 12)]
        sweep(P, rail, rrect(0.022, 0.03, 0.006, 1), MT, ups=Vector((0, 0, 1)))
        for x in (3.0, 2.45, 1.85, 1.35):
            w, h, b = can_sec(x)
            rbox(P, (x, s * (w - GLASS_T - 0.03), b + 0.012), (0.05, 0.016, 0.024), MT, r=0.004)
    hinge = pivot("Canopy", (3.95, 0, top_z(3.95, 0.06) - 0.02))
    P.finish(pivot=hinge)


# ---------------------------------------------------------------- cockpit tub
def wall_top(x):
    return top_z(x, WALL_Y) - 0.004


def hood_top(x, y):
    """the glare shield's top surface: from the lip (LIP_Z) down to the windscreen base at x 3.85"""
    k = max(0.0, min(1.0, (3.85 - x) / (3.85 - LIP_X)))
    hmax = LIP_Z - top_z(LIP_X, 0.0)
    ya = abs(y) / 0.47
    edge = 1.0 if ya < 0.9 else max(0.0, math.cos((ya - 0.9) / 0.1 * math.pi / 2))
    return top_z(x, y) + 0.004 + hmax * k * (0.25 + 0.75 * edge)


def build_cockpit():
    P = Part("SM_F35B_Cockpit")
    # --- the deck that closes the body's cockpit opening (x 0.95..3.95, |y| up to ~0.61) around the well:
    # caulk / tape colour outside the canopy rim, dark coaming inside it
    grid_slab(P, lin(0.88, 3.98, 32), lin(-0.66, 0.66, 34), lambda x, y: top_z(x, y) + 0.003, 0.012,
              lambda x, y: "Jet_Tape" if abs(y) > can_sec(x)[0] - 0.012 else PL,
              skip=lambda x, y: 1.07 < x < LIP_X - 0.02 and abs(y) < WALL_Y - 0.005)
    # --- floor, side walls (up to the sill), footwell bulkhead
    rbox(P, (2.05, 0, FLOOR_Z - 0.015), (2.3, 2 * WALL_Y, 0.03), PL, r=0.005)
    for x in lin(1.85, 2.95, 5):
        for s in (1, -1):
            rbox(P, (x, s * 0.14, FLOOR_Z + 0.002), (0.16, 0.12, 0.006), RB, r=0.002, seg=1)       # non-slip heel pads
    for s in (1, -1):
        wx = lin(0.95, 3.15, 23)
        T = [Vector((x, s * WALL_Y, wall_top(x))) for x in wx]
        B = [Vector((x, s * WALL_Y, FLOOR_Z - 0.02)) for x in wx]
        To = [p + Vector((0, s * 0.02, 0)) for p in T]
        Bo = [p + Vector((0, s * 0.02, 0)) for p in B]
        for k in range(len(wx) - 1):
            P.face([T[k], T[k + 1], B[k + 1], B[k]], PL)
            P.face([To[k], Bo[k], Bo[k + 1], To[k + 1]], PL)
            P.face([T[k], To[k], To[k + 1], T[k + 1]], PL)
            P.face([B[k], B[k + 1], Bo[k + 1], Bo[k]], PL)
        for k in (0, len(wx) - 1):
            P.face([T[k], B[k], Bo[k], To[k]], PL)
        # the rounded sill coaming on top of the wall
        sweep(P, [Vector((x, s * (WALL_Y - 0.005), wall_top(x) + 0.004)) for x in lin(1.08, 2.45, 14)],
              rrect(0.05, 0.028, 0.012, 2), PL, ups=Vector((0, 0, 1)))
        # stiffener ribs and a rivet row on the wall
        for x in (1.30, 2.55, 2.85):
            rbox(P, (x, s * (WALL_Y - 0.01), (FLOOR_Z + wall_top(x)) / 2), (0.025, 0.02, wall_top(x) - FLOOR_Z - 0.04), PL, r=0.004)
        rivets(P, [(x, s * (WALL_Y - 0.0005), wall_top(x) - 0.06) for x in lin(1.12, 2.40, 24)], (0, -s, 0), r=0.0025)
    rbox(P, (3.13, 0, 0.05), (0.03, 2 * WALL_Y, 0.62), PL, r=0.005)
    # --- side consoles: the throttle on the left (+y), the stick on the right (-y)
    cx0, cx1 = 1.38, 2.48
    for s in (1, -1):
        yi, yo = 0.31, WALL_Y
        rbox(P, ((cx0 + cx1) / 2, s * (yi + yo) / 2, (CONSOLE_Z + FLOOR_Z) / 2), (cx1 - cx0, yo - yi, CONSOLE_Z - FLOOR_Z),
             PL, r=0.012, seg=2)
        rbox(P, ((cx0 + cx1) / 2, s * (yi + 0.005), CONSOLE_Z - 0.012), (cx1 - cx0, 0.012, 0.03), MT, r=0.004)   # edge trim

        def F(x, y):
            return Frame((x, s * y, CONSOLE_Z), (1, 0, 0), (0, s, 0), (0, 0, 1))

        if s > 0:
            # left: the throttle slot, switch panels fore and aft of it
            rbox(P, (2.00, 0.40, CONSOLE_Z + 0.002), (0.38, 0.05, 0.012), PL, r=0.003)
            rbox(P, (2.00, 0.40, CONSOLE_Z + 0.006), (0.36, 0.012, 0.006), RB, r=0.001)       # brush seal
            for x in lin(1.84, 2.16, 9):
                rbox(P, (x, 0.40 - 0.03, CONSOLE_Z + 0.009), (0.003, 0.012, 0.002), MT, r=0)   # detent marks
            switch_panel(P, F(2.33, 0.40), 0.22, 0.15, ["tgt", "kbk", "tt."])
            switch_panel(P, F(1.58, 0.40), 0.30, 0.15, ["gtt", "kbB", "ttb", "b.k"])
        else:
            # right: forearm rest behind the stick, panels around it
            rbox(P, (1.80, -0.40, CONSOLE_Z + 0.025), (0.26, 0.10, 0.05), ST, r=0.02, seg=3)
            rbox(P, (STICK_BASE.x, -0.40, CONSOLE_Z + 0.004), (0.14, 0.13, 0.008), PL, r=0.006)
            P.cyl(STICK_BASE, STICK_BASE + Vector((0, 0, 0.01)), 0.045, 0.045, 16, RB)           # boot ring
            switch_panel(P, F(2.35, 0.40), 0.18, 0.15, ["tkt", "btb"])
            switch_panel(P, F(1.53, 0.40), 0.22, 0.15, ["kBt", "ttg", "bbb"])
        # upper wall panel above each console (oxygen / comm / canopy controls)
        W = Frame((1.95, s * (WALL_Y - 0.002), 0.52), (1, 0, 0), (0, 0, 1), (0, -s, 0))
        switch_panel(P, W, 0.34, 0.07, ["k", "t", "b", "t", "k"])
    # --- instrument panel body behind the display, the glare shield hood above it
    tilt = Matrix.Rotation(PCD_TILT, 3, "Y")        # local +z -> PCD_U, local -x -> PCD_N
    rbox(P, PCD_C - PCD_N * 0.20 - PCD_U * 0.02, (0.34, 0.95, 0.34), PL, r=0.01, rot=tilt)
    grid_slab(P, lin(LIP_X, 3.86, 16), lin(-0.47, 0.47, 20), hood_top, 0.025, lambda x, y: PL)
    sweep(P, [Vector((LIP_X, y, hood_top(LIP_X, y) - 0.012)) for y in lin(-0.46, 0.46, 12)], circle(0.014, 10), RB,
          ups=Vector((0, 0, 1)))                                                         # padded lip
    for s in (1, -1):   # cheek plates under the hood sides
        cx = lin(LIP_X, 3.6, 10)
        T = [Vector((x, s * 0.465, hood_top(x, s * 0.465) - 0.01)) for x in cx]
        B = [Vector((x, s * 0.465, top_z(x, 0.465) - 0.012)) for x in cx]
        o = V(0, -s * 0.01, 0)
        for k in range(len(cx) - 1):
            P.face([T[k], T[k + 1], B[k + 1], B[k]], PL)
            P.face([T[k] + o, B[k] + o, B[k + 1] + o, T[k + 1] + o], PL)
            P.face([T[k], T[k] + o, T[k + 1] + o, T[k + 1]], PL)
            P.face([B[k], B[k + 1], B[k + 1] + o, B[k] + o], PL)
        for k in (0, len(cx) - 1):
            P.face([T[k], B[k], B[k] + o, T[k] + o], PL)
    # --- lower panel under the PCD: integrated standby display (ISD), gear handle, guarded switches
    LF = Frame(PCD_C - PCD_U * (PCD_H / 2 + 0.105) + PCD_N * 0.004, PCD_Y, PCD_U, PCD_N)
    LF.box(P, 0, 0, -0.01, (0.70, 0.13, 0.02), PL, r=0.006, seg=2)
    LF.box(P, 0, 0, 0.002, (0.115, 0.105, 0.008), BZ, r=0.004)
    LF.box(P, 0, 0, 0.0065, (0.085, 0.085, 0.002), SC, r=0.0)
    for k in range(4):
        LF.button(P, -0.045 + k * 0.03, -0.047, s=0.009)
    LF.box(P, 0.21, 0, 0.0, (0.03, 0.10, 0.006), RB, r=0.002)                           # gear handle slot
    g0, g1 = LF.p(0.21, 0.02, 0.0), LF.p(0.21, 0.02, 0.075)
    P.cyl(g0, g1, 0.006, 0.006, 8, MT)
    P.cyl(g1, g1 + LF.en * 0.012, 0.024, 0.024, 16, MT)
    P.cyl(g1 + LF.en * 0.012, g1 + LF.en * 0.022, 0.026, 0.022, 16, HD)                 # wheel-shaped knob
    switch_panel(P, Frame(LF.p(-0.22, 0, 0.0), LF.eu, LF.ev, LF.en), 0.16, 0.09, ["gtg"])
    switch_panel(P, Frame(LF.p(0.31, 0, 0.0), LF.eu, LF.ev, LF.en), 0.07, 0.09, ["k"])
    # --- rudder pedals: arms from under the panel, pedal plates with rubber treads and heel stops
    pr = Matrix.Rotation(math.radians(-25), 3, "Y")
    for s in (1, -1):
        name = "PedalL" if s > 0 else "PedalR"
        pedal = Part("SM_F35B_" + name)
        pv = Vector((2.92, s * 0.14, 0.30))
        foot = Vector((2.92, s * 0.14, -0.12))
        tube(pedal, [pv, foot], 0.012, MT, seg=8, smooth=False)
        P.cyl(pv + V(0, -0.04, 0), pv + V(0, 0.04, 0), 0.02, 0.02, 12, MT)
        rbox(pedal, foot + V(-0.01, 0, 0), (0.025, 0.11, 0.21), MT, r=0.006, rot=pr)
        for k in range(5):
            rbox(pedal, foot + pr @ V(-0.015, 0, -0.08 + k * 0.04), (0.006, 0.09, 0.012), RB, r=0.002, rot=pr)
        rbox(pedal, foot + pr @ V(-0.02, 0, -0.11), (0.05, 0.12, 0.015), MT, r=0.004, rot=pr)
        pedal.finish(pivot=pivot(name, pv), uv="box")
    # --- rear bulkhead behind the seat (parallel to the seat back), from the floor to the deck
    tan18 = math.tan(math.radians(18))

    def bx(z):
        return 1.293 - (z - SRP.z) * tan18

    zs = lin(FLOOR_Z - 0.02, 0.84, 6)
    Fr = [Vector((bx(z), -WALL_Y, z)) for z in zs]
    Fl = [Vector((bx(z), WALL_Y, z)) for z in zs]
    o = Vector((-0.02, 0, 0))
    for k in range(len(zs) - 1):
        P.face([Fr[k], Fl[k], Fl[k + 1], Fr[k + 1]], PL)
        P.face([Fr[k] + o, Fr[k + 1] + o, Fl[k + 1] + o, Fl[k] + o], PL)
        P.face([Fr[k], Fr[k + 1], Fr[k + 1] + o, Fr[k] + o], PL)
        P.face([Fl[k], Fl[k] + o, Fl[k + 1] + o, Fl[k + 1]], PL)
    for k in (0, len(zs) - 1):
        P.face([Fr[k], Fr[k] + o, Fl[k] + o, Fl[k]], PL)
    # seat guide rails bolted to the bulkhead, rivet rows
    for s in (1, -1):
        a = Vector((bx(-0.10) + 0.025, s * 0.17, -0.10))
        b = Vector((bx(0.80) + 0.025, s * 0.17, 0.80))
        sweep(P, [a, b], rrect(0.04, 0.05, 0.006, 1), MT, ups=Vector((1, 0, tan18)))
        rivets(P, [a.lerp(b, k / 14) + Vector((0.0, s * 0.03, 0)) for k in range(15)], (1, 0, tan18))
    # avionics bay doors on the bulkhead: screws and latches
    for s in (1, -1):
        Fb = Frame(Vector((bx(0.45) + 0.003, s * 0.36, 0.45)), (0, s, 0), (-tan18, 0, 1), (1, 0, tan18))
        Fb.box(P, 0, 0, 0.002, (0.18, 0.30, 0.004), PL, r=0.0015)
        Fb.screws(P, 0.18, 0.30)
        Fb.box(P, 0, 0.11, 0.006, (0.05, 0.02, 0.008), MT, r=0.002)
    P.finish(uv="box")


# ---------------------------------------------------------------- panoramic cockpit display
def build_pcd():
    F = Frame(PCD_C, PCD_Y, PCD_U, PCD_N)
    B = Part("SM_F35B_PcdBezel")
    bl, br, bt, bb = 0.024, 0.024, 0.028, 0.046        # border widths (left, right, top, bottom)
    ow, oh = PCD_W + bl + br, PCD_H + bt + bb
    d = 0.032
    F.box(B, 0, PCD_H / 2 + bt / 2, 0.004 - d / 2, (ow, bt, d), BZ, r=0.004, seg=2)
    F.box(B, 0, -PCD_H / 2 - bb / 2, 0.004 - d / 2, (ow, bb, d), BZ, r=0.004, seg=2)
    F.box(B, PCD_W / 2 + bl / 2, 0, 0.004 - d / 2, (bl, PCD_H + 0.002, d), BZ, r=0.004, seg=2)
    F.box(B, -PCD_W / 2 - br / 2, 0, 0.004 - d / 2, (br, PCD_H + 0.002, d), BZ, r=0.004, seg=2)
    F.box(B, 0, -(bb - bt) / 2, -0.0045 - 0.03, (ow - 0.01, oh - 0.01, 0.06), PL, r=0.006)   # housing behind the glass
    # keys along the bottom border (a group under each half of the picture), the power rocker between them,
    # brightness knobs at the corners, ambient light sensors on the top border
    Fb = Frame(F.p(0, -PCD_H / 2 - bb / 2, 0.004), F.eu, F.ev, F.en)
    for g in (-1, 1):
        for k in range(5):
            Fb.box(B, g * (0.055 + k * 0.034), -0.004, 0.0025, (0.024, 0.012, 0.005), RB, r=0.002, seg=1)
    Fb.box(B, 0, -0.004, 0.0025, (0.03, 0.014, 0.005), MT, r=0.003, seg=1)
    for g in (-1, 1):
        Fb.knob(B, g * (ow / 2 - 0.035), 0.0, r=0.012, h=0.014)
    for g in (-1, 1):
        p = F.p(g * 0.12, PCD_H / 2 + bt / 2, 0.004)
        B.cyl(p, p + F.en * 0.0015, 0.003, 0.003, 8, SC)
    B.finish(uv="box")
    static_part("PcdBezel")

    # glass: a 4 mm slab with a 16 x 8 grid on both faces; UV (0,0) bottom-left .. (1,1) top-right as the pilot sees it
    def uv(p):
        q = p - PCD_C
        u = 0.5 - q.dot(PCD_Y) / PCD_W                   # +y is the pilot's left -> u = 0 at the left edge
        v = 0.5 + q.dot(PCD_U) / PCD_H
        return (min(max(u, 0.0), 1.0), min(max(v, 0.0), 1.0))

    G = UVPart("SM_F35B_PcdGlass", uv)
    nu, nv = 16, 8
    front = [[F.p(-PCD_W / 2 + PCD_W * i / nu, -PCD_H / 2 + PCD_H * j / nv, 0.0) for j in range(nv + 1)] for i in range(nu + 1)]
    back = [[p - F.en * 0.004 for p in row] for row in front]
    for i in range(nu):
        for j in range(nv):
            G.face([front[i][j], front[i + 1][j], front[i + 1][j + 1], front[i][j + 1]], PG)
            G.face([back[i][j], back[i][j + 1], back[i + 1][j + 1], back[i + 1][j]], PG)
    rim = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + \
          [(0, j) for j in range(nv, 0, -1)]
    for k in range(len(rim)):
        a, b = rim[k], rim[(k + 1) % len(rim)]
        G.face([front[a[0]][a[1]], back[a[0]][a[1]], back[b[0]][b[1]], front[b[0]][b[1]]], PG)
    pv = pivot("PcdGlass", PCD_C)
    pivot("Screen", PCD_C)
    G.finish(pivot=pv)


# ---------------------------------------------------------------- ejection seat (US16E-like, no maker marks)
def SB(x, y, z):
    return SRP + RB_ @ Vector((x, y, z))


def SPn(x, y, z):
    return SRP + RP_ @ Vector((x, y, z))


def build_seat():
    P = Part("SM_F35B_Seat")
    nb = RB_ @ Vector((1, 0, 0))        # back normal (forward)
    npn = RP_ @ Vector((0, 0, 1))       # pan normal (up)
    # main beams (they ride the bulkhead rails), guide rollers, cross members, catapult tube
    for s in (1, -1):
        rbox(P, SB(-0.20, s * 0.17, 0.44), (0.06, 0.05, 1.42), MT, r=0.006, rot=RB_)
        for z in (0.0, 0.35, 0.70, 1.0):
            P.cyl(SB(-0.23, s * 0.17, z), SB(-0.245, s * 0.17, z), 0.016, 0.016, 10, MT)
    for z in (0.05, 0.55):
        rbox(P, SB(-0.20, 0, z), (0.04, 0.34, 0.05), MT, r=0.006, rot=RB_)
    P.cyl(SB(-0.20, 0, -0.25), SB(-0.20, 0, 0.90), 0.035, 0.035, 14, MT)
    # back shell, back cushion, lumbar pad, stitch seams
    rbox(P, SB(-0.065, 0, 0.42), (0.05, 0.44, 0.80), PL, r=0.012, rot=RB_)
    rbox(P, SB(0.0, 0, 0.42), (0.07, 0.40, 0.66), ST, r=0.03, seg=3, rot=RB_)
    rbox(P, SB(0.033, 0, 0.17), (0.035, 0.34, 0.15), ST, r=0.016, seg=3, rot=RB_)
    for z in (0.32, 0.52):
        rbox(P, SB(0.035, 0, z), (0.004, 0.36, 0.006), RB, r=0.001, rot=RB_)
    # side beams of the back with rivet rows and big bolts
    for s in (1, -1):
        rbox(P, SB(-0.08, s * 0.235, 0.30), (0.18, 0.025, 0.62), MT, r=0.006, rot=RB_)
        rivets(P, [SB(x, s * 0.2485, z) for x in (-0.155, -0.005) for z in lin(0.03, 0.57, 12)], RB_ @ Vector((0, s, 0)))
        rivets(P, [SB(-0.08, s * 0.2485, z) for z in (0.05, 0.30, 0.55)], RB_ @ Vector((0, s, 0)), r=0.006)
    # headbox (drogue / parachute container): head pad, harness exit, top lids, side plates
    rbox(P, SB(-0.12, 0, 0.96), (0.22, 0.40, 0.30), PL, r=0.03, seg=3, rot=RB_)
    rbox(P, SB(0.005, 0, 0.93), (0.05, 0.26, 0.20), ST, r=0.02, seg=3, rot=RB_)
    rbox(P, SB(0.0, 0, 0.815), (0.03, 0.24, 0.02), RB, r=0.006, rot=RB_)
    for s in (1, -1):
        rbox(P, SB(-0.12, s * 0.10, 1.11), (0.17, 0.16, 0.012), MT, r=0.004, rot=RB_)
        rivets(P, [SB(-0.12 + dx, s * 0.10 + dy, 1.116) for dx in (-0.075, 0.075) for dy in (-0.07, 0.07)], RB_ @ Vector((0, 0, 1)))
        rbox(P, SB(-0.12, s * 0.20, 0.96), (0.18, 0.012, 0.22), MT, r=0.004, rot=RB_)
        rivets(P, [SB(-0.12 + dx, s * 0.207, 0.96 + dz) for dx in (-0.07, 0.07) for dz in lin(-0.09, 0.09, 4)], RB_ @ Vector((0, s, 0)))
    # pan: seat bucket / survival kit, cushion, thigh roll, side plates
    rbox(P, SPn(0.22, 0, -0.12), (0.46, 0.44, 0.20), PL, r=0.015, rot=RP_)
    rbox(P, SPn(0.21, 0, -0.005), (0.42, 0.40, 0.06), ST, r=0.025, seg=3, rot=RP_)
    rbox(P, SPn(0.37, 0, 0.02), (0.10, 0.36, 0.03), ST, r=0.012, seg=2, rot=RP_)
    for s in (1, -1):
        rbox(P, SPn(0.20, s * 0.235, -0.07), (0.46, 0.025, 0.22), MT, r=0.006, rot=RP_)
        rivets(P, [SPn(x, s * 0.2485, z) for x in lin(0.02, 0.40, 10) for z in (-0.15, 0.01)], RP_ @ Vector((0, s, 0)))
        rbox(P, SPn(0.05, s * 0.26, -0.06), (0.10, 0.03, 0.10), PL, r=0.006, rot=RP_)             # actuator housings
    P.cyl(SPn(0.10, 0.25, -0.02), SPn(0.10, 0.30, -0.02), 0.022, 0.022, 12, MT)                    # personal equipment connector
    P.cyl(SPn(0.10, 0.30, -0.02), SPn(0.10, 0.31, -0.02), 0.018, 0.018, 12, RB)
    # hoses along the outer side beams (oxygen / anti-g / comm), clamped
    for s, rr in ((1, 0.0075), (-1, 0.0055)):
        path = [SPn(0.10, s * 0.30, -0.02), SPn(0.0, s * 0.27, 0.02), SB(-0.03, s * 0.262, 0.15), SB(-0.03, s * 0.262, 0.42),
                SB(-0.10, s * 0.262, 0.60), SB(-0.18, s * 0.24, 0.66)]
        tube(P, path, rr, RB, seg=8)
        for z in (0.2, 0.4):
            rbox(P, SB(-0.03, s * 0.262, z), (0.02, rr * 2 + 0.006, 0.012), MT, r=0.002, rot=RB_)
    # the firing handle: a loop at the front of the seat bucket between the knees, yellow / black bands
    hp = [SPn(0.445, -0.075, -0.10), SPn(0.462, -0.075, -0.04), SPn(0.478, -0.055, -0.010), SPn(0.484, 0.0, -0.002),
          SPn(0.478, 0.055, -0.010), SPn(0.462, 0.075, -0.04), SPn(0.445, 0.075, -0.10)]
    sweep(P, catmull(hp, 5), circle(0.0095, 10), [HD, HD, HD, RB, RB], ups=Vector((1, 0, 0)))
    for s in (1, -1):
        rbox(P, SPn(0.445, s * 0.075, -0.115), (0.03, 0.03, 0.03), MT, r=0.004, rot=RP_)
        # warning stripes on the bucket front either side of the handle (geometry, no text)
        for k in range(4):
            rbox(P, SPn(0.453, s * (0.11 + k * 0.025), -0.12), (0.004, 0.012, 0.11), WR if k % 2 == 0 else RB, r=0.0,
                 rot=RP_ @ Matrix.Rotation(math.radians(30 * s), 3, "X"))
    # harness: shoulder straps from the headbox down the back, lap belts from the sides, negative-g strap, buckle
    buckle = SPn(0.26, 0, 0.045)
    for s in (1, -1):
        sp = [SB(0.037, s * 0.07, 0.81), SB(0.038, s * 0.085, 0.60), SB(0.038, s * 0.10, 0.32), SB(0.06, s * 0.10, 0.06),
              SPn(0.12, s * 0.08, 0.032), buckle + Vector((0, s * 0.02, 0.008))]
        strap(P, sp, [nb, nb, nb, (nb + npn).normalized(), npn, npn])
        strap(P, [SPn(0.03, s * 0.20, 0.03), SPn(0.13, s * 0.15, 0.037), buckle + Vector((0, s * 0.03, 0.006))],
              [npn, npn, npn], w=0.048)
        rbox(P, SB(0.042, s * 0.09, 0.50), (0.012, 0.055, 0.03), MT, r=0.003, rot=RB_)             # adjusters
        rbox(P, SPn(0.03, s * 0.205, 0.03), (0.04, 0.02, 0.03), MT, r=0.004, rot=RP_)              # lap belt anchors
    strap(P, [SPn(0.43, 0, 0.03), SPn(0.35, 0, 0.034), buckle], [npn, npn, npn], w=0.04)
    rbox(P, buckle + npn * 0.012, (0.075, 0.075, 0.022), MT, r=0.008, seg=2, rot=RP_)
    P.cyl(buckle + npn * 0.023, buckle + npn * 0.033, 0.026, 0.024, 16, MT)
    rbox(P, buckle + npn * 0.034, (0.036, 0.008, 0.004), RB, r=0.001, rot=RP_)
    # leg restraint lines from the bucket front to the floor
    for s in (1, -1):
        tube(P, [SPn(0.44, s * 0.20, -0.17), Vector((2.10, s * 0.20, FLOOR_Z + 0.02))], 0.0035, HR, seg=6, smooth=False)
    P.finish(uv="box")
    static_part("Seat")


# ---------------------------------------------------------------- side-stick (right) and throttle (left)
def build_stick():
    S = Part("SM_F35B_Stick")
    b = STICK_BASE
    sp = pivot("Stick", b)
    # rubber boot (bellows) and the short shaft
    rings = []
    for k in range(9):
        z = 0.004 + 0.05 * k / 8
        r = (0.038 - 0.016 * k / 8) * (1.0 if k % 2 == 0 else 0.86)
        rings.append([b + Vector((r * math.cos(2 * math.pi * i / 16), r * math.sin(2 * math.pi * i / 16), z)) for i in range(16)])
    loft(S, rings, RB)
    S.cyl(b + V(0, 0, 0.05), b + V(0, 0, 0.075), 0.016, 0.016, 12, MT)
    # grip: 24-point sections up an axis leaning 12 deg forward and 6 deg outboard; palm swell on the rear-right,
    # three finger grooves on the front
    ax = Vector((math.sin(math.radians(12)), -math.sin(math.radians(6)), 1)).normalized()
    g0 = b + V(0, 0, 0.072)
    H = 0.125
    n = 24
    rings = []
    for k in range(17):
        s = k / 16
        c = g0 + ax * (H * s)
        a = 0.030 + 0.006 * math.sin(math.pi * min(s * 1.2, 1.0))        # half depth (x)
        w = 0.021 + 0.003 * math.sin(math.pi * s)                          # half width (y)
        ring = []
        for i in range(n):
            t = 2 * math.pi * i / n
            ct, st = math.cos(t), math.sin(t)
            rad = Vector((a * math.copysign(abs(ct) ** 0.8, ct), w * math.copysign(abs(st) ** 0.8, st), 0))
            dirw = max(0.0, (-ct * 0.6 - st * 0.8))
            sw = 0.007 * dirw ** 2 * math.exp(-((s - 0.45) / 0.22) ** 2)
            gr = 0.0
            if ct > 0.3 and 0.12 < s < 0.62:
                gr = 0.0035 * max(0.0, math.sin((s - 0.12) / 0.5 * 3 * math.pi)) * ct
            ring.append(c + rad + rad.normalized() * (sw - gr))
        rings.append(ring)
    loft(S, rings, RB)
    top = g0 + ax * H
    # top: trim hat, sensor hat, the thumb button on the left side
    S.cyl(top + V(0.012, 0, -0.002), top + V(0.012, 0, 0.010), 0.008, 0.007, 10, MT)
    S.box(top + V(0.012, 0, 0.012), (0.012, 0.004, 0.003), MT)
    S.box(top + V(0.012, 0, 0.012), (0.004, 0.012, 0.003), MT)
    S.cyl(top + V(-0.012, 0.004, -0.002), top + V(-0.012, 0.004, 0.008), 0.0065, 0.006, 10, MT)
    S.cyl(top + V(0.0, 0.020, -0.02), top + V(-0.002, 0.030, -0.02), 0.0055, 0.005, 8, MT)
    # trigger (two-stage) under a guard on the front, pinky switch low on the front
    tp = [g0 + ax * (H * 0.74) + V(0.036, 0, 0), g0 + ax * (H * 0.66) + V(0.050, 0, 0), g0 + ax * (H * 0.56) + V(0.048, 0, 0)]
    sweep(S, catmull(tp, 3), rrect(0.012, 0.006, 0.002, 1), MT, ups=Vector((0, 1, 0)))
    gp = [g0 + ax * (H * 0.80) + V(0.034, 0, 0), g0 + ax * (H * 0.72) + V(0.066, 0, 0), g0 + ax * (H * 0.52) + V(0.064, 0, 0),
          g0 + ax * (H * 0.45) + V(0.036, 0, 0)]
    for s in (1, -1):
        sweep(S, catmull([p + V(0, s * 0.009, 0) for p in gp], 3), circle(0.0022, 6), RB, ups=Vector((0, 1, 0)))
    S.cyl(g0 + ax * (H * 0.18) + V(0.030, 0, 0), g0 + ax * (H * 0.18) + V(0.042, 0, 0), 0.006, 0.0055, 8, MT)
    S.finish(pivot=sp, uv="box")


def build_throttle():
    T = Part("SM_F35B_Throttle")
    b = THROTTLE_BASE
    tp = pivot("Throttle", b)
    # carriage in the slot, a stem leaning forward, the grip shaped for the left hand
    T.box(b + V(0, 0, 0.004), (0.05, 0.03, 0.012), MT)
    sweep(T, catmull([b + V(0, 0, 0.008), b + V(0.02, 0, 0.06), b + V(0.045, -0.005, 0.095)], 3),
          rrect(0.03, 0.022, 0.006, 1), MT, ups=Vector((0, 1, 0)))
    # grip: sections along x (aft -> fore): a rounded block with a palm hump on top, the thumb side (inboard, -y) flatter
    rings = []
    n = 24
    x0 = b.x - 0.02
    L = 0.115
    for k in range(13):
        s = k / 12
        x = x0 + L * s
        hz = 0.030 + 0.012 * math.sin(math.pi * min(s * 1.15, 1.0))
        hy = 0.026 + 0.004 * math.sin(math.pi * s)
        zc = b.z + 0.11 + 0.008 * math.sin(math.pi * s) - 0.02 * max(0.0, s - 0.8)
        ring = []
        for i in range(n):
            t = 2 * math.pi * i / n
            ct, st = math.cos(t), math.sin(t)
            y = hy * math.copysign(abs(ct) ** 0.7, ct)
            z = hz * math.copysign(abs(st) ** 0.75, st)
            if y < 0:
                y *= 0.85
            ring.append(Vector((x, b.y - 0.006 + y, zc + z)))
        rings.append(ring)
    loft(T, rings, RB)
    front = x0 + L
    zt = b.z + 0.11
    # switches: a hat on the top front, buttons and the slew pad on the thumb side, finger switches at the front
    T.cyl(V(front - 0.025, b.y - 0.006, zt + 0.042), V(front - 0.025, b.y - 0.006, zt + 0.054), 0.007, 0.006, 10, MT)
    T.box(V(front - 0.025, b.y - 0.006, zt + 0.056), (0.010, 0.004, 0.003), MT)
    T.box(V(front - 0.025, b.y - 0.006, zt + 0.056), (0.004, 0.010, 0.003), MT)
    for k, (dx, dz) in enumerate(((-0.02, 0.012), (0.01, 0.015), (0.03, 0.0))):
        T.cyl(V(front - 0.06 + dx, b.y - 0.030, zt + dz), V(front - 0.06 + dx, b.y - 0.038, zt + dz), 0.006, 0.0055, 8,
              MT if k == 0 else RB)
    T.box(V(front - 0.02, b.y - 0.033, zt - 0.01), (0.016, 0.006, 0.010), MT)
    for dz in (0.02, 0.0, -0.02):
        T.box(V(front + 0.001, b.y - 0.002, zt + dz), (0.006, 0.016, 0.010), MT)
    T.finish(pivot=tp, uv="box")


def build():
    static_part("Cockpit")
    build_canopy()
    build_cockpit()
    build_pcd()
    build_seat()
    build_stick()
    build_throttle()
    pivot("Eye", EYE)
    motion("Canopy", (-35, 0, 0), "Canopy")            # hinged at the front, the rear swings up
