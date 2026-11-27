"""Phase 13: bake ship decal textures (white on transparent, tinted in the decal material).

Run headless:
  blender -b --factory-startup --python build_decals.py -- <out_dir>
Outputs (PNG RGBA):
  T_Decal_Name     2048x512   "WAVE CREST" + 波頭 (bow sides)
  T_Decal_Stern    2048x1024  name + fictional port of registry (transom)
  T_Decal_Draft    256x2048   metric draft ladder 0..11 m (numerals 10 cm, every 20 cm)
  T_Decal_Bulb     512x512    bulbous-bow mark (half ring open aft + bar; drawn for bow on the right)
  T_Decal_Numbers  2048x2048  5x5 atlas of lifeboat numbers 1..25
The ship and port names are fictional.
"""
import bpy, sys, os, math

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "."
os.makedirs(OUT, exist_ok=True)
LATIN = "C:/Windows/Fonts/bahnschrift.ttf"
JP = "C:/Windows/Fonts/YuGothB.ttc"
PORT = "AOSHIO"   # fictional port of registry

sc = bpy.context.scene
sc.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
sc.render.film_transparent = True
sc.render.image_settings.file_format = "PNG"
sc.render.image_settings.color_mode = "RGBA"
sc.view_settings.view_transform = "Standard"
sc.world = bpy.data.worlds.new("W") if not sc.world else sc.world

white = bpy.data.materials.new("White")
white.use_nodes = True
nt = white.node_tree
nt.nodes.clear()
em = nt.nodes.new("ShaderNodeEmission"); em.inputs["Strength"].default_value = 1.0
o = nt.nodes.new("ShaderNodeOutputMaterial")
nt.links.new(em.outputs[0], o.inputs[0])

fonts = {}


def font(path):
    if path not in fonts:
        fonts[path] = bpy.data.fonts.load(path)
    return fonts[path]


def clear():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)


def cam(w, h):
    """Ortho camera covering w x h metres centred on the origin, looking down -Z."""
    c = bpy.data.cameras.new("C"); c.type = "ORTHO"; c.ortho_scale = max(w, h)
    ob = bpy.data.objects.new("C", c); ob.location = (0, 0, 10)
    bpy.context.collection.objects.link(ob); sc.camera = ob
    return ob


def text(s, x, y, size, path=LATIN, align="CENTER", valign="CENTER"):
    cu = bpy.data.curves.new("T", "FONT"); cu.body = s; cu.font = font(path); cu.size = size
    cu.align_x = align; cu.align_y = valign
    ob = bpy.data.objects.new("T", cu); ob.location = (x, y, 0); ob.data.materials.append(white)
    bpy.context.collection.objects.link(ob)
    return ob


def rect(x0, y0, x1, y1):
    bpy.ops.mesh.primitive_plane_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, 0))
    ob = bpy.context.active_object; ob.scale = (x1 - x0, y1 - y0, 1); ob.data.materials.append(white)
    return ob


def render(name, px_w, px_h):
    sc.render.resolution_x, sc.render.resolution_y = px_w, px_h
    sc.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    print("wrote", sc.render.filepath)


# ---------------------------------------------------------------- bow name (8 x 2 units)
clear(); cam(8, 2)
text("WAVE CREST", -0.55, 0.0, 1.05)
text("波頭", 3.05, -0.02, 0.95, JP)
render("T_Decal_Name", 2048, 512)

# ---------------------------------------------------------------- stern (8 x 4)
clear(); cam(8, 4)
text("WAVE CREST", 0, 0.95, 1.25)
text("波頭", 0, -0.45, 0.95, JP)
text(PORT, 0, -1.45, 0.62)
render("T_Decal_Stern", 2048, 1024)

# ---------------------------------------------------------------- draft ladder: 1 unit = 1 m, 1.2 x 9.6 m (bottom = keel)
clear(); cam(1.2, 9.6)
H = 9.6
for i in range(0, 48):               # every 0.2 m
    z = i * 0.2 - H / 2 + 0.05       # bottom edge of the numeral sits on the mark height
    m, r = divmod(i, 5)
    if r == 0:
        text("%dM" % m if m else "0", -0.55, z, 0.13, align="LEFT", valign="BOTTOM")
    else:
        text("%d" % (r * 2), -0.55, z, 0.10, align="LEFT", valign="BOTTOM")
render("T_Decal_Draft", 256, 2048)

# ---------------------------------------------------------------- bulbous bow mark: half ring facing forward (+X = bow) with a bar aft, 1 x 1
clear(); cam(1, 1)
cu = bpy.data.curves.new("Arc", "CURVE"); cu.dimensions = "2D"
sp = cu.splines.new("POLY"); N = 32
sp.points.add(N)
for i in range(N + 1):
    a = -math.pi / 2 + math.pi * i / N
    sp.points[i].co = (0.05 + 0.3 * math.cos(a), 0.3 * math.sin(a), 0, 1)
cu.bevel_depth = 0.04; cu.fill_mode = "BOTH"
arc = bpy.data.objects.new("Arc", cu); arc.data.materials.append(white); bpy.context.collection.objects.link(arc)
rect(-0.38, -0.04, 0.35, 0.04)
render("T_Decal_Bulb", 512, 512)

# ---------------------------------------------------------------- lifeboat numbers atlas 5x5, cell 1x1
clear(); cam(5, 5)
for n in range(1, 26):
    cx, cy = (n - 1) % 5, (n - 1) // 5
    text(str(n), cx - 2.0, 2.0 - cy, 0.78, valign="CENTER")
render("T_Decal_Numbers", 2048, 2048)
