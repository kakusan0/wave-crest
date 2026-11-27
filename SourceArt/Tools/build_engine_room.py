"""Build the engine room and the swappable engine parts (Blender, run inside Blender).

Each part is one object whose origin is its slot's attach point (top of the plinth), so it
drops straight into the slot in Unreal. Objects are laid out at their slot positions for
preview; export_engine_parts() moves each one to the origin while exporting.
"""
import bpy, bmesh, math, json, os
from mathutils import Matrix, Vector

COL = "EngineRoom"
OUT = "C:/UnrealProjects/MyProject/SourceArt/Engine"

# slot attach points (Blender m). Unreal: x*100, -y*100, z*100
SLOTS = {"ME": (2.0, 0.0, 0.3), "TC": (11.3, 0.0, 3.6), "PR": (-14.0, 0.0, 0.3),
         "RD": (-19.5, 0.0, 0.3), "BT": (2.0, -9.0, 0.3), "GN": (2.0, 10.0, 0.3)}

MATS = {
    "ER_Floor": ((0.12, 0.14, 0.13), 0.6, 0.3), "ER_Wall": ((0.55, 0.57, 0.58), 0.6, 0.0),
    "Machine_Grey": ((0.35, 0.38, 0.40), 0.45, 0.2), "Machine_Blue": ((0.08, 0.22, 0.45), 0.4, 0.1),
    "Machine_Green": ((0.18, 0.32, 0.22), 0.45, 0.1), "Bronze": ((0.72, 0.48, 0.20), 0.3, 1.0),
    "Steel_Dark": ((0.08, 0.08, 0.09), 0.5, 0.6), "Pipe_Red": ((0.55, 0.05, 0.04), 0.45, 0.0),
    "Metal": ((0.6, 0.6, 0.62), 0.3, 1.0), "Paint_Yellow": ((0.9, 0.68, 0.04), 0.5, 0.0),
    "Hull_Red": ((0.5, 0.06, 0.05), 0.5, 0.0), "Light_Panel": ((1, 1, 1), 0.3, 0.0),
    "Console_Dark": ((0.03, 0.03, 0.035), 0.4, 0.2), "Screen_Amber": ((1, 0.6, 0.1), 0.2, 0.0),
    "Ceiling_White": ((0.8, 0.8, 0.78), 0.7, 0.0),
}


