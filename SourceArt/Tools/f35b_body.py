"""Phase 22a unit 'body': the fuselage, wings, LERX, canted vertical tails, intakes and the all-moving stabilisers.
Writes SM_F35B_Body, SM_F35B_StabL/R and F35B_parts_body.json."""
import math
from mathutils import Vector, Matrix
import bmesh
from f35b_common import *


def build_body():
    P = Part("SM_F35B_Body")
    n = 48
    stations = []
    x = 7.65
    while x > -7.0:
        stations.append(x)
        x -= 0.18 if x > 5.0 else 0.25
    stations.append(-7.0)
    rings = [ring(s, n) for s in stations]
    for a, b in zip(rings[:-1], rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            P.face([a[i], a[j], b[j], b[i]], SKIN)
    tip = Vector((7.72, 0, -0.15))
    for i in range(n):
        P.face([tip, rings[0][(i + 1) % n], rings[0][i]], SKIN)
    # tail: an annular face to the nozzle mount, dark inside
    P.face(list(reversed(rings[-1])), DARK)
    # the cockpit opening (the canopy and the tub fill it)
    dele = [f for f in P.bm.faces if 0.9 < f.calc_center_median().x < 3.85 and abs(f.calc_center_median().y) < 0.5
            and f.calc_center_median().z > 0.05]
    bmesh.ops.delete(P.bm, geom=dele, context="FACES")
    # wings: biconvex 4.5 % section, root LE (1.2, 1.6) .. tip LE (-1.13, 5.35)
    def surface(root_le, root_c, root_y, tip_le, tip_c, tip_y, zr, zt, thick, mside, cant=0.0, side=1):
        nc, ns = 12, 6
        top, bot = [], []
        for j in range(ns + 1):
            s = j / ns
            le = root_le + (tip_le - root_le) * s
            ch = root_c + (tip_c - root_c) * s
            y = root_y + (tip_y - root_y) * s
            z = zr + (zt - zr) * s
            rt, rb = [], []
            for i in range(nc + 1):
                c = i / nc
                xx = le - ch * c
                th = thick * ch * 2 * c * (1 - c) * (1.0 if c > 0.02 else 0.6)
                rt.append(Vector((xx, side * y, z + th)))
                rb.append(Vector((xx, side * y, z - th)))
            top.append(rt)
            bot.append(rb)
        for j in range(ns):
            for i in range(nc):
                P.face([top[j][i], top[j][i + 1], top[j + 1][i + 1], top[j + 1][i]], SKIN, flip=(side > 0))
                P.face([bot[j][i], bot[j + 1][i], bot[j + 1][i + 1], bot[j][i + 1]], SKIN, flip=(side > 0))
        for i in range(nc):
            P.face([top[ns][i], bot[ns][i], bot[ns][i + 1], top[ns][i + 1]], SKIN, flip=(side > 0))
    for side in (1, -1):
        surface(1.9, 5.3, 1.2, -1.13, 1.55, 5.35, -0.12, -0.02, 0.045, SKIN, side=side)
        # leading-edge root extension into the intake shoulder
        surface(2.6, 3.0, 1.2, 1.9, 2.6, 1.95, -0.10, -0.11, 0.05, SKIN, side=side)
    # vertical tails, canted 25 deg outboard (root (LE -4.3, y 1.15, z 0.55), 2.15 m span)
    for side in (1, -1):
        cant = math.radians(25)
        nc, ns = 10, 5
        rows = []
        for j in range(ns + 1):
            s = j / ns
            span = 2.15 * s
            le = -4.25 - span * math.tan(math.radians(40))
            ch = 2.9 + (1.15 - 2.9) * s
            y0 = side * (1.12 + span * math.sin(cant))
            z0 = 0.50 + span * math.cos(cant)
            row = []
            for i in range(nc + 1):
                c = i / nc
                th = 0.045 * ch * 2 * c * (1 - c)
                nrm = Vector((0, side * math.cos(cant), -math.sin(cant)))
                base = Vector((le - ch * c, y0, z0))
                row.append((base + nrm * th, base - nrm * th))
            rows.append(row)
        for j in range(ns):
            for i in range(nc):
                a, b, c2, d = rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]
                P.face([a[0], b[0], c2[0], d[0]], SKIN, flip=(side < 0))
                P.face([a[1], d[1], c2[1], b[1]], SKIN, flip=(side < 0))
        for i in range(nc):
            a, b = rows[ns][i], rows[ns][i + 1]
            P.face([a[0], a[1], b[1], b[0]], SKIN, flip=(side < 0))
    # intake mouths (caret, dark duct inside) and the diverterless bump
    for side in (1, -1):
        x0 = 2.55
        w, ht, hb, zc = sect(x0)
        yo, yi = side * (w + 0.02), side * (w - 0.55)
        lip = [Vector((x0, yi, 0.30)), Vector((x0 + 0.25, yo, 0.20)), Vector((x0 + 0.25, yo, -0.62)), Vector((x0, yi, -0.70))]
        P.face(lip, DARK, flip=(side < 0))
        P.box((x0 - 0.3, side * (w - 0.2), 0.1), (0.6, 0.35, 0.5), SKIN)
    # antenna / sensor bumps: the chin optical window (dark facets) and a blade antenna
    P.box((5.3, 0, -0.72), (0.55, 0.36, 0.12), DARK)
    P.box((-2.6, 0, 0.92), (0.35, 0.02, 0.16), SKIN)
    # main gear bays outline and the lift fan exhaust (dark, under the doors)
    P.box((-0.1, 0, -0.95), (1.35, 1.05, 0.02), DARK)
    P.finish()


def build_stabs():
    # all-moving horizontal stabilisers, pivot at 40 % root chord
    for side, nm in ((1, "StabL"), (-1, "StabR")):
        S = Part("SM_F35B_" + nm)
        nc, ns = 10, 4
        top, bot = [], []
        for j in range(ns + 1):
            s = j / ns
            y = 1.35 + (3.45 - 1.35) * s
            le = -5.35 - (y - 1.35) * math.tan(math.radians(42))
            ch = 2.6 + (0.95 - 2.6) * s
            rt, rb = [], []
            for i in range(nc + 1):
                c = i / nc
                th = 0.04 * ch * 2 * c * (1 - c)
                rt.append(Vector((le - ch * c, side * y, -0.18 + th)))
                rb.append(Vector((le - ch * c, side * y, -0.18 - th)))
            top.append(rt)
            bot.append(rb)
        for j in range(ns):
            for i in range(nc):
                S.face([top[j][i], top[j][i + 1], top[j + 1][i + 1], top[j + 1][i]], SKIN, flip=(side > 0))
                S.face([bot[j][i], bot[j + 1][i], bot[j + 1][i + 1], bot[j][i + 1]], SKIN, flip=(side > 0))
        for i in range(nc):
            S.face([top[ns][i], bot[ns][i], bot[ns][i + 1], top[ns][i + 1]], SKIN, flip=(side > 0))
        hp = pivot(nm, (-6.4, side * 1.35, -0.18))
        S.finish(pivot=hp)


def build():
    static_part("Body")
    build_body()
    build_stabs()
