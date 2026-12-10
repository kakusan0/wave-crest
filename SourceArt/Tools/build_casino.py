"""Phase 19a: casino furniture (slot banks, roulette, blackjack, stud poker, baccarat, cashier cage).

Run with Blender in the background:
  blender -b --factory-startup --python build_casino.py -- [meshes] [preview]

Same conventions as build_interior.py:
  Origin at the centre-bottom of the piece's footprint, the player side (front) faces Unreal +Y (Blender -y),
  the dealer / wall side is Blender +y. Coordinates: Blender (x, y, z) m -> Unreal (x, -y, z) * 100 cm.
  Material slot names are the theme slots (Int_*) plus the casino slots Cas_Felt, Cas_FeltBlue, Cas_Screen
  (their materials are made by phase19/p19_import_casino.py and set on the Casino theme).
Outputs: SourceArt/Casino/SM_Casino_*.fbx, SourceArt/Casino/Casino.blend, SourceArt/Previews/casino_*.png
All designs are generic and fictional (no real casino, maker or brand).
"""
import bpy, bmesh, math, os, sys, random
from mathutils import Matrix, Vector

ROOT = "C:/UnrealProjects/MyProject/SourceArt/Casino"
PREV = "C:/UnrealProjects/MyProject/SourceArt/Previews"
TAU = 2 * math.pi

# preview colours per slot (Blender preview only; Unreal uses the theme's materials)
SLOTS = {
    "Int_Wood": (0.10, 0.04, 0.02), "Int_Fabric": (0.25, 0.02, 0.03), "Int_Trim": (0.75, 0.52, 0.15),
    "Int_Accent": (0.55, 0.05, 0.05), "Int_Linen": (0.90, 0.88, 0.82), "Int_Glass": (0.55, 0.70, 0.75),
    "Int_Light": (1.0, 0.8, 0.5), "Int_Stone": (0.85, 0.82, 0.75), "Int_WallAccent": (0.30, 0.05, 0.06),
    "Cas_Felt": (0.02, 0.20, 0.08), "Cas_FeltBlue": (0.02, 0.06, 0.22), "Cas_Screen": (0.3, 0.5, 1.0),
}
EMISSIVE = {"Int_Light": 6.0, "Cas_Screen": 4.0}


def clear_scene():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)


def collection(name):
    c = bpy.data.collections.get(name)
    if c is None:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c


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
    col = SLOTS[name]
    if name in EMISSIVE:
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = (*col, 1)
        em.inputs["Strength"].default_value = EMISSIVE[name]
        nt.links.new(em.outputs[0], out.inputs[0])
        return m
    p = nt.nodes.new("ShaderNodeBsdfPrincipled")
    p.inputs["Base Color"].default_value = (*col, 1)
    p.inputs["Roughness"].default_value = 0.2 if name in ("Int_Trim", "Int_Glass") else 0.7
    p.inputs["Metallic"].default_value = 1.0 if name == "Int_Trim" else 0.0
    nt.links.new(p.outputs[0], out.inputs[0])
    return m