def mat(name):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        rgb, rough, metal = MATS[name]
        nt = m.node_tree
        p = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if p is None:
            p = nt.nodes.new("ShaderNodeBsdfPrincipled")
            out = next((n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"), None) or nt.nodes.new("ShaderNodeOutputMaterial")
            nt.links.new(p.outputs[0], out.inputs[0])
        p.inputs["Base Color"].default_value = (*rgb, 1)
        p.inputs["Roughness"].default_value = rough
        p.inputs["Metallic"].default_value = metal
    return m


ROT_X = Matrix.Rotation(math.pi / 2, 4, 'Y')   # Z-axis primitive -> along X
ROT_Y = Matrix.Rotation(-math.pi / 2, 4, 'X')  # Z-axis primitive -> along Y


class Part:
    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []

    def _mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag(self, verts, m):
        idx = self._mi(m)
        faces = set()
        for v in verts:
            faces.update(v.link_faces)
        for f in faces:
            f.material_index = idx

    def box(self, c, s, m, rot=None):
        M = Matrix.Translation(Vector(c)) @ (rot or Matrix()) @ Matrix.Diagonal((*s, 1))
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)
        self._tag(r["verts"], m)

    def cyl(self, c, r, d, m, axis="Z", seg=24, r2=None, rot=None):
        A = {"Z": Matrix(), "X": ROT_X, "Y": ROT_Y}[axis]
        M = Matrix.Translation(Vector(c)) @ (rot or Matrix()) @ A
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r,
                                    radius2=r if r2 is None else r2, depth=d, matrix=M)
        self._tag(res["verts"], m)

    def tube(self, c, rin, rout, length, m, axis="Y", seg=32):
        A = {"Z": Matrix(), "X": ROT_X, "Y": ROT_Y}[axis]
        M = Matrix.Translation(Vector(c)) @ A
        bm = self.bm
        rings = []
        for z in (-length / 2, length / 2):
            for r in (rout, rin):
                rings.append([bm.verts.new(M @ Vector((r * math.cos(2 * math.pi * i / seg),
                                                        r * math.sin(2 * math.pi * i / seg), z))) for i in range(seg)])
        o0, i0, o1, i1 = rings
        idx = self._mi(m)
        for i in range(seg):
            j = (i + 1) % seg
            for q in ((o0[i], o0[j], o1[j], o1[i]), (i0[j], i0[i], i1[i], i1[j]),
                      (o0[j], o0[i], i0[i], i0[j]), (o1[i], o1[j], i1[j], i1[i])):
                f = bm.faces.new(q)
                f.material_index = idx

    def blades(self, c, n, length, chord, thick, m, axis="X", pitch=25.0, hub=0.5, phase=0.0):
        """n blades radiating from an axis through c."""
        A = {"X": Matrix(), "Y": Matrix.Rotation(math.pi / 2, 4, 'Z'), "Z": Matrix.Rotation(-math.pi / 2, 4, 'Y')}[axis]
        for k in range(n):
            ang = 2 * math.pi * k / n + phase
            R = A @ Matrix.Rotation(ang, 4, 'X') @ Matrix.Translation((0, 0, hub + length / 2)) \
                @ Matrix.Rotation(math.radians(pitch), 4, 'Z') @ Matrix.Diagonal((thick, chord, length, 1))
            M = Matrix.Translation(Vector(c)) @ R
            # unit cube subdivided along the radial axis, then shaped into a skewed, tapered blade
            for v in self.bm.verts:          # mark existing geometry; new verts come back untagged
                v.tag = True
            res = bmesh.ops.create_cube(self.bm, size=1.0)
            vs = res["verts"]
            for v in vs:
                v.tag = False
            edges = list({e for v in vs for e in v.link_edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 0.5})
            bmesh.ops.subdivide_edges(self.bm, edges=edges, cuts=3, use_grid_fill=True)
            allv = [v for v in self.bm.verts if not v.tag]
            for v in allv:
                t = v.co.z + 0.5                                    # 0 root .. 1 tip
                w = 0.75 + 0.6 * math.sin(math.pi * min(t, 0.95)) - 0.45 * t * t   # chord profile
                v.co.y = v.co.y * w + 0.18 * t * t                  # skew toward trailing side
                v.co.x *= (1.0 - 0.6 * t)                           # thinner at tip
                v.co = M @ v.co
            self._tag(list(allv), m)

    def rails(self, x0, x1, y0, y1, z, m, h=1.0):
        """Simple handrail rectangle at height z (posts + top rail)."""
        for (a, b) in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            ln = math.dist(a, b)
            mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, z + h)
            axis = "X" if abs(a[1] - b[1]) < 1e-6 else "Y"
            self.cyl(mid, 0.03, ln, m, axis=axis, seg=8)
            self.cyl((mid[0], mid[1], z + h * 0.5), 0.02, ln, m, axis=axis, seg=8)
            steps = max(1, int(ln / 1.5))
            for i in range(steps + 1):
                t = i / steps
                self.cyl((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, z + h / 2), 0.03, h, m, seg=8)

    def build(self, loc=(0, 0, 0), flip=False, bevel=0.025):
        if flip:
            bmesh.ops.reverse_faces(self.bm, faces=self.bm.faces[:])
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(mat(m))
        ob = bpy.data.objects.new(self.name, me)
        bpy.data.collections[COL].objects.link(ob)
        ob.location = loc
        if bevel:
            b = ob.modifiers.new("Bevel", "BEVEL")
            b.width = bevel
            b.segments = 2
            b.limit_method = "ANGLE"
            b.harden_normals = False
        for p in me.polygons:
            p.use_smooth = False
        return ob


