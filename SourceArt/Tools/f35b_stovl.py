"""Phase 22a unit 'stovl': the lift fan doors, auxiliary inlet doors, fan lower doors, weapon bay doors, roll post doors,
the three-bearing swivel nozzle and the landing gear. Writes their FBX and F35B_parts_stovl.json."""
import math
from mathutils import Vector, Matrix
import bmesh
from f35b_common import *


def build_doors():
    # lift fan door (top, hinged at its rear edge), the two auxiliary inlet doors behind it
    D = Part("SM_F35B_FanDoor")
    x0, x1, hw = 0.75, -1.05, 0.62
    n = 8
    rows = []
    for i in range(n + 1):
        x = x1 + (x0 - x1) * i / n
        row = []
        for k in range(7):
            y = -hw + 2 * hw * k / 6
            row.append(Vector((x, y, top_z(x, y) + 0.015)))
        rows.append(row)
    for a, b in zip(rows[:-1], rows[1:]):
        for k in range(6):
            D.face([a[k], a[k + 1], b[k + 1], b[k]], SKIN, flip=True)
            D.face([Vector((a[k].x, a[k].y, a[k].z - 0.04)), Vector((b[k].x, b[k].y, b[k].z - 0.04)),
                    Vector((b[k + 1].x, b[k + 1].y, b[k + 1].z - 0.04)), Vector((a[k + 1].x, a[k + 1].y, a[k + 1].z - 0.04))], DARK, flip=True)
    hinge = pivot("FanDoor", (x1, 0, top_z(x1, 0)))
    D.finish(pivot=hinge)
    for side, nm in ((1, "AuxDoorL"), (-1, "AuxDoorR")):
        A = Part("SM_F35B_" + nm)
        A.box((-1.55, side * 0.32, top_z(-1.55, 0.32) + 0.005), (0.6, 0.32, 0.025), SKIN)
        hp = pivot(nm, (-1.85, side * 0.32, top_z(-1.85, 0.32)))
        A.finish(pivot=hp)
    # lift fan lower doors (hinged at the outer edge) and the weapon bay doors (hinged at the outer edge)
    for side, nm in ((1, "FanLowL"), (-1, "FanLowR")):
        L = Part("SM_F35B_" + nm)
        L.box((-0.1, side * 0.27, bot_z(-0.1, 0.27) - 0.015), (1.3, 0.52, 0.025), SKIN)
        hp = pivot(nm, (-0.1, side * 0.53, bot_z(-0.1, 0.53)))
        L.finish(pivot=hp)
    for side, nm in ((1, "BayDoorL"), (-1, "BayDoorR")):
        B = Part("SM_F35B_" + nm)
        B.box((-1.6, side * 0.82, bot_z(-1.6, 0.82) - 0.015), (2.4, 0.62, 0.025), SKIN)
        hp = pivot(nm, (-1.6, side * 1.13, bot_z(-1.6, 1.13)))
        B.finish(pivot=hp)
    # roll post doors under the wings
    for side, nm in ((1, "RollDoorL"), (-1, "RollDoorR")):
        R = Part("SM_F35B_" + nm)
        R.box((-1.6, side * 3.55, -0.16), (0.42, 0.30, 0.02), SKIN)
        hp = pivot(nm, (-1.6, side * 3.70, -0.16))
        R.finish(pivot=hp)



def build_nozzle():
    # three-bearing swivel nozzle: segment A (pivot at the tail) and segment B / the nozzle (pivot on A)
    A = Part("SM_F35B_NozzleA")
    A.cyl((-6.95, 0, 0), (-7.45, 0, 0), 0.63, 0.62, 24, NOZZLE, caps=False)
    A.cyl((-6.95, 0, 0), (-7.45, 0, 0), 0.55, 0.55, 24, DARK, caps=False, inward=True)
    pa = pivot("NozzleA", (-7.0, 0, 0))
    A.finish(pivot=pa, uv="box", recalc=False)
    B = Part("SM_F35B_NozzleB")
    B.cyl((-7.43, 0, 0), (-8.0, 0, 0), 0.62, 0.53, 24, NOZZLE, caps=False)
    B.cyl((-7.43, 0, 0), (-8.0, 0, 0), 0.55, 0.47, 24, NOZZLE, caps=False, inward=True)
    # petals (serrated rim) and the hot flame holder deep inside
    for k in range(12):
        t = 2 * math.pi * k / 12
        B.box((-8.02, 0.5 * math.cos(t), 0.5 * math.sin(t)), (0.06, 0.12, 0.05), NOZZLE,
              rot=Matrix.Rotation(t, 3, "X"))
    B.cyl((-7.2, 0, 0), (-7.25, 0, 0), 0.4, 0.4, 16, NOZZLE)
    pb = pivot("NozzleB", (-7.45, 0, 0))
    B.finish(pivot=pb, uv="box", recalc=False)
    PIVOTS["NozzleB_onA"] = [round((pb[0] - pa[0]) * 100, 1), 0.0, 0.0]


def build_gear():
    for nm, x, y, r, top in (("GearNose", 4.6, 0.0, 0.30, -0.72), ("GearL", -1.3, 1.55, 0.38, -0.80), ("GearR", -1.3, -1.55, 0.38, -0.80)):
        G = Part("SM_F35B_" + nm)
        cz = -1.85 + r
        G.cyl((x, y, top), (x + 0.05, y, cz + 0.05), 0.07, 0.06, 10, "Cockpit_Metal")
        G.cyl((x - 0.05, y, cz + 0.35), (x + 0.15, y, cz + 0.05), 0.03, 0.03, 8, "Cockpit_Metal")
        w = 0.18 if nm == "GearNose" else 0.24
        for s in ((1, -1) if nm == "GearNose" else (1,)):
            yy = y + (s * 0.12 if nm == "GearNose" else 0.0)
            G.cyl((x + 0.05, yy - w / 2, cz), (x + 0.05, yy + w / 2, cz), r, r, 20, TIRE)
            G.cyl((x + 0.05, yy - w / 2 - 0.005, cz), (x + 0.05, yy + w / 2 + 0.005, cz), r * 0.55, r * 0.55, 12, "Cockpit_Metal")
        # the door on the strut
        G.box((x, y + (0.0 if nm == "GearNose" else math.copysign(0.12, y)), (top + cz) / 2), (0.8, 0.02, 0.6), SKIN)
        hp = pivot(nm, (x, y, top))
        G.finish(pivot=hp, uv="box")


def motions():
    motion("FanDoor", (70, 0, 0), "FanDoor")          # hinged at its rear edge, the front swings up
    for nm, k in (("AuxDoorL", 1), ("AuxDoorR", 1)):
        motion(nm, (35, 0, 0), "AuxInlet")
    motion("FanLowL", (0, 0, 80), "FanLow")           # hinged at the outer edge, the inner edge swings down
    motion("FanLowR", (0, 0, -80), "FanLow")
    motion("RollDoorL", (0, 0, 60), "RollPost")
    motion("RollDoorR", (0, 0, -60), "RollPost")
    motion("BayDoorL", (0, 0, 85), "Bay")
    motion("BayDoorR", (0, 0, -85), "Bay")
    motion("NozzleA", (47.5, 0, 0), "Nozzle")          # two segments of 47.5 deg = 95 deg down at full
    motion("NozzleB", (47.5, 0, 0), "Nozzle", parent="NozzleA")
    for nm in ("GearNose", "GearL", "GearR"):
        motion(nm, (90, 0, 0), "Gear")                 # retracted: the strut swings forward into the bay


def build():
    build_doors()
    build_nozzle()
    build_gear()
    motions()
