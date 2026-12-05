"""Phase 20a: the fictional nuclear attack submarine SSN-01 "Abyss" (playable second vessel).

Run with Blender in the background:
  blender -b --factory-startup --python build_submarine.py -- [meshes] [preview]

A generic modern layout (teardrop hull, low raked sail with sail planes, X-stern, pump-jet, bow sonar window,
flank arrays, 4 bow torpedo-tube doors, 12 vertical launch hatches). Not a copy of any real class: no real
name, hull number, insignia or exact outline.

Conventions (as the other build_*.py):
  Blender (x, y, z) m -> Unreal (x, -y, z) * 100 cm. Bow toward +x. FBX: axis_forward -Z, axis_up Y, FBX_SCALE_NONE.
  SM_Sub_Hull origin = the hull axis at midships (the pawn's root). Moving parts have their hinge / spin axis at
  their origin and are placed by ASubmarinePawn at the sockets written to SourceArt/Submarine/Submarine_sockets.json.
Outputs: SourceArt/Submarine/SM_Sub_*.fbx, Submarine.blend, Submarine_sockets.json, SourceArt/Previews/submarine_*.png
"""
import bpy, bmesh, math, os, sys, json
from mathutils import Matrix, Vector

ROOT = "C:/UnrealProjects/MyProject/SourceArt/Submarine"
PREV = "C:/UnrealProjects/MyProject/SourceArt/Previews"
TAU = 2 * math.pi

L, R = 112.0, 5.4                 # length, hull radius (m)
X_BOW, X_STERN = L / 2, -L / 2
BOW_LEN, STERN_LEN = 18.0, 32.0   # nose and tail taper lengths
R_TAIL = 1.25                     # radius where the pump-jet hub starts

SLOTS = {   # preview colours; Unreal materials are made by phase20/p20_import_submarine.py
    "Sub_Hull": (0.025, 0.027, 0.03), "Sub_HullLow": (0.06, 0.05, 0.05), "Sub_Sonar": (0.05, 0.07, 0.07),
    "Sub_Metal": (0.35, 0.33, 0.3), "Sub_Glass": (0.2, 0.3, 0.35), "Sub_Light": (1.0, 0.9, 0.7), "Sub_Weapon": (0.4, 0.42, 0.38),
    "Sub_Mark": (0.75, 0.75, 0.72), "Sub_Target": (0.9, 0.35, 0.05),
}


def clear_scene():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)
    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)


def slot_mat(name):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    if name == "Sub_Light":
        e = nt.nodes.new("ShaderNodeEmission")
        e.inputs["Color"].default_value = (*SLOTS[name], 1)
        e.inputs["Strength"].default_value = 8
        nt.links.new(e.outputs[0], out.inputs[0])
        return m
    p = nt.nodes.new("ShaderNodeBsdfPrincipled")
    p.inputs["Base Color"].default_value = (*SLOTS[name], 1)
    p.inputs["Roughness"].default_value = 0.25 if name in ("Sub_Metal", "Sub_Glass") else 0.85
    p.inputs["Metallic"].default_value = 1.0 if name == "Sub_Metal" else 0.0
    nt.links.new(p.outputs[0], out.inputs[0])
    return m