# ---------------------------------------------------------------- room
def room():
    p = Part("SM_ER_Room")
    L, W, H = 44.0, 28.0, 11.0
    # shell (inward faces): floor, walls, ceiling as separate boxes so materials differ
    sh = Part("tmp")
    p.box((0, 0, -0.1), (L, W, 0.2), "ER_Floor")
    p.box((0, 0, H + 0.1), (L, W, 0.2), "Ceiling_White")
    p.box((L / 2 + 0.1, 0, H / 2), (0.2, W, H), "ER_Wall")
    p.box((-L / 2 - 0.1, 0, H / 2), (0.2, W, H), "ER_Wall")
    p.box((0, W / 2 + 0.1, H / 2), (L, 0.2, H), "ER_Wall")
    p.box((0, -W / 2 - 0.1, H / 2), (L, 0.2, H), "ER_Wall")
    # wall stiffeners (frames) every 2.2 m
    for i in range(-9, 10):
        x = i * 2.2
        for y in (W / 2 - 0.15, -W / 2 + 0.15):
            p.box((x, y, H / 2), (0.25, 0.3, H), "ER_Wall")
    # floor plate seams / walkway stripes
    for y in (-6.2, 6.2):
        p.box((0, y, 0.01), (L - 1, 0.12, 0.02), "Paint_Yellow")
    for x in (-17.0, 15.0):
        p.box((x, 0, 0.01), (0.12, W - 1, 0.02), "Paint_Yellow")
    # slot plinths
    p.box((SLOTS["ME"][0], 0, 0.15), (16.5, 5.0, 0.3), "Steel_Dark")
    p.box((SLOTS["PR"][0], 0, 0.15), (7.0, 6.0, 0.3), "Steel_Dark")
    p.box((SLOTS["RD"][0], 0, 0.15), (4.0, 4.0, 0.3), "Steel_Dark")
    p.box((SLOTS["BT"][0], SLOTS["BT"][1], 0.15), (6.0, 5.0, 0.3), "Steel_Dark")
    p.box((SLOTS["GN"][0], SLOTS["GN"][1], 0.15), (21.0, 3.6, 0.3), "Steel_Dark")
    # turbo stand
    tx = SLOTS["TC"][0]
    p.box((tx, 0, 1.8), (1.6, 3.6, 3.6), "Machine_Grey")
    p.box((tx, 0, 3.55), (2.0, 4.2, 0.1), "Steel_Dark")
    # shaft line from engine to propulsor, running in a trench
    p.box((-6.0, 0, 0.02), (12.0, 1.4, 0.04), "Steel_Dark")
    # pipes along the walls
    for z, m in ((8.6, "Pipe_Red"), (8.0, "Machine_Green"), (7.4, "Machine_Blue"), (6.8, "Metal")):
        for y in (W / 2 - 0.7, -W / 2 + 0.7):
            p.cyl((0, y, z), 0.16, L - 2, m, axis="X", seg=12)
    # pipe brackets
    for i in range(-9, 10):
        for y in (W / 2 - 0.6, -W / 2 + 0.6):
            p.box((i * 2.2, y, 7.7), (0.12, 0.5, 2.4), "Steel_Dark")
    # gantry crane rails
    for y in (-5.5, 5.5):
        p.box((0, y, 9.9), (L - 1, 0.5, 0.7), "Paint_Yellow")
    p.box((3.0, 0, 9.4), (1.0, 11.5, 0.9), "Paint_Yellow")      # bridge beam
    p.box((3.0, 0, 8.7), (0.9, 0.9, 0.6), "Steel_Dark")         # hoist
    p.cyl((3.0, 0, 7.8), 0.03, 1.2, "Steel_Dark", seg=6)
    # ceiling light panels
    for x in (-15, -7.5, 0, 7.5, 15):
        for y in (-8, 0, 8):
            p.box((x, y, H - 0.05), (3.0, 0.6, 0.08), "Light_Panel")
    # control console along the fore wall
    cx = L / 2 - 1.2
    p.box((cx, 0, 0.55), (1.2, 8.0, 1.1), "Console_Dark")
    p.box((cx - 0.2, 0, 1.35), (0.5, 8.0, 0.7), "Console_Dark", rot=Matrix.Rotation(math.radians(-25), 4, 'Y'))
    for y in (-3, -1, 1, 3):
        p.box((cx - 0.42, y, 1.45), (0.05, 1.5, 0.45), "Screen_Amber", rot=Matrix.Rotation(math.radians(-25), 4, 'Y'))
    p.box((L / 2 - 0.25, 0, 3.4), (0.1, 8.5, 2.2), "Console_Dark")         # mimic board
    for y in range(-4, 5):
        p.box((L / 2 - 0.31, y * 0.9, 3.4), (0.04, 0.5, 0.25), "Screen_Amber")
    # mezzanine catwalk along port & starboard walls with railings
    for y in (W / 2 - 1.4, -W / 2 + 1.4):
        p.box((0, y, 4.5), (L - 2, 2.4, 0.08), "Steel_Dark")
    p.rails(-L / 2 + 1, L / 2 - 1, W / 2 - 2.6, W / 2 - 2.6, 4.5, "Paint_Yellow")
    p.rails(-L / 2 + 1, L / 2 - 1, -W / 2 + 2.6, -W / 2 + 2.6, 4.5, "Paint_Yellow")
    # ladder posts
    for x in (-18, 18):
        for y in (W / 2 - 2.6, -W / 2 + 2.6):
            p.box((x, y, 2.25), (0.15, 0.15, 4.5), "Paint_Yellow")
    return p.build(flip=False, bevel=0.0)


