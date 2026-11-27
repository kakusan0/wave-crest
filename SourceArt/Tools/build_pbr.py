"""Phase 13: tileable PBR textures for the ship, baked from Blender procedural nodes.

Run:  blender -b --factory-startup --python build_pbr.py -- [bake] [preview]

Each material gets T_<Name>_BC (sRGB), T_<Name>_N (DirectX normal, linear) and T_<Name>_ORM
(R = AO, G = roughness, B = metallic, linear). Masks: T_Grime_M (R streaks, G macro, B blotches).
All patterns are exactly periodic: noise is sampled on a 4D torus. Height is baked from nodes and turned
into normal and AO with numpy (wrap-around), so the edges match.

Texel density (px per metre): hull 256 (+ 1 m detail normal 2048), deck 512, painted metal 512.
Outputs go to SourceArt/Textures/Ship, previews to SourceArt/Previews/pbr_*.png.
"""
import bpy, math, os, sys
import numpy as np

OUT = "C:/UnrealProjects/MyProject/SourceArt/Textures/Ship"
PREV = "C:/UnrealProjects/MyProject/SourceArt/Previews"
TAU = 2 * math.pi
RES = 2048


def nodes_of(idb):
    try:
        idb.use_nodes = True
    except Exception:
        pass
    return idb.node_tree


class G:
    """Node-expression helper; every pattern is periodic in u, v on [0, 1)."""

    def __init__(self, nt):
        self.nt = nt
        tc = nt.nodes.new("ShaderNodeTexCoord")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["UV"], sep.inputs[0])
        self.u, self.v = sep.outputs[0], sep.outputs[1]

    def _in(self, s, x):
        if isinstance(x, (int, float)):
            s.default_value = x
        else:
            self.nt.links.new(x, s)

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
    def div(self, a, b): return self.m("DIVIDE", a, b)
    def sin(self, a): return self.m("SINE", self.mul(a, TAU))
    def cos(self, a): return self.m("COSINE", self.mul(a, TAU))
    def fract(self, a): return self.m("FRACT", a)
    def floor(self, a): return self.m("FLOOR", a)
    def absv(self, a): return self.m("ABSOLUTE", a)
    def pow(self, a, b): return self.m("POWER", a, b)
    def lt(self, a, b): return self.m("LESS_THAN", a, b)
    def gt(self, a, b): return self.m("GREATER_THAN", a, b)
    def mn(self, a, b): return self.m("MINIMUM", a, b)
    def mx(self, a, b): return self.m("MAXIMUM", a, b)
    def mod(self, a, b): return self.m("FLOORED_MODULO", a, b)
    def mix(self, a, b, t): return self.add(a, self.mul(self.sub(b, a), t))
    def clamp(self, a): return self.m("MINIMUM", self.m("MAXIMUM", a, 0.0), 1.0)
    def smooth(self, e0, e1, x): return self.m("SMOOTHERSTEP", e0, e1, x) if False else self.clamp(self.div(self.sub(x, e0), e1 - e0))

    def noise(self, scale, detail=4.0, rough=0.5, su=1.0, sv=1.0, kind="noise", seed=0.0):
        """Tileable noise; su/sv stretch it (su > sv gives streaks running along v)."""
        cu, ssu = self.mul(self.cos(self.u), su), self.mul(self.sin(self.u), su)
        cv, ssv = self.mul(self.cos(self.v), sv), self.mul(self.sin(self.v), sv)
        comb = self.nt.nodes.new("ShaderNodeCombineXYZ")
        for i, s in enumerate((cu, ssu, cv)):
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
        if seed:
            off = self.nt.nodes.new("ShaderNodeVectorMath")
            off.operation = "ADD"
            off.inputs[1].default_value = (seed, seed * 1.7, seed * 2.3)
            self.nt.links.new(comb.outputs[0], off.inputs[0])
            self.nt.links.new(off.outputs[0], n.inputs["Vector"])
        else:
            self.nt.links.new(comb.outputs[0], n.inputs["Vector"])
        self.nt.links.new(ssv, n.inputs["W"])
        n.inputs["Scale"].default_value = scale
        return out

    def white(self, w):
        n = self.nt.nodes.new("ShaderNodeTexWhiteNoise")
        n.noise_dimensions = "1D"
        self.nt.links.new(w, n.inputs["W"])
        return n.outputs["Value"]


