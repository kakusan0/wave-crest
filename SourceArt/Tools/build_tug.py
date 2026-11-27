"""Harbour tug (generic tractor tug, ~30 m) for the berthing assist.

  blender -b --factory-startup --python build_tug.py -- [preview]

Output: SourceArt/Tug/SM_Tug.fbx (+ Tug.blend, Previews/tug.png). Bow toward Blender +x (= Unreal +X), origin at the
waterline amidships. Material slots: Tug_Hull, Tug_Top, Tug_Fender, Tug_Deck, Tug_Glass, Tug_Metal, Tug_Light.
"""
import bpy, bmesh, math, os, sys
from mathutils import Matrix, Vector

ROOT = "C:/UnrealProjects/MyProject/SourceArt/Tug"
PREV = "C:/UnrealProjects/MyProject/SourceArt/Previews"
COLORS = {"Tug_Hull": (0.55, 0.05, 0.04), "Tug_Top": (0.85, 0.85, 0.82), "Tug_Fender": (0.03, 0.03, 0.03),
          "Tug_Deck": (0.18, 0.22, 0.2), "Tug_Glass": (0.05, 0.08, 0.1), "Tug_Metal": (0.8, 0.6, 0.1),
          "Tug_Light": (1.0, 0.9, 0.7)}

L, B = 30.0, 11.0          # length, beam (m)
FREE = 2.4                 # freeboard (deck height above water)
DRAFT = 4.5


def mat(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*COLORS[name], 1)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    if p:
        p.inputs["Base Color"].default_value = (*COLORS[name], 1)
        p.inputs["Roughness"].default_value = 0.2 if name == "Tug_Glass" else 0.55
    return m


class Part:
    def __init__(self, name):
        self.name, self.bm, self.mats = name, bmesh.new(), []

    def mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def tag(self, verts, m, smooth=False):
        i = self.mi(m)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = i
            f.smooth = smooth and len(f.verts) <= 4

    def box(self, c, s, m, rz=0.0, ry=0.0):
        M = Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ Matrix.Rotation(math.radians(ry), 4, "Y") @ Matrix.Diagonal((*s, 1))
        self.tag(bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)["verts"], m)

    def cyl(self, c, r, h, m, seg=16, r2=None, axis="Z"):
        A = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(math.pi / 2, 4, "X")}[axis]
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h,
                                    matrix=Matrix.Translation(Vector(c)) @ A)
        self.tag(res["verts"], m, smooth=True)

    def loft(self, rings, m, cap_top=True, cap_bottom=True):
        """rings: list of closed vertex loops (same count), bottom to top."""
        i = self.mi(m)
        vs = [[self.bm.verts.new(p) for p in r] for r in rings]
        n = len(rings[0])
        for a, b in zip(vs[:-1], vs[1:]):
            for k in range(n):
                f = self.bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
                f.material_index = i
                f.smooth = True
        if cap_bottom:
            self.bm.faces.new(list(reversed(vs[0]))).material_index = i
        if cap_top:
            self.bm.faces.new(vs[-1]).material_index = i

    def build(self, bevel=0.0):
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        uv = self.bm.loops.layers.uv.new("UVMap")
        for f in self.bm.faces:
            ax = max(range(3), key=lambda k: abs(f.normal[k]))
            for lp in f.loops:
                co = lp.vert.co
                lp[uv].uv = (co.x, co.y) if ax == 2 else ((co.y, co.z) if ax == 0 else (co.x, co.z))
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(mat(m))
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        if bevel:
            md = ob.modifiers.new("Bevel", "BEVEL")
            md.width, md.segments, md.limit_method, md.angle_limit = bevel, 2, "ANGLE", math.radians(35)
        return ob


def outline(scale_x=1.0, scale_y=1.0, n=40):
    """Plan-view deck outline: full, rounded stern; bluff bow (tractor tugs are short and wide)."""
    pts = []
    for k in range(n):
        t = 2 * math.pi * k / n
        c, s = math.cos(t), math.sin(t)
        # superellipse: blunter at the stern (x<0), a softer point at the bow
        e = 2.6 if c < 0 else 1.7
        x = math.copysign(abs(c) ** (2 / e), c) * L / 2
        y = math.copysign(abs(s) ** (2 / 3.2), s) * B / 2
        if c > 0:
            y *= 1.0 - 0.35 * c ** 3          # narrow toward the stem
        pts.append((x * scale_x, y * scale_y))
    return pts


def ring(pts, z, dx=0.0):
    return [Vector((x + dx, y, z)) for x, y in pts]