# ---------------------------------------------------------------- main engines
def diesel(name, body, ncyl, extra=None):
    p = Part(name)
    p.box((0, 0, 0.6), (15.0, 3.8, 1.2), "Steel_Dark")             # bedplate
    p.box((0, 0, 2.4), (14.0, 3.2, 2.4), body)                       # frame box
    p.box((0.3, 0, 4.1), (12.6, 2.6, 1.0), body)                     # cylinder block
    pitch = 12.0 / ncyl
    for i in range(ncyl):
        x = -5.7 + pitch * (i + 0.5) + 0.3
        p.cyl((x, 0, 4.85), 0.55, 0.5, "Machine_Grey", seg=20)       # cylinder cover
        p.cyl((x, 0, 5.2), 0.18, 0.25, "Metal", seg=12)
        for s in (1.62, -1.62):
            p.box((x, s, 2.3), (0.9, 0.05, 1.0), "Machine_Grey")    # crankcase doors
            p.cyl((x, s * 1.02, 2.3), 0.12, 0.06, "Metal", axis="Y", seg=10)
        p.cyl((x, 1.0, 4.95), 0.15, 0.6, "Metal", axis="Y", seg=10)  # exhaust stub
    p.cyl((0.3, 1.55, 4.9), 0.45, 12.4, "Metal", axis="X", seg=18)   # exhaust receiver
    p.cyl((0.3, -1.55, 4.4), 0.25, 12.4, "Machine_Grey", axis="X", seg=12)  # scavenge air
    p.cyl((-7.3, 0, 2.2), 1.7, 0.5, "Steel_Dark", axis="X", seg=40)  # flywheel
    p.cyl((-7.9, 0, 2.2), 0.35, 1.2, "Metal", axis="X", seg=16)      # shaft coupling
    p.rails(-6.8, 7.0, -1.25, 1.25, 4.6, "Paint_Yellow", h=0.9)       # top platform rail
    if extra:
        extra(p)
    return p


def lng_extra(p):
    p.cyl((0.3, -1.1, 5.25), 0.22, 12.0, "Paint_Yellow", axis="X", seg=12)  # double-wall gas pipe
    p.box((7.6, 0, 1.6), (1.0, 2.8, 3.2), "Machine_Blue")                    # gas valve unit
    for y in (-0.9, 0.9):
        p.cyl((7.6, y, 3.6), 0.12, 0.8, "Paint_Yellow", seg=10)