# --------------------------------------------------------------- materials
def mat_hull_plate(g):
    """8 m tile of welded hull plating: 4 strakes of 2 m, butts every 4 m (staggered), slight plate distortion."""
    row = g.floor(g.mul(g.v, 4))
    fv = g.fract(g.mul(g.v, 4))
    bu = g.fract(g.add(g.mul(g.u, 2), g.mul(row, 0.5)))
    col = g.floor(g.add(g.mul(g.u, 2), g.mul(row, 0.5)))
    dv = g.mn(fv, g.sub(1, fv)) # distance to seam in strake units (1 = 2 m)
    du = g.mn(bu, g.sub(1, bu)) # (1 = 4 m)
    d = g.mn(g.mul(dv, 2.0), g.mul(du, 4.0))   # metres
    weld = g.pow(g.clamp(g.sub(1, g.div(d, 0.012))), 2.0)
    plate_id = g.add(g.mul(g.mod(row, 4), 7.0), g.mod(col, 2))
    tone = g.white(plate_id)
    dent = g.noise(3.0, 3, 0.5, seed=1.3)
    h = g.add(g.mul(0.35, dent), g.mul(0.22, weld))
    seam_dirt = g.mul(g.clamp(g.sub(1, g.div(d, 0.05))), g.noise(20.0, 4))
    base = g.sub(g.add(0.70, g.mul(0.02, g.sub(tone, 0.5))), g.mul(0.045, seam_dirt))
    base = g.add(base, g.mul(0.03, g.sub(g.noise(1.5, 5, 0.6, seed=4.1), 0.5)))
    r = g.add(g.add(0.30, g.mul(0.06, g.noise(6.0, 4, seed=2.2))), g.mul(0.2, seam_dirt))
    return dict(bc=(base, base, g.mul(base, 0.985)), h=h, r=r, m=0.0, strength=0.8, ao=0.3)


def mat_deck_teak(g):
    """4 m tile: 32 planks of 12.5 cm with black caulking, 2 m plank lengths staggered, varnished teak."""
    p = g.floor(g.mul(g.v, 32))
    fv = g.fract(g.mul(g.v, 32))
    caulk = g.mx(g.lt(fv, 0.06), g.gt(fv, 0.985))
    off = g.white(g.add(p, 0.37))
    ju = g.fract(g.add(g.mul(g.u, 2), off))
    joint = g.mx(g.lt(ju, 0.004), g.gt(ju, 0.996))
    seam = g.mx(caulk, joint)
    tone = g.white(p)
    grain_t = g.add(g.add(g.mul(g.v, 32 * 6), g.mul(g.noise(2.5, 4, 0.55, su=0.4, sv=6.0), 3.0)), g.mul(tone, 5.0))
    grain = g.pow(g.add(0.5, g.mul(0.5, g.sin(grain_t))), 3.0)
    weather = g.clamp(g.mul(g.sub(g.noise(1.0, 6, 0.6, seed=7.0), 0.35), 2.5))
    def chan(c_new, c_old, c_seam):
        wood = g.mul(g.add(c_new * 0.8, g.mul(c_new * 0.35, g.add(tone, g.mul(0.6, grain)))), 1.0)
        wood = g.mix(wood, c_old, g.mul(weather, 0.35))
        return g.mix(wood, c_seam, seam)
    bc = (chan(0.36, 0.20, 0.02), chan(0.17, 0.17, 0.02), chan(0.055, 0.13, 0.02))
    h = g.sub(g.add(0.75, g.mul(0.08, grain)), g.mul(0.7, seam))
    r = g.add(g.add(0.36, g.mul(0.15, weather)), g.mul(0.35, seam))
    return dict(bc=bc, h=h, r=r, m=0.0, strength=2.0, ao=1.0)


