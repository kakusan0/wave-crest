"""Phase 22a unit 'cockpit': the canopy, the cockpit tub with the panoramic display, the seat, stick and throttle.
Writes their FBX and F35B_parts_cockpit.json (also the pilot's eye and the screen centre)."""
import math
from mathutils import Vector, Matrix
import bmesh
from f35b_common import *


def build_canopy():
    P = Part("SM_F35B_Canopy")
    xs = [3.95, 3.6, 3.1, 2.5, 1.9, 1.4, 1.1, 0.85]
    wc = [0.06, 0.40, 0.55, 0.585, 0.585, 0.56, 0.48, 0.32]
    hc = [0.04, 0.34, 0.52, 0.60, 0.61, 0.58, 0.50, 0.30]
    n = 20
    rows = []
    for x, w, h in zip(xs, wc, hc):
        base = top_z(x, w) - 0.02
        row = []
        for i in range(n + 1):
            t = math.pi * i / n
            row.append(Vector((x, w * math.cos(t), base + h * math.sin(t))))
        rows.append(row)
    for a, b in zip(rows[:-1], rows[1:]):
        for i in range(n):
            P.face([a[i], b[i], b[i + 1], a[i + 1]], GLASS)
    # frame: the rim along both sills and the bow between the two transparencies (x 1.75), and the aft arch
    for k in range(len(xs) - 1):
        for side in (0, n):
            a, b = rows[k][side], rows[k + 1][side]
            P.box(((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2 + 0.02), (abs(a.x - b.x) + 0.02, 0.07, 0.07), SKIN)
    for xb in (1.75, 0.87):
        w = lerp_tab(xs, wc, xb)
        h = lerp_tab(xs, hc, xb)
        base = top_z(xb, w) - 0.02
        for i in range(n):
            t0, t1 = math.pi * i / n, math.pi * (i + 1) / n
            p0 = Vector((xb, w * math.cos(t0), base + h * math.sin(t0)))
            p1 = Vector((xb, w * math.cos(t1), base + h * math.sin(t1)))
            m = (p0 + p1) / 2
            P.box(m, (0.07, max(abs(p0.y - p1.y), 0.03) + 0.02, max(abs(p0.z - p1.z), 0.03) + 0.02), SKIN)
    hinge = pivot("Canopy", (3.95, 0, top_z(3.95, 0.06) - 0.02))
    P.finish(pivot=hinge)


def build_cockpit():
    P = Part("SM_F35B_Cockpit")
    PL, ST, MT, SC, HD = "Cockpit_Plastic", "Cockpit_Seat", "Cockpit_Metal", "Cockpit_Screen", "Cockpit_Handle"
    # tub: floor, side walls up to the sill, rear bulkhead (normals inward)
    P.box((2.35, 0, -0.62), (3.0, 1.02, 0.04), PL)
    for s in (1, -1):
        P.box((2.35, s * 0.52, -0.15), (3.0, 0.04, 0.95), PL)
        # side consoles (throttle on the left, stick on the right) with a few switch blocks
        P.box((2.05, s * 0.40, -0.22), (1.25, 0.22, 0.10), PL)
        for k in range(5):
            P.box((1.6 + k * 0.2, s * 0.40, -0.165), (0.12, 0.16, 0.02), MT)
        # canopy sill coaming
        P.box((2.35, s * 0.50, top_z(2.35, 0.5) - 0.04), (2.9, 0.08, 0.05), PL)
    P.box((0.92, 0, -0.1), (0.04, 1.02, 0.95), PL)
    # instrument panel: one wide panoramic screen (20 x 8 in = 0.508 x 0.203 m) in a bezel, tilted back 18 deg,
    # small standby display below, glare shield above
    tilt = Matrix.Rotation(math.radians(-18), 3, "Y")
    pc = Vector((2.62, 0, 0.10))
    P.box(pc + tilt @ Vector((0.03, 0, 0)), (0.05, 0.62, 0.29), PL, rot=tilt)
    P.box(pc + tilt @ Vector((-0.002, 0, 0)), (0.006, 0.508, 0.203), SC, rot=tilt)
    for k in range(8):
        # bezel keys along the bottom edge
        P.box(pc + tilt @ Vector((-0.01, -0.21 + k * 0.06, -0.125)), (0.02, 0.035, 0.018), MT, rot=tilt)
    P.box((2.66, 0, -0.10), (0.06, 0.16, 0.08), SC)
    P.box((2.85, 0, 0.27), (0.55, 0.70, 0.05), PL)
    P.box((2.95, 0, -0.08), (0.5, 0.68, 0.62), PL)
    # rudder pedals
    for s in (1, -1):
        P.box((3.15, s * 0.16, -0.45), (0.05, 0.11, 0.2), MT, rot=Matrix.Rotation(math.radians(-25), 3, "Y"))
    # ejection seat: pan, back reclined 18 deg, headbox, firing handle (yellow), side rails
    P.box((1.42, 0, -0.38), (0.48, 0.46, 0.10), ST)
    back = Matrix.Rotation(math.radians(18), 3, "Y")
    P.box(Vector((1.13, 0, 0.0)), (0.10, 0.46, 0.75), ST, rot=back)
    P.box(Vector((1.02, 0, 0.47)), (0.16, 0.36, 0.26), MT, rot=back)
    for s in (1, -1):
        P.box(Vector((1.08, s * 0.26, 0.05)), (0.08, 0.05, 1.1), MT, rot=back)
    P.box((1.62, 0, -0.32), (0.06, 0.16, 0.05), HD)
    P.finish(uv="box")
    # stick (right console) and throttle (left console): their own parts for the animation
    S = Part("SM_F35B_Stick")
    sp = pivot("Stick", (2.25, -0.40, -0.17))
    S.cyl((2.25, -0.40, -0.17), (2.25, -0.40, 0.02), 0.022, 0.02, 10, "Cockpit_Metal")
    S.box((2.26, -0.40, 0.07), (0.07, 0.05, 0.12), "Cockpit_Plastic")
    S.box((2.29, -0.40, 0.13), (0.03, 0.03, 0.02), "Cockpit_Metal")
    S.finish(pivot=sp, uv="box")
    T = Part("SM_F35B_Throttle")
    tp = pivot("Throttle", (2.0, 0.40, -0.17))
    T.box((2.0, 0.40, -0.12), (0.05, 0.05, 0.10), "Cockpit_Metal")
    T.box((2.02, 0.42, -0.04), (0.09, 0.07, 0.09), "Cockpit_Plastic")
    T.finish(pivot=tp, uv="box")
    pivot("Eye", (1.62, 0, 0.47))
    pivot("Screen", (2.618, 0, 0.10))



def build():
    static_part("Cockpit")
    build_canopy()
    build_cockpit()
    motion("Canopy", (-35, 0, 0), "Canopy")            # hinged at the front, the rear swings up
