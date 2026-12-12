"""Phase 22a unit 'stovl': every moving part of the STOVL system and the landing gear, each its own mesh with its pivot on
its hinge line. Writes their FBX and Content/CruiseShip/Jet/Data/F35B_parts_stovl.json. The how-to is
Prompts/Phase22/stovl_parts.md.

Parts (motion group in brackets, see f35b_common.write_pivots):
  FanDoor                 lift fan upper door, hinged at its rear edge, the front swings up 75 deg       [FanDoor]
  FanVane0..4             the vane box louvres under the fan, each on its own span-wise axis            [FanLow]
  FanLowL/R               lift fan lower doors, hinged at the outer edges, swing down 80 deg            [FanLow]
  AuxDoorL/R              auxiliary inlet doors behind the fan door, hinged at the rear, up 35 deg      [AuxInlet]
  NozzleA/B/C             the three-bearing swivel nozzle, a chain A -> B -> C, 3 x 31.67 = 95 deg down [Nozzle]
  RollDoorL/R             roll post doors under the wings, hinged outboard, down 70 deg                 [RollPost]
  BayDoorL/R              weapon bay doors, hinged outboard, down 85 deg                                [Bay]
  GearNose, GearL/R       struts with oleo, torque links and wheels; retract forward 90 deg             [Gear]
  GearDoorNL/NR, GearDoorL/R  gear bay doors: built OPEN (gear down), close when the gear is up        [Gear]
  StovlWells (static)     the dark openings under the doors: fan inlet with the fan, aux inlets, bays, gear wells
  RollPostL/R (static)    the roll post nozzles in the wings (seen when the doors open)

Everything is placed from top_z / bot_z (f35b_common) so that it follows the fuselage when the body unit changes it;
the wing underside mirrors the numbers of f35b_body.surface (wing_bot below).
"""
import math
from mathutils import Vector, Matrix
import bmesh
from f35b_common import *

UP = Vector((0, 0, 1))
METAL = "Cockpit_Metal"
LINER = "Jet_NozzleLiner"
INTAKE = "Jet_Intake"
SKIN_OFF = 0.012     # door outer surface stands this far off the skin (the RAM-taped seam reads as a step)
DOOR_T = 0.035       # door thickness (inner face 2.3 cm inside the skin: hidden while closed)
WELL_OFF = 0.004     # the dark openings lie this far off the skin, inside the closed door's volume
SUPPORT = 0.025      # support loop distance from every panel edge (keeps the shape under Subdivision Surface)


# ---------------------------------------------------------------- surfaces
def wing_bot(x, y):
    """underside of the main wing (the numbers of f35b_body.surface: root LE 1.9 / chord 5.3 / y 1.2 / z -0.12,
    tip LE -1.13 / chord 1.55 / y 5.35 / z -0.02, biconvex 4.5 %)"""
    s = min(max((abs(y) - 1.2) / (5.35 - 1.2), 0.0), 1.0)
    le = 1.9 + (-1.13 - 1.9) * s
    ch = 5.3 + (1.55 - 5.3) * s
    z = -0.12 + 0.10 * s
    c = min(max((le - x) / ch, 0.0), 1.0)
    return z - 0.045 * ch * 2 * c * (1 - c)


def surf(kind, x, y, off):
    """a point off the skin; off > 0 is outward (up on the top, down underneath)"""
    if kind == "top":
        return Vector((x, y, top_z(x, y) + off))
    if kind == "bot":
        return Vector((x, y, bot_z(x, y) - off))
    return Vector((x, y, wing_bot(x, y) - off))


def outward(kind):
    return UP.copy() if kind == "top" else -UP


# ---------------------------------------------------------------- faces with a wanted facing
def qf(P, pts, slot, want):
    f = P.face([Vector(p) for p in pts], slot)
    if f is None:
        return None
    f.normal_update()
    if f.normal.dot(want) < 0:
        f.normal_flip()
    return f


def spaced(n, edge):
    """0..1 in n steps plus support loops at 'edge' from both ends"""
    e = min(max(edge, 0.005), 0.2)
    vals = {0.0, e, 1.0 - e, 1.0}
    for i in range(1, n):
        t = i / n
        if e * 1.5 < t < 1 - e * 1.5:
            vals.add(t)
    return sorted(vals)