def mat_painted_metal(g):
    """4 m tile of white painted steel for superstructure, funnel and fittings: roller marks and a few chips."""
    roll = g.noise(3.0, 3, 0.5, su=0.3, sv=4.0, seed=3.0)
    chips_n = g.noise(14.0, 2, 0.5, kind="voronoi", seed=5.0)
    gate = g.gt(g.noise(2.0, 2, seed=9.0), 0.68)
    chip = g.mul(g.lt(chips_n, 0.07), gate)
    base = g.add(0.68, g.mul(0.04, g.sub(roll, 0.5)))
    rust = (0.12, 0.05, 0.02)
    bc = tuple(g.mix(base if i < 2 else g.mul(base, 0.98), rust[i], chip) for i in range(3))
    h = g.sub(g.add(0.6, g.mul(0.15, roll)), g.mul(0.5, chip))
    r = g.add(g.add(0.38, g.mul(0.08, roll)), g.mul(0.35, chip))
    return dict(bc=bc, h=h, r=r, m=0.0, strength=1.0, ao=0.5)


def mat_detail_paint(g):
    """1 m tile orange-peel paint micro relief (normal only)."""
    h = g.add(g.mul(0.7, g.noise(45.0, 3, 0.45)), g.mul(0.3, g.noise(120.0, 2, 0.4, seed=2.0)))
    return dict(bc=(0.5, 0.5, 0.5), h=h, r=0.5, m=0.0, strength=0.6, ao=0.0, only_n=True)


def mat_grime(g):
    """Masks (linear): R vertical streaks (tile 4 m), G macro variation (tile 64 m), B blotches (tile 8 m)."""
    st = g.noise(1.0, 4, 0.55, su=12.0, sv=0.6)
    streak = g.clamp(g.mul(g.sub(st, 0.45), 3.0))
    macro = g.noise(2.0, 6, 0.6, seed=11.0)
    blot = g.clamp(g.mul(g.sub(g.noise(5.0, 5, 0.6, seed=6.0), 0.48), 4.0))
    return dict(mask=(streak, macro, blot))


MATS = {"HullPlate": mat_hull_plate, "DeckTeak": mat_deck_teak, "PaintedMetal": mat_painted_metal,
        "DetailPaint": mat_detail_paint, "Grime": mat_grime}


# --------------------------------------------------------------- bake helpers
def setup_scene(res):
    sc = bpy.context.scene
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 4
    sc.cycles.use_denoising = False
    sc.cycles.filter_width = 0.01
    sc.render.resolution_x = sc.render.resolution_y = res
    sc.render.resolution_percentage = 100
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    sc.render.image_settings.file_format = "OPEN_EXR"
    sc.render.image_settings.color_depth = "32"
    sc.render.image_settings.color_mode = "RGB"
    w = bpy.data.worlds.new("Black")
    nt = nodes_of(w)
    bg = next((n for n in nt.nodes if n.type == "BACKGROUND"), None)
    if bg:
        bg.inputs[1].default_value = 0.0
    sc.world = w
    me = bpy.data.meshes.new("TexPlane")
    me.from_pydata([(-0.5, -0.5, 0), (0.5, -0.5, 0), (0.5, 0.5, 0), (-0.5, 0.5, 0)], [], [(0, 1, 2, 3)])
    uvl = me.uv_layers.new(name="UVMap")
    for i, lp in enumerate(me.loops):
        co = me.vertices[lp.vertex_index].co
        uvl.data[i].uv = (co.x + 0.5, co.y + 0.5)
    plane = bpy.data.objects.new("TexPlane", me)
    sc.collection.objects.link(plane)
    cd = bpy.data.cameras.new("TexCam")
    cd.type = "ORTHO"
    cd.ortho_scale = 1.0
    cam = bpy.data.objects.new("TexCam", cd)
    cam.location = (0, 0, 2)
    sc.collection.objects.link(cam)
    sc.camera = cam
    return me