def tug():
    p = Part("SM_Tug")
    top = outline()
    p.loft([ring(outline(0.55, 0.35), -DRAFT), ring(outline(0.86, 0.8), -DRAFT * 0.55), ring(outline(0.97, 0.96), 0.0),
            ring(top, FREE)], "Tug_Hull", cap_top=False)
    # deck, bulwark and the heavy rubber fender all round
    p.loft([ring(outline(0.985, 0.985), FREE - 0.01), ring(outline(0.985, 0.985), FREE)], "Tug_Deck")
    p.loft([ring(top, FREE), ring(top, FREE + 1.0), ring(outline(0.965, 0.955), FREE + 1.0), ring(outline(0.965, 0.955), FREE)],
           "Tug_Top", cap_top=False, cap_bottom=False)
    for z, r in ((FREE - 0.3, 0.45), (0.9, 0.38)):
        p.loft([ring(outline(1.0 + r / L * 2, 1.0 + r / B * 2), z - r), ring(outline(1.0 + r / L * 4, 1.0 + r / B * 4), z),
                ring(outline(1.0 + r / L * 2, 1.0 + r / B * 2), z + r)], "Tug_Fender", cap_top=False, cap_bottom=False)
    for k in range(7):                                       # bow push fender (cylinders across the stem)
        y = -3.0 + k
        p.cyl((L / 2 - 0.5 - 0.2 * abs(y), y, FREE - 0.2), 0.55, 2.6, "Tug_Fender", seg=12)
    # deckhouse, wheelhouse with all-round windows, mast
    p.box((2.5, 0, FREE + 1.6), (9.0, 7.2, 3.2), "Tug_Top")
    p.box((3.0, 0, FREE + 4.4), (6.0, 6.6, 2.4), "Tug_Top")
    p.box((3.0, 0, FREE + 4.6), (6.1, 6.7, 1.1), "Tug_Glass")
    p.box((3.0, 0, FREE + 5.75), (6.6, 7.2, 0.3), "Tug_Top")
    p.cyl((2.4, 0, FREE + 8.0), 0.15, 4.2, "Tug_Top", seg=8)
    p.box((2.4, 0, FREE + 7.6), (0.15, 2.4, 0.12), "Tug_Top")
    p.box((2.4, 0, FREE + 9.9), (0.4, 0.4, 0.3), "Tug_Light")
    for y in (-2.6, 2.6):                                    # twin funnels aft of the house
        p.cyl((-2.6, y, FREE + 3.0), 0.55, 3.0, "Tug_Top", seg=14)
        p.cyl((-2.6, y, FREE + 4.55), 0.6, 0.25, "Tug_Fender", seg=14)
    # towing winch forward, staple (H-frame) aft, bitts
    p.box((9.5, 0, FREE + 0.8), (2.2, 3.2, 1.6), "Tug_Metal")
    p.cyl((9.5, 0, FREE + 0.9), 0.7, 3.4, "Tug_Fender", seg=16, axis="Y")
    for y in (-3.2, 3.2):
        p.box((-11.0, y, FREE + 2.0), (0.4, 0.4, 4.0), "Tug_Metal")
    p.box((-11.0, 0, FREE + 4.0), (0.4, 6.8, 0.4), "Tug_Metal")
    for x, y in ((12.5, 1.8), (12.5, -1.8), (-12.8, 2.5), (-12.8, -2.5)):
        p.cyl((x, y, FREE + 0.5), 0.3, 1.0, "Tug_Metal", seg=10)
    # navigation lights
    p.box((3.0, 3.45, FREE + 4.2), (0.3, 0.15, 0.3), "Tug_Light")
    p.box((3.0, -3.45, FREE + 4.2), (0.3, 0.15, 0.3), "Tug_Light")
    return p.build(0.05)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    ob = tug()
    os.makedirs(ROOT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(ROOT, "SM_Tug.fbx"), use_selection=True, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="-Z", axis_up="Y",
                             object_types={"MESH"}, use_mesh_modifiers=True, mesh_smooth_type="FACE", add_leaf_bones=False,
                             bake_anim=False)
    if "preview" in args:
        sc = bpy.context.scene
        sc.render.engine = "CYCLES"
        sc.cycles.samples = 32
        sc.render.resolution_x, sc.render.resolution_y = 1280, 720
        w = bpy.data.worlds.new("Sky")
        sc.world = w
        w.use_nodes = True
        bg = [n for n in w.node_tree.nodes if n.type == "BACKGROUND"]
        if bg:
            bg[0].inputs[0].default_value = (0.6, 0.7, 0.85, 1)
        sd = bpy.data.lights.new("Sun", "SUN"); sd.energy = 3
        s = bpy.data.objects.new("Sun", sd); s.rotation_euler = (math.radians(50), 0, math.radians(30)); sc.collection.objects.link(s)
        cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
        cam.location = (32, -30, 14)
        cam.rotation_euler = (math.radians(72), 0, math.radians(47))
        cam.data.lens = 40
        sc.render.filepath = os.path.join(PREV, "tug.png")
        bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Tug.blend"))
    print("tug ok", len(ob.data.polygons))


main()