def panel(P, kind, plan, nu, nv, lu, lv, outer=SKIN, inner=INTAKE, wall=DARK, off=SKIN_OFF, thick=DOOR_T,
          ribs=(), rib_depth=0.045, rib_t=0.012):
    """a door: plan(u, v) -> (x, y) over [0,1]^2, outer skin, inner face, closed edge walls (a solid),
    support loops at SUPPORT from every edge, and stiffening ribs on the inner face: ribs = [("u", v0) | ("v", u0)]"""
    us, vs = spaced(nu, SUPPORT / lu), spaced(nv, SUPPORT / lv)
    O = [[surf(kind, *plan(u, v), off) for v in vs] for u in us]
    I = [[surf(kind, *plan(u, v), off - thick) for v in vs] for u in us]
    out = outward(kind)
    for i in range(len(us) - 1):
        for j in range(len(vs) - 1):
            qf(P, [O[i][j], O[i + 1][j], O[i + 1][j + 1], O[i][j + 1]], outer, out)
            qf(P, [I[i][j], I[i + 1][j], I[i + 1][j + 1], I[i][j + 1]], inner, -out)
    cx, cy = plan(0.5, 0.5)
    ctr = Vector((cx, cy, 0))

    def side(a, b, c, d):
        m = (a + b + c + d) / 4
        w = Vector((m.x - ctr.x, m.y - ctr.y, 0))
        qf(P, [a, b, c, d], wall, w if w.length > 1e-6 else Vector((1, 0, 0)))
    for i in range(len(us) - 1):
        side(O[i][0], O[i + 1][0], I[i + 1][0], I[i][0])
        side(O[i][-1], O[i + 1][-1], I[i + 1][-1], I[i][-1])
    for j in range(len(vs) - 1):
        side(O[0][j], O[0][j + 1], I[0][j + 1], I[0][j])
        side(O[-1][j], O[-1][j + 1], I[-1][j + 1], I[-1][j])
    for axis, t0 in ribs:
        line = [plan(u, t0) for u in spaced(nu, 0.08)] if axis == "u" else [plan(t0, v) for v in spaced(nv, 0.08)]
        rib(P, kind, line, off - thick, rib_depth, rib_t)


def rib(P, kind, line, off, depth, t):
    """a thin wall standing on the inner face of a door along the (x, y) polyline"""
    inn = -outward(kind)
    for (x0, y0), (x1, y1) in zip(line[:-1], line[1:]):
        d = Vector((x1 - x0, y1 - y0, 0))
        if d.length < 1e-6:
            continue
        s = Vector((-d.y, d.x, 0)).normalized() * (t / 2)
        a0, a1 = surf(kind, x0, y0, off), surf(kind, x1, y1, off)
        b0, b1 = a0 + inn * depth, a1 + inn * depth
        for sg in (1, -1):
            qf(P, [a0 + s * sg, a1 + s * sg, b1 + s * sg, b0 + s * sg], INTAKE, s * sg)
        qf(P, [b0 + s, b1 + s, b1 - s, b0 - s], INTAKE, inn)
    for k, (x, y) in ((0, line[0]), (-1, line[-1])):
        x2, y2 = line[1] if k == 0 else line[-2]
        d = Vector((x - x2, y - y2, 0)).normalized()
        s = Vector((-d.y, d.x, 0)) * (t / 2)
        a = surf(kind, x, y, off)
        b = a + inn * depth
        qf(P, [a + s, a - s, b - s, b + s], INTAKE, d)


def patch(P, kind, plan, nu, nv, off, slot):
    """a one-sided surface on the skin (the dark openings), facing outward"""
    out = outward(kind)
    us, vs = [i / nu for i in range(nu + 1)], [j / nv for j in range(nv + 1)]
    G = [[surf(kind, *plan(u, v), off) for v in vs] for u in us]
    for i in range(nu):
        for j in range(nv):
            qf(P, [G[i][j], G[i + 1][j], G[i + 1][j + 1], G[i][j + 1]], slot, out)


def chev(x0, x1, y0, y1, ymid=None, k0=0.0, k1=0.0):
    """planform: u along x from the rear edge x0 to the front edge x1, v across y0..y1; the edges are chevrons
    (k0 / k1 push the rear / front edge outward by k at ymid), the saw-tooth edges of the real doors"""
    ym = (y0 + y1) / 2 if ymid is None else ymid
    half = max(abs(y1 - ym), abs(y0 - ym), 1e-6)

    def plan(u, v):
        y = y0 + (y1 - y0) * v
        q = 1 - abs(y - ym) / half
        xr = x0 - k0 * q
        xf = x1 + k1 * q
        return (xr + (xf - xr) * u, y)
    return plan