class Part:
    """bmesh accumulator with a transform stack (as build_interior.py / build_casino.py)."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []
        self.M = [Matrix()]

    def push(self, loc=(0, 0, 0), rz=0.0, rx=0.0, ry=0.0):
        self.M.append(self.M[-1] @ Matrix.Translation(Vector(loc)) @ Matrix.Rotation(math.radians(rz), 4, "Z")
                      @ Matrix.Rotation(math.radians(ry), 4, "Y") @ Matrix.Rotation(math.radians(rx), 4, "X"))

    def pop(self):
        self.M.pop()

    def mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def tag(self, verts, m, smooth=False):
        idx = self.mi(m)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = idx
            f.smooth = smooth

    def box(self, c, s, m, rz=0.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ Matrix.Diagonal((*s, 1))
        self.tag(bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)["verts"], m)

    def cyl(self, c, r, h, m, seg=24, r2=None, axis="Z"):
        A = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(math.pi / 2, 4, "X")}[axis]
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ A
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h, matrix=M)
        self.tag(res["verts"], m, smooth=seg >= 12)

    def revolve(self, prof, m, seg=48, cap0=True, cap1=True, mats=None):
        """Surface of revolution about the x axis from (x, r) pairs; mats(x) may pick a slot per band."""
        M = self.M[-1]
        rings = []
        for x, r in prof:
            rings.append([self.bm.verts.new(M @ Vector((x, r * math.cos(TAU * i / seg), r * math.sin(TAU * i / seg)))) for i in range(seg)])
        for k in range(len(rings) - 1):
            a, b = rings[k], rings[k + 1]
            slot = mats(prof[k][0]) if mats else m
            for i in range(seg):
                j = (i + 1) % seg
                f = self.bm.faces.new((a[i], a[j], b[j], b[i]))
                f.material_index = self.mi(slot)
                f.smooth = True
        for cap, ring in ((cap0, rings[0]), (cap1, rings[-1])):
            if cap and len(ring) > 2:
                f = self.bm.faces.new(ring if cap is cap0 else ring[::-1])
                f.material_index = self.mi(m)

    def ball(self, c, r, m, sub=1, sz=1.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Diagonal((1, 1, sz, 1))
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=sub, radius=r, matrix=M)
        self.tag(res["verts"], m, smooth=True)

    def foil(self, root, tip, m, thick=0.12):
        """Thin tapered fin. root/tip: ((x_lead, x_trail), z) in the part's frame; the fin lies in the x-z plane."""
        (lr, tr), zr = root
        (lt, tt), zt = tip
        pts = []
        for (lx, tx, z, t) in ((lr, tr, zr, thick), (lt, tt, zt, thick * 0.5)):
            for y in (-t, t):
                pts.append((lx, y, z))
                pts.append((tx, y * 0.3, z))
        M = self.M[-1]
        v = [self.bm.verts.new(M @ Vector(p)) for p in pts]
        # pts: 0 lead-y- 1 trail-y- 2 lead-y+ 3 trail-y+ (root), 4..7 the same at the tip
        for q in ((0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5), (0, 2, 3, 1), (4, 5, 7, 6)):
            f = self.bm.faces.new([v[i] for i in q])
            f.material_index = self.mi(m)

    def slab_xz(self, outline, y0, y1, m):
        """Extrude an x-z outline between y0 and y1 (the sail)."""
        M = self.M[-1]
        a = [self.bm.verts.new(M @ Vector((x, y0, z))) for x, z in outline]
        b = [self.bm.verts.new(M @ Vector((x, y1, z))) for x, z in outline]
        fs = [self.bm.faces.new(a[::-1]), self.bm.faces.new(b)]
        n = len(a)
        for i in range(n):
            j = (i + 1) % n
            fs.append(self.bm.faces.new((a[i], a[j], b[j], b[i])))
        for f in fs:
            f.material_index = self.mi(m)

    def loft(self, loops, m, cap_top=True, smooth=True):
        """Connect closed loops (same vertex count, given in the part's frame) with quads; optional flat top cap."""
        M = self.M[-1]
        rings = [[self.bm.verts.new(M @ Vector(v)) for v in loop] for loop in loops]
        idx = self.mi(m)
        n = len(rings[0])
        for a, b in zip(rings, rings[1:]):
            for i in range(n):
                j = (i + 1) % n
                f = self.bm.faces.new((a[i], a[j], b[j], b[i]))
                f.material_index = idx
                f.smooth = smooth
        if cap_top:
            f = self.bm.faces.new(rings[-1])
            f.material_index = idx

    def build(self, col, smooth_angle=40):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0005)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv = bm.loops.layers.uv.new("UVMap")
        for f in bm.faces:
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for lp in f.loops:
                co = lp.vert.co
                lp[uv].uv = (co.x * 0.25, co.y * 0.25) if ax == 2 else ((co.y * 0.25, co.z * 0.25) if ax == 0 else (co.x * 0.25, co.z * 0.25))
        me = bpy.data.meshes.new(self.name)
        bm.to_mesh(me)
        bm.free()
        for m in self.mats:
            me.materials.append(slot_mat(m))
        ob = bpy.data.objects.new(self.name, me)
        col.objects.link(ob)
        return ob


# ------------------------------------------------------------------ hull profile
def hull_radius(x):
    if x > X_BOW - BOW_LEN:                                   # elliptic nose
        t = (x - (X_BOW - BOW_LEN)) / BOW_LEN
        return R * max(0.0, 1 - t ** 2.1) ** (1 / 2.1)
    if x < X_STERN + STERN_LEN:                               # long tapered tail
        t = ((X_STERN + STERN_LEN) - x) / STERN_LEN
        return R_TAIL + (R - R_TAIL) * (1 - t ** 1.7)
    return R


