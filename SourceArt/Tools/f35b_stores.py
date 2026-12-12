"""Phase 22a unit 'stores': the gun pod, AIM-120, GBU-32 and the fictional aerial target drone."""
import math
from mathutils import Vector, Matrix
import bmesh
from f35b_common import *


def build_stores():
    # GAU-22/A gun pod (centreline, aft of the lift fan exit)
    G = Part("SM_F35B_GunPod")
    n = 14
    for i, (x, w, h) in enumerate([(-0.95, 0.06, 0.04), (-1.2, 0.22, 0.17), (-1.8, 0.25, 0.2), (-3.0, 0.24, 0.19), (-3.6, 0.08, 0.06)]):
        pass
    G.cyl((-0.95, 0, -1.10), (-1.5, 0, -1.12), 0.06, 0.21, n, SKIN)
    G.cyl((-1.5, 0, -1.12), (-3.2, 0, -1.10), 0.21, 0.19, n, SKIN, caps=False)
    G.cyl((-3.2, 0, -1.10), (-3.65, 0, -1.05), 0.19, 0.05, n, SKIN)
    G.cyl((-0.9, 0, -1.10), (-1.0, 0, -1.10), 0.03, 0.03, 8, DARK)
    G.box((-2.3, 0, -0.98), (1.6, 0.12, 0.06), SKIN)
    G.finish()
    # AIM-120 (3.65 m, 178 mm) with mid-body and tail fins
    M = Part("SM_F35B_AIM120")
    M.cyl((1.82, 0, 0), (1.55, 0, 0), 0.005, 0.089, 16, "Wpn_Body")
    M.cyl((1.55, 0, 0), (-1.82, 0, 0), 0.089, 0.089, 16, "Wpn_Body")
    M.cyl((1.25, 0, 0), (1.15, 0, 0), 0.0905, 0.0905, 16, "Wpn_Band", caps=False)
    for k in range(4):
        R = Matrix.Rotation(math.pi / 4 + k * math.pi / 2, 3, "X")
        M.box(R @ Vector((0.25, 0, 0.17)), (0.45, 0.008, 0.16), "Wpn_Body", rot=R)
        M.box(R @ Vector((-1.6, 0, 0.18)), (0.4, 0.008, 0.18), "Wpn_Body", rot=R)
    M.cyl((-1.82, 0, 0), (-1.86, 0, 0), 0.06, 0.06, 12, "Wpn_Dark")
    M.finish(uv="box", uvscale=0.25)
    # GBU-32 (1,000 lb JDAM): bomb body and the tail kit
    B = Part("SM_F35B_GBU32")
    B.cyl((1.5, 0, 0), (1.0, 0, 0), 0.04, 0.18, 16, "Wpn_Body")
    B.cyl((1.0, 0, 0), (-0.8, 0, 0), 0.18, 0.17, 16, "Wpn_Body")
    B.cyl((0.85, 0, 0), (0.75, 0, 0), 0.182, 0.182, 16, "Wpn_Band", caps=False)
    B.cyl((-0.8, 0, 0), (-1.5, 0, 0), 0.17, 0.09, 16, "Wpn_Dark")
    for k in range(4):
        R = Matrix.Rotation(math.pi / 4 + k * math.pi / 2, 3, "X")
        B.box(R @ Vector((-1.25, 0, 0.22)), (0.4, 0.01, 0.22), "Wpn_Dark", rot=R)
    B.finish(uv="box", uvscale=0.25)


def build_drone():
    # fictional jet-powered aerial target: orange and white, 5 m, straight wing, twin tails
    D = Part("SM_Jet_TargetDrone")
    D.cyl((2.5, 0, 0), (1.8, 0, 0), 0.02, 0.28, 14, "Drone_Orange")
    D.cyl((1.8, 0, 0), (-2.1, 0, 0), 0.28, 0.24, 14, "Drone_White")
    D.cyl((-2.1, 0, 0), (-2.5, 0, 0), 0.24, 0.16, 14, "Drone_Orange")
    D.box((0.0, 0, 0.02), (0.9, 3.4, 0.07), "Drone_Orange")
    for s in (1, -1):
        D.box((-2.1, s * 0.25, 0.35), (0.55, 0.05, 0.6), "Drone_Orange", rot=Matrix.Rotation(math.radians(-s * 15), 3, "X"))
    D.cyl((-0.6, 0, -0.35), (-1.6, 0, -0.35), 0.13, 0.12, 12, "Drone_White")
    D.finish(uv="box", uvscale=0.5)


def build():
    build_stores()
    build_drone()