# ---------------------------------------------------------------- bodies of revolution
def basis(axis):
    ax = Vector(axis).normalized()
    up = Vector((0, 0, 1)) if abs(ax.z) < 0.9 else Vector((1, 0, 0))
    u = ax.cross(up).normalized()
    return ax, u, ax.cross(u)


def revolve(P, c, axis, prof, seg, slot, mode="out", loop=None, aoff=None):
    """rings of radius r at a along the axis from c: prof = [(a, r), ...].
    mode: "out"/"in" (facing away from / toward the axis), "aft"/"fwd" (along +axis / -axis), "loop" (closed profile
    around loop = (a, r): facing away from it). aoff(theta) shifts the LAST ring along the axis (serrated edges)."""
    c = Vector(c)
    ax, u, w = basis(axis)
    ts = [2 * math.pi * i / seg for i in range(seg)]
    rings = []
    for k, (a, r) in enumerate(prof):
        ring_ = []
        for t in ts:
            aa = a + (aoff(t) if (aoff and k == len(prof) - 1) else 0.0)
            ring_.append(c + ax * aa + (u * math.cos(t) + w * math.sin(t)) * r)
        rings.append(ring_)

    def want(fc, t):
        rad = (fc - c) - ax * (fc - c).dot(ax)
        if mode == "out":
            return rad
        if mode == "in":
            return -rad
        if mode == "aft":
            return ax.copy()
        if mode == "fwd":
            return -ax
        d = u * math.cos(t) + w * math.sin(t)
        return fc - (c + ax * loop[0] + d * loop[1])
    nk = len(prof) if mode == "loop" else len(prof) - 1
    for k in range(nk):
        k2 = (k + 1) % len(prof)
        for i in range(seg):
            j = (i + 1) % seg
            pts = [rings[k][i], rings[k][j], rings[k2][j], rings[k2][i]]
            if prof[k][1] < 1e-4:
                pts = [rings[k][i], rings[k2][j], rings[k2][i]]
            elif prof[k2][1] < 1e-4:
                pts = [rings[k][i], rings[k][j], rings[k2][i]]
            fc = sum(pts, Vector()) / len(pts)
            qf(P, pts, slot, want(fc, ts[i] + math.pi / seg))
    return rings


def tube(P, a, b, r, seg, slot):
    """closed cylinder from point a to point b"""
    a, b = Vector(a), Vector(b)
    L = (b - a).length
    revolve(P, a, b - a, [(0, 0.0), (0, r), (L, r), (L, 0.0)], seg, slot, mode="loop", loop=(L / 2, 0.0))


def wheel(P, c, axis, R, wdt, rim_slot=METAL):
    """tyre (rounded section) on a rim with a dished hub, axis along 'axis' (unit), centred on c"""
    h = wdt / 2
    ri = R * 0.62
    prof = [(-h * 0.85, ri), (-h, ri + 0.03), (-h, R - 0.06), (-h * 0.8, R - 0.015), (-h * 0.4, R), (h * 0.4, R),
            (h * 0.8, R - 0.015), (h, R - 0.06), (h, ri + 0.03), (h * 0.85, ri)]
    revolve(P, c, axis, prof, 28, TIRE, mode="loop", loop=(0.0, (ri + R) / 2))
    hub = [(-h * 0.85, 0.0), (-h * 0.85, ri * 0.35), (-h * 0.95, ri * 0.8), (-h * 0.85, ri), (h * 0.85, ri),
           (h * 0.95, ri * 0.8), (h * 0.85, ri * 0.35), (h * 0.85, 0.0)]
    revolve(P, c, axis, hub, 20, rim_slot, mode="loop", loop=(0.0, ri * 0.4))


def crease_and_finish(P, pivot_pt, uv="atlas", rot_back=None, deg=50.0):
    """merge, then crease the hard edges (the support loops keep the rest round under subdivision) and export"""
    bm = P.bm
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    cr = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
    for e in bm.edges:
        if len(e.link_faces) != 2 or math.degrees(e.calc_face_angle(0)) > deg:
            e[cr] = 1.0
    return P.finish(pivot=pivot_pt, uv=uv, recalc=False, rot_back=rot_back)


# ---------------------------------------------------------------- lift fan, aux inlets, lower doors, vanes
FAN_X1, FAN_XF, FAN_HW = -1.05, 0.78, 0.62     # fan door: hinge x, front edge x (centre), half width
FAN_C, FAN_R = (-0.13, 0.0), 0.52              # the fan (50 in) under it
LOW_X0, LOW_X1, LOW_HW = -0.78, 0.58, 0.53     # lower opening
VANES = [-0.58, -0.34, -0.10, 0.14, 0.38]      # vane chord centres (x)
VANE_C = 0.22