def hull_profile():
    xs = []
    x = X_STERN
    while x < X_BOW - 0.01:
        step = 0.4 if (x > X_BOW - BOW_LEN or x < X_STERN + STERN_LEN) else 2.0
        xs.append(x)
        x += step
    xs.append(X_BOW - 0.05)
    return [(x, max(0.05, hull_radius(x))) for x in xs]


SAIL_X0, SAIL_X1 = 14.0, 27.0        # sail foot, aft and fore
SAIL_TOP = R + 7.2
VLS = [(28.0 + 2.3 * (k // 2), (-1.2 if k % 2 == 0 else 1.2)) for k in range(12)]   # between the sail and the nose taper   # x, y of the 12 hatches
TUBES = [(43.0, s * 3.0, -1.4 + 2.2 * u) for s in (-1, 1) for u in (0, 1)]          # x, y, z of the 4 tube doors
FINS_X = -46.5
PLANE_X, PLANE_Z = 23.0, R + 4.4


def foil_loop(x_le, chord, thick, z, n=28, fat=1.0):
    """Closed symmetric foil section in the x-y plane at height z, leading edge at x_le (pointing +x)."""
    pts = []
    for k in range(n + 1):                      # upper surface, LE -> TE (cosine spacing)
        u = 0.5 * (1 - math.cos(math.pi * k / n))
        yt = 5 * thick * (0.2969 * math.sqrt(u) - 0.126 * u - 0.3516 * u * u + 0.2843 * u ** 3 - 0.1036 * u ** 4)
        pts.append((x_le - u * chord, yt * chord * fat, z))
    lower = [(x, -y, zz) for (x, y, zz) in pts[-2:0:-1]]
    return pts + lower


def on_hull(p, x, ang, size, m, off=0.0, kind="box"):
    """Place a small part on the hull surface at station x, angle ang (degrees from the top toward Blender +y),
    its local z along the surface normal."""
    r = hull_radius(x) + off
    a = math.radians(ang)
    p.push((x, r * math.sin(a), r * math.cos(a)), 0, -ang, 0)
    if kind == "box":
        p.box((0, 0, 0), size, m)
    else:
        p.cyl((0, 0, 0), size[0], size[1], m, seg=16)
    p.pop()


def f_hull(col):
    p = Part("SM_Sub_Hull")
    sonar_band = lambda x: "Sub_Sonar" if x > X_BOW - 9.0 else "Sub_Hull"
    p.revolve(hull_profile(), "Sub_Hull", seg=72, cap0=True, cap1=False, mats=sonar_band)
    # sonar window seam and a darker free-flood band behind it
    p.revolve([(X_BOW - 9.05, hull_radius(X_BOW - 9.05) + 0.03), (X_BOW - 8.85, hull_radius(X_BOW - 8.85) + 0.03)],
              "Sub_Metal", seg=72, cap0=False, cap1=False)
    # flank arrays: three flat panels a side (slightly proud of the tiles)
    for side in (-1, 1):
        for (x0, x1) in ((-12.0, -2.0), (0.0, 10.0), (12.0, 22.0)):
            p.box(((x0 + x1) / 2, side * (R + 0.04), -0.6), (x1 - x0, 0.12, 2.6), "Sub_Sonar")
            p.box(((x0 + x1) / 2, side * (R + 0.1), -0.6), (x1 - x0 + 0.2, 0.04, 0.08), "Sub_Metal")
    # ---- sail: foil sections, a fillet at the root, raked leading edge, rounded top
    z0, zt = R - 0.9, SAIL_TOP
    loops = []
    for k in range(11):
        t = k / 10
        z = z0 + (zt - z0) * t
        x_le = SAIL_X1 - 3.6 * t ** 1.3            # rake: the leading edge leans back toward the top
        x_te = SAIL_X0 + 0.6 * t
        fat = 1.0 + 0.9 * max(0.0, 1 - t / 0.18) ** 2   # fillet into the hull
        loops.append(foil_loop(x_le, x_le - x_te, 0.15, z, fat=fat))
    t = 1.0
    x_le, x_te = SAIL_X1 - 3.6, SAIL_X0 + 0.6
    loops.append(foil_loop(x_le - 0.15, x_le - x_te - 0.35, 0.12, zt + 0.12))   # rounded crown
    p.loft(loops, "Sub_Hull")
    # bridge cockpit and windows at the top front of the sail
    xb = SAIL_X1 - 5.2
    p.box((xb, 0, zt + 0.08), (1.6, 0.8, 0.14), "Sub_HullLow")
    for side in (-1, 1):
        for k in range(3):
            p.box((xb - 0.5 + 0.45 * k, side * 0.86, zt - 0.45), (0.32, 0.05, 0.22), "Sub_Glass")
    # mast openings on the crown (dark slots) and the raised masts
    for dx in (-1.0, -2.4, -3.6, -4.9, -6.1):
        p.box((xb + dx, 0, zt + 0.13), (0.7, 0.42, 0.02), "Sub_HullLow")
    def mast(x, h, r, head):
        p.cyl((x, 0, zt + h / 2), r, h, "Sub_Metal", seg=14)
        top = zt + h
        if head == "optronic":                       # non-hull-penetrating optronic mast: sensor head with windows
            p.box((x, 0, top + 0.3), (0.5, 0.42, 0.6), "Sub_Metal")
            p.cyl((x + 0.26, 0, top + 0.38), 0.12, 0.05, "Sub_Glass", seg=14, axis="X")
            p.cyl((x + 0.26, 0, top + 0.16), 0.07, 0.05, "Sub_Glass", seg=12, axis="X")
        elif head == "esm":                          # ESM / radar mast with a radome and a masthead light
            p.ball((x, 0, top + 0.35), 0.36, "Sub_HullLow", sub=2, sz=0.8)
            p.cyl((x, 0, top + 0.75), 0.05, 0.3, "Sub_Metal", seg=8)
            p.ball((x, 0, top + 0.95), 0.07, "Sub_Light", sub=1)
        elif head == "comms":                        # communications whip
            p.cyl((x, 0, top + 1.1), 0.04, 2.2, "Sub_Metal", seg=6)
        elif head == "snorkel":                      # emergency diesel induction mast
            p.box((x, 0, top + 0.25), (0.6, 0.5, 0.5), "Sub_Metal")
            p.box((x + 0.31, 0, top + 0.25), (0.02, 0.4, 0.3), "Sub_HullLow")
    mast(xb - 1.0, 1.8, 0.2, "optronic")
    mast(xb - 2.4, 1.3, 0.2, "optronic")
    mast(xb - 3.6, 2.4, 0.16, "esm")
    mast(xb - 4.9, 1.6, 0.12, "comms")
    mast(xb - 6.1, 1.2, 0.25, "snorkel")
    # ---- casing: safety track, cleats, capstan, hatches
    p.box((3.5, 0, R + 0.03), (67.0, 0.12, 0.05), "Sub_Metal")                  # safety track
    p.box((3.5, 0, R + 0.005), (67.0, 1.7, 0.03), "Sub_HullLow")                # non-skid walkway
    for x in (36.5, 33.0, 6.0, -12.0, -28.0):                                    # retractable cleats
        for side in (-1, 1):
            p.box((x, side * 0.95, R + 0.06), (0.5, 0.16, 0.1), "Sub_Metal")
    p.cyl((37.0, 0, R + 0.06), 0.32, 0.12, "Sub_Metal", seg=16)                # capstan
    for x in (11.5, -24.0):                                                       # escape trunk hatches
        p.cyl((x, 0, R + 0.04), 0.75, 0.06, "Sub_HullLow", seg=28)
        p.cyl((x, 0, R + 0.08), 0.62, 0.04, "Sub_Hull", seg=28)
        p.box((x + 0.45, 0, R + 0.1), (0.12, 0.5, 0.04), "Sub_Metal")           # hinge
    p.box((8.0, 0.0, R + 0.05), (2.6, 1.1, 0.06), "Sub_HullLow")                 # weapons shipping hatch
    # VLS hatch rims (the hatches themselves are SM_Sub_VLSHatch)
    for x, y in VLS:
        p.cyl((x, y, R + 0.03), 1.14, 0.04, "Sub_HullLow", seg=28)
    # ---- free-flood holes along the casing at the bow and the stern (both sides)
    for side in (-1, 1):
        for x0, x1 in ((27.0, 47.0), (-44.0, -26.0)):
            x = x0
            while x < x1:
                on_hull(p, x, side * 62.0, (0.55, 0.08, 0.17), "Sub_HullLow", off=0.01)
                x += 0.85
    # ---- draft marks (ticks only, no numerals) at the bow and the stern
    for xs in (X_BOW - 6.0, X_STERN + 9.0):
        for side in (-1, 1):
            for k in range(7):
                ang = side * (80 + k * 6.0)
                on_hull(p, xs, ang, (0.06, 0.25, 0.05), "Sub_Mark", off=0.01)
    # ---- towed-array fairing along the starboard lower side, to the lower starboard fin
    ang_ta = -128.0
    xs_ta = [x * 1.0 for x in range(-44, 18, 1)]
    prof = []
    for x in xs_ta:
        r = hull_radius(x) + 0.22
        a = math.radians(ang_ta)
        prof.append((x, r * math.sin(a), r * math.cos(a)))
    for (xa, ya, za), (xb2, yb, zb) in zip(prof, prof[1:]):
        L2 = math.dist((xa, ya, za), (xb2, yb, zb))
        p.push(((xa + xb2) / 2, (ya + yb) / 2, (za + zb) / 2), 0, 0, 0)
        p.cyl((0, 0, 0), 0.2, L2 + 0.02, "Sub_Hull", seg=10, axis="X")
        p.pop()
    # ---- tube door recesses (doors are SM_Sub_TubeDoor)
    for x, y, z in TUBES:
        rr = hull_radius(x)
        p.push((x, math.copysign(math.sqrt(max(0.1, rr * rr - z * z)), y) * 0.98, z), 0, 0, 0)
        p.box((0, 0, 0), (1.5, 0.08, 1.0), "Sub_HullLow")
        p.pop()
    # ---- zinc anodes near the stern, shaft fairing where the pump-jet sits
    for k in range(8):
        on_hull(p, X_STERN + 14.0 + (k % 2) * 1.5, 22.5 + 45 * k, (0.5, 0.25, 0.08), "Sub_Metal", off=0.02)
    p.cyl((X_STERN - 0.3, 0, 0), R_TAIL, 0.6, "Sub_Hull", seg=32, axis="X")
    return p.build(col)


def f_sail_planes(col):
    """Both sail planes in one mesh; origin on the hinge line (y axis), turning about Unreal Y."""
    p = Part("SM_Sub_SailPlanes")
    for side in (-1, 1):
        p.push((0, side * 0.95, 0), 0, -90 * side, 0)
        p.foil(((-1.3, 1.6), 0.0), ((-0.8, 1.0), 3.6), "Sub_Hull", thick=0.16)
        p.pop()
    return p.build(col)


def f_fin(col):
    """One X-stern control fin, span along +z from its root hinge (origin), chord along x."""
    p = Part("SM_Sub_Fin")
    p.foil(((-2.6, 2.4), 0.0), ((-1.4, 1.4), 4.4), "Sub_Hull", thick=0.2)
    p.box((0.0, 0, 4.42), (2.9, 0.34, 0.06), "Sub_Hull")        # tip plate
    p.box((-1.2, 0, 4.47), (0.5, 0.2, 0.08), "Sub_Metal")       # towed-array / sensor pod at the tip
    return p.build(col)


def f_pumpjet(col):
    """Pump-jet shroud and stator vanes; origin on the shaft axis at the duct's front."""
    p = Part("SM_Sub_PumpJet")
    duct = [(-0.0, 2.75), (-1.2, 2.85), (-3.2, 2.7), (-4.4, 2.4)]
    inner = [(x, r - 0.35) for x, r in duct][::-1]
    p.revolve(duct + inner, "Sub_Hull", seg=48, cap0=False, cap1=False)
    p.cyl((-2.2, 0, 0), 1.05, 4.4, "Sub_Hull", seg=32, r2=0.55, axis="X")
    for k in range(9):
        a = 360.0 * k / 9
        p.push((-0.8, 0, 0), 0, a, 0)
        p.box((0, 0, 1.75), (0.6, 0.06, 1.6), "Sub_Hull")
        p.pop()
    return p.build(col)


def f_rotor(col):
    """Rotor blades inside the duct; spins about the x axis (origin on the axis)."""
    p = Part("SM_Sub_Rotor")
    p.cyl((0, 0, 0), 0.6, 0.8, "Sub_Metal", seg=24, axis="X")
    for k in range(11):
        a = 360.0 * k / 11
        p.push((0, 0, 0), 0, a, 0)
        p.box((0, 0, 1.4), (0.5, 0.05, 1.7), "Sub_Metal", rz=28)
        p.pop()
    return p.build(col)


def f_tube_door(col):
    """Torpedo tube shutter; hinge on its fore edge (origin), slides open by turning about z."""
    p = Part("SM_Sub_TubeDoor")
    p.box((-0.7, 0.0, 0), (1.4, 0.07, 0.95), "Sub_Hull")
    return p.build(col)


def f_vls_hatch(col):
    """Vertical launch hatch, centred on its tube (origin); ASubmarinePawn opens it about its outboard edge."""
    p = Part("SM_Sub_VLSHatch")
    p.cyl((0, 0, 0.04), 1.05, 0.08, "Sub_Hull", seg=28)
    p.cyl((0, 0, 0.09), 0.7, 0.02, "Sub_HullLow", seg=28)
    p.box((0, 1.0, 0.06), (0.5, 0.12, 0.06), "Sub_Metal")       # hinge on the outboard edge (+y)
    return p.build(col)


def f_torpedo(col):
    """Fictional heavyweight torpedo (6.4 m, 0.53 m), nose toward +x, origin at its middle."""
    p = Part("SM_Sub_Torpedo")
    prof = [(-3.2, 0.12), (-2.9, 0.24), (-2.4, 0.265), (2.6, 0.265), (2.95, 0.22), (3.15, 0.12), (3.2, 0.02)]
    p.revolve(prof, "Sub_Weapon", seg=20)
    for k in range(4):
        p.push((-2.95, 0, 0), 0, 45 + 90 * k, 0)
        p.box((0, 0, 0.33), (0.35, 0.02, 0.16), "Sub_Weapon")
        p.pop()
    p.cyl((-3.3, 0, 0), 0.14, 0.12, "Sub_Metal", seg=12, axis="X")
    p.revolve([(2.0, 0.267), (2.2, 0.267)], "Sub_Mark", seg=20, cap0=False, cap1=False)
    return p.build(col)


def f_missile(col):
    """Fictional vertical-launch missile (6.2 m, 0.53 m), nose toward +x, origin at its middle, folding wings shown open."""
    p = Part("SM_Sub_Missile")
    prof = [(-3.1, 0.2), (-2.9, 0.265), (2.2, 0.265), (2.8, 0.2), (3.1, 0.05)]
    p.revolve(prof, "Sub_Weapon", seg=20)
    for side in (-1, 1):
        p.box((0.2, side * 0.75, 0), (0.55, 1.0, 0.04), "Sub_Weapon")
    for k in range(4):
        p.push((-2.8, 0, 0), 0, 45 + 90 * k, 0)
        p.box((0, 0, 0.4), (0.4, 0.02, 0.3), "Sub_Weapon")
        p.pop()
    p.cyl((-3.2, 0, 0), 0.18, 0.15, "Sub_Metal", seg=12, axis="X")
    return p.build(col)


def f_target(col):
    """Practice target ship (fictional, unmanned hulk painted orange): 60 m, waterline at z = 0, bow toward +x."""
    p = Part("SM_Sub_TargetShip")
    L2, B = 60.0, 11.0
    # hull: a box with a pointed bow, freeboard 3 m, draft 3 m
    outline = []
    for k in range(9):
        t = k / 8
        outline.append((L2 / 2 - 8.0 + 8.0 * t, (B / 2) * (1 - t ** 1.6)))
    pts = [(-L2 / 2, -B / 2), (L2 / 2 - 8.0, -B / 2)] + [(x, -y) for x, y in outline[1:]][::-1][::-1]
    poly = [(-L2 / 2, -B / 2)] + [(x, -y) for x, y in outline] + [(x, y) for x, y in outline[::-1]] + [(-L2 / 2, B / 2)]
    M = p.M[-1]
    a = [p.bm.verts.new(M @ Vector((x, y, -3.0))) for x, y in poly]
    b = [p.bm.verts.new(M @ Vector((x, y, 3.0))) for x, y in poly]
    fs = [p.bm.faces.new(a[::-1]), p.bm.faces.new(b)]
    for i in range(len(a)):
        j = (i + 1) % len(a)
        fs.append(p.bm.faces.new((a[i], a[j], b[j], b[i])))
    idx = p.mi("Sub_Target")
    for f in fs:
        f.material_index = idx
    p.box((0, 0, 0.0), (L2 - 0.5, B + 0.06, 0.6), "Sub_Mark")             # white boot band at the waterline
    p.box((-12.0, 0, 5.5), (14.0, 8.0, 5.0), "Sub_Target")                # superstructure block
    p.box((-12.0, 0, 8.2), (10.0, 6.0, 0.4), "Sub_Mark")
    for k in range(6):                                                    # dark window band
        p.box((-18.0 + 2.4 * k, 4.02, 6.5), (1.4, 0.04, 0.8), "Sub_HullLow")
        p.box((-18.0 + 2.4 * k, -4.02, 6.5), (1.4, 0.04, 0.8), "Sub_HullLow")
    p.cyl((-8.0, 0, 13.0), 0.15, 9.0, "Sub_Metal", seg=8)                 # mast
    for k in range(3):                                                    # corner radar reflector
        p.push((-8.0, 0, 16.5), 0, 0, 0)
        p.box((0, 0, 0), (1.4, 0.04, 1.4), "Sub_Metal", rz=60 * k)
        p.pop()
    p.box((-7.4, 0, 15.0), (1.0, 0.03, 0.6), "Sub_Target")                # flag
    for x in (20.0, 0.0):                                                 # big white aim marks on the hull sides
        for side in (-1, 1):
            p.box((x, side * (B / 2 + 0.04), 1.2), (4.0, 0.04, 2.6), "Sub_Mark")
    return p.build(col)


def f_decoy(col):
    """Launched acoustic decoy canister (fictional), 1.2 m, axis along x, origin at the middle."""
    p = Part("SM_Sub_Decoy")
    p.revolve([(-0.6, 0.0), (-0.58, 0.1), (0.5, 0.1), (0.6, 0.04)], "Sub_Weapon", seg=14)
    p.revolve([(0.1, 0.101), (0.2, 0.101)], "Sub_Target", seg=14, cap0=False, cap1=False)
    return p.build(col)


def f_mine(col):
    """Tube-laid ground / moored mine (fictional), 2.3 m long, axis along x, origin at the middle."""
    p = Part("SM_Sub_Mine")
    p.revolve([(-1.15, 0.0), (-1.1, 0.22), (-0.9, 0.26), (0.9, 0.26), (1.1, 0.2), (1.15, 0.0)], "Sub_Weapon", seg=18)
    for k in range(4):
        p.push((0.6, 0, 0), 0, 0, 90 * k)
        p.cyl((0, 0, 0.3), 0.04, 0.12, "Sub_Metal", seg=8)
        p.pop()
    return p.build(col)


PIECES = [f_hull, f_sail_planes, f_fin, f_pumpjet, f_rotor, f_tube_door, f_vls_hatch, f_torpedo, f_missile,
          f_target, f_decoy, f_mine]


def sockets():
    """Where ASubmarinePawn mounts the moving parts (Unreal cm, hull frame: x fwd, y right = Blender -y, z up)."""
    ue = lambda x, y, z: [round(x * 100, 1), round(-y * 100, 1), round(z * 100, 1)]
    fins = []
    for k, roll in enumerate((45, 135, 225, 315)):        # X-stern, roll about the x axis from +z
        a = math.radians(roll)
        rr = hull_radius(FINS_X)
        fins.append({"loc": ue(FINS_X, -math.sin(a) * rr * 0.92, math.cos(a) * rr * 0.92), "roll": roll})
    return {
        "hull_length_m": L, "hull_radius_m": R, "sail_top_m": SAIL_TOP,
        "sail_planes": ue(PLANE_X, 0, PLANE_Z),
        "fins": fins,
        "pumpjet": ue(X_STERN + 0.2, 0, 0),
        "rotor": ue(X_STERN - 1.6, 0, 0),
        "tube_doors": [ue(x + 0.7, y * hull_radius(x) / 3.0 * 0.98, z) for x, y, z in TUBES],
        "vls_hatches": [ue(x, y + (1.05 if y > 0 else -1.05) * 0, R + 0.08) for x, y in VLS],
        "periscope_eye": ue(SAIL_X0 + 6.2, 0, SAIL_TOP + 2.2),
        "sail_top_eye": ue(SAIL_X1 - 3.0, 0, SAIL_TOP + 1.6),
    }


def assemble_preview(objs):
    """Place copies of the moving parts on the hull for the preview render."""
    s = sockets()
    O = {o.name: o for o in objs}
    col = bpy.data.collections.new("Preview")
    bpy.context.scene.collection.children.link(col)
    def inst(name, loc_ue, rot=(0, 0, 0)):
        ob = bpy.data.objects.new(name + "_p", O[name].data)
        ob.location = (loc_ue[0] / 100, -loc_ue[1] / 100, loc_ue[2] / 100)
        ob.rotation_euler = [math.radians(a) for a in rot]
        col.objects.link(ob)
    inst("SM_Sub_Hull", [0, 0, 0])
    inst("SM_Sub_SailPlanes", s["sail_planes"])
    for f in s["fins"]:
        inst("SM_Sub_Fin", f["loc"], (-f["roll"], 0, 0))
    inst("SM_Sub_PumpJet", s["pumpjet"])
    inst("SM_Sub_Rotor", s["rotor"])
    for t in s["tube_doors"]:
        inst("SM_Sub_TubeDoor", t, (0, 0, 0))
    for h in s["vls_hatches"]:
        inst("SM_Sub_VLSHatch", h)
    for o in objs:
        o.hide_render = True
    # weapons beside the boat for scale
    t = bpy.data.objects.new("torp_p", O["SM_Sub_Torpedo"].data); t.location = (20, -14, 0); col.objects.link(t)
    m = bpy.data.objects.new("mis_p", O["SM_Sub_Missile"].data); m.location = (20, -12, 0); col.objects.link(m)
    return col


def render(path, loc, look, lens=35, water=True):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 24
    sc.cycles.use_denoising = True
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1280, 720
    w = bpy.data.worlds.get("W") or bpy.data.worlds.new("W")
    w.use_nodes = True
    next(n for n in w.node_tree.nodes if n.type == "BACKGROUND").inputs[0].default_value = (0.55, 0.62, 0.72, 1)
    sc.world = w
    if "Sun" not in bpy.data.objects:
        sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        sun.data.energy = 3.5
        sun.rotation_euler = (math.radians(50), 0, math.radians(35))
        sc.collection.objects.link(sun)
    if water and "Sea" not in bpy.data.objects:
        bpy.ops.mesh.primitive_plane_add(size=600, location=(0, 0, 2.2))
        sea = bpy.context.active_object
        sea.name = "Sea"
        mat = bpy.data.materials.new("SeaMat")
        mat.use_nodes = True
        b = mat.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (0.02, 0.08, 0.12, 1)
        b.inputs["Roughness"].default_value = 0.15
        b.inputs["Alpha"].default_value = 0.75
        sea.data.materials.append(mat)
    if "Sea" in bpy.data.objects:
        bpy.data.objects["Sea"].hide_render = not water
    cam = bpy.data.objects.get("Cam") or bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    if cam.name not in sc.collection.objects:
        sc.collection.objects.link(cam)
    cam.data.lens = lens
    cam.location = loc
    d = Vector(look) - Vector(loc)
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    sc.camera = cam
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["meshes", "preview"]
    clear_scene()
    for m in [m for m in bpy.data.materials if m.name in SLOTS]:
        bpy.data.materials.remove(m)
    col = bpy.data.collections.new("Submarine")
    bpy.context.scene.collection.children.link(col)
    objs = [fn(col) for fn in PIECES]
    os.makedirs(ROOT, exist_ok=True)
    if "meshes" in args:
        opts = dict(use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", global_scale=1.0,
                    axis_forward="-Z", axis_up="Y", object_types={"MESH"}, use_mesh_modifiers=True, mesh_smooth_type="FACE",
                    add_leaf_bones=False, bake_anim=False, path_mode="AUTO")
        for ob in objs:
            bpy.ops.object.select_all(action="DESELECT")
            ob.select_set(True)
            bpy.context.view_layer.objects.active = ob
            bpy.ops.export_scene.fbx(filepath=os.path.join(ROOT, ob.name + ".fbx"), **opts)
        json.dump(sockets(), open(os.path.join(ROOT, "Submarine_sockets.json"), "w"), indent=1)
    for o in objs:
        print("%-20s %6.1f x %5.1f x %5.1f m  tris %d" % (o.name, o.dimensions.x, o.dimensions.y, o.dimensions.z,
                                                     sum(len(p.vertices) - 2 for p in o.data.polygons)))
    if "preview" in args:
        assemble_preview(objs)
        os.makedirs(PREV, exist_ok=True)
        render(os.path.join(PREV, "submarine_side.png"), (10, -95, 14), (0, 0, 3), lens=35)
        render(os.path.join(PREV, "submarine_bow.png"), (80, -40, 22), (20, 0, 4), lens=40)
        render(os.path.join(PREV, "submarine_stern.png"), (-80, -32, 14), (-45, 0, 0), lens=45, water=False)
        render(os.path.join(PREV, "submarine_top.png"), (5, -1, 120), (5, 0, 0), lens=40, water=False)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Submarine.blend"))


main()
