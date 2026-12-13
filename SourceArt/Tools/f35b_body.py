"""Phase 22a unit 'body': the fuselage, wings, canted vertical tails, tail booms, intakes and the all-moving stabilisers.
Writes SM_F35B_Body, SM_F35B_StabL/R and F35B_parts_body.json.

How the shape is made (Prompts/Phase22/exterior.md has the steps by hand):
  1. a quad cage (rings of the section from f35b_common.ring, wing / tail / boom lofts) with support loops next to the
     edges that must stay crisp (the chine, the leading and trailing edges, the tips, the intake lip, the tail rim),
  2. edge creases on those edges (crease_edge: 1 = sharp, 0.5 = the softer chine aft of the wing),
  3. one level of Catmull-Clark (Subdivision Surface, creases on), applied,
  4. small hard-surface details added after the subdivision (they would turn into pillows),
  5. Part.finish (atlas UV, sharp edges by angle), then the FBX written again with a Weighted Normal modifier
     (face area, keep sharp) so the flat panels do not ripple.
"""
import math
import os
import bpy
import bmesh
from mathutils import Vector, Matrix
from f35b_common import *

CHINE_FWD_X = 1.4               # ahead of this the chine crease is 1 (sharp), aft of it 0.5
LIP_X, LIP_SWEEP = 2.85, 0.30   # the intake lip: its top at x 2.85, its bottom 0.30 m further forward (swept)
DSI_Y = 0.62                    # half width of the body between the intakes (the side with the diverterless bump)


def key(p):
    return (round(p[0], 4), round(p[1], 4), round(p[2], 4))


class Cage:
    """a Part whose faces are the subdivision cage, plus the crease weights by vertex position"""

    def __init__(self, name):
        self.P = Part(name)
        self.crease = {}

    def face(self, pts, m):
        q = []
        for p in pts:
            p = Vector(p)
            if not q or (p - q[-1]).length > 1e-6:
                q.append(p)
        if len(q) > 2 and (q[0] - q[-1]).length < 1e-6:
            q.pop()
        if len(q) >= 3:
            self.P.face(q, m)

    def mark(self, pts, w=1.0):
        for p in pts:
            k = key(p)
            self.crease[k] = max(self.crease.get(k, 0.0), w)

    def subdivide(self):
        """weld, crease, one Catmull-Clark level applied; the Part's bmesh is replaced by the result"""
        P = self.P
        bm = P.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        cl = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
        n = 0
        for e in bm.edges:
            a, b = self.crease.get(key(e.verts[0].co)), self.crease.get(key(e.verts[1].co))
            if a and b:
                e[cl] = min(a, b)
                n += 1
        me = bpy.data.meshes.new(P.name + "_cage")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new(P.name + "_cage", me)
        bpy.context.collection.objects.link(ob)
        md = ob.modifiers.new("Subd", "SUBSURF")
        md.levels = md.render_levels = 1
        md.use_creases = True
        md.boundary_smooth = "PRESERVE_CORNERS"
        md.uv_smooth = "NONE"
        dg = bpy.context.evaluated_depsgraph_get()
        nb = bmesh.new()
        nb.from_object(ob, dg)
        # the subdivided creased edges stay sharp in the normals too
        cl2 = nb.edges.layers.float.get("crease_edge")
        ns = 0
        if cl2:
            for e in nb.edges:
                if e[cl2] > 0.9:
                    e.smooth = False
                    ns += 1
        bpy.data.objects.remove(ob)
        bpy.data.meshes.remove(me)
        P.bm = nb
        P.uvl = nb.loops.layers.uv.get("UVMap") or nb.loops.layers.uv.new("UVMap")
        print("%s cage: %d creased edges -> %d faces after the subdivision (%d sharp)" % (P.name, n, len(nb.faces), ns))
        return P


def finish_weighted(P, pivot=(0, 0, 0), sharp_deg=30.0):
    """Part.finish, then the FBX again with a Weighted Normal modifier (the custom normals go into the FBX)"""
    ob = P.finish(pivot=pivot, sharp_deg=sharp_deg)
    md = ob.modifiers.new("WN", "WEIGHTED_NORMAL")
    md.mode = "FACE_AREA"
    md.weight = 50
    md.keep_sharp = True
    md.thresh = 0.01
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, P.name + ".fbx"), use_selection=True, axis_forward="-Z",
                             axis_up="Y", apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="EDGE",
                             use_mesh_modifiers=True)
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    print("exported %s with weighted normals (%d triangles)" % (P.name, tris))
    return ob


# ---------------------------------------------------------------- the fuselage
TAUS = [0.0, 0.035, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9]   # per quadrant, 0 = chine; 0.035 = the support loop