class Part:
    """Accumulates primitives into one bmesh; a transform stack places sub-assemblies (as in build_interior.py)."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []
        self.M = [Matrix()]

    def push(self, loc=(0, 0, 0), rz=0.0, rx=0.0):
        self.M.append(self.M[-1] @ Matrix.Translation(Vector(loc)) @ Matrix.Rotation(math.radians(rz), 4, "Z")
                      @ Matrix.Rotation(math.radians(rx), 4, "X"))

    def pop(self):
        self.M.pop()

    def _mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag(self, verts, m, smooth=False):
        idx = self._mi(m)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = idx
            f.smooth = smooth and len(f.verts) <= 4

    def box(self, c, s, m, rz=0.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ Matrix.Diagonal((*s, 1))
        self._tag(bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)["verts"], m)

    def boxr(self, x0, x1, y0, y1, z0, z1, m):
        self.box(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), m)

    def cyl(self, c, r, h, m, seg=20, r2=None, axis="Z"):
        A = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(math.pi / 2, 4, "X")}[axis]
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ A
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h, matrix=M)
        self._tag(res["verts"], m, smooth=seg >= 8)

    def ring(self, c, r_out, r_in, z0, z1, m, seg=40):
        """A flat ring (tube) round the z axis through c: outer and inner walls, top and bottom."""
        idx = self._mi(m)
        M = self.M[-1]

        def circ(r, z):
            return [self.bm.verts.new(M @ Vector((c[0] + r * math.cos(TAU * i / seg), c[1] + r * math.sin(TAU * i / seg), z)))
                    for i in range(seg)]
        ob, ot, ib, it = circ(r_out, z0), circ(r_out, z1), circ(r_in, z0), circ(r_in, z1)
        for i in range(seg):
            j = (i + 1) % seg
            for q in ((ob[i], ob[j], ot[j], ot[i]), (ib[j], ib[i], it[i], it[j]), (ot[i], ot[j], it[j], it[i]), (ob[j], ob[i], ib[i], ib[j])):
                f = self.bm.faces.new(q)
                f.material_index = idx

    def ball(self, c, r, m, sub=1, sz=1.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Diagonal((1, 1, sz, 1))
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=sub, radius=r, matrix=M)
        for f in {f for v in res["verts"] for f in v.link_faces}:
            f.material_index = self._mi(m)
            f.smooth = True

    def slab(self, outline_xy, z0, z1, m):
        """Extrude a polygon given in the x/y plane (counter-clockwise) between z0 and z1."""
        idx = self._mi(m)
        M = self.M[-1]
        a = [self.bm.verts.new(M @ Vector((x, y, z0))) for x, y in outline_xy]
        b = [self.bm.verts.new(M @ Vector((x, y, z1))) for x, y in outline_xy]
        faces = [self.bm.faces.new(a[::-1]), self.bm.faces.new(b)]
        n = len(a)
        for i in range(n):
            j = (i + 1) % n
            faces.append(self.bm.faces.new((a[i], a[j], b[j], b[i])))
        for f in faces:
            f.material_index = idx

    def build(self, col, bevel=0.0):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0001)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv = bm.loops.layers.uv.new("UVMap")
        for f in bm.faces:
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for lp in f.loops:
                co = lp.vert.co
                lp[uv].uv = (co.x, co.y) if ax == 2 else ((co.y, co.z) if ax == 0 else (co.x, co.z))
        me = bpy.data.meshes.new(self.name)
        bm.to_mesh(me)
        bm.free()
        for m in self.mats:
            me.materials.append(slot_mat(m))
        ob = bpy.data.objects.new(self.name, me)
        col.objects.link(ob)
        if bevel > 0:
            md = ob.modifiers.new("Bevel", "BEVEL")
            md.width = bevel
            md.segments = 2
            md.limit_method = "ANGLE"
            md.angle_limit = math.radians(35)
        return ob


# ------------------------------------------------------------------ shared bits
def outline_ellipse(rx, ry, seg=40, a0=0.0, a1=TAU):
    full = abs(a1 - a0 - TAU) < 1e-6
    n = seg if full else seg + 1
    return [(rx * math.cos(a0 + (a1 - a0) * i / seg), ry * math.sin(a0 + (a1 - a0) * i / seg)) for i in range(n)]


def stool(p, x, y, face_deg=0.0):
    """Bar stool at (x, y); the sitter faces face_deg (0 = Blender -y, the table / machine is at -y... +y)."""
    p.push((x, y, 0), face_deg)
    p.cyl((0, 0, 0.015), 0.22, 0.03, "Int_Trim", seg=20)
    p.cyl((0, 0, 0.36), 0.03, 0.68, "Int_Trim", seg=10)
    p.cyl((0, 0, 0.28), 0.17, 0.02, "Int_Trim", seg=16)                      # foot ring
    p.cyl((0, 0, 0.73), 0.21, 0.08, "Int_Fabric", seg=20)
    p.boxr(-0.18, 0.18, -0.24, -0.2, 0.78, 1.08, "Int_Fabric")                 # low back (on the far side from the machine)
    p.pop()


def chair(p, x, y, face_deg):
    """Padded table chair; the sitter faces face_deg (0 = the sitter looks toward Blender +y)."""
    p.push((x, y, 0), face_deg)
    for lx in (-0.2, 0.2):
        for ly in (-0.2, 0.2):
            p.cyl((lx, ly, 0.24), 0.022, 0.48, "Int_Wood", seg=8)
    p.box((0, 0, 0.5), (0.5, 0.5, 0.08), "Int_Fabric")
    p.box((0, -0.23, 0.82), (0.5, 0.06, 0.6), "Int_Fabric")
    p.box((0, -0.265, 0.82), (0.52, 0.02, 0.62), "Int_Wood")
    p.pop()


def chip_stack(p, x, y, z, n, mat, r=0.02):
    p.cyl((x, y, z + n * 0.0035 / 2), r, n * 0.0035, mat, seg=12)


def chip_tray(p, x0, x1, y, z):
    """Dealer's chip rack: rows of stacks in a wooden tray."""
    p.boxr(x0, x1, y - 0.07, y + 0.07, z - 0.02, z + 0.01, "Int_Wood")
    mats = ["Int_Accent", "Int_Linen", "Int_Trim", "Cas_FeltBlue", "Int_Fabric"]
    n = int((x1 - x0) / 0.05)
    for i in range(n):
        chip_stack(p, x0 + 0.025 + i * 0.05, y, z + 0.01, 10, mats[i % len(mats)], r=0.019)