def build_fan():
    D = Part("SM_F35B_FanDoor")
    plan = chev(FAN_X1, FAN_XF - 0.18, -FAN_HW, FAN_HW, k1=0.18)
    panel(D, "top", plan, 8, 8, FAN_XF - FAN_X1, 2 * FAN_HW, ribs=[("u", 0.2), ("u", 0.5), ("u", 0.8), ("v", 0.35), ("v", 0.7)],
          rib_depth=0.05)
    # two hinge knuckles at the rear edge and the actuator lug (seen when open)
    for y in (-0.42, 0.42):
        D.box((FAN_X1 + 0.05, y, top_z(FAN_X1, y) - 0.04), (0.10, 0.08, 0.05), METAL)
    D.box((FAN_X1 + 0.35, 0, top_z(FAN_X1 + 0.35, 0) - 0.06), (0.14, 0.05, 0.06), METAL)
    hinge = pivot("FanDoor", (FAN_X1, 0, top_z(FAN_X1, 0) + SKIN_OFF - DOOR_T / 2))
    crease_and_finish(D, hinge)

    for side, nm in ((1, "AuxDoorL"), (-1, "AuxDoorR")):
        A = Part("SM_F35B_" + nm)
        y0, y1 = sorted((side * 0.18, side * 0.48))
        panel(A, "top", chev(-1.85, -1.33, y0, y1, k1=0.07), 4, 3, 0.55, 0.30, ribs=[("u", 0.5)], rib_depth=0.03, rib_t=0.01)
        hp = pivot(nm, (-1.85, side * 0.33, top_z(-1.85, 0.33) + SKIN_OFF - DOOR_T / 2))
        crease_and_finish(A, hp)

    for side, nm in ((1, "FanLowL"), (-1, "FanLowR")):
        L = Part("SM_F35B_" + nm)
        y0, y1 = sorted((side * 0.006, side * LOW_HW))
        # the two doors together make a V at the front and the back (pointing out at the centre line)
        plan = chev(LOW_X0 + 0.12, LOW_X1 - 0.12, y0, y1, ymid=0.0, k0=0.12, k1=0.12)
        panel(L, "bot", plan, 6, 4, LOW_X1 - LOW_X0, LOW_HW, ribs=[("u", 0.5), ("v", 0.33), ("v", 0.66)], rib_depth=0.04)
        xm = (LOW_X0 + LOW_X1) / 2
        hp = pivot(nm, (xm, side * LOW_HW, bot_z(xm, LOW_HW) - SKIN_OFF + DOOR_T / 2))
        crease_and_finish(L, hp)

    # vane box louvres: lens-section blades spanning y, each turning about its own span-wise axis
    for k, xc in enumerate(VANES):
        V = Part("SM_F35B_FanVane%d" % k)
        zc = bot_z(xc, 0) + 0.025
        hy = LOW_HW - 0.05
        sec = [(-VANE_C / 2, 0.0), (-VANE_C / 4, 0.006), (VANE_C / 4, 0.007), (VANE_C / 2, 0.0), (VANE_C / 4, -0.005), (-VANE_C / 4, -0.004)]
        rows = [[Vector((xc + dx, y, zc + dz)) for dx, dz in sec] for y in (-hy, -hy + SUPPORT, hy - SUPPORT, hy)]
        n = len(sec)
        for a, b in zip(rows[:-1], rows[1:]):
            for i in range(n):
                j = (i + 1) % n
                m = (a[i] + a[j]) / 2
                qf(V, [a[i], a[j], b[j], b[i]], INTAKE, Vector((m.x - xc, 0, m.z - zc)))
        for row, s in ((rows[0], -1), (rows[-1], 1)):
            qf(V, row, INTAKE, Vector((0, s, 0)))
        hp = pivot("FanVane%d" % k, (xc, 0, zc))
        crease_and_finish(V, hp, uv="box")


# ---------------------------------------------------------------- three-bearing swivel nozzle
J1 = -7.0                                   # the engine flange at the end of the fuselage
LA, LB, LC = 0.36, 0.34, 0.40               # segment lengths
RJ = [0.55, 0.545, 0.535]                   # bearing radii at J1, J2, J3
R_EXIT = 0.48
LINER_T = 0.035
ZONE = 36.0                                 # the spherical bearing band (deg): > the 31.67 deg each joint turns
NOZ_STEP = round(95.0 / 3, 3)