def ring_ts():
    """section angles: 10 per quadrant, a support loop next to each chine (t 0 and pi), and the centre lines"""
    ts = set()
    for tau in TAUS:
        h = tau * math.pi / 2
        for t in (h, math.pi - h, math.pi + h, 2 * math.pi - h):
            ts.add(round(t % (2 * math.pi), 9))
    ts.add(round(math.pi / 2, 9))
    ts.add(round(3 * math.pi / 2, 9))
    return sorted(ts)


def lower_index(ts, side, tau):
    """index of the bottom-half angle tau (0 = chine, 1 = keel) on the side (+1 = +y)"""
    t = (2 * math.pi - tau * math.pi / 2) % (2 * math.pi) if side > 0 else math.pi + tau * math.pi / 2
    return min(range(len(ts)), key=lambda i: abs(ts[i] - round(t, 9)))


def build_body():
    C = Cage("SM_F35B_Body")
    ts = ring_ts()
    n = len(ts)
    chine = [0, ts.index(round(math.pi, 9))]
    # stations: 0.2 m near the nose, 0.3 m after; a gap around the swept intake lip
    stations = []
    x = 7.65
    while x > -7.0:
        if not (LIP_X - 0.2 < x < LIP_X + LIP_SWEEP + 0.25):
            stations.append(round(x, 4))
        x -= 0.2 if x > 5.0 else 0.3
    stations = sorted(set(stations + [-7.0, LIP_X]), reverse=True)
    # the intake mouth: per side the bottom-half indices from the chine (tau 0) to the mouth's bottom corner
    lower = {side: [lower_index(ts, side, tau) for tau in TAUS + [1.0]] for side in (1, -1)}
    R0 = ring(LIP_X, ts=ts)
    mouth = {}
    for side in (1, -1):
        m = next(k for k, i in enumerate(lower[side]) if abs(R0[i].y) <= DSI_Y + 0.05)
        mouth[side] = lower[side][:m + 1]
    # the cowl ring W at the lip (its bottom half swept forward) and the inner ring N (the mouth's inner wall)
    W = [p.copy() for p in R0]
    for side in (1, -1):
        m = len(mouth[side]) - 1
        for k, i in enumerate(lower[side]):
            W[i].x = LIP_X + LIP_SWEEP * min(k / m, 1.0)
    N = [p.copy() for p in W]
    w, ht, hb, zc = sect(LIP_X)
    for side in (1, -1):
        idx = mouth[side]
        m = len(idx) - 1
        a, d = W[idx[0]], W[idx[-1]]
        # chine -> the roof's inner corner -> the bump on the body side -> the mouth's bottom corner
        path = [(0.0, Vector((a.y, a.z))), (0.35, Vector((side * (DSI_Y + 0.12), zc - 0.07))),
                (0.7, Vector((side * (DSI_Y + 0.05), (zc + d.z) / 2))), (1.0, Vector((d.y, d.z)))]
        for k, i in enumerate(idx):
            u = k / m
            for (u0, p0), (u1, p1) in zip(path[:-1], path[1:]):
                if u0 <= u <= u1:
                    yz = p0.lerp(p1, (u - u0) / (u1 - u0))
                    break
            N[i] = Vector((W[i].x, yz.x, yz.y))
    rings = [(s, W if s == LIP_X else ring(s, ts=ts)) for s in stations]
    # the skin, ring to ring (forward of the lip it meets the inner ring N, aft of it the cowl ring W)
    for (xa, a), (xb, b) in zip(rings[:-1], rings[1:]):
        if xb == LIP_X:
            b = N
        for i in range(n):
            j = (i + 1) % n
            C.face([a[i], a[j], b[j], b[i]], SKIN)
    # the intake mouth: a groove from the cowl lip W back into the duct and forward again to the inner wall N
    fs = [0.0, 0.06, 0.25, 0.5, 0.75, 0.94, 1.0]
    mats = ["Jet_Intake", "Jet_Intake", DARK, DARK, "Jet_Intake", "Jet_Intake"]
    for side in (1, -1):
        idx = mouth[side]
        rows = []
        for f in fs:
            row = []
            for i in idx:
                gap = (Vector((N[i].y, N[i].z)) - Vector((W[i].y, W[i].z))).length
                depth = 0.9 * math.sin(math.pi * f) ** 0.6 * min(1.0, gap / 0.12)
                p = W[i].lerp(N[i], f)
                row.append(Vector((W[i].x - depth, p.y, p.z)))
            rows.append(row)
        for r in range(len(fs) - 1):
            for k in range(len(idx) - 1):
                C.face([rows[r][k], rows[r][k + 1], rows[r + 1][k + 1], rows[r + 1][k]], mats[r])
        C.mark([W[i] for i in idx], 1.0)        # the cowl lip
        C.mark([N[i] for i in idx], 0.8)        # the inner (bump) edge
    # the nose tip, the chine creases, the tail rim
    tip = Vector((7.72, 0, -0.15))
    first = rings[0][1]
    for i in range(n):
        C.face([tip, first[(i + 1) % n], first[i]], SKIN)
    C.mark([tip], 1.0)
    for s, R in rings:
        for c in chine:
            C.mark([R[c]], 1.0 if s > CHINE_FWD_X else 0.5)
    last = rings[-1][1]
    C.face(list(reversed(last)), DARK)
    C.mark(last, 1.0)
    # the cockpit opening (the canopy and the tub fill it)
    dele = [f for f in C.P.bm.faces if 0.9 < f.calc_center_median().x < 3.85 and abs(f.calc_center_median().y) < 0.5
            and f.calc_center_median().z > 0.05]
    bmesh.ops.delete(C.P.bm, geom=dele, context="FACES")
    # wings: biconvex 4.5 % section, root LE (1.9, 1.2) .. tip LE (-1.13, 5.35); the LE line meets the chine at x ~1.45
    for side in (1, -1):
        lift_surface(C, side, 1.9, 5.3, 1.2, -1.13, 1.55, 5.35, -0.10, -0.02, 0.045, shoulder=True)
        # a small strake that carries the chine edge into the wing leading edge
        lift_surface(C, side, 2.25, 2.6, 1.55, 1.24, 1.9, 2.1, -0.10, -0.10, 0.04, ns=3)
    # tail booms either side of the nozzle: they carry the canted fins and the stabilisers
    for side in (1, -1):
        boom(C, side)
    # vertical tails, canted 25 deg outboard, the roots in the booms
    for side in (1, -1):
        fin(C, side)
    P = C.subdivide()
    # hard-surface details after the subdivision: the chin optical window (dark facets), a blade antenna, the dark
    # lift fan exhaust under the lower doors
    P.box((5.3, 0, bot_z(5.3, 0) - 0.02), (0.55, 0.36, 0.10), DARK)
    P.box((-2.6, 0, top_z(-2.6, 0) + 0.07), (0.35, 0.02, 0.16), SKIN)
    P.box((-0.1, 0, bot_z(-0.1, 0) + 0.005), (1.35, 1.05, 0.02), DARK)
    finish_weighted(P)


