"""Phase 22a: a quick workbench preview of the exported F-35B parts (or the assault ship) -> SourceArt/Previews/.
usage: blender -b --factory-startup --python preview_jet.py -- [jet|ship]
"""
import bpy, os, sys, json, math
from mathutils import Vector

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
what = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "jet"
bpy.ops.wm.read_factory_settings(use_empty=True)
os.makedirs(os.path.join(ROOT, "Previews"), exist_ok=True)


def imp(path, loc=(0, 0, 0)):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path, axis_forward="-Z", axis_up="Y")
    for o in set(bpy.data.objects) - before:
        o.location = loc
        o.scale = (1, 1, 1)
    return list(set(bpy.data.objects) - before)


if what == "jet":
    piv = json.load(open(os.path.join(ROOT, "Jet", "F35B_parts.json")))
    for f in sorted(os.listdir(os.path.join(ROOT, "Jet"))):
        if not f.endswith(".fbx") or "TargetDrone" in f or "AIM120" in f or "GBU32" in f:
            continue
        key = f[len("SM_F35B_"):-4]
        p = piv.get(key, [0, 0, 0])
        loc = (p[0] / 100, -p[1] / 100, p[2] / 100)
        if key == "NozzleB":
            pa = piv["NozzleA"]
            loc = (pa[0] / 100 + piv["NozzleB_onA"][0] / 100, 0, 0)
        imp(os.path.join(ROOT, "Jet", f), loc)
    views = [("front34", (14, 11, 6)), ("rear34", (-14, -10, 5)), ("top", (0.01, 0, 30)), ("side", (0, 22, 0.5)), ("below", (3, 8, -14)), ("cockpit", (1.62, 0.0, 0.47))]
    tgt = Vector((0, 0, 0))
else:
    imp(os.path.join(ROOT, "Jet", "SM_AssaultShip.fbx"))
    views = [("ship34", (220, 200, 120)), ("shipside", (0, -330, 30)), ("shiptop", (0.1, 0, 420)), ("shipdeck", (-140, 10, 40))]
    tgt = Vector((0, 0, 15))

sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "STUDIO"
sc.display.shading.color_type = "MATERIAL"
sc.display.shading.show_cavity = True
sc.render.resolution_x, sc.render.resolution_y = 960, 540
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
for name, pos in views:
    cam.location = pos
    if name == "cockpit":
        cam.data.lens = 18
        d = Vector((1, 0, -0.35))
    else:
        cam.data.lens = 50
        d = tgt - Vector(pos)
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(ROOT, "Previews", "%s_%s.png" % (what, name))
    bpy.ops.render.render(write_still=True)
print("previews done")