def render_channel(me, build, tmp):
    """build(g) -> (r, g, b) sockets/floats; renders them as emission to an EXR and returns HxWx3 float array."""
    mat = bpy.data.materials.new("Bake")
    nt = nodes_of(mat)
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    g = G(nt)
    rgb = build(g)
    comb = nt.nodes.new("ShaderNodeCombineColor")
    for i, s in enumerate(rgb):
        g._in(comb.inputs[i], s)
    em = nt.nodes.new("ShaderNodeEmission")
    nt.links.new(comb.outputs[0], em.inputs["Color"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(em.outputs[0], out.inputs[0])
    me.materials.clear()
    me.materials.append(mat)
    sc = bpy.context.scene
    sc.render.filepath = tmp
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(tmp)
    img.colorspace_settings.name = "Non-Color"
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    bpy.data.materials.remove(mat)
    return a.reshape(h, w, 4)[:, :, :3]


def to_srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - 0.055)


def save_png(arr, path):
    h, w, _ = arr.shape
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[:, :, :3] = np.clip(arr, 0, 1)
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def blur(x, r):
    acc = np.zeros_like(x)
    n = 0
    for dy in range(-r, r + 1, max(1, r // 3)):
        for dx in range(-r, r + 1, max(1, r // 3)):
            acc += np.roll(np.roll(x, dy, 0), dx, 1)
            n += 1
    return acc / n


def normal_from_height(hgt, strength):
    """DirectX normal map (Unreal). hgt rows run bottom-to-top as Blender stores them."""
    dx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * strength * hgt.shape[1] / 256.0
    dy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * strength * hgt.shape[0] / 256.0
    n = np.stack([-dx, -dy, np.ones_like(hgt)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    n[:, :, 1] *= -1.0      # OpenGL -> DirectX (green down)
    return n * 0.5 + 0.5


def bake_all():
    os.makedirs(OUT, exist_ok=True)
    me = setup_scene(RES)
    tmp = os.path.join(OUT, "_tmp.exr")
    done = []
    for name, fn in MATS.items():
        spec = {}

        def grab(key, idx=None):
            def b(g):
                d = fn(g)
                spec.update({k: v for k, v in d.items() if not hasattr(v, "is_linked") and not isinstance(v, tuple)})
                v = d[key]
                if isinstance(v, tuple):
                    return v
                return (v, v, v)
            return render_channel(me, b, tmp)

        if name == "Grime":
            save_png(grab("mask"), os.path.join(OUT, "T_Grime_M.png"))
            done.append("Grime_M")
            continue
        hgt = grab("h")[:, :, 0]
        n = normal_from_height(hgt, spec.get("strength", 1.0))
        save_png(n, os.path.join(OUT, "T_%s_N.png" % name))
        if spec.get("only_n"):
            done.append(name + "_N")
            continue
        bc = grab("bc")
        save_png(to_srgb(bc), os.path.join(OUT, "T_%s_BC.png" % name))
        rough = grab("r")[:, :, 0]
        metal = grab("m")[:, :, 0]
        cav = np.clip(blur(hgt, 12) - hgt, 0, 1)
        ao = np.clip(1.0 - spec.get("ao", 0.5) * 4.0 * cav, 0, 1)
        save_png(np.stack([ao, rough, metal], -1), os.path.join(OUT, "T_%s_ORM.png" % name))
        done.append(name)
    if os.path.exists(tmp):
        os.remove(tmp)
    return done


# --------------------------------------------------------------- preview (sphere + plane)
def preview():
    sc = bpy.context.scene
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 48
    sc.cycles.use_denoising = True
    sc.cycles.filter_width = 1.5
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1600, 520
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_depth = "8"
    w = bpy.data.worlds.new("Sky")
    nt = nodes_of(w)
    bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
    sky = nt.nodes.new("ShaderNodeTexSky")
    nt.links.new(sky.outputs[0], bg.inputs[0])
    bg.inputs[1].default_value = 0.6
    sc.world = w
    sd = bpy.data.lights.new("Sun", "SUN")
    sd.energy = 3.5
    sd.angle = math.radians(1.0)
    sun = bpy.data.objects.new("Sun", sd)
    sun.rotation_euler = (math.radians(55), 0, math.radians(-40))
    sc.collection.objects.link(sun)
    tiles = {"HullPlate": 1.0, "DeckTeak": 1.0, "PaintedMetal": 1.0}
    for i, (name, tile) in enumerate(tiles.items()):
        mat = bpy.data.materials.new("P_" + name)
        nt = nodes_of(mat)
        p = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        def tex(suffix, srgb):
            t = nt.nodes.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(os.path.join(OUT, "T_%s_%s.png" % (name, suffix)))
            t.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
            return t
        bc, nn, orm = tex("BC", True), tex("N", False), tex("ORM", False)
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(orm.outputs[0], sep.inputs[0])
        mul = nt.nodes.new("ShaderNodeMix")
        mul.data_type = "RGBA"
        mul.blend_type = "MULTIPLY"
        mul.inputs[0].default_value = 1.0
        nt.links.new(bc.outputs[0], mul.inputs[6])
        nt.links.new(sep.outputs[0], mul.inputs[7])
        nt.links.new(mul.outputs[2], p.inputs["Base Color"])
        nt.links.new(sep.outputs[1], p.inputs["Roughness"])
        nt.links.new(sep.outputs[2], p.inputs["Metallic"])
        sepn = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(nn.outputs[0], sepn.inputs[0])
        inv = nt.nodes.new("ShaderNodeMath")
        inv.operation = "SUBTRACT"
        inv.inputs[0].default_value = 1.0
        nt.links.new(sepn.outputs[1], inv.inputs[1])
        comb = nt.nodes.new("ShaderNodeCombineColor")
        nt.links.new(sepn.outputs[0], comb.inputs[0])
        nt.links.new(inv.outputs[0], comb.inputs[1])
        nt.links.new(sepn.outputs[2], comb.inputs[2])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(comb.outputs[0], nm.inputs["Color"])
        nt.links.new(nm.outputs[0], p.inputs["Normal"])
        x0 = (i - 1) * 3.4
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.8, location=(x0 - 0.7, 0, 0.8), segments=64, ring_count=32)
        s = bpy.context.object
        bpy.ops.object.shade_smooth()
        s.data.materials.append(mat)
        bpy.ops.mesh.primitive_plane_add(size=1.6, location=(x0 + 0.95, 0, 0.8), rotation=(math.radians(90), 0, 0))
        pl = bpy.context.object
        pl.data.materials.append(mat)
        for ob in (s, pl):
            for uvd in ob.data.uv_layers.active.data:
                uvd.uv = (uvd.uv[0] * tile, uvd.uv[1] * tile)
    bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, 0))
    cd = bpy.data.cameras.new("Cam")
    cd.lens = 35
    cam = bpy.data.objects.new("Cam", cd)
    cam.location = (0, -9.5, 1.6)
    cam.rotation_euler = (math.radians(88), 0, 0)
    sc.collection.objects.link(cam)
    sc.camera = cam
    sc.render.filepath = os.path.join(PREV, "pbr_ship_materials.png")
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["bake", "preview"]
    if "bake" in args:
        print("baked:", bake_all())
    if "preview" in args:
        preview()


main()