def zone(r, a0, aft, n=4):
    """points of a sphere band of radius r around the joint at a0, from the equator to ZONE deg (aft or forward)"""
    pts = []
    for i in range(n + 1):
        lam = math.radians(ZONE * i / n)
        pts.append((a0 + (1 if aft else -1) * r * math.sin(lam), r * math.cos(lam)))
    return pts


def nozzle_segment(P, c, L, r0, r1, front_zone, aft_zone):
    """outer skin, ceramic liner and the bearing bands of one segment; c is its front joint, the axis points aft.
    The bands are spheres around the joint centre, so the segment can turn about the joint without opening a gap."""
    axis = (-1, 0, 0)
    for r_off, slot, mode in ((0.0, NOZZLE, "out"), (LINER_T, LINER, "in")):
        a, b = r0 - r_off, r1 - r_off
        prof = []
        if front_zone:
            prof += list(reversed(zone(a, 0.0, False)))[:-1]
        prof += [(0.0, a), (L, b)]
        if aft_zone:
            prof += zone(b, L, True)[1:]
        revolve(P, c, axis, prof, 32, slot, mode=mode)
    lam = math.radians(ZONE)
    if front_zone:   # close the band rims (outer to liner)
        revolve(P, c, axis, [(-r0 * math.sin(lam), r0 * math.cos(lam)), (-(r0 - LINER_T) * math.sin(lam), (r0 - LINER_T) * math.cos(lam))],
                32, NOZZLE, mode="fwd")
    if aft_zone:
        revolve(P, c, axis, [(L + r1 * math.sin(lam), r1 * math.cos(lam)), (L + (r1 - LINER_T) * math.sin(lam), (r1 - LINER_T) * math.cos(lam))],
                32, NOZZLE, mode="aft")
    # the raised bearing race just behind the front joint
    rr = r0 + 0.012
    revolve(P, c, axis, [(0.03, r0), (0.03, rr), (0.07, rr), (0.07, r0 - 0.001)], 32, NOZZLE, mode="out")


def build_nozzle():
    J2, J3 = J1 - LA, J1 - LA - LB
    A = Part("SM_F35B_NozzleA")
    nozzle_segment(A, (J1, 0, 0), LA, RJ[0], RJ[1], True, True)
    # deep inside: the turbine face and the tail cone (dark), so the duct never shows a hole
    revolve(A, (J1, 0, 0), (-1, 0, 0), [(-0.05, 0.0), (-0.05, RJ[0] - LINER_T)], 24, DARK, mode="aft")
    revolve(A, (J1, 0, 0), (-1, 0, 0), [(-0.04, 0.22), (0.12, 0.15), (0.26, 0.0)], 20, DARK, mode="out")
    pa = pivot("NozzleA", (J1, 0, 0))
    crease_and_finish(A, pa, uv="box")

    B = Part("SM_F35B_NozzleB")
    nozzle_segment(B, (J2, 0, 0), LB, RJ[1], RJ[2], False, True)
    pb = pivot("NozzleB", (J2, 0, 0))
    crease_and_finish(B, pb, uv="box")

    C = Part("SM_F35B_NozzleC")
    nozzle_segment(C, (J3, 0, 0), LC, RJ[2], R_EXIT, False, False)
    # serrated exit lip (outer -> liner) and the overlapping petals on the last 0.28 m
    npet = 14
    serr = lambda t: 0.05 * abs(((t * npet / (2 * math.pi)) % 1.0) * 2 - 1)
    o = revolve(C, (J3, 0, 0), (-1, 0, 0), [(LC, R_EXIT), (LC, R_EXIT + 0.003)], 56, NOZZLE, mode="out", aoff=serr)
    i = revolve(C, (J3, 0, 0), (-1, 0, 0), [(LC, R_EXIT - LINER_T), (LC, R_EXIT - LINER_T)], 56, LINER, mode="in", aoff=serr)
    for k in range(56):
        j = (k + 1) % 56
        qf(C, [o[-1][k], o[-1][j], i[-1][j], i[-1][k]], NOZZLE, Vector((-1, 0, 0)))
    for k in range(npet):
        t0 = 2 * math.pi * (k + 0.06) / npet
        t1 = 2 * math.pi * (k + 0.94) / npet
        tm = (t0 + t1) / 2
        pts = []
        for a in (LC - 0.28, LC - 0.02):
            ra = RJ[2] + (R_EXIT - RJ[2]) * (a / LC) + 0.006
            pts.append([Vector((J3 - a, ra * math.cos(t), ra * math.sin(t))) for t in (t0, t1)])
        rt = R_EXIT + 0.006
        ptip = Vector((J3 - LC - 0.03, rt * math.cos(tm), rt * math.sin(tm)))
        rad = Vector((0, math.cos(tm), math.sin(tm)))
        qf(C, [pts[0][0], pts[0][1], pts[1][1], pts[1][0]], NOZZLE, rad)
        qf(C, [pts[1][0], pts[1][1], ptip], NOZZLE, rad)
    pc = pivot("NozzleC", (J3, 0, 0))
    crease_and_finish(C, pc, uv="box")
    PIVOTS["NozzleB_onNozzleA"] = [round((J2 - J1) * 100, 1), 0.0, 0.0]
    PIVOTS["NozzleC_onNozzleB"] = [round((J3 - J2) * 100, 1), 0.0, 0.0]
    # a marker (no mesh): the exit centre, at rest in the aircraft frame and relative to NozzleC (for the effects)
    pivot("NozzleExit", (J3 - LC, 0, 0))
    PIVOTS["NozzleExit_onNozzleC"] = [round(-LC * 100, 1), 0.0, 0.0]