def gas_turbine():
    p = Part("SM_ER_ME2")
    p.box((0, 0, 0.4), (15.0, 3.6, 0.8), "Steel_Dark")                     # skid
    for x in (-5, 0, 5):
        p.box((x, 0, 1.2), (0.6, 2.4, 0.9), "Machine_Grey")                # supports
    cz = 2.6
    p.cyl((6.5, 0, cz), 1.3, 1.2, "Metal", axis="X", seg=40, r2=0.9)        # bellmouth
    p.cyl((4.3, 0, cz), 1.05, 3.2, "Metal", axis="X", seg=40, r2=0.95)      # compressor
    p.cyl((1.6, 0, cz), 1.5, 2.2, "Machine_Grey", axis="X", seg=40)        # combustor
    for i in range(10):
        a = 2 * math.pi * i / 10
        p.cyl((1.6, 1.6 * math.cos(a), cz + 1.6 * math.sin(a)), 0.12, 2.0, "Metal", axis="X", seg=8)
    p.cyl((-0.8, 0, cz), 1.25, 2.6, "Metal", axis="X", seg=40, r2=1.4)      # turbine
    p.cyl((-3.6, 0, cz), 1.1, 3.0, "Steel_Dark", axis="X", seg=40)         # power turbine
    p.box((-6.2, 0, 3.4), (2.4, 3.2, 4.4), "Machine_Grey")                 # exhaust collector
    p.box((-6.2, 0, 5.4), (2.0, 2.6, 0.4), "Steel_Dark")
    for x in (6.5, 4.3, -0.8):
        p.cyl((x, 0, cz), 1.32 if x > 5 else 1.12, 0.12, "Steel_Dark", axis="X", seg=40)  # flanges
    p.cyl((-7.6, 0, 1.6), 0.35, 1.2, "Metal", axis="X", seg=16)
    return p


def hybrid():
    p = Part("SM_ER_ME3")
    p.box((0, 0, 0.3), (15.0, 3.8, 0.6), "Steel_Dark")
    # propulsion motor
    p.cyl((-3.5, 0, 2.3), 1.8, 5.5, "Machine_Grey", axis="X", seg=48)
    for i in range(9):
        p.cyl((-5.9 + i * 0.6, 0, 2.3), 1.9, 0.12, "Steel_Dark", axis="X", seg=48)  # cooling ribs
    p.cyl((-6.6, 0, 2.3), 0.4, 1.0, "Metal", axis="X", seg=16)
    p.box((-3.5, 0, 4.4), (3.0, 1.6, 0.8), "Machine_Blue")                 # cooler on top
    p.box((-3.5, 0, 1.1), (5.0, 3.4, 1.0), "Machine_Grey")                 # motor feet
    # battery cabinets
    for i in range(4):
        x = 1.0 + i * 1.6
        p.box((x, 0, 1.9), (1.4, 3.0, 2.6), "Machine_Blue")
        for y in (1.52, -1.52):
            p.box((x, y, 2.7), (0.6, 0.04, 0.12), "Screen_Amber")
            p.box((x, y, 1.6), (1.1, 0.03, 1.4), "Machine_Grey")
    p.box((7.2, 0, 1.8), (1.2, 3.2, 2.4), "Machine_Grey")                 # converter
    # cable trays
    p.box((1.0, 0, 3.5), (12.0, 0.8, 0.12), "Steel_Dark")
    for i in range(6):
        p.cyl((-4.0 + i * 2.2, 0, 3.6), 0.06, 0.8, "Pipe_Red", axis="Y", seg=8)
    return p