def felt_table(p, outline, top_z, felt, rail=0.09):
    """Table top from an x/y outline: wooden skirt, felt top, padded rail along the outline."""
    p.slab(outline, top_z - 0.12, top_z - 0.02, "Int_Wood")
    p.slab(outline, top_z - 0.02, top_z, felt)
    # padded rail: thin slabs along each edge of the outline
    n = len(outline)
    for i in range(n):
        (x0, y0), (x1, y1) = outline[i], outline[(i + 1) % n]
        L = math.hypot(x1 - x0, y1 - y0)
        if L < 1e-4:
            continue
        ang = math.degrees(math.atan2(y1 - y0, x1 - x0))
        p.box(((x0 + x1) / 2, (y0 + y1) / 2, top_z + 0.025), (L + 0.02, rail, 0.07), "Int_Fabric", rz=ang)


def pedestal(p, x, y, top_z, r=0.25):
    p.cyl((x, y, 0.03), r, 0.06, "Int_Wood", seg=20)
    p.cyl((x, y, top_z / 2), 0.12, top_z - 0.12, "Int_Wood", seg=16)


# ------------------------------------------------------------------ pieces
def f_slot_bank(col):
    """Three slot machines side by side (2.4 m) with stools; screens face the player (Blender -y)."""
    p = Part("SM_Casino_SlotBank")
    for i, x in enumerate((-0.8, 0.0, 0.8)):
        p.push((x, 0.38, 0))
        p.boxr(-0.36, 0.36, -0.28, 0.32, 0.0, 0.08, "Int_Trim")                    # plinth
        p.boxr(-0.35, 0.35, -0.27, 0.31, 0.08, 0.95, "Int_Wood")                   # base cabinet
        p.boxr(-0.33, 0.33, -0.33, -0.2, 0.86, 0.94, "Int_Accent")                 # button deck
        for bx in (-0.22, -0.08, 0.06, 0.2):
            p.cyl((bx, -0.3, 0.955), 0.025, 0.02, "Int_Light", seg=10)
        p.boxr(-0.34, 0.34, -0.12, 0.3, 0.95, 1.85, "Int_Wood")                    # upper cabinet
        p.boxr(-0.29, 0.29, -0.135, -0.11, 1.0, 1.42, "Cas_Screen")                 # main screen (reels)
        p.boxr(-0.29, 0.29, -0.135, -0.11, 1.48, 1.78, "Cas_Screen")                # pay table screen
        for z in (0.99, 1.43, 1.47, 1.79):
            p.boxr(-0.31, 0.31, -0.14, -0.12, z - 0.01, z + 0.01, "Int_Trim")
        p.boxr(-0.35, 0.35, -0.12, 0.3, 1.85, 2.08, "Int_Light")                    # topper light box
        p.boxr(-0.36, 0.36, -0.13, 0.31, 2.08, 2.12, "Int_Trim")
        p.cyl((0.4, 0.05, 1.05), 0.018, 0.3, "Int_Trim", seg=8)                     # side lever
        p.ball((0.4, 0.05, 1.22), 0.04, "Int_Accent", sub=1)
        p.pop()
        stool(p, x, -0.45, 0.0)
    return p.build(col, 0.006)