# ---------------------------------------------------------------- roll posts
ROLL_X, ROLL_Y0, ROLL_Y1 = -1.6, 3.40, 3.72


def build_roll():
    for side, nm in ((1, "L"), (-1, "R")):
        R = Part("SM_F35B_RollDoor" + nm)
        y0, y1 = sorted((side * ROLL_Y0, side * ROLL_Y1))
        panel(R, "wing", chev(ROLL_X - 0.20, ROLL_X + 0.20, y0, y1, k0=0.05, k1=0.05), 4, 3, 0.5, ROLL_Y1 - ROLL_Y0,
              ribs=[("u", 0.5)], rib_depth=0.025, rib_t=0.01, thick=0.03)
        hp = pivot("RollDoor" + nm, (ROLL_X, side * ROLL_Y1, wing_bot(ROLL_X, ROLL_Y1) - SKIN_OFF + 0.015))
        crease_and_finish(R, hp)
        # the roll post nozzle inside (static): a ring, the dark throat and its vane slats
        N = Part("SM_F35B_RollPost" + nm)
        yc = side * (ROLL_Y0 + ROLL_Y1) / 2
        z = wing_bot(ROLL_X, yc) - WELL_OFF
        c = (ROLL_X, yc, z)
        revolve(N, c, (0, 0, 1), [(0.0, 0.0), (0.0, 0.10)], 20, DARK, mode="fwd")
        revolve(N, c, (0, 0, 1), [(0.0, 0.10), (0.0, 0.135)], 20, NOZZLE, mode="fwd")
        for k in range(-2, 3):
            N.box((ROLL_X + k * 0.035, yc, z - 0.0015), (0.008, 0.19, 0.003), NOZZLE)   # stays inside the closed door
        static_part("RollPost" + nm)
        crease_and_finish(N, (0, 0, 0), uv="box")


# ---------------------------------------------------------------- weapon bays
BAY_X0, BAY_X1, BAY_Y0, BAY_Y1 = -2.80, -0.40, 0.52, 1.13


def build_bays():
    for side, nm in ((1, "BayDoorL"), (-1, "BayDoorR")):
        B = Part("SM_F35B_" + nm)
        y0, y1 = sorted((side * BAY_Y0, side * BAY_Y1))
        panel(B, "bot", chev(BAY_X0 + 0.1, BAY_X1 - 0.1, y0, y1, k0=0.1, k1=0.1), 10, 4, BAY_X1 - BAY_X0, BAY_Y1 - BAY_Y0,
              ribs=[("u", 0.3), ("u", 0.7), ("v", 0.2), ("v", 0.4), ("v", 0.6), ("v", 0.8)], rib_depth=0.04)
        xm = (BAY_X0 + BAY_X1) / 2
        hp = pivot(nm, (xm, side * BAY_Y1, bot_z(xm, BAY_Y1) - SKIN_OFF + DOOR_T / 2))
        crease_and_finish(B, hp)


# ---------------------------------------------------------------- landing gear
GEAR = {  # name: pivot (trunnion, inside the fuselage), axle centre, wheel radius, tyre width, wheel y offsets
    "GearNose": ((4.60, 0.0, -0.22), (4.54, 0.0, -1.55), 0.30, 0.16, (0.13, -0.13)),
    "GearL": ((-1.30, 1.32, -0.30), (-1.25, 1.32, -1.47), 0.38, 0.24, (0.26,)),
    "GearR": ((-1.30, -1.32, -0.30), (-1.25, -1.32, -1.47), 0.38, 0.24, (-0.26,)),
}
GDOOR = {  # name: x0, x1, y inner, y hinge (outer)
    "GearDoorNL": (4.15, 5.35, 0.015, 0.30),
    "GearDoorNR": (4.15, 5.35, -0.015, -0.30),
    "GearDoorL": (-1.55, -0.05, 1.27, 1.86),
    "GearDoorR": (-1.55, -0.05, -1.27, -1.86),
}