CHORD = [0.0, 0.03, 0.1, 0.2, 0.3, 0.42, 0.55, 0.68, 0.8, 0.9, 0.97, 1.0]   # support loops at 3 % and 97 %


def lift_surface(C, side, root_le, root_c, root_y, tip_le, tip_c, tip_y, zr, zt, thick, ns=6, shoulder=False):
    """a wing-like surface (the top and bottom rows share the LE / TE points); creased LE, TE and tip"""
    spans = [j / ns for j in range(ns + 1)]
    if shoulder:
        spans.extend([0.06, 0.12, 0.20, 0.26, 0.38, 0.44])
    if ns >= 4:
        spans.append(0.93)      # a support loop next to the tip
    spans = sorted(set(round(s, 4) for s in spans))
    top, bot = [], []
    for s in spans:
        le = root_le + (tip_le - root_le) * s
        ch = root_c + (tip_c - root_c) * s
        y = root_y + (tip_y - root_y) * s
        z = zr + (zt - zr) * s
        rt, rb = [], []
        for c in CHORD:
            xx = le - ch * c
            th = thick * ch * 2 * c * (1 - c) * (1.0 if c > 0.02 else 0.6)
            # Fade the upper shoulder into the wing. Keep the lower surface and rim fixed
            # so the separate underside panels and the sharp outline still meet.
            t = max(0.0, 1.0 - s / 0.46) if shoulder else 0.0
            crown = 0.63 * t * t * (3 - 2 * t) * (4 * c * (1 - c)) ** 1.5
            rt.append(Vector((xx, side * y, z + th + crown)))
            rb.append(Vector((xx, side * y, z - th)))
        top.append(rt)
        bot.append(rb)
    J, I = len(spans) - 1, len(CHORD) - 1
    for j in range(J):
        for i in range(I):
            C.face([top[j][i], top[j][i + 1], top[j + 1][i + 1], top[j + 1][i]], SKIN)
            C.face([bot[j][i], bot[j + 1][i], bot[j + 1][i + 1], bot[j][i + 1]], SKIN)
    for i in range(I):
        C.face([top[J][i], bot[J][i], bot[J][i + 1], top[J][i + 1]], SKIN)
    C.mark([r[0] for r in top], 1.0)
    C.mark([r[-1] for r in top], 1.0)
    C.mark(top[J] + bot[J], 1.0)