def f_roulette(col):
    """European roulette table: wheel bowl on the right (Blender +x), betting layout, 5 stools on the front."""
    p = Part("SM_Casino_Roulette")
    top = 0.9
    L, Dp = 3.0, 1.3
    outline = [(-L / 2, -Dp / 2), (L / 2, -Dp / 2), (L / 2, Dp / 2), (-L / 2, Dp / 2)]
    for x in (-1.1, 0.0, 1.0):
        pedestal(p, x, 0.0, top - 0.12)
    felt_table(p, outline, top, "Cas_Felt")
    # betting layout (generic grid: 12 x 3 numbers, zero, outside bets)
    for c in range(13):
        x = -1.25 + c * 0.13
        p.boxr(x - 0.003, x + 0.003, -0.25, 0.25, top, top + 0.003, "Int_Linen")
    for r in range(4):
        y = -0.25 + r * (0.5 / 3)
        p.boxr(-1.25, 0.31, y - 0.003, y + 0.003, top, top + 0.003, "Int_Linen")
    for r in range(3):
        for c in range(12):
            if (r + c) % 2 == 0:
                x = -1.25 + c * 0.13 + 0.065
                y = -0.25 + r * (0.5 / 3) + 0.083
                p.cyl((x, y, top + 0.002), 0.03, 0.003, "Int_Accent", seg=10)
    p.boxr(-1.25, 0.31, -0.45, -0.3, top, top + 0.003, "Int_Linen")              # outside bets strip
    # wheel bowl (the rotor is SM_Casino_RouletteRotor, placed at (1.0, 0, top + 0.02))
    # open bowl: a floor under the rotor, the wall, the ball track inside the wall and a brass rim (19d: the rotor shows)
    p.cyl((1.0, 0.0, top + 0.02), 0.5, 0.04, "Int_Wood", seg=40)
    p.ring((1.0, 0.0), 0.5, 0.455, top, top + 0.15, "Int_Wood")
    p.ring((1.0, 0.0), 0.455, 0.405, top + 0.12, top + 0.13, "Int_Linen")
    p.ring((1.0, 0.0), 0.505, 0.455, top + 0.15, top + 0.16, "Int_Trim")
    # dealer side: chip tray and marker
    chip_tray(p, -1.0, -0.2, 0.55, top)
    p.cyl((-0.3, 0.0, top + 0.05), 0.02, 0.1, "Int_Trim", seg=10)
    for i in range(5):
        stool(p, -1.25 + i * 0.6, -0.95, 0.0)
    return p.build(col, 0.006)


def f_roulette_rotor(col):
    """The spinning part of the wheel (origin at its centre); numbered pockets in alternating colours."""
    p = Part("SM_Casino_RouletteRotor")
    p.cyl((0, 0, 0.03), 0.4, 0.04, "Int_Wood", seg=37 * 2)
    for i in range(37):
        a = TAU * i / 37
        m = "Cas_Felt" if i == 0 else ("Int_Accent" if i % 2 else "Int_Wood")
        p.push((0.33 * math.cos(a), 0.33 * math.sin(a), 0.055), math.degrees(a))
        p.box((0, 0, 0), (0.09, 0.055, 0.012), m)
        p.pop()
    p.cyl((0, 0, 0.07), 0.24, 0.04, "Int_Trim", seg=32, r2=0.12)               # centre cone
    for k in range(4):
        a = TAU * k / 4
        p.box((0.1 * math.cos(a), 0.1 * math.sin(a), 0.11), (0.2, 0.02, 0.02), "Int_Trim", rz=math.degrees(a))
    p.cyl((0, 0, 0.13), 0.03, 0.05, "Int_Trim", seg=12)
    return p.build(col, 0.0)


def semi_outline(R=1.1, back=0.45, seg=36):
    """Half-moon table: straight dealer edge at Blender y=+back, arc toward the players (-y)."""
    arc = outline_ellipse(R, R * 0.85, seg, math.pi, TAU)       # from -x through -y to +x
    pts = [(x, y + back - 0.05) for x, y in arc]
    return pts + [(R, back), (-R, back)]