def build_gear():
    for nm, (pv, ax, R, wdt, offs) in GEAR.items():
        G = Part("SM_F35B_" + nm)
        pv, ax = Vector(pv), Vector(ax)
        nose = nm == "GearNose"
        r_up, r_pis = (0.07, 0.045) if nose else (0.085, 0.055)
        knee = Vector((ax.x, pv.y, -1.05 if nose else -1.0))
        tube(G, pv, knee + Vector((0, 0, -0.05)), r_up, 16, INTAKE)            # oleo cylinder (white-grey)
        tube(G, knee, ax + Vector((0, 0, 0.04)), r_pis, 14, METAL)            # chrome piston
        revolve(G, knee, (0, 0, 1), [(-0.04, r_up + 0.012), (0.04, r_up + 0.012)], 16, INTAKE, mode="out")  # gland nut
        # torque links (a V on the front of the oleo)
        G.box((knee.x + 0.07, pv.y, knee.z - 0.08), (0.05, 0.04, 0.2), METAL, rot=Matrix.Rotation(math.radians(-25), 3, "Y"))
        G.box((knee.x + 0.07, pv.y, knee.z - 0.28), (0.05, 0.04, 0.2), METAL, rot=Matrix.Rotation(math.radians(25), 3, "Y"))
        # drag brace up into the bay (inside the fuselage once the gear swings forward)
        tube(G, pv + Vector((0, 0, -0.55)), Vector((pv.x + 0.75, pv.y, pv.z - 0.10)), 0.035, 10, INTAKE)
        # axle and wheels
        ys = [ax.y + o for o in offs]
        lo, hi = min(ys + [ax.y]) - 0.02, max(ys + [ax.y]) + 0.02
        tube(G, (ax.x, lo, ax.z), (ax.x, hi, ax.z), 0.04, 12, METAL)
        G.box((ax.x, ax.y, ax.z + 0.06), (0.14, 0.12, 0.14), METAL)              # axle fork / steering collar
        for y in ys:
            wheel(G, Vector((ax.x, y, ax.z)), Vector((0, 1, 0)), R, wdt)
        if nose:
            G.box((knee.x + 0.09, pv.y, knee.z + 0.12), (0.06, 0.12, 0.08), METAL)   # landing / taxi light housing
            G.box((knee.x + 0.125, pv.y, knee.z + 0.12), (0.012, 0.10, 0.06), GLASS)
        hp = pivot(nm, tuple(pv))
        crease_and_finish(G, hp, uv="box")

    for nm, (x0, x1, yi, yo) in GDOOR.items():
        D = Part("SM_F35B_" + nm)
        y0, y1 = sorted((yi, yo))
        panel(D, "bot", chev(x0 + 0.06, x1 - 0.06, y0, y1, k0=0.06, k1=0.06), 6, 3, x1 - x0, abs(yo - yi),
              ribs=[("u", 0.5)], rib_depth=0.03, rib_t=0.01)
        xm = (x0 + x1) / 2
        hp = pivot(nm, (xm, yo, bot_z(xm, yo) - SKIN_OFF + DOOR_T / 2))
        # built open (gear down): hanging straight down from the outer hinge; the Gear group closes it
        s = 1 if yo > 0 else -1
        crease_and_finish(D, hp, rot_back=Matrix.Rotation(math.radians(90 * s), 3, "X"))


