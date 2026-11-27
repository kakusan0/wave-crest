"""Phase 12: modular interior kit, furniture sets and baked pattern textures.

Run with Blender in the background:
  blender -b --factory-startup --python build_interior.py -- [textures] [meshes] [preview]

Outputs (SourceArt/Interior/):
  Textures/T_Int_*.png   tileable 1024px grayscale masks baked from procedural nodes (1 tile = 1 m)
  Modules/SM_Int_*.fbx   grid parts (1 m grid, 3 m storey). Origin at the part's corner.
  Furniture/SM_Furn_*.fbx furniture sets. Origin at centre-bottom (ceiling items: centre-top),
                          front faces Unreal +Y (Blender -y), back at the wall side.
  Interior.blend          the kit plus a preview room (collection "Preview")
  ../Previews/interior_*.png

Coordinates: Blender (x, y, z) m  ->  Unreal (x, -y, z) * 100 cm.
Wall parts run along +x, occupy Blender y 0..0.1 (outside the room) and face the room at y = 0 (Blender -y).
Floor/ceiling tiles occupy x 0..1, y -1..0. Material slot names are the theme slots used in Unreal.
"""
import bpy, bmesh, math, os, sys, random
from mathutils import Matrix, Vector

ROOT = "C:/UnrealProjects/MyProject/SourceArt/Interior"
PREV = "C:/UnrealProjects/MyProject/SourceArt/Previews"
TAU = 2 * math.pi

# preview colours per slot: (colour A, colour B, texture, tiling)
SLOTS = {
    "Int_Floor": ((0.20, 0.13, 0.07), (0.55, 0.38, 0.22), "Planks", 1),
    "Int_Wall": ((0.78, 0.75, 0.70), (0.90, 0.88, 0.84), "Plaster", 1),
    "Int_WallAccent": ((0.22, 0.12, 0.06), (0.45, 0.26, 0.13), "Wood", 1),
    "Int_Ceiling": ((0.85, 0.85, 0.83), (0.95, 0.95, 0.93), "Plaster", 1),
    "Int_Trim": ((0.55, 0.40, 0.15), (0.80, 0.62, 0.30), "Plaster", 1),
    "Int_Wood": ((0.18, 0.09, 0.04), (0.42, 0.24, 0.12), "Wood", 1),
    "Int_Fabric": ((0.05, 0.08, 0.22), (0.12, 0.17, 0.38), "Fabric", 1),
    "Int_Accent": ((0.45, 0.06, 0.06), (0.85, 0.65, 0.30), "Carpet", 1),
    "Int_Stone": ((0.25, 0.25, 0.25), (0.92, 0.91, 0.88), "Marble", 1),
    "Int_Glass": ((0.55, 0.70, 0.75), (0.55, 0.70, 0.75), None, 1),
    "Int_Light": ((1.0, 0.85, 0.6), (1.0, 0.85, 0.6), None, 1),
    "Int_Plant": ((0.05, 0.18, 0.04), (0.15, 0.40, 0.10), "Plaster", 1),
    "Int_Linen": ((0.85, 0.84, 0.80), (0.95, 0.95, 0.92), "Fabric", 1),
    "Int_Deck": ((0.30, 0.20, 0.11), (0.55, 0.40, 0.24), "Planks", 1),
}


# ------------------------------------------------------------------ helpers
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


def nodes_of(mat):
    try:
        mat.use_nodes = True
    except Exception:
        pass
    return mat.node_tree


def bg_of(world):
    nt = nodes_of(world)
    bg = next((n for n in nt.nodes if n.type == "BACKGROUND"), None)
    if bg is None:
        bg = nt.nodes.new("ShaderNodeBackground")
        out = next((n for n in nt.nodes if n.type == "OUTPUT_WORLD"), None) or nt.nodes.new("ShaderNodeOutputWorld")
        nt.links.new(bg.outputs[0], out.inputs[0])
    return bg