# ---------------------------------------------------------------- turbochargers
def turbo_unit(p, y):
    p.cyl((0, y, 0.25), 0.55, 0.5, "Steel_Dark", seg=20)                   # foot
    p.cyl((0.5, y, 1.1), 0.85, 0.7, "Metal", axis="X", seg=32)             # compressor scroll
    p.cyl((0.0, y, 1.1), 0.35, 0.6, "Steel_Dark", axis="X", seg=16)        # bearing housing
    p.cyl((-0.5, y, 1.1), 0.75, 0.6, "Machine_Grey", axis="X", seg=32)     # turbine housing
    p.cyl((1.25, y, 1.1), 0.65, 0.8, "Machine_Grey", axis="X", seg=32)     # silencer / filter
    for i in range(5):
        p.cyl((0.95 + i * 0.15, y, 1.1), 0.7, 0.04, "Steel_Dark", axis="X", seg=32)
    p.cyl((-0.5, y, 1.9), 0.3, 1.0, "Metal", seg=16)                       # exhaust outlet


def turbo(name, n):
    p = Part(name)
    if n == 0:
        p.cyl((0, 0, 0.05), 0.6, 0.1, "Steel_Dark", seg=24)                # blank flange
        for i in range(8):
            a = 2 * math.pi * i / 8
            p.cyl((0.5 * math.cos(a), 0.5 * math.sin(a), 0.12), 0.04, 0.06, "Metal", seg=6)
    else:
        for y in ([0.0] if n == 1 else [-1.0, 1.0]):
            turbo_unit(p, y)
    return p


# ---------------------------------------------------------------- propulsors
def prop_display(name, cpp):
    p = Part(name)
    hz = 3.2
    p.box((1.0, 0, 1.3), (1.4, 2.0, 2.6), "Steel_Dark")                    # bearing pedestal
    p.cyl((1.0, 0, hz - 0.3), 0.6, 1.2, "Machine_Grey", axis="X", seg=24)
    p.cyl((2.4, 0, hz), 0.28, 4.4, "Metal", axis="X", seg=20)              # shaft
    add_prop(p, (-0.2, 0, hz), cpp)
    if cpp:
        p.cyl((3.0, 0, hz), 0.55, 1.2, "Machine_Blue", axis="X", seg=24)   # oil distribution box
        p.cyl((3.0, 0, hz + 0.8), 0.08, 0.8, "Metal", seg=8)
    return p


def add_prop(p, c, cpp, scale=1.0):
    x, y, z = c
    if cpp:
        p.cyl((x, y, z), 0.75 * scale, 1.6 * scale, "Bronze", axis="X", seg=32)
        p.cyl((x - 1.0 * scale, y, z), 0.75 * scale, 0.5 * scale, "Bronze", axis="X", seg=32, r2=0.2 * scale)
        p.blades((x, y, z), 4, 1.9 * scale, 1.3 * scale, 0.1 * scale, "Bronze", pitch=30, hub=0.7 * scale)
    else:
        p.cyl((x, y, z), 0.5 * scale, 1.2 * scale, "Bronze", axis="X", seg=28)
        p.cyl((x - 0.8 * scale, y, z), 0.5 * scale, 0.5 * scale, "Bronze", axis="X", seg=28, r2=0.15 * scale)
        p.blades((x, y, z), 5, 2.1 * scale, 0.9 * scale, 0.08 * scale, "Bronze", pitch=22, hub=0.45 * scale)


def add_pod(p, c, frame):
    x, y, z = c
    p.cyl((x, y, z), 1.0, 4.6, "Machine_Grey", axis="X", seg=40)           # pod body
    p.cyl((x - 2.8, y, z), 1.0, 1.0, "Machine_Grey", axis="X", seg=40, r2=0.25)  # tail cone
    p.box((x - 0.2, y, z + 1.6), (2.6, 0.55, 2.4), "Machine_Grey")          # strut
    p.box((x - 0.2, y, z - 1.15), (1.6, 0.12, 0.5), "Machine_Grey")         # skeg fin
    p.cyl((x - 0.2, y, z + 3.0), 1.7, 0.5, "Steel_Dark", seg=40)            # slewing ring
    add_prop(p, (x + 2.9, y, z), False, scale=0.95)
    if frame:
        for yy in (-2.3, 2.3):
            p.box((x - 0.2, y + yy, (z + 3.2) / 2), (0.4, 0.4, z + 3.2), "Paint_Yellow")
        p.box((x - 0.2, y, z + 3.4), (0.5, 5.0, 0.4), "Paint_Yellow")