def f_halfmoon(col, name, felt, seats=5):
    p = Part(name)
    top = 0.9
    outline = semi_outline()
    pedestal(p, -0.5, 0.1, top - 0.12)
    pedestal(p, 0.5, 0.1, top - 0.12)
    felt_table(p, outline, top, felt)
    # printed arcs and betting spots (generic)
    for k in range(seats):
        a = math.pi + math.pi * (k + 0.5) / seats
        p.cyl((0.75 * math.cos(a), 0.62 * math.sin(a) + 0.4, top + 0.002), 0.06, 0.003, "Int_Linen", seg=16)
        chair(p, 1.45 * math.cos(a), 1.22 * math.sin(a) + 0.4, math.degrees(a) + 90.0)   # faces the table centre
    for r in (0.45, 0.5):
        for i in range(24):
            a0 = math.pi * (1.15 + 0.7 * i / 24)
            p.box((r * math.cos(a0), 0.85 * r * math.sin(a0) + 0.4, top + 0.002), (0.05, 0.006, 0.003), "Int_Trim", rz=math.degrees(a0) + 90)
    chip_tray(p, -0.4, 0.4, 0.3, top)
    p.boxr(0.62, 0.86, 0.12, 0.3, top, top + 0.1, "Int_Wood")                     # card shoe
    p.boxr(0.64, 0.84, 0.11, 0.13, top + 0.02, top + 0.08, "Int_Accent")
    p.boxr(-0.8, -0.62, 0.15, 0.3, top, top + 0.12, "Int_Glass")                   # discard holder
    return p.build(col, 0.006)


def f_baccarat(col):
    """Baccarat table: wide oval, dealer in the middle of the back, 6 seats along the front."""
    p = Part("SM_Casino_Baccarat")
    top = 0.9
    outline = [(x, y) for x, y in outline_ellipse(1.5, 0.8, 48)]
    for x in (-0.8, 0.0, 0.8):
        pedestal(p, x, 0.0, top - 0.12)
    felt_table(p, outline, top, "Cas_Felt")
    p.boxr(-0.45, 0.45, 0.48, 0.81, top - 0.12, top + 0.005, "Int_Wood")          # dealer cut-out panel
    for k in range(6):
        a = math.pi + math.pi * (k + 0.5) / 6
        bx, by = 1.1 * math.cos(a), 0.55 * math.sin(a)
        p.cyl((bx, by, top + 0.002), 0.07, 0.003, "Int_Linen", seg=16)              # player box
        p.cyl((bx * 0.8, by * 0.7, top + 0.002), 0.05, 0.003, "Int_Accent", seg=16)  # banker box
        chair(p, 1.85 * math.cos(a), 1.05 * math.sin(a), math.degrees(math.atan2(-1.05 * math.sin(a), -1.85 * math.cos(a))) - 90.0)
    chip_tray(p, -0.35, 0.35, 0.6, top)
    p.boxr(0.5, 0.72, 0.4, 0.58, top, top + 0.1, "Int_Wood")                       # shoe
    return p.build(col, 0.006)


def f_cage(col):
    """Cashier cage against a wall: back panel, counter with two windows, brass grille and a glowing sign band."""
    p = Part("SM_Casino_Cage")
    W = 4.0
    p.boxr(-W / 2, W / 2, 0.45, 0.6, 0.0, 2.7, "Int_WallAccent")                  # back panel (wall side)
    p.boxr(-W / 2, W / 2, -0.6, -0.1, 0.0, 1.05, "Int_Wood")                     # counter body
    p.boxr(-W / 2 - 0.02, W / 2 + 0.02, -0.66, -0.06, 1.05, 1.1, "Int_Stone")     # counter top
    p.boxr(-W / 2, W / 2, -0.62, -0.58, 0.1, 1.0, "Int_Trim")                     # brass front strip
    for x in (-W / 2, W / 2):
        p.boxr(x - 0.08, x + 0.08, -0.6, 0.6, 0.0, 2.7, "Int_Wood")               # side posts
    p.boxr(-W / 2, W / 2, -0.6, 0.6, 2.4, 2.7, "Int_Wood")                        # header
    p.boxr(-W / 2 + 0.1, W / 2 - 0.1, -0.62, -0.6, 2.45, 2.62, "Cas_Screen")        # sign band
    # grille between counter and header, with two open windows
    windows = [(-0.9, 0.5), (0.9, 0.5)]
    nb = int(W / 0.08)
    for i in range(nb + 1):
        x = -W / 2 + i * W / nb
        if any(abs(x - wx) < ww / 2 for wx, ww in windows):
            p.cyl((x, -0.3, 2.2), 0.008, 0.4, "Int_Trim", seg=6)                  # short bars above the window
        else:
            p.cyl((x, -0.3, 1.75), 0.008, 1.3, "Int_Trim", seg=6)
    for wx, ww in windows:
        p.boxr(wx - ww / 2, wx + ww / 2, -0.32, -0.28, 1.95, 2.0, "Int_Trim")
        p.boxr(wx - 0.2, wx + 0.2, -0.5, -0.2, 1.1, 1.12, "Int_Linen")            # chip tray in the window
        for k in range(6):
            chip_stack(p, wx - 0.15 + k * 0.06, -0.35, 1.12, 8, ["Int_Accent", "Int_Linen", "Cas_FeltBlue"][k % 3])
    p.boxr(-W / 2, W / 2, -0.3, -0.29, 1.1, 2.4, "Int_Glass")
    # back shelves with chip racks
    for z in (1.3, 1.7):
        p.boxr(-1.6, 1.6, 0.25, 0.45, z, z + 0.03, "Int_Wood")
        for k in range(20):
            chip_stack(p, -1.5 + k * 0.155, 0.35, z + 0.03, 14, ["Int_Accent", "Int_Linen", "Int_Trim", "Cas_FeltBlue"][k % 4])
    return p.build(col, 0.005)