def slot_mat(name):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name)
    nt = nodes_of(m)
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    a, b, tex, til = SLOTS[name]
    if name == "Int_Light":
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = (*a, 1)
        em.inputs["Strength"].default_value = 6
        nt.links.new(em.outputs[0], out.inputs[0])
        return m
    p = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(p.outputs[0], out.inputs[0])
    p.inputs["Roughness"].default_value = 0.1 if name in ("Int_Glass", "Int_Trim") else 0.6
    p.inputs["Metallic"].default_value = 1.0 if name == "Int_Trim" else 0.0
    if name == "Int_Glass":
        p.inputs["Base Color"].default_value = (*a, 1)
        p.inputs["Alpha"].default_value = 0.25
        return m
    img_path = os.path.join(ROOT, "Textures", "T_Int_%s.png" % tex) if tex else None
    if img_path and os.path.exists(img_path):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(img_path, check_existing=True)
        t.image.colorspace_settings.name = "Non-Color"
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs[6].default_value = (*a, 1)
        mix.inputs[7].default_value = (*b, 1)
        nt.links.new(t.outputs["Color"], mix.inputs[0])
        nt.links.new(mix.outputs[2], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = (*b, 1)
    return m


class Part:
    """Accumulates primitives into one bmesh; a transform stack places sub-assemblies."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []
        self.M = [Matrix()]

    def push(self, loc=(0, 0, 0), rz=0.0):
        self.M.append(self.M[-1] @ Matrix.Translation(Vector(loc)) @ Matrix.Rotation(math.radians(rz), 4, "Z"))

    def pop(self):
        self.M.pop()

    def _mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag(self, verts, m, smooth=False):
        idx = self._mi(m)
        faces = set()
        for v in verts:
            faces.update(v.link_faces)
        for f in faces:
            f.material_index = idx
            # round parts: smooth sides, flat caps (caps are the n-gons)
            f.smooth = smooth and len(f.verts) <= 4

    def box(self, c, s, m, rz=0.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z") @ Matrix.Diagonal((*s, 1))
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)
        self._tag(r["verts"], m)

    def boxx(self, c, s, m, rx=0.0, rz=0.0):
        M = (self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z")
             @ Matrix.Rotation(math.radians(rx), 4, "X") @ Matrix.Diagonal((*s, 1)))
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=M)
        self._tag(r["verts"], m)

    def boxr(self, x0, x1, y0, y1, z0, z1, m):
        self.box(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), m)

    def cyl(self, c, r, h, m, seg=20, r2=None, axis="Z"):
        A = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(math.pi / 2, 4, "X")}[axis]
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ A
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h, matrix=M)
        self._tag(res["verts"], m, smooth=seg >= 8)

    def ball(self, c, r, m, sub=1, sz=1.0, sx=1.0, sy=1.0):
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Diagonal((sx, sy, sz, 1))
        res = bmesh.ops.create_icosphere(self.bm, subdivisions=sub, radius=r, matrix=M)
        for f in {f for v in res["verts"] for f in v.link_faces}:
            f.material_index = self._mi(m)
            f.smooth = True

    def cushion(self, c, s, m, puff=0.35, rz=0.0):
        """Soft box: a subdivided cube pushed toward a rounded shape (seat cushions, pillows, mattresses)."""
        M = self.M[-1] @ Matrix.Translation(Vector(c)) @ Matrix.Rotation(math.radians(rz), 4, "Z")
        tmp = bmesh.new()
        bmesh.ops.create_cube(tmp, size=1.0)
        bmesh.ops.subdivide_edges(tmp, edges=tmp.edges[:], cuts=3, use_grid_fill=True)
        for v in tmp.verts:
            p = Vector((v.co.x * 2, v.co.y * 2, v.co.z * 2))      # -1..1
            q = p.lerp(p.normalized(), puff)           # corners and edges pulled in, faces stay flat-ish
            v.co = Vector((q.x * s[0] / 2, q.y * s[1] / 2, q.z * s[2] / 2))
        idx = self._mi(m)
        vmap = {v: self.bm.verts.new(M @ v.co) for v in tmp.verts}
        for f in tmp.faces:
            nf = self.bm.faces.new([vmap[v] for v in f.verts])
            nf.material_index = idx
            nf.smooth = True
        tmp.free()

    def prism(self, outline_xz, y0, y1, m):
        """Extrude a polygon given in the x/z plane between y0 and y1 (used for arches)."""
        idx = self._mi(m)
        M = self.M[-1]
        a = [self.bm.verts.new(M @ Vector((x, y0, z))) for x, z in outline_xz]
        b = [self.bm.verts.new(M @ Vector((x, y1, z))) for x, z in outline_xz]
        faces = [self.bm.faces.new(a[::-1]), self.bm.faces.new(b)]
        n = len(a)
        for i in range(n):
            j = (i + 1) % n
            faces.append(self.bm.faces.new((a[i], a[j], b[j], b[i])))
        for f in faces:
            f.material_index = idx

    def build(self, col, bevel=0.0, segs=2):
        bm = self.bm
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
            md.segments = segs
            md.harden_normals = False
            md.limit_method = "ANGLE"
            md.angle_limit = math.radians(35)
        return ob


# ------------------------------------------------------------------ textures (procedural nodes -> PNG)
class G:
    """Tiny node-expression helper. All patterns are exactly periodic in u, v on [0, 1)."""

    def __init__(self, nt):
        self.nt = nt
        tc = nt.nodes.new("ShaderNodeTexCoord")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["UV"], sep.inputs[0])
        self.u, self.v = sep.outputs[0], sep.outputs[1]

    def _in(self, sock, x):
        if isinstance(x, (int, float)):
            sock.default_value = x
        else:
            self.nt.links.new(x, sock)

    def m(self, op, a, b=None, c=None):
        n = self.nt.nodes.new("ShaderNodeMath")
        n.operation = op
        for i, x in enumerate((a, b, c)):
            if x is not None:
                self._in(n.inputs[i], x)
        return n.outputs[0]

    def add(self, a, b): return self.m("ADD", a, b)
    def sub(self, a, b): return self.m("SUBTRACT", a, b)
    def mul(self, a, b): return self.m("MULTIPLY", a, b)
    def sin(self, a): return self.m("SINE", self.mul(a, TAU))      # sin(2*pi*a)
    def cos(self, a): return self.m("COSINE", self.mul(a, TAU))
    def fract(self, a): return self.m("FRACT", a)
    def floor(self, a): return self.m("FLOOR", a)
    def absv(self, a): return self.m("ABSOLUTE", a)
    def pow(self, a, b): return self.m("POWER", a, b)
    def lt(self, a, b): return self.m("LESS_THAN", a, b)
    def mn(self, a, b): return self.m("MINIMUM", a, b)
    def mx(self, a, b): return self.m("MAXIMUM", a, b)
    def mod(self, a, b): return self.m("FLOORED_MODULO", a, b)
    def mix(self, a, b, t): return self.add(a, self.mul(self.sub(b, a), t))
    def clamp(self, a): return self.m("MINIMUM", self.m("MAXIMUM", a, 0.0), 1.0)

    def noise(self, scale, detail=4.0, rough=0.5, kind="noise"):
        """Noise sampled on a 4D torus so it tiles: (cos u, sin u, cos v, sin v)."""
        cu, su, cv, sv = self.cos(self.u), self.sin(self.u), self.cos(self.v), self.sin(self.v)
        comb = self.nt.nodes.new("ShaderNodeCombineXYZ")
        for i, s in enumerate((cu, su, cv)):
            self.nt.links.new(s, comb.inputs[i])
        if kind == "voronoi":
            n = self.nt.nodes.new("ShaderNodeTexVoronoi")
            n.voronoi_dimensions = "4D"
            out = n.outputs["Distance"]
        else:
            n = self.nt.nodes.new("ShaderNodeTexNoise")
            n.noise_dimensions = "4D"
            n.inputs["Detail"].default_value = detail
            n.inputs["Roughness"].default_value = rough
            out = n.outputs["Fac"]
        self.nt.links.new(comb.outputs[0], n.inputs["Vector"])
        self.nt.links.new(sv, n.inputs["W"])
        n.inputs["Scale"].default_value = scale
        return out

    def white(self, w):
        n = self.nt.nodes.new("ShaderNodeTexWhiteNoise")
        n.noise_dimensions = "1D"
        self.nt.links.new(w, n.inputs["W"])
        return n.outputs["Value"]


def pat_wood(g):
    t = g.add(g.mul(g.v, 14), g.mul(g.noise(1.2, 3), 3.0))
    rings = g.pow(g.add(0.5, g.mul(0.5, g.sin(t))), 2.5)
    fine = g.noise(9.0, 6, 0.6)
    return g.clamp(g.add(g.add(0.35, g.mul(0.45, rings)), g.mul(0.25, g.sub(fine, 0.5))))


def pat_planks(g):
    p = g.floor(g.mul(g.v, 5))
    tone = g.white(p)
    fv = g.fract(g.mul(g.v, 5))
    groove = g.mx(g.lt(fv, 0.025), g.m("GREATER_THAN", fv, 0.985))
    ju = g.fract(g.add(g.u, g.mul(p, 0.37)))
    joint = g.mx(g.lt(ju, 0.006), g.m("GREATER_THAN", ju, 0.994))
    grain = pat_wood(g)
    base = g.add(g.add(0.25, g.mul(0.3, tone)), g.mul(0.45, grain))
    return g.clamp(g.mul(base, g.sub(1.0, g.mul(0.85, g.mx(groove, joint)))))


def pat_marble(g):
    t = g.add(g.mul(g.add(g.u, g.v), 2), g.mul(g.noise(1.2, 3, 0.5), 3.0))
    vein = g.pow(g.sub(1.0, g.absv(g.sin(g.mul(t, 0.5)))), 5.0)
    base = g.add(0.85, g.mul(0.15, g.sub(g.noise(4.0, 5), 0.5)))
    return g.clamp(g.sub(base, g.mul(0.55, vein)))


def pat_tile(g):
    c = g.mod(g.add(g.floor(g.mul(g.u, 2)), g.floor(g.mul(g.v, 2))), 2)
    fu, fv = g.fract(g.mul(g.u, 2)), g.fract(g.mul(g.v, 2))
    e = g.mn(g.mn(fu, g.sub(1, fu)), g.mn(fv, g.sub(1, fv)))
    grout = g.lt(e, 0.012)
    n = g.mul(0.12, g.noise(3.0, 5))
    tile = g.mix(g.add(0.04, n), g.sub(0.98, n), c)
    return g.clamp(g.mix(tile, 0.5, grout))


def pat_carpet(g):
    d1 = g.mul(g.cos(g.mul(g.u, 4)), g.cos(g.mul(g.v, 4)))
    d2 = g.mul(g.cos(g.mul(g.add(g.u, g.v), 8)), g.cos(g.mul(g.sub(g.u, g.v), 8)))
    pat = g.add(g.add(0.5, g.mul(0.3, d1)), g.mul(0.2, d2))
    s = g.clamp(g.add(0.5, g.mul(g.sub(pat, 0.5), 3.0)))
    fiber = g.noise(80.0, 2)
    return g.clamp(g.add(s, g.mul(0.12, g.sub(fiber, 0.5))))


def pat_tatami(g):
    rows = g.add(0.5, g.mul(0.5, g.sin(g.mul(g.v, 90))))
    fiber = g.noise(25.0, 4)
    mat = g.add(g.add(0.5, g.mul(0.25, rows)), g.mul(0.25, g.sub(fiber, 0.5)))
    band = g.lt(g.u, 0.045)
    return g.clamp(g.mix(mat, 0.05, band))


def pat_fabric(g):
    w = g.add(g.mul(0.25, g.sin(g.mul(g.u, 160))), g.mul(0.25, g.sin(g.mul(g.v, 160))))
    return g.clamp(g.add(g.add(0.5, g.mul(0.6, w)), g.mul(0.2, g.sub(g.noise(12.0, 4), 0.5))))


def pat_plaster(g):
    return g.clamp(g.add(g.add(0.5, g.mul(0.35, g.sub(g.noise(3.0, 8, 0.55), 0.5))), g.mul(0.15, g.sub(g.noise(30.0, 3), 0.5))))


def pat_geo(g):
    fu = g.sub(g.fract(g.mul(g.u, 4)), 0.5)
    fv = g.sub(g.fract(g.mul(g.v, 4)), 0.5)
    d = g.add(g.absv(fu), g.absv(fv))
    line = g.lt(g.fract(g.mul(d, 4)), 0.14)
    diag = g.lt(g.absv(g.sub(g.absv(fu), g.absv(fv))), 0.015)
    return g.clamp(g.add(g.mx(line, diag), g.mul(0.08, g.sub(g.noise(6.0, 3), 0.5))))


def pat_grime(g):
    """Large soft blotches (wear, dust, sun-fading); sampled at about 1/4 scale in Unreal to break up tiling."""
    a = g.noise(2.0, 6, 0.6)
    b = g.noise(7.0, 4, 0.55)
    return g.clamp(g.add(0.5, g.mul(1.6, g.add(g.mul(0.7, g.sub(a, 0.5)), g.mul(0.3, g.sub(b, 0.5))))))


PATTERNS = {"Wood": pat_wood, "Planks": pat_planks, "Marble": pat_marble, "Tile": pat_tile, "Carpet": pat_carpet,
            "Tatami": pat_tatami, "Fabric": pat_fabric, "Plaster": pat_plaster, "Geo": pat_geo, "Grime": pat_grime}

# relief strength used to turn each mask into a normal map (mask = height; dark = low)
RELIEF = {"Wood": 0.8, "Planks": 2.0, "Marble": 0.25, "Tile": 2.5, "Carpet": 1.05, "Tatami": 1.0, "Fabric": 0.27,
          "Plaster": 2.2, "Geo": 0.6}


def make_normals():
    """T_Int_<name>_N.png: tangent-space normal maps (DirectX / Unreal green) from the baked masks, tiling kept."""
    import numpy as np
    stats = {}
    for name, k in RELIEF.items():
        path = os.path.join(ROOT, "Textures", "T_Int_%s.png" % name)
        img = bpy.data.images.load(path, check_existing=False)
        w, h = img.size
        px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
        hgt = px[:, :, 0]
        # light blur so single-texel noise does not sparkle
        hgt = (hgt * 4 + np.roll(hgt, 1, 0) + np.roll(hgt, -1, 0) + np.roll(hgt, 1, 1) + np.roll(hgt, -1, 1)) / 8.0
        dx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * (w / 64.0)
        dy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * (h / 64.0)    # rows go up the image in Blender
        nx, ny, nz = -dx * k, dy * k, np.ones_like(hgt)                          # green flipped for Unreal
        ln = np.sqrt(nx * nx + ny * ny + nz * nz)
        out = np.stack([nx / ln * 0.5 + 0.5, ny / ln * 0.5 + 0.5, nz / ln * 0.5 + 0.5, np.ones_like(hgt)], axis=-1)
        stats[name] = round(float(np.mean(np.sqrt(nx * nx + ny * ny) / ln)), 3)
        ni = bpy.data.images.new("T_Int_%s_N" % name, w, h, alpha=False)
        ni.colorspace_settings.name = "Non-Color"
        ni.pixels[:] = out.ravel().tolist()
        ni.filepath_raw = os.path.join(ROOT, "Textures", "T_Int_%s_N.png" % name)
        ni.file_format = "PNG"
        ni.save()
        bpy.data.images.remove(ni)
        bpy.data.images.remove(img)
    return stats


def bake_textures(res=1024, only=None):
    os.makedirs(os.path.join(ROOT, "Textures"), exist_ok=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 4
    sc.cycles.use_denoising = False
    sc.cycles.filter_width = 0.01
    sc.render.resolution_x = sc.render.resolution_y = res
    sc.render.resolution_percentage = 100
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGB"
    sc.render.image_settings.color_depth = "8"
    world = bpy.data.worlds.new("Black")
    bg_of(world).inputs[1].default_value = 0.0
    sc.world = world
    me = bpy.data.meshes.new("TexPlane")
    me.from_pydata([(-0.5, -0.5, 0), (0.5, -0.5, 0), (0.5, 0.5, 0), (-0.5, 0.5, 0)], [], [(0, 1, 2, 3)])
    uvl = me.uv_layers.new(name="UVMap")
    for i, lp in enumerate(me.loops):
        co = me.vertices[lp.vertex_index].co
        uvl.data[i].uv = (co.x + 0.5, co.y + 0.5)
    plane = bpy.data.objects.new("TexPlane", me)
    sc.collection.objects.link(plane)
    cam_d = bpy.data.cameras.new("TexCam")
    cam_d.type = "ORTHO"
    cam_d.ortho_scale = 1.0
    cam = bpy.data.objects.new("TexCam", cam_d)
    cam.location = (0, 0, 2)
    sc.collection.objects.link(cam)
    sc.camera = cam
    done = []
    for name, fn in PATTERNS.items():
        if only and name not in only:
            continue
        mat = bpy.data.materials.new("Tex_" + name)
        nt = nodes_of(mat)
        for n in list(nt.nodes):
            nt.nodes.remove(n)
        g = G(nt)
        val = fn(g)
        em = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(val, em.inputs["Color"])
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(em.outputs[0], out.inputs[0])
        me.materials.clear()
        me.materials.append(mat)
        sc.render.filepath = os.path.join(ROOT, "Textures", "T_Int_%s.png" % name)
        bpy.ops.render.render(write_still=True)
        done.append(name)
    bpy.data.objects.remove(plane, do_unlink=True)
    bpy.data.objects.remove(cam, do_unlink=True)
    return done


# ------------------------------------------------------------------ modules
H = 3.0      # storey height
T = 0.1      # wall thickness (outside the room)


def skirting(p, x0, x1):
    p.boxr(x0, x1, -0.016, 0.0, 0.0, 0.13, "Int_Trim")       # board
    p.boxr(x0, x1, -0.024, 0.0, 0.0, 0.02, "Int_Trim")       # plinth foot
    p.boxr(x0, x1, -0.022, 0.0, 0.112, 0.132, "Int_Trim")    # top bead


def cornice(p, x0, x1):
    """Crown moulding stepping out from the wall under the ceiling."""
    p.boxr(x0, x1, -0.014, 0.0, H - 0.17, H, "Int_Trim")
    p.boxr(x0, x1, -0.03, 0.0, H - 0.12, H, "Int_Trim")
    p.boxr(x0, x1, -0.022, 0.0, H - 0.142, H - 0.128, "Int_Trim")
    p.boxr(x0, x1, -0.055, 0.0, H - 0.05, H, "Int_Trim")
    p.boxr(x0, x1, -0.045, 0.0, H - 0.075, H - 0.06, "Int_Trim")


def wall_trim(p, x0, x1):
    skirting(p, x0, x1)
    cornice(p, x0, x1)


def mod_wall(col):
    p = Part("SM_Int_Wall")
    p.boxr(0, 1, 0, T, 0, H, "Int_Wall")
    wall_trim(p, 0, 1)
    return p.build(col)


def mod_wall_panel(col):
    p = Part("SM_Int_Wall_Panel")
    p.boxr(0, 1, 0, T, 0, H, "Int_Wall")
    wall_trim(p, 0, 1)
    p.boxr(0, 1, -0.015, 0, 0.12, 1.0, "Int_WallAccent")    # wainscot
    p.boxr(0.12, 0.88, -0.03, -0.015, 0.22, 0.88, "Int_WallAccent")  # raised panel
    p.boxr(0, 1, -0.035, 0, 0.98, 1.04, "Int_Trim")          # chair rail
    p.boxr(0.15, 0.85, -0.012, 0, 1.35, 2.65, "Int_WallAccent")   # upper inset
    for z in (1.33, 2.67):
        p.boxr(0.13, 0.87, -0.02, 0, z - 0.02, z + 0.02, "Int_Trim")
    for x in (0.13, 0.87):
        p.boxr(x - 0.02, x + 0.02, -0.02, 0, 1.31, 2.69, "Int_Trim")
    return p.build(col)


def mod_wall_shoji(col):
    p = Part("SM_Int_Wall_Shoji")
    p.boxr(0, 1, 0, T, 0, H, "Int_Wall")
    p.boxr(0, 1, -0.02, 0, 0.0, 0.10, "Int_Trim")
    p.boxr(0, 1, -0.03, 0, 2.55, 2.65, "Int_Trim")           # kamoi (lintel)
    p.boxr(0.02, 0.98, -0.012, 0, 0.10, 2.55, "Int_WallAccent")   # washi
    for z in [0.10 + 0.35 * i for i in range(8)]:
        p.boxr(0.02, 0.98, -0.03, -0.012, z - 0.012, z + 0.012, "Int_Trim")
    for x in (0.02, 0.33, 0.66, 0.98):
        p.boxr(x - 0.015, x + 0.015, -0.035, -0.012, 0.10, 2.55, "Int_Trim")
    return p.build(col)


def window_frame(p, x0, x1, z0, z1, glass=True):
    w = 0.06
    # outer casing on the room side, deep reveal lining through the wall
    for a, b, c, d in ((x0 - w, x1 + w, z0 - w, z0), (x0 - w, x1 + w, z1, z1 + w), (x0 - w, x0, z0, z1), (x1, x1 + w, z0, z1)):
        p.boxr(a, b, -0.03, -0.005, c, d, "Int_Trim")
    p.boxr(x0 - 0.01, x0, -0.005, T + 0.01, z0, z1, "Int_Trim")
    p.boxr(x1, x1 + 0.01, -0.005, T + 0.01, z0, z1, "Int_Trim")
    p.boxr(x0, x1, -0.005, T + 0.01, z1, z1 + 0.01, "Int_Trim")
    # sash frame and a transom bar at the glass
    for a, b, c, d in ((x0, x1, z0, z0 + 0.035), (x0, x1, z1 - 0.035, z1), (x0, x0 + 0.035, z0, z1), (x1 - 0.035, x1, z0, z1)):
        p.boxr(a, b, 0.035, 0.065, c, d, "Int_Trim")
    zt = z0 + (z1 - z0) * 0.72
    p.boxr(x0, x1, 0.038, 0.062, zt - 0.015, zt + 0.015, "Int_Trim")
    if glass:
        p.boxr(x0, x1, 0.045, 0.055, z0, z1, "Int_Glass")


def curtains(p, x0, x1, z_top, z_bot):
    """Pleated curtain panels drawn to both sides of an opening, with a rod above."""
    p.cyl(((x0 + x1) / 2, -0.09, z_top + 0.06), 0.012, x1 - x0 + 0.5, "Int_Trim", seg=10, axis="X")
    for e in (x0 - 0.25, x1 + 0.25):
        p.cyl((e, -0.09, z_top + 0.06), 0.022, 0.03, "Int_Trim", seg=10, axis="X")
    for side, xs in ((-1, x0 - 0.2), (1, x1 + 0.2)):
        n = 6
        for i in range(n):
            x = xs - side * i * 0.042 if side < 0 else xs - i * 0.042
            x = (x0 - 0.2 + i * 0.042) if side < 0 else (x1 + 0.2 - i * 0.042)
            y = -0.09 + (0.018 if i % 2 else -0.012)
            p.cyl((x, y, (z_top + z_bot) / 2 + 0.02), 0.028, z_top - z_bot + 0.04, "Int_Fabric", seg=10)
        # tie-back
        xc = (x0 - 0.2 + 0.105) if side < 0 else (x1 + 0.2 - 0.105)
        p.box((xc, -0.09, z_bot + (z_top - z_bot) * 0.42), (0.27, 0.09, 0.03), "Int_Accent")


def mod_wall_window(col):
    p = Part("SM_Int_Wall_Window")
    x0, x1, z0, z1 = 0.2, 0.8, 0.9, 2.2
    p.boxr(0, 1, 0, T, 0, z0, "Int_Wall")
    p.boxr(0, 1, 0, T, z1, H, "Int_Wall")
    p.boxr(0, x0, 0, T, z0, z1, "Int_Wall")
    p.boxr(x1, 1, 0, T, z0, z1, "Int_Wall")
    window_frame(p, x0, x1, z0, z1)
    p.boxr(x0 - 0.1, x1 + 0.1, -0.09, 0.03, z0 - 0.09, z0 - 0.055, "Int_Trim")   # sill
    p.boxr(x0 - 0.06, x1 + 0.06, -0.02, 0.0, z0 - 0.2, z0 - 0.09, "Int_Trim")     # apron under the sill
    curtains(p, x0, x1, z1 + 0.25, 0.12)
    wall_trim(p, 0, 1)
    return p.build(col)


def mod_wall_glass(col):
    p = Part("SM_Int_Wall_Glass")
    p.boxr(0, 0.04, -0.02, T, 0, H, "Int_Trim")
    p.boxr(0.96, 1, -0.02, T, 0, H, "Int_Trim")
    p.boxr(0, 1, -0.02, T, 0, 0.06, "Int_Trim")
    p.boxr(0, 1, -0.02, T, 2.4, 2.46, "Int_Trim")
    p.boxr(0, 1, 0, T, 2.46, H, "Int_Wall")
    p.boxr(0.04, 0.96, 0.045, 0.055, 0.06, 2.4, "Int_Glass")
    return p.build(col)


def door_casing(p, x0, x1, top, arch=False):
    w = 0.08
    for y0, y1 in ((-0.025, 0.0), (T, T + 0.025)):
        p.boxr(x0 - w, x0, y0, y1, 0, top, "Int_Trim")
        p.boxr(x1, x1 + w, y0, y1, 0, top, "Int_Trim")
        if not arch:
            p.boxr(x0 - w, x1 + w, y0, y1, top, top + w, "Int_Trim")
    p.boxr(x0, x0 + 0.01, 0, T, 0, top, "Int_Trim")
    p.boxr(x1 - 0.01, x1, 0, T, 0, top, "Int_Trim")


def door_plate(p, x1):
    """Number plate and a small light beside the opening, on the outside (corridor) face."""
    p.boxr(x1 + 0.14, x1 + 0.34, T, T + 0.012, 1.42, 1.58, "Int_Trim")
    p.boxr(x1 + 0.155, x1 + 0.325, T + 0.012, T + 0.016, 1.435, 1.565, "Int_Stone")
    p.boxr(x1 + 0.2, x1 + 0.28, T + 0.016, T + 0.02, 1.47, 1.53, "Int_Wood")       # the "number"
    p.boxr(x1 + 0.2, x1 + 0.28, T, T + 0.03, 1.66, 1.70, "Int_Light")              # door light


def mod_wall_door(col):
    """2 m wide part with a 1 m x 2.2 m opening."""
    p = Part("SM_Int_Wall_Door")
    x0, x1, top = 0.5, 1.5, 2.2
    p.boxr(0, x0, 0, T, 0, H, "Int_Wall")
    p.boxr(x1, 2, 0, T, 0, H, "Int_Wall")
    p.boxr(x0, x1, 0, T, top, H, "Int_Wall")
    door_casing(p, x0, x1, top)
    wall_trim(p, 0, x0 - 0.08)
    wall_trim(p, x1 + 0.08, 2)
    cornice(p, x0 - 0.08, x1 + 0.08)
    door_plate(p, x1)
    return p.build(col)


def mod_wall_door_arch(col):
    p = Part("SM_Int_Wall_DoorArch")
    x0, x1, spring = 0.5, 1.5, 2.0
    r = (x1 - x0) / 2
    cx = (x0 + x1) / 2
    p.boxr(0, x0, 0, T, 0, H, "Int_Wall")
    p.boxr(x1, 2, 0, T, 0, H, "Int_Wall")
    seg = 16
    arc = [(cx - r * math.cos(math.pi * i / seg), spring + r * math.sin(math.pi * i / seg)) for i in range(seg + 1)]
    p.prism(arc + [(x1, H), (x0, H)], 0.0, T, "Int_Wall")
    door_casing(p, x0, x1, spring, arch=True)
    for i in range(seg):                     # arch moulding
        (ax, az), (bx, bz) = arc[i], arc[i + 1]
        ang = math.degrees(math.atan2(bz - az, bx - ax))
        mx_, mz = (ax + bx) / 2, (az + bz) / 2
        nx, nz = mx_ - cx, mz - spring
        ln = math.hypot(nx, nz)
        ox, oz = mx_ + nx / ln * 0.04, mz + nz / ln * 0.04
        for y in (-0.0125, T + 0.0125):
            M = Matrix.Translation((ox, y, oz)) @ Matrix.Rotation(math.radians(-ang), 4, "Y") @ Matrix.Diagonal((math.dist(arc[i], arc[i + 1]) + 0.02, 0.025, 0.08, 1))
            res = bmesh.ops.create_cube(p.bm, size=1.0, matrix=M)
            p._tag(res["verts"], "Int_Trim")
    p.box((cx, -0.02, spring + r + 0.06), (0.12, 0.04, 0.16), "Int_Trim")    # keystone
    wall_trim(p, 0, x0 - 0.08)
    wall_trim(p, x1 + 0.08, 2)
    cornice(p, x0 - 0.08, x1 + 0.08)
    door_plate(p, x1)
    return p.build(col)


def mod_corner(col):
    p = Part("SM_Int_Corner")
    p.boxr(-T, 0, 0, T, 0, H, "Int_Wall")
    return p.build(col)


def mod_floor(col):
    p = Part("SM_Int_Floor")
    p.boxr(0, 1, -1, 0, -0.05, 0, "Int_Floor")
    return p.build(col)


def mod_floor_medallion(col):
    """2 x 2 m floor piece with a round inlay, for room centres."""
    p = Part("SM_Int_Floor_Medallion")
    p.boxr(0, 2, -2, 0, -0.05, -0.002, "Int_Floor")
    p.cyl((1, -1, -0.001), 0.95, 0.002, "Int_Trim", seg=48)
    p.cyl((1, -1, 0.0), 0.9, 0.002, "Int_Stone", seg=48)
    for k in range(8):
        p.push((1, -1, 0.001), 22.5 * k)
        p.box((0, 0, 0), (1.7, 0.06, 0.002), "Int_Trim")
        p.pop()
    p.cyl((1, -1, 0.0015), 0.25, 0.002, "Int_Accent", seg=32)
    return p.build(col)


def mod_ceiling(col):
    p = Part("SM_Int_Ceiling")
    p.boxr(0, 1, -1, 0, 0, 0.05, "Int_Ceiling")
    return p.build(col)


def mod_ceiling_cove(col):
    """Perimeter ceiling tile with a dropped soffit and an indirect light strip (wall side at y = 0)."""
    p = Part("SM_Int_Ceiling_Cove")
    p.boxr(0, 1, -1, 0, 0, 0.05, "Int_Ceiling")
    p.boxr(0, 1, -0.3, 0, -0.18, 0, "Int_Ceiling")
    p.boxr(0, 1, -0.34, -0.3, -0.18, -0.12, "Int_Ceiling")   # lip hiding the strip
    p.boxr(0, 1, -0.33, -0.31, -0.12, -0.10, "Int_Light")
    return p.build(col)


def mod_pillar(col):
    p = Part("SM_Int_Pillar")
    p.boxr(0, 0.4, -0.4, 0, 0, H, "Int_Stone")
    p.boxr(-0.05, 0.45, -0.45, 0.05, 0, 0.15, "Int_Trim")
    p.boxr(-0.05, 0.45, -0.45, 0.05, H - 0.2, H, "Int_Trim")
    return p.build(col)


def mod_pillar_round(col):
    p = Part("SM_Int_Pillar_Round")
    p.cyl((0.2, -0.2, H / 2), 0.18, H, "Int_Stone", seg=24)
    p.cyl((0.2, -0.2, 0.08), 0.25, 0.16, "Int_Trim", seg=24)
    p.cyl((0.2, -0.2, H - 0.12), 0.26, 0.24, "Int_Trim", seg=24, r2=0.2)
    return p.build(col)


def mod_stair(col):
    """1 m wide, rises 3 m over 5 m toward Unreal +Y (Blender -y)."""
    p = Part("SM_Int_Stair")
    n = 17
    rise, run = H / n, 5.0 / n
    for i in range(n):
        p.boxr(0, 1, -(i + 1) * run, -i * run, 0, (i + 1) * rise, "Int_Stone")
        p.boxr(0, 1, -(i + 1) * run - 0.01, -(i + 1) * run + 0.03, (i + 1) * rise - 0.02, (i + 1) * rise + 0.005, "Int_Trim")
    return p.build(col)


def mod_railing(col):
    p = Part("SM_Int_Railing")
    p.boxr(0, 1, -0.04, 0.0, 0.97, 1.03, "Int_Trim")
    p.boxr(0, 0.04, -0.04, 0.0, 0, 1.0, "Int_Trim")
    p.boxr(0.04, 1, -0.025, -0.015, 0.08, 0.95, "Int_Glass")
    p.boxr(0, 1, -0.04, 0.0, 0.0, 0.06, "Int_Trim")
    return p.build(col)


def mod_balcony(col):
    p = Part("SM_Int_BalconyDeck")
    p.boxr(0, 1, -1, 0, -0.05, 0, "Int_Deck")
    return p.build(col)


MODULES = [mod_wall, mod_wall_panel, mod_wall_shoji, mod_wall_window, mod_wall_glass, mod_wall_door, mod_wall_door_arch,
           mod_corner, mod_floor, mod_floor_medallion, mod_ceiling, mod_ceiling_cove, mod_pillar, mod_pillar_round,
           mod_stair, mod_railing, mod_balcony]


# ------------------------------------------------------------------ furniture
def chair(p, x, y, face_deg, rattan=False):
    """Chair at (x, y); the sitter faces face_deg (0 = Blender -y)."""
    p.push((x, y, 0), face_deg)
    legs = "Int_Wood"
    for lx in (-0.19, 0.19):
        for ly in (-0.19, 0.19):
            p.cyl((lx, ly, 0.22), 0.02, 0.44, legs, seg=8)
    p.box((0, 0, 0.47), (0.46, 0.46, 0.06), "Int_Fabric" if not rattan else "Int_WallAccent")
    p.box((0, 0.21, 0.78), (0.46, 0.04, 0.56), legs if not rattan else "Int_WallAccent")
    p.box((0, 0.185, 0.8), (0.38, 0.02, 0.36), "Int_Fabric")
    p.pop()


def place_setting(p, x, y, face_deg, z, wine=True):
    """Plate, napkin, cutlery and a glass in front of a seat; 'forward' (towards the table centre) is local -y."""
    p.push((x, y, z), face_deg)
    p.cyl((0, 0, 0.006), 0.135, 0.012, "Int_Linen", seg=28, r2=0.12)
    p.cyl((0, 0, 0.014), 0.095, 0.004, "Int_Linen", seg=24)
    p.box((0.0, 0.035, 0.022), (0.12, 0.05, 0.014), "Int_Accent")                  # folded napkin
    p.box((-0.165, 0, 0.003), (0.016, 0.19, 0.005), "Int_Trim")                    # fork
    p.box((0.165, 0, 0.003), (0.016, 0.21, 0.005), "Int_Trim")                     # knife
    p.box((0.195, 0.01, 0.003), (0.014, 0.16, 0.005), "Int_Trim")                  # spoon
    if wine:
        gx, gy = 0.13, -0.17
        p.cyl((gx, gy, 0.004), 0.035, 0.008, "Int_Glass", seg=12)
        p.cyl((gx, gy, 0.06), 0.005, 0.1, "Int_Glass", seg=8)
        p.cyl((gx, gy, 0.15), 0.03, 0.09, "Int_Glass", seg=14, r2=0.04)
    p.cyl((0.03, -0.19, 0.05), 0.03, 0.1, "Int_Glass", seg=14)                     # water glass
    p.pop()


def cup(p, x, y, z, tea=False):
    p.cyl((x, y, z + 0.004), 0.075, 0.008, "Int_Linen", seg=20)
    p.cyl((x, y, z + 0.045), 0.04, 0.075, "Int_Linen", seg=16, r2=0.048)
    p.cyl((x, y, z + 0.075), 0.044, 0.004, "Int_Wood" if not tea else "Int_Plant", seg=16)
    p.box((x + 0.055, y, z + 0.05), (0.02, 0.008, 0.035), "Int_Linen")


def vase_flowers(p, x, y, z, h=0.2, r=0.05):
    p.cyl((x, y, z + h / 2), r, h, "Int_Stone", seg=16, r2=r * 0.7)
    rng = random.Random(int(x * 100 + y * 37))
    for i in range(7):
        a = rng.uniform(0, TAU)
        d = rng.uniform(0.0, r * 1.4)
        p.ball((x + d * math.cos(a), y + d * math.sin(a), z + h + rng.uniform(0.03, 0.12)), rng.uniform(0.025, 0.04),
               "Int_Accent" if i % 3 else "Int_Linen", sub=1)
    for i in range(4):
        a = TAU * i / 4 + 0.4
        p.ball((x + r * 1.2 * math.cos(a), y + r * 1.2 * math.sin(a), z + h + 0.01), 0.035, "Int_Plant", sub=1, sz=0.4)


def book_stack(p, x, y, z, n, rng, rz=0.0):
    for i in range(n):
        w, d, h = rng.uniform(0.15, 0.24), rng.uniform(0.2, 0.3), rng.uniform(0.02, 0.04)
        p.box((x, y, z + h / 2), (w, d, h), rng.choice(("Int_Accent", "Int_Fabric", "Int_Linen", "Int_WallAccent")),
              rz=rz + rng.uniform(-12, 12))
        p.box((x, y, z + h / 2), (w - 0.01, d - 0.004, h * 0.8), "Int_Linen", rz=rz)      # page block
        z += h
    return z


def clock(p, x, y, z, face=0):
    p.push((x, y, z), face)
    p.boxx((0, 0, 0.055), (0.12, 0.05, 0.11), "Int_Wood", rx=-8)
    p.cyl((0, -0.027, 0.06), 0.04, 0.004, "Int_Linen", seg=20, axis="Y")
    p.box((0, -0.03, 0.07), (0.004, 0.002, 0.03), "Int_Trim")
    p.box((0.01, -0.03, 0.06), (0.024, 0.002, 0.004), "Int_Trim")
    p.pop()


def towels(p, x, y, z, rz=0.0):
    p.push((x, y, z), rz)
    p.box((0, 0, 0.03), (0.42, 0.3, 0.06), "Int_Linen")
    p.box((0, 0.0, 0.08), (0.36, 0.26, 0.04), "Int_Linen")
    p.box((0, -0.153, 0.03), (0.42, 0.004, 0.012), "Int_Accent")                   # woven band
    p.ball((0.0, 0.0, 0.115), 0.035, "Int_Accent", sub=1, sz=0.5)                  # wrapped soap / chocolate
    p.pop()


def ring_chairs(p, n, r, rattan=False):
    for k in range(n):
        a = TAU * k / n
        x, y = r * math.sin(a), -r * math.cos(a)
        chair(p, x, y, math.degrees(a) + 180, rattan)


def f_dining_round(col):
    p = Part("SM_Furn_DiningRound4")
    p.cyl((0, 0, 0.74), 0.6, 0.04, "Int_Wood", seg=32)
    p.cyl((0, 0, 0.37), 0.07, 0.7, "Int_Trim", seg=12)
    p.cyl((0, 0, 0.015), 0.3, 0.03, "Int_Trim", seg=20)
    p.cyl((0, 0, 0.765), 0.62, 0.01, "Int_Linen", seg=40)
    p.cyl((0, 0, 0.6), 0.635, 0.32, "Int_Linen", seg=40, r2=0.62)                  # cloth hanging down
    for k in range(4):
        a = TAU * k / 4
        place_setting(p, 0.4 * math.sin(a), -0.4 * math.cos(a), math.degrees(a) + 180, 0.77)
    vase_flowers(p, 0, 0, 0.77, 0.16, 0.045)
    for a in (0.8, 3.9):
        p.cyl((0.13 * math.cos(a), 0.13 * math.sin(a), 0.80), 0.02, 0.06, "Int_Trim", seg=10)
        p.cyl((0.13 * math.cos(a), 0.13 * math.sin(a), 0.86), 0.012, 0.06, "Int_Linen", seg=8)
    ring_chairs(p, 4, 0.85)
    return p.build(col, 0.006)


def f_dining_square(col):
    p = Part("SM_Furn_DiningRect6")
    p.box((0, 0, 0.74), (1.8, 0.9, 0.04), "Int_Wood")
    for lx in (-0.82, 0.82):
        for ly in (-0.37, 0.37):
            p.box((lx, ly, 0.36), (0.06, 0.06, 0.72), "Int_Wood")
    p.box((0, 0, 0.765), (1.4, 0.35, 0.01), "Int_Linen")
    for x in (-0.5, 0.5):
        place_setting(p, x, -0.28, 0, 0.76)
        place_setting(p, x, 0.28, 180, 0.76)
        chair(p, x, -0.72, 180)
        chair(p, x, 0.72, 0)
    place_setting(p, -0.68, 0, -90, 0.76, wine=False)
    place_setting(p, 0.68, 0, 90, 0.76, wine=False)
    chair(p, -1.2, 0, 90)
    chair(p, 1.2, 0, -90)
    vase_flowers(p, 0, 0, 0.77, 0.12, 0.06)
    for x in (-0.25, 0.25):
        p.cyl((x, 0, 0.78), 0.03, 0.02, "Int_Trim", seg=12)
        p.cyl((x, 0, 0.84), 0.008, 0.1, "Int_Trim", seg=8)
        p.cyl((x, 0, 0.94), 0.012, 0.1, "Int_Linen", seg=8)
    return p.build(col, 0.006)


def f_cafe(col):
    p = Part("SM_Furn_Cafe2")
    p.cyl((0, 0, 0.73), 0.36, 0.03, "Int_Stone", seg=32)
    p.cyl((0, 0, 0.36), 0.04, 0.72, "Int_Trim", seg=10)
    p.cyl((0, 0, 0.01), 0.22, 0.02, "Int_Trim", seg=16)
    cup(p, 0.0, -0.18, 0.745)
    cup(p, 0.05, 0.19, 0.745)
    p.cyl((-0.17, 0.0, 0.78), 0.035, 0.07, "Int_Linen", seg=14)                    # sugar pot
    p.ball((-0.17, 0.0, 0.82), 0.02, "Int_Trim", sub=1, sz=0.5)
    p.boxx((0.17, 0.03, 0.8), (0.1, 0.012, 0.12), "Int_Accent", rx=12, rz=-60)       # menu card
    p.cyl((0.15, -0.08, 0.75), 0.06, 0.01, "Int_Linen", seg=16)                     # cake plate
    p.box((0.15, -0.08, 0.775), (0.06, 0.045, 0.04), "Int_Accent", rz=20)
    ring_chairs(p, 2, 0.62)
    return p.build(col, 0.005)


def sofa(p, x, y, w, face=0):
    p.push((x, y, 0), face)
    p.box((0, 0, 0.2), (w, 0.85, 0.3), "Int_Fabric")
    p.cushion((0, 0.33, 0.62), (w - 0.3, 0.22, 0.58), "Int_Fabric", puff=0.25)
    p.box((0, 0.38, 0.5), (w, 0.1, 0.5), "Int_Fabric")
    for sx in (-1, 1):
        p.cushion((sx * (w / 2 - 0.09), 0, 0.44), (0.18, 0.86, 0.46), "Int_Fabric", puff=0.3)
    seats = max(1, round((w - 0.4) / 0.6))
    sw = (w - 0.36) / seats
    for i in range(seats):
        cx = -w / 2 + 0.18 + sw * (i + 0.5)
        p.cushion((cx, -0.04, 0.41), (sw - 0.02, 0.7, 0.14), "Int_Fabric", puff=0.35)
        p.cushion((cx, 0.17, 0.7), (sw * 0.6, 0.14, 0.36), "Int_Accent", puff=0.55, rz=(i * 7) % 11 - 5)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.cyl((sx * (w / 2 - 0.08), sy * 0.33, 0.03), 0.025, 0.06, "Int_Trim", seg=8)
    p.pop()


def armchair(p, x, y, face):
    sofa(p, x, y, 0.9, face)


def f_sofa_set(col):
    p = Part("SM_Furn_SofaSet")
    sofa(p, 0, 0.75, 2.1)
    p.box((0, -0.25, 0.4), (1.1, 0.6, 0.04), "Int_Stone")
    p.box((0, -0.25, 0.2), (1.0, 0.5, 0.36), "Int_Wood")
    rng = random.Random(21)
    book_stack(p, -0.32, -0.3, 0.42, 3, rng, rz=8)
    p.box((0.2, -0.25, 0.425), (0.4, 0.26, 0.01), "Int_Trim")                      # tray
    cup(p, 0.12, -0.25, 0.43)
    cup(p, 0.3, -0.2, 0.43)
    vase_flowers(p, 0.42, -0.42, 0.42, 0.18, 0.04)
    p.box((-0.05, -0.08, 0.423), (0.22, 0.3, 0.006), "Int_Accent", rz=-15)         # magazine
    armchair(p, -1.45, -0.3, 90)
    armchair(p, 1.45, -0.3, -90)
    return p.build(col, 0.012)


def f_sofa_l(col):
    p = Part("SM_Furn_SofaL")
    sofa(p, -0.2, 0.75, 2.4)
    sofa(p, 1.4, -0.5, 1.6, -90)
    p.cyl((-0.2, -0.4, 0.38), 0.5, 0.04, "Int_Stone", seg=40)
    p.cyl((-0.2, -0.4, 0.18), 0.4, 0.36, "Int_Wood", seg=32)
    rng = random.Random(22)
    book_stack(p, -0.4, -0.3, 0.4, 2, rng, rz=-20)
    vase_flowers(p, -0.05, -0.5, 0.4, 0.2, 0.05)
    cup(p, -0.35, -0.65, 0.4, tea=True)
    p.box((1.3, 0.3, 0.52), (0.5, 0.6, 0.03), "Int_Accent", rz=8)                  # folded throw on the seat
    return p.build(col, 0.012)


def f_bed_double(col):
    p = Part("SM_Furn_BedDouble")
    p.box((0, 0, 0.2), (1.7, 2.1, 0.3), "Int_Wood")
    p.cushion((0, -0.02, 0.46), (1.6, 2.0, 0.24), "Int_Linen", puff=0.12)
    p.cushion((0, -0.35, 0.585), (1.66, 1.3, 0.05), "Int_Linen", puff=0.2)          # duvet
    p.cushion((0, -0.75, 0.6), (1.7, 0.5, 0.04), "Int_Accent", puff=0.2)            # bed runner
    for x in (-0.4, 0.4):
        p.cushion((x, 0.75, 0.65), (0.66, 0.38, 0.17), "Int_Linen", puff=0.6)
    p.cushion((0, 0.6, 0.66), (0.42, 0.14, 0.3), "Int_Accent", puff=0.6)
    towels(p, 0.35, -0.75, 0.62, 90)
    p.box((0, 1.08, 0.75), (1.8, 0.1, 1.3), "Int_Fabric")
    for i in range(6):                                                           # tufted headboard panels
        p.cushion((-0.75 + 0.3 * i, 1.02, 0.95), (0.28, 0.06, 0.6), "Int_Fabric", puff=0.5)
    p.box((0, 1.1, 1.42), (1.84, 0.12, 0.06), "Int_Wood")
    rng = random.Random(31)
    for x in (-1.2, 1.2):
        p.box((x, 0.85, 0.28), (0.5, 0.42, 0.56), "Int_Wood")
        p.box((x, 0.639, 0.42), (0.44, 0.004, 0.16), "Int_Trim")                    # drawer line
        p.box((x, 0.636, 0.42), (0.08, 0.01, 0.015), "Int_Trim")                     # handle
        p.cyl((x, 0.9, 0.62), 0.05, 0.12, "Int_Trim", seg=12)
        p.cyl((x, 0.9, 0.8), 0.16, 0.24, "Int_Light", seg=20, r2=0.11)
    clock(p, -1.32, 0.75, 0.56, 0)
    p.cyl((-1.08, 0.72, 0.61), 0.03, 0.1, "Int_Glass", seg=14)                       # glass of water
    book_stack(p, 1.25, 0.72, 0.56, 2, rng, rz=10)
    return p.build(col, 0.012)


def f_bed_twin(col):
    p = Part("SM_Furn_BedTwin")
    for x in (-0.75, 0.75):
        p.box((x, 0, 0.2), (0.95, 2.05, 0.3), "Int_Wood")
        p.cushion((x, -0.02, 0.46), (0.9, 1.95, 0.24), "Int_Linen", puff=0.12)
        p.cushion((x, -0.4, 0.585), (0.96, 1.1, 0.05), "Int_Accent", puff=0.2)
        p.cushion((x, 0.72, 0.65), (0.62, 0.37, 0.16), "Int_Linen", puff=0.6)
        p.box((x, 1.05, 0.7), (1.0, 0.08, 1.1), "Int_Fabric")
        towels(p, x, -0.65, 0.61, 0)
    p.box((0, 0.85, 0.28), (0.45, 0.4, 0.56), "Int_Wood")
    p.cyl((0, 0.9, 0.7), 0.15, 0.22, "Int_Light", seg=20, r2=0.1)
    clock(p, -0.12, 0.75, 0.56, 0)
    p.cyl((0.12, 0.72, 0.61), 0.03, 0.1, "Int_Glass", seg=14)
    return p.build(col, 0.012)


def f_desk(col):
    p = Part("SM_Furn_Desk")
    p.box((0, 0.0, 0.74), (1.3, 0.6, 0.04), "Int_Wood")
    for x in (-0.6, 0.6):
        p.box((x, 0.0, 0.36), (0.05, 0.56, 0.72), "Int_Wood")
    p.box((0.4, 0.0, 0.55), (0.45, 0.55, 0.3), "Int_Wood")
    for z in (0.47, 0.62):
        p.box((0.4, -0.277, z), (0.4, 0.004, 0.003), "Int_Trim")
        p.box((0.4, -0.282, z + 0.04), (0.1, 0.012, 0.015), "Int_Trim")
    p.cyl((-0.45, 0.15, 0.78), 0.07, 0.03, "Int_Trim", seg=16)
    p.cyl((-0.45, 0.15, 0.95), 0.015, 0.34, "Int_Trim", seg=8)
    p.cyl((-0.45, 0.1, 1.12), 0.13, 0.15, "Int_Light", seg=20, r2=0.06)
    # laptop, papers, pen, mug, a framed photo
    p.box((0.05, -0.05, 0.768), (0.34, 0.24, 0.016), "Int_Trim", rz=-6)
    p.push((0.05, -0.05, 0.776), -6)
    p.boxx((0, 0.12, 0.11), (0.34, 0.01, 0.23), "Int_Trim", rx=-12)
    p.boxx((0, 0.113, 0.11), (0.31, 0.004, 0.2), "Int_Stone", rx=-12)
    p.pop()
    for i in range(3):
        p.box((-0.3 + 0.01 * i, -0.12, 0.762 + 0.002 * i), (0.21, 0.297, 0.002), "Int_Linen", rz=8 + 7 * i)
    p.cyl((-0.22, -0.15, 0.768), 0.005, 0.14, "Int_Trim", seg=8, axis="X")
    cup(p, 0.38, -0.12, 0.76)
    p.boxx((0.45, 0.2, 0.84), (0.13, 0.015, 0.17), "Int_Trim", rx=-12, rz=-15)
    p.boxx((0.45, 0.193, 0.84), (0.1, 0.004, 0.13), "Int_Accent", rx=-12, rz=-15)
    chair(p, 0, -0.55, 180)
    return p.build(col, 0.006)


def f_wardrobe(col):
    p = Part("SM_Furn_Wardrobe")
    p.box((0, 0, 1.15), (1.2, 0.6, 2.1), "Int_Wood")
    p.box((0, 0, 0.05), (1.16, 0.56, 0.1), "Int_Trim")                              # plinth
    p.box((0, -0.305, 1.17), (0.005, 0.01, 2.0), "Int_Trim")
    for sx in (-1, 1):                                                           # raised door panels
        for z0, z1 in ((0.25, 1.15), (1.25, 2.05)):
            p.box((sx * 0.3, -0.303, (z0 + z1) / 2), (0.46, 0.008, z1 - z0), "Int_Wood")
    for x in (-0.06, 0.06):
        p.box((x, -0.32, 1.15), (0.02, 0.03, 0.3), "Int_Trim")
    p.box((0, 0, 2.23), (1.26, 0.64, 0.06), "Int_Wood")
    # suitcase on top
    p.box((0.15, 0.02, 2.4), (0.7, 0.45, 0.28), "Int_Accent")
    p.box((0.15, -0.205, 2.4), (0.7, 0.01, 0.02), "Int_Trim")
    p.box((0.15, 0.02, 2.55), (0.18, 0.03, 0.025), "Int_Trim")
    return p.build(col, 0.008)


def books(p, x0, x1, z, depth, rng):
    x = x0
    while x < x1 - 0.03:
        r = rng.random()
        if r < 0.07 and x < x1 - 0.3:                                             # a lying stack
            book_stack(p, x + 0.13, 0.0, z, rng.randint(2, 4), rng, rz=90)
            x += 0.28
            continue
        if r < 0.11 and x < x1 - 0.2:                                             # an ornament
            if rng.random() < 0.5:
                p.cyl((x + 0.07, 0.0, z + 0.09), 0.05, 0.18, "Int_Stone", seg=16, r2=0.03)
            else:
                p.ball((x + 0.07, 0.0, z + 0.06), 0.06, "Int_Trim", sub=2)
            x += 0.16
            continue
        w = rng.uniform(0.025, 0.06)
        h = rng.uniform(0.2, 0.3)
        lean = rng.uniform(-4, 4) if rng.random() < 0.15 else 0.0
        p.box((x + w / 2, 0.0, z + h / 2), (w * 0.95, depth, h), rng.choice(("Int_Accent", "Int_Fabric", "Int_Linen", "Int_WallAccent")), rz=lean)
        x += w
        if rng.random() < 0.06:
            x += 0.08


def f_bookshelf(col, name="SM_Furn_Bookshelf", h=2.2, w=1.6):
    p = Part(name)
    rng = random.Random(7 if h > 1.5 else 3)
    d = 0.36
    p.box((0, 0.02, h / 2), (w, 0.02, h), "Int_Wood")
    for x in (-w / 2 + 0.02, w / 2 - 0.02):
        p.box((x, 0, h / 2), (0.04, d, h), "Int_Wood")
    shelves = int(h / 0.38)
    for i in range(shelves + 1):
        z = 0.08 + i * (h - 0.12) / shelves
        p.box((0, 0, z), (w, d, 0.03), "Int_Wood")
        if i < shelves:
            books(p, -w / 2 + 0.05, w / 2 - 0.05, z + 0.015, d * 0.75, rng)
    p.box((0, 0, h), (w + 0.04, d + 0.02, 0.04), "Int_Wood")
    return p.build(col, 0.004)


def f_bar(col):
    p = Part("SM_Furn_BarCounter")
    w = 4.0
    p.box((0, -0.55, 0.53), (w, 0.6, 1.06), "Int_Wood")
    p.box((0, -0.57, 1.08), (w + 0.1, 0.75, 0.05), "Int_Stone")
    p.box((0, -0.88, 0.1), (w, 0.04, 0.04), "Int_Trim")
    p.box((0, 0.1, 1.0), (w, 0.3, 2.0), "Int_Wood")
    rng = random.Random(5)
    for z in (1.1, 1.5):
        p.box((0, 0.0, z), (w - 0.1, 0.32, 0.03), "Int_Glass")
        x = -w / 2 + 0.15
        while x < w / 2 - 0.15:
            hgt = rng.uniform(0.22, 0.32)
            p.cyl((x, 0.0, z + hgt / 2), 0.04, hgt, rng.choice(("Int_Glass", "Int_Accent", "Int_Trim")), seg=8)
            x += rng.uniform(0.1, 0.18)
    p.box((0, -0.04, 1.95), (w, 0.1, 0.06), "Int_Light")
    # on the counter: glasses, a shaker, a fruit bowl, menus
    for i, gx in enumerate((-1.6, -1.45, -0.2, 0.9, 1.05, 1.7)):
        p.cyl((gx, -0.75, 1.15), 0.03, 0.09, "Int_Glass", seg=14, r2=0.035)
        if i % 2:
            p.cyl((gx, -0.75, 1.12), 0.026, 0.02, "Int_Accent", seg=12)
    p.cyl((0.4, -0.5, 1.2), 0.04, 0.18, "Int_Trim", seg=14, r2=0.03)
    p.cyl((-0.8, -0.5, 1.14), 0.14, 0.07, "Int_Stone", seg=24, r2=0.1)
    for k in range(6):
        p.ball((-0.8 + 0.06 * math.cos(k), -0.5 + 0.06 * math.sin(k), 1.19 + 0.02 * (k % 2)), 0.04, "Int_Accent" if k % 2 else "Int_Plant", sub=1)
    for gx in (-1.0, 0.6):
        p.boxx((gx, -0.8, 1.17), (0.12, 0.01, 0.16), "Int_Linen", rx=15)
    for i in range(5):
        x = -1.6 + 0.8 * i
        p.cyl((x, -1.25, 0.37), 0.025, 0.74, "Int_Trim", seg=8)
        p.cyl((x, -1.25, 0.77), 0.2, 0.07, "Int_Fabric", seg=16)
        p.cyl((x, -1.25, 0.02), 0.2, 0.03, "Int_Trim", seg=16)
    return p.build(col, 0.006)


def floor_lamp(p, x, y):
    p.cyl((x, y, 0.015), 0.16, 0.03, "Int_Trim", seg=16)
    p.cyl((x, y, 0.8), 0.015, 1.55, "Int_Trim", seg=8)
    p.cyl((x, y, 1.55), 0.24, 0.3, "Int_Light", seg=20, r2=0.15)


def f_reading(col):
    p = Part("SM_Furn_ReadingNook")
    armchair(p, -0.6, 0.1, 25)
    armchair(p, 0.6, 0.1, -25)
    p.cyl((0, -0.1, 0.5), 0.25, 0.03, "Int_Wood", seg=28)
    p.cyl((0, -0.1, 0.25), 0.04, 0.5, "Int_Trim", seg=10)
    rng = random.Random(41)
    book_stack(p, -0.06, -0.08, 0.515, 2, rng, rz=30)
    p.box((0.09, -0.15, 0.53), (0.15, 0.22, 0.03), "Int_Accent", rz=-25)            # open book face down
    cup(p, 0.1, -0.2, 0.515, tea=True)
    p.push((-0.6, 0.1, 0), 25)
    p.box((0.38, 0.0, 0.66), (0.06, 0.6, 0.02), "Int_Accent")                      # throw over the arm
    p.box((0.42, 0.0, 0.48), (0.02, 0.6, 0.36), "Int_Accent")
    p.pop()
    floor_lamp(p, 1.2, 0.5)
    return p.build(col, 0.01)


def f_plant(col):
    p = Part("SM_Furn_Plant")
    p.cyl((0, 0, 0.25), 0.26, 0.5, "Int_Stone", seg=16, r2=0.2)
    p.cyl((0, 0, 0.75), 0.03, 0.6, "Int_Wood", seg=6)
    rng = random.Random(11)
    for i in range(9):
        a = rng.uniform(0, TAU)
        r = rng.uniform(0.05, 0.3)
        p.ball((r * math.cos(a), r * math.sin(a), rng.uniform(0.85, 1.55)), rng.uniform(0.18, 0.28), "Int_Plant", sub=1)
    return p.build(col)


def f_palm(col):
    p = Part("SM_Furn_Palm")
    p.cyl((0, 0, 0.22), 0.3, 0.44, "Int_WallAccent", seg=16, r2=0.25)
    for i in range(6):
        p.cyl((0.012 * i, 0, 0.5 + 0.25 * i), 0.07 - 0.006 * i, 0.26, "Int_Wood", seg=8)
    for k in range(9):
        a = 360 * k / 9
        p.push((0.07, 0, 2.0), a)
        for j in range(5):
            t = j / 4
            p.box((0.15 + 0.22 * j, 0, -0.08 * j * j * 0.5), (0.24, 0.2 * (1 - 0.6 * t) + 0.04, 0.015), "Int_Plant")
        p.pop()
    return p.build(col)


def f_lamp(col):
    p = Part("SM_Furn_FloorLamp")
    floor_lamp(p, 0, 0)
    return p.build(col)


def f_painting(col, name="SM_Furn_Painting", w=1.0, h=0.7):
    p = Part(name)
    f = 0.07
    p.boxr(-w / 2, w / 2, -0.035, 0, -h / 2, -h / 2 + f, "Int_Trim")
    p.boxr(-w / 2, w / 2, -0.035, 0, h / 2 - f, h / 2, "Int_Trim")
    p.boxr(-w / 2, -w / 2 + f, -0.035, 0, -h / 2, h / 2, "Int_Trim")
    p.boxr(w / 2 - f, w / 2, -0.035, 0, -h / 2, h / 2, "Int_Trim")
    p.boxr(-w / 2 + f, w / 2 - f, -0.02, 0, -h / 2 + f, h / 2 - f, "Int_Accent")
    return p.build(col)


def f_rug(col):
    p = Part("SM_Furn_Rug")
    p.box((0, 0, 0.004), (2.8, 2.0, 0.008), "Int_Accent")
    p.box((0, 0, 0.0035), (2.9, 2.1, 0.007), "Int_Fabric")
    return p.build(col)


def f_rug_round(col):
    p = Part("SM_Furn_RugRound")
    p.cyl((0, 0, 0.004), 1.2, 0.008, "Int_Accent", seg=48)
    p.cyl((0, 0, 0.0035), 1.26, 0.007, "Int_Fabric", seg=48)
    return p.build(col)


def f_chandelier(col):
    p = Part("SM_Furn_Chandelier")
    p.cyl((0, 0, -0.03), 0.18, 0.06, "Int_Trim", seg=16)
    p.cyl((0, 0, -0.45), 0.012, 0.8, "Int_Trim", seg=6)
    for ring, (r, z, n) in enumerate(((0.7, -0.95, 12), (0.45, -1.15, 8))):
        for k in range(n):
            a = TAU * k / n
            x, y = r * math.cos(a), r * math.sin(a)
            p.push((x / 2, y / 2, z + 0.05), math.degrees(a))
            p.box((0, 0, 0), (r, 0.02, 0.02), "Int_Trim")
            p.pop()
            p.cyl((x, y, z + 0.02), 0.04, 0.04, "Int_Trim", seg=8)
            p.cyl((x, y, z + 0.1), 0.012, 0.12, "Int_Light", seg=6)
            p.ball((x, y, z - 0.08), 0.03, "Int_Glass", sub=1, sz=1.8)
    p.ball((0, 0, -1.25), 0.12, "Int_Glass", sub=2, sz=1.5)
    return p.build(col)


def f_ceiling_lamp(col):
    p = Part("SM_Furn_CeilingLamp")
    p.cyl((0, 0, -0.012), 0.09, 0.024, "Int_Trim", seg=20)
    p.cyl((0, 0, -0.03), 0.28, 0.02, "Int_Trim", seg=32)
    p.cyl((0, 0, -0.075), 0.27, 0.07, "Int_Light", seg=32, r2=0.22)
    p.cyl((0, 0, -0.112), 0.06, 0.006, "Int_Trim", seg=16)
    return p.build(col)


def f_low_table(col):
    p = Part("SM_Furn_LowTable")
    p.box((0, 0, 0.33), (1.2, 0.8, 0.04), "Int_Wood")
    for lx in (-0.52, 0.52):
        for ly in (-0.32, 0.32):
            p.box((lx, ly, 0.16), (0.06, 0.06, 0.32), "Int_Wood")
    for x, y, a in ((-0.35, -0.65, 0), (0.35, -0.65, 0), (-0.35, 0.65, 0), (0.35, 0.65, 0), (-0.85, 0, 90), (0.85, 0, 90)):
        p.cushion((x, y, 0.045), (0.55, 0.55, 0.09), "Int_Accent", puff=0.35, rz=a)
    # tea set on a tray
    p.box((0, 0, 0.36), (0.42, 0.28, 0.02), "Int_Wood")
    p.ball((0, 0.02, 0.42), 0.07, "Int_Stone", sub=2, sz=0.8)
    p.cyl((0, 0.02, 0.48), 0.025, 0.02, "Int_Stone", seg=12)
    p.cyl((0.08, 0.02, 0.43), 0.012, 0.07, "Int_Stone", seg=8, r2=0.008)
    for x, y in ((-0.35, -0.25), (0.35, -0.25), (-0.35, 0.25), (0.35, 0.25)):
        p.cyl((x, y, 0.375), 0.032, 0.05, "Int_Stone", seg=14, r2=0.036)
        p.cyl((x, y, 0.398), 0.03, 0.003, "Int_Plant", seg=14)
    vase_flowers(p, -0.45, 0.0, 0.35, 0.14, 0.035)
    return p.build(col, 0.01)


def f_rattan(col):
    p = Part("SM_Furn_RattanSet")
    p.cyl((0, 0, 0.45), 0.4, 0.03, "Int_Glass", seg=24)
    p.cyl((0, 0, 0.22), 0.32, 0.42, "Int_WallAccent", seg=16, r2=0.2)
    for x, a in ((-0.85, 90), (0.85, -90)):
        p.push((x, 0, 0), a)
        p.cyl((0, 0, 0.22), 0.42, 0.44, "Int_WallAccent", seg=16, r2=0.38)
        p.box((0, 0.0, 0.47), (0.7, 0.7, 0.1), "Int_Fabric")
        p.cyl((0, 0.28, 0.75), 0.42, 0.5, "Int_WallAccent", seg=16, r2=0.48)
        p.cushion((0, 0.15, 0.7), (0.5, 0.12, 0.3), "Int_Accent", puff=0.55)
        p.pop()
    for gx in (-0.12, 0.1):                                                      # two drinks with a straw
        p.cyl((gx, 0.05, 0.53), 0.035, 0.13, "Int_Glass", seg=14, r2=0.04)
        p.cyl((gx, 0.05, 0.52), 0.03, 0.08, "Int_Accent", seg=12)
        p.cyl((gx + 0.01, 0.05, 0.62), 0.004, 0.12, "Int_Plant", seg=6)
    vase_flowers(p, 0.15, -0.18, 0.465, 0.1, 0.03)
    return p.build(col, 0.008)


def f_planter(col):
    p = Part("SM_Furn_PlanterBench")
    p.cyl((0, 0, 0.3), 1.0, 0.6, "Int_Stone", seg=40)
    p.cyl((0, 0, 0.45), 1.45, 0.06, "Int_Wood", seg=40)
    p.cyl((0, 0, 0.21), 1.35, 0.42, "Int_Stone", seg=40)
    rng = random.Random(4)
    for i in range(16):
        a = rng.uniform(0, TAU)
        r = rng.uniform(0.0, 0.75)
        p.ball((r * math.cos(a), r * math.sin(a), rng.uniform(0.8, 1.6)), rng.uniform(0.22, 0.38), "Int_Plant", sub=1)
    for k in range(5):
        p.cyl((0.1 * math.cos(k), 0.1 * math.sin(k), 1.0 + 0.3 * k), 0.06, 0.32, "Int_Wood", seg=6)
    return p.build(col, 0.01)


FURNITURE = [f_dining_round, f_dining_square, f_cafe, f_sofa_set, f_sofa_l, f_bed_double, f_bed_twin, f_desk, f_wardrobe,
             f_bookshelf, lambda c: f_bookshelf(c, "SM_Furn_BookshelfLow", 1.0, 1.6), f_bar, f_reading, f_plant, f_palm,
             f_lamp, f_painting, lambda c: f_painting(c, "SM_Furn_PaintingWide", 1.6, 0.6), f_rug, f_rug_round,
             f_chandelier, f_ceiling_lamp, f_low_table, f_rattan, f_planter]


# ------------------------------------------------------------------ export / preview
def export(objs, sub):
    out = os.path.join(ROOT, sub)
    os.makedirs(out, exist_ok=True)
    opts = dict(use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", global_scale=1.0,
                axis_forward="-Z", axis_up="Y", object_types={"MESH"}, use_mesh_modifiers=True, mesh_smooth_type="FACE",
                add_leaf_bones=False, bake_anim=False, path_mode="AUTO")
    for ob in objs:
        bpy.ops.object.select_all(action="DESELECT")
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(out, ob.name + ".fbx"), **opts)


def inst(src, loc, rz=0.0, col=None):
    ob = bpy.data.objects.new(src.name + "_i", src.data)
    ob.location = loc
    ob.rotation_euler = (0, 0, math.radians(rz))
    for md in src.modifiers:
        n = ob.modifiers.new(md.name, md.type)
        n.width, n.segments, n.limit_method, n.angle_limit = md.width, md.segments, md.limit_method, md.angle_limit
    (col or collection("Preview")).objects.link(ob)
    return ob


def preview_room(K, F, W=6, D=5):
    """Preview room in Blender coordinates (room spans x 0..W, y -D..0). Ceiling left off for the cutaway."""
    col = collection("Preview")
    for x in range(W):
        for y in range(D):
            inst(K["SM_Int_Floor"], (x, -y, 0), col=col)
    # south (Blender y=0 side = Unreal Y 0): wall faces -y -> rz 0
    seq = ["SM_Int_Wall_Panel", "SM_Int_Wall_Panel", "door", None, "SM_Int_Wall_Panel", "SM_Int_Wall_Panel"]
    for i, s in enumerate(seq):
        if s == "door":
            inst(K["SM_Int_Wall_DoorArch"], (i, 0, 0), col=col)
        elif s:
            inst(K[s], (i, 0, 0), col=col)
    # east wall (x=W): Unreal yaw 90 == Blender rz -90 (Unreal Y is mirrored)
    for j in range(D):
        inst(K["SM_Int_Wall_Window" if j % 2 == 1 else "SM_Int_Wall"], (W, -j, 0), -90, col)
    # north (y=-D): yaw 180
    for i in range(W):
        inst(K["SM_Int_Wall_Window" if i % 2 == 1 else "SM_Int_Wall"], (W - i, -D, 0), 180, col)
    # west (x=0): yaw 270 -> Blender rz 90
    for j in range(D):
        inst(K["SM_Int_Wall"], (0, -D + j, 0), 90, col)
    for (x, y, rz) in ((0, 0, 0), (W, 0, -90), (W, -D, 180), (0, -D, 90)):
        inst(K["SM_Int_Corner"], (x, y, 0), rz, col)
    inst(K["SM_Int_Pillar_Round"], (1.8, -1.8, 0), col=col)
    inst(F["SM_Furn_DiningRound4"], (3.5, -2.8, 0), col=col)
    inst(F["SM_Furn_Rug"], (3.5, -2.8, 0), col=col)
    inst(F["SM_Furn_Bookshelf"], (0.2, -3.6, 0), 90, col)        # against west wall, front faces +x
    inst(F["SM_Furn_Plant"], (5.5, -0.5, 0), col=col)
    inst(F["SM_Furn_Painting"], (3.0, -D + 0.0, 1.6), 180, col)


def render_preview(path, loc, rot, lens=20, samples=48):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.cycles.filter_width = 1.5
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1280, 720
    world = bpy.data.worlds.get("Sky") or bpy.data.worlds.new("Sky")
    bg = bg_of(world)
    bg.inputs[0].default_value = (0.7, 0.75, 0.85, 1)
    bg.inputs[1].default_value = 1.0
    sc.world = world
    if "PrevSun" not in bpy.data.objects:
        sd = bpy.data.lights.new("PrevSun", "SUN")
        sd.energy = 3.0
        sun = bpy.data.objects.new("PrevSun", sd)
        sun.rotation_euler = (math.radians(50), 0, math.radians(30))
        sc.collection.objects.link(sun)
    cam = bpy.data.objects.get("PrevCam")
    if cam is None:
        cam = bpy.data.objects.new("PrevCam", bpy.data.cameras.new("PrevCam"))
        sc.collection.objects.link(cam)
    cam.data.lens = lens
    cam.location = loc
    cam.rotation_euler = [math.radians(a) for a in rot]
    sc.camera = cam
    sc.render.filepath = path
    sc.render.image_settings.file_format = "PNG"
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["textures", "meshes", "preview"]
    clear_scene()
    if "textures" in args:
        print("textures:", bake_textures())
    elif "grime" in args:
        print("textures:", bake_textures(only=("Grime",)))
    if "normals" in args:
        print("normals:", make_normals())
    for n in [n for n in bpy.data.materials if n.name.startswith("Int_")]:
        bpy.data.materials.remove(n)
    km = collection("Modules")
    kf = collection("Furniture")
    K = {ob.name: ob for ob in (fn(km) for fn in MODULES)}
    F = {ob.name: ob for ob in (fn(kf) for fn in FURNITURE)}
    # lay the kit out in rows for inspection
    for i, ob in enumerate(K.values()):
        ob.location = (-30 + 3 * i, 20, 0)
    for i, ob in enumerate(F.values()):
        ob.location = (-30 + 4.5 * (i % 10), 30 + 5 * (i // 10), 0)
    if "meshes" in args:
        keep = {ob: ob.location.copy() for ob in list(K.values()) + list(F.values())}
        for ob in keep:
            ob.location = (0, 0, 0)
        export(list(K.values()), "Modules")
        export(list(F.values()), "Furniture")
        for ob, l in keep.items():
            ob.location = l
    if "preview" in args:
        preview_room(K, F)
        os.makedirs(PREV, exist_ok=True)
        # top-down cutaway from the south-west, looking north-east into the room
        render_preview(os.path.join(PREV, "interior_room_test.png"), (-1.8, 1.8, 5.2), (52, 0, -135 + 0), lens=16)
        render_preview(os.path.join(PREV, "interior_seams.png"), (3.0, -2.5, 1.4), (80, 0, -130), lens=24, samples=32)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Interior.blend"))
    print("modules", len(K), "furniture", len(F))


main()