def azipod_display():
    p = Part("SM_ER_PR2")
    add_pod(p, (0, 0, 2.6), True)
    return p


# ---------------------------------------------------------------- rudders
def rudder(name, flap):
    p = Part(name)
    p.box((0, 0, 0.3), (2.0, 2.0, 0.6), "Steel_Dark")
    p.cyl((0.4, 0, 0.6 + 3.0), 1.0, 5.0, "Hull_Red", seg=24,
          rot=Matrix.Diagonal((1.6, 0.28, 1.0, 1)))                         # elliptic blade
    p.cyl((1.0, 0, 6.6), 0.22, 2.4, "Metal", seg=16)                        # rudder stock
    p.cyl((1.0, 0, 7.6), 0.6, 0.5, "Steel_Dark", seg=24)                    # steering gear ring
    if flap:
        p.box((-1.6, 0.06, 3.6), (0.9, 0.18, 4.6), "Hull_Red", rot=Matrix.Rotation(math.radians(12), 4, 'Z'))
        p.cyl((-1.15, 0, 3.6), 0.08, 4.8, "Metal", seg=10)                  # hinge
        for z in (1.05, 6.15):
            p.box((0.0, 0, z), (3.8, 1.1, 0.08), "Hull_Red")                # end plates
    return p


# ---------------------------------------------------------------- bow thrusters
def thruster(name, rin):
    p = Part(name)
    rout = rin + 0.18
    cz = rout + 0.35
    L = 2.2 + rin
    p.tube((0, 0, cz), rin, rout, L, "Hull_Red", axis="Y")
    for yy in (-L / 2, L / 2):
        p.tube((0, yy, cz), rin, rout + 0.12, 0.15, "Steel_Dark", axis="Y")  # flanges
    p.cyl((0, 0, cz), 0.3 * rin, 0.8 * rin, "Steel_Dark", axis="Y", seg=20)  # hub
    p.blades((0, 0, cz), 4, rin * 0.62, rin * 0.45, 0.06, "Bronze", axis="Y", pitch=30, hub=0.3 * rin)
    for yy in (-L / 3, L / 3):
        p.box((0, yy, (cz - rout) / 2 + 0.05), (rout * 1.6, 0.3, cz - rout + 0.1), "Steel_Dark")  # saddles
    p.box((0, 0, cz + rout + 0.25), (1.0, 0.9, 0.5), "Machine_Grey")        # gearbox
    p.cyl((0, 0, cz + rout + 0.5 + 0.6 * rin + 0.3), 0.45 + 0.15 * rin, 1.2 * rin + 0.6, "Machine_Blue", seg=24)
    return p


# ---------------------------------------------------------------- generators
def genset(p, x):
    p.box((x, 0, 0.2), (6.4, 2.4, 0.4), "Steel_Dark")                      # skid
    p.box((x - 1.3, 0, 1.45), (3.4, 1.7, 2.1), "Machine_Green")           # engine
    for i in range(6):
        p.cyl((x - 2.6 + i * 0.52, 0, 2.6), 0.18, 0.2, "Machine_Grey", seg=12)
    p.cyl((x + 1.6, 0, 1.45), 1.0, 2.4, "Machine_Blue", axis="X", seg=36)  # alternator
    p.box((x + 1.6, 0, 0.7), (2.2, 1.9, 0.6), "Machine_Grey")
    p.cyl((x - 2.2, 0.5, 3.2), 0.18, 1.4, "Metal", seg=12)                 # exhaust
    p.box((x + 2.9, 0.9, 1.0), (0.5, 0.5, 1.2), "Console_Dark")           # terminal box
    p.box((x + 2.9, 1.16, 1.2), (0.3, 0.02, 0.15), "Screen_Amber")


def generators(name, n):
    p = Part(name)
    for i in range(n):
        genset(p, (i - (n - 1) / 2) * 7.0)
    return p