def boom(C, side):
    """a flat rounded box loft beside the engine (its top about flush with the aft fuselage), x -3.0 (inside the
    fuselage) .. -7.8, closed at the back"""
    yc, hy, zt, zb = 1.12, 0.33, 0.30, -0.24
    xs = [-3.0, -3.6, -4.2, -5.0, -5.8, -6.6, -7.3, -7.65, -7.8]
    sc = [0.35, 0.7, 0.95, 1.0, 1.0, 1.0, 0.84, 0.54, 0.30]
    k = 16
    rows = []
    for x, f in zip(xs, sc):
        zm, hz = (zt + zb) / 2, (zt - zb) / 2 * f
        row = []
        for i in range(k):
            t = 2 * math.pi * i / k
            c, s = math.cos(t), math.sin(t)
            row.append(Vector((x, side * (yc + hy * f * math.copysign(abs(c) ** 0.5, c)),
                               zm + (zt - zb) / 2 * (1 - f) * 0.3 + hz * math.copysign(abs(s) ** 0.35, s))))
        rows.append(row)
    for a, b in zip(rows[:-1], rows[1:]):
        for i in range(k):
            j = (i + 1) % k
            C.face([a[i], a[j], b[j], b[i]], SKIN)
    C.face(list(reversed(rows[-1])), SKIN)
    C.face(rows[0], SKIN)
    C.mark(rows[-1], 1.0)


def fin(C, side):
    cant = math.radians(25)
    spans = [0.0, 0.2, 0.4, 0.6, 0.8, 0.93, 1.0]
    nrm = Vector((0, side * math.cos(cant), -math.sin(cant)))
    rows = []
    for s in spans:
        span = 2.42 * s
        le = -4.25 - span * math.tan(math.radians(40))
        ch = 2.9 + (1.15 - 2.9) * s
        y0, z0 = side * (1.10 + span * math.sin(cant)), 0.24 + span * math.cos(cant)
        row = []
        for c in CHORD:
            th = 0.045 * ch * 2 * c * (1 - c)
            base = Vector((le - ch * c, y0, z0))
            row.append((base + nrm * th, base - nrm * th))
        rows.append(row)
    J, I = len(spans) - 1, len(CHORD) - 1
    for j in range(J):
        for i in range(I):
            a, b, c2, d = rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]
            C.face([a[0], b[0], c2[0], d[0]], SKIN)
            C.face([a[1], d[1], c2[1], b[1]], SKIN)
    for i in range(I):
        a, b = rows[J][i], rows[J][i + 1]
        C.face([a[0], a[1], b[1], b[0]], SKIN)
    C.mark([r[0][0] for r in rows] + [r[-1][0] for r in rows], 1.0)
    C.mark([p for pr in rows[J] for p in pr], 1.0)


def build_stabs():
    # all-moving horizontal stabilisers, pivot at 40 % root chord; the root sits inside the boom
    for side, nm in ((1, "StabL"), (-1, "StabR")):
        C = Cage("SM_F35B_" + nm)
        spans = [0.0, 0.25, 0.5, 0.75, 0.92, 1.0]
        top, bot = [], []
        for s in spans:
            y = 1.30 + (3.45 - 1.30) * s
            le = -5.35 - (y - 1.35) * math.tan(math.radians(42))
            ch = 2.6 + (0.95 - 2.6) * (y - 1.35) / 2.1
            rt, rb = [], []
            for c in CHORD:
                th = 0.04 * ch * 2 * c * (1 - c)
                rt.append(Vector((le - ch * c, side * y, -0.18 + th)))
                rb.append(Vector((le - ch * c, side * y, -0.18 - th)))
            top.append(rt)
            bot.append(rb)
        J, I = len(spans) - 1, len(CHORD) - 1
        for j in range(J):
            for i in range(I):
                C.face([top[j][i], top[j][i + 1], top[j + 1][i + 1], top[j + 1][i]], SKIN)
                C.face([bot[j][i], bot[j + 1][i], bot[j + 1][i + 1], bot[j][i + 1]], SKIN)
        for i in range(I):
            C.face([top[J][i], bot[J][i], bot[J][i + 1], top[J][i + 1]], SKIN)
        C.mark([r[0] for r in top] + [r[-1] for r in top], 1.0)
        C.mark(top[J] + bot[J], 1.0)
        P = C.subdivide()
        hp = pivot(nm, (-6.4, side * 1.35, -0.18))
        finish_weighted(P, pivot=hp)


def build():
    static_part("Body")
    build_body()
    build_stabs()