# ---------------------------------------------------------------- the dark openings and the fan (static)
def build_wells():
    W = Part("SM_F35B_StovlWells")
    # lift fan inlet, inset from the door outline, with the fan: hub, 22 blades, the stator ring
    patch(W, "top", chev(FAN_X1 + 0.03, FAN_XF - 0.18 - 0.03, -FAN_HW + 0.03, FAN_HW - 0.03, k1=0.16), 8, 8, WELL_OFF, DARK)
    cx, cy = FAN_C
    nb = 22
    for k in range(nb):
        t0 = 2 * math.pi * k / nb
        pts = []
        for r, w, sk in ((0.16, 0.10, 0.0), (FAN_R, 0.05, 0.12)):
            for d in (-w, w):
                t = t0 + d + sk
                pts.append(surf("top", cx + r * math.cos(t), cy + r * math.sin(t), WELL_OFF + 0.003 + (0.002 if d > 0 else 0)))
        qf(W, [pts[0], pts[1], pts[3], pts[2]], METAL, UP)

    def ring_pts(r, off):
        return [surf("top", cx + r * math.cos(2 * math.pi * i / 32), cy + r * math.sin(2 * math.pi * i / 32), off) for i in range(32)]
    hub = ring_pts(0.16, WELL_OFF + 0.006)
    ctr = surf("top", cx, cy, WELL_OFF + 0.008)
    for i in range(32):
        qf(W, [ctr, hub[i], hub[(i + 1) % 32]], INTAKE, UP)
    ri, ro = ring_pts(FAN_R + 0.005, WELL_OFF + 0.002), ring_pts(FAN_R + 0.035, WELL_OFF + 0.002)
    for i in range(32):
        j = (i + 1) % 32
        qf(W, [ri[i], ri[j], ro[j], ro[i]], INTAKE, UP)
    # auxiliary inlets
    for side in (1, -1):
        y0, y1 = sorted((side * 0.20, side * 0.46))
        patch(W, "top", chev(-1.82, -1.36, y0, y1, k1=0.06), 3, 2, WELL_OFF, DARK)
    # lift fan exhaust (under the lower doors)
    patch(W, "bot", chev(LOW_X0 + 0.14, LOW_X1 - 0.14, -LOW_HW + 0.02, LOW_HW - 0.02, ymid=0.0, k0=0.11, k1=0.11), 6, 6, WELL_OFF, DARK)
    # weapon bays, with two light-grey rails (the launcher tracks)
    for side in (1, -1):
        y0, y1 = sorted((side * (BAY_Y0 + 0.03), side * (BAY_Y1 - 0.03)))
        patch(W, "bot", chev(BAY_X0 + 0.13, BAY_X1 - 0.13, y0, y1, k0=0.08, k1=0.08), 8, 3, WELL_OFF, DARK)
        for yr in (0.72, 0.95):
            a, b = sorted((side * yr - 0.015, side * yr + 0.015))
            patch(W, "bot", chev(BAY_X0 + 0.3, BAY_X1 - 0.3, a, b), 6, 1, WELL_OFF + 0.002, INTAKE)
    # gear wells
    for nm, (x0, x1, yi, yo) in GDOOR.items():
        y0, y1 = sorted((yi, yo))
        patch(W, "bot", chev(x0 + 0.08, x1 - 0.08, y0 + 0.02, y1 - 0.02, k0=0.05, k1=0.05), 5, 2, WELL_OFF, DARK)
    static_part("StovlWells")
    crease_and_finish(W, (0, 0, 0))


# ---------------------------------------------------------------- motions (Unreal degrees [pitch, yaw, roll] at group = 1)
def motions():
    motion("FanDoor", (75, 0, 0), "FanDoor")            # rear hinge: the front swings up (real door: about 70 deg and more)
    for k in range(len(VANES)):
        motion("FanVane%d" % k, (70, 0, 0), "FanLow")   # flat (closed box) -> nearly vertical, lower edge aft
    motion("FanLowL", (0, 0, 80), "FanLow")             # outer hinges: the inner edges swing down
    motion("FanLowR", (0, 0, -80), "FanLow")
    motion("AuxDoorL", (35, 0, 0), "AuxInlet")
    motion("AuxDoorR", (35, 0, 0), "AuxInlet")
    motion("NozzleA", (NOZ_STEP, 0, 0), "Nozzle")       # 3 x 31.67 = 95 deg down at full
    motion("NozzleB", (NOZ_STEP, 0, 0), "Nozzle", parent="NozzleA")
    motion("NozzleC", (NOZ_STEP, 0, 0), "Nozzle", parent="NozzleB")
    motion("RollDoorL", (0, 0, 70), "RollPost")
    motion("RollDoorR", (0, 0, -70), "RollPost")
    motion("BayDoorL", (0, 0, 85), "Bay")
    motion("BayDoorR", (0, 0, -85), "Bay")
    for nm in GEAR:
        motion(nm, (90, 0, 0), "Gear")                  # retracted: the strut swings forward into its bay
    motion("GearDoorNL", (0, 0, -90), "Gear")           # built open; the gear-up group closes them
    motion("GearDoorNR", (0, 0, 90), "Gear")
    motion("GearDoorL", (0, 0, -90), "Gear")
    motion("GearDoorR", (0, 0, 90), "Gear")


def build():
    build_fan()
    build_nozzle()
    build_roll()
    build_bays()
    build_gear()
    build_wells()
    motions()