# ---------------------------------------------------------------- exterior variants
def ext_cpp():
    p = Part("SM_Ext_PropCPP")
    add_prop(p, (0, 0, 0), True, scale=1.15)
    return p


def ext_azipod():
    p = Part("SM_Ext_Azipod")
    add_pod(p, (0, 0, 0), False)
    p.box((-0.2, 0, 3.8), (3.4, 0.7, 1.6), "Machine_Grey")                # strut extension up into hull
    return p


def build_all():
    if COL not in bpy.data.collections:
        c = bpy.data.collections.new(COL)
        bpy.context.scene.collection.children.link(c)
    c = bpy.data.collections[COL]
    for ob in list(c.objects):
        me = ob.data
        bpy.data.objects.remove(ob)
        if me and me.users == 0:
            bpy.data.meshes.remove(me)
    ROOM_OFFSET = Vector((0, 60, 0))   # preview: room laid out off to the side of the ship
    objs = {}
    objs["SM_ER_Room"] = room()
    parts = [("ME", diesel("SM_ER_ME0", "Machine_Grey", 8)), ("ME", diesel("SM_ER_ME1", "Machine_Blue", 6, lng_extra)),
             ("ME", gas_turbine()), ("ME", hybrid()),
             ("TC", turbo("SM_ER_TC0", 0)), ("TC", turbo("SM_ER_TC1", 1)), ("TC", turbo("SM_ER_TC2", 2)),
             ("PR", prop_display("SM_ER_PR0", False)), ("PR", prop_display("SM_ER_PR1", True)), ("PR", azipod_display()),
             ("RD", rudder("SM_ER_RD0", False)), ("RD", rudder("SM_ER_RD1", True)),
             ("BT", thruster("SM_ER_BT0", 0.9)), ("BT", thruster("SM_ER_BT1", 1.2)), ("BT", thruster("SM_ER_BT2", 1.5)),
             ("GN", generators("SM_ER_GN0", 1)), ("GN", generators("SM_ER_GN1", 2)), ("GN", generators("SM_ER_GN2", 3))]
    for slot, part in parts:
        ob = part.build()
        objs[ob.name] = ob
    # preview layout: show variant 0 in its slot, others in a row behind the room
    room_ob = objs["SM_ER_Room"]
    room_ob.location = ROOM_OFFSET
    rowx = {}
    for slot, part in parts:
        ob = objs[part.name]
        k = int(part.name[-1])
        if k == 0:
            ob.location = ROOM_OFFSET + Vector(SLOTS[slot])
        else:
            rowx.setdefault(slot, 0)
            ob.location = ROOM_OFFSET + Vector((-30 + 18 * list(SLOTS).index(slot), 30 + 12 * k, 0))
    for nm, part in (("SM_Ext_PropCPP", ext_cpp()), ("SM_Ext_Azipod", ext_azipod())):
        ob = part.build()
        ob.location = ROOM_OFFSET + Vector((40, -10 if "CPP" in nm else -25, 4))
        objs[nm] = ob
    return sorted(objs)


def export_all():
    os.makedirs(OUT, exist_ok=True)
    opts = dict(use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', global_scale=1.0,
                axis_forward='-Z', axis_up='Y', object_types={'MESH'}, use_mesh_modifiers=True, mesh_smooth_type='FACE',
                add_leaf_bones=False, bake_anim=False, path_mode='AUTO')
    if bpy.context.object and bpy.context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    done = []
    for ob in bpy.data.collections[COL].objects:
        keep = ob.location.copy()
        ob.location = (0, 0, 0)
        bpy.ops.object.select_all(action='DESELECT')
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=OUT + "/" + ob.name + ".fbx", **opts)
        ob.location = keep
        done.append(ob.name)
    slots_ue = {k: [v[0] * 100, -v[1] * 100, v[2] * 100] for k, v in SLOTS.items()}
    json.dump({"slots_cm": slots_ue, "room_size_m": [44, 28, 11]}, open(OUT + "/EngineRoom_slots.json", "w"), indent=1)
    return done