PIECES = [f_slot_bank, f_roulette, f_roulette_rotor,
          lambda c: f_halfmoon(c, "SM_Casino_Blackjack", "Cas_Felt"),
          lambda c: f_halfmoon(c, "SM_Casino_Stud", "Cas_FeltBlue"),
          f_baccarat, f_cage]


# ------------------------------------------------------------------ export / preview
def export(objs):
    os.makedirs(ROOT, exist_ok=True)
    opts = dict(use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", global_scale=1.0,
                axis_forward="-Z", axis_up="Y", object_types={"MESH"}, use_mesh_modifiers=True, mesh_smooth_type="FACE",
                add_leaf_bones=False, bake_anim=False, path_mode="AUTO")
    for ob in objs:
        bpy.ops.object.select_all(action="DESELECT")
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(ROOT, ob.name + ".fbx"), **opts)


def render_preview(path, loc, rot, lens=24, samples=24):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1280, 720
    world = bpy.data.worlds.get("Sky") or bpy.data.worlds.new("Sky")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.5, 0.5, 0.55, 1)
    sc.world = world
    if "PrevSun" not in bpy.data.objects:
        sun = bpy.data.objects.new("PrevSun", bpy.data.lights.new("PrevSun", "SUN"))
        sun.data.energy = 3.0
        sun.rotation_euler = (math.radians(45), 0, math.radians(30))
        sc.collection.objects.link(sun)
    cam = bpy.data.objects.get("PrevCam") or bpy.data.objects.new("PrevCam", bpy.data.cameras.new("PrevCam"))
    if cam.name not in sc.collection.objects:
        sc.collection.objects.link(cam)
    cam.data.lens = lens
    cam.location = loc
    cam.rotation_euler = [math.radians(a) for a in rot]
    sc.camera = cam
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["meshes", "preview"]
    clear_scene()
    for m in [m for m in bpy.data.materials if m.name in SLOTS]:
        bpy.data.materials.remove(m)
    col = collection("Casino")
    objs = [fn(col) for fn in PIECES]
    if "meshes" in args:
        export(objs)
    # lay out for the preview: a row of everything, the rotor on its table
    xs = 0.0
    for ob in objs:
        if ob.name == "SM_Casino_RouletteRotor":
            continue
        w = ob.dimensions.x
        ob.location = (xs + w / 2, 0, 0)
        if ob.name == "SM_Casino_Roulette":
            rot = bpy.data.objects["SM_Casino_RouletteRotor"]
            rot.location = (xs + w / 2 + 1.0, 0, 0.92)
        xs += w + 0.8
        print("%-26s %.2f x %.2f x %.2f m  tris %d" % (ob.name, ob.dimensions.x, ob.dimensions.y, ob.dimensions.z,
                                                     sum(len(pl.vertices) - 2 for pl in ob.data.polygons)))
    if "preview" in args:
        os.makedirs(PREV, exist_ok=True)
        render_preview(os.path.join(PREV, "casino_pieces.png"), (xs / 2, -9.5, 5.0), (65, 0, 0), lens=22)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Casino.blend"))


main()
