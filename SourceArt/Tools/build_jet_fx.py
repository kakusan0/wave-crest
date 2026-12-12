"""Phase 22 (unit 7, effects): simple meshes for the F-35B's heat haze.

  blender.exe -b --factory-startup --python SourceArt/Tools/build_jet_fx.py

Writes SourceArt/Jet/FX/SM_Jet_HazeCone.fbx (a sub-folder, so p22_import_jet.py, which imports SourceArt/Jet/*.fbx, does
not pick it up; phase22/p22_fx.py imports it to /Game/CruiseShip/FX/SM_Jet_HazeCone).

SM_Jet_HazeCone: an open tube that widens along +X (Unreal and Blender agree on X), 1 m long, radius 0.5 m at x = 0 and
1.0 m at x = 1. The game puts its x = 0 at the nozzle exit (or under the lift fan), points +X along the jet and scales it
(length, width). The material M_JetHeatHaze fades it along X (LocalPosition.x / 100 cm) and at the silhouette (normal vs
view), so the ends need no caps. Outward normals, one material slot "Jet_HeatHaze", no collision.
"""
import math
import os

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Jet", "FX")
SEG, RINGS = 24, 10
R0, R1, LEN = 0.5, 1.0, 1.0


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    for coll in (bpy.data.meshes, bpy.data.materials):
        for b in list(coll):
            coll.remove(b)


def haze_cone():
    verts, faces, uvs = [], [], []
    for j in range(RINGS + 1):
        t = j / RINGS
        x = LEN * t
        r = R0 + (R1 - R0) * t
        for i in range(SEG + 1):   # one extra column: the UV seam
            a = 2.0 * math.pi * i / SEG
            verts.append((x, r * math.cos(a), r * math.sin(a)))
    cols = SEG + 1
    for j in range(RINGS):
        for i in range(SEG):
            a, b = j * cols + i, j * cols + i + 1
            c, d = (j + 1) * cols + i + 1, (j + 1) * cols + i
            faces.append((a, d, c, b))   # winding: normals point away from the axis
    me = bpy.data.meshes.new("SM_Jet_HazeCone")
    me.from_pydata(verts, [], faces)
    me.update()
    uv = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            vi = me.loops[li].vertex_index
            j, i = divmod(vi, cols)
            uv.data[li].uv = (i / SEG, j / RINGS)
    # make sure the normals point outward (from_pydata keeps the winding; check one face)
    p = me.polygons[0]
    cx = p.center
    if p.normal.y * cx.y + p.normal.z * cx.z < 0:
        for poly in me.polygons:
            poly.flip()
        me.update()
    for poly in me.polygons:
        poly.use_smooth = True
    mat = bpy.data.materials.new("Jet_HeatHaze")
    me.materials.append(mat)
    ob = bpy.data.objects.new("SM_Jet_HazeCone", me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def export(ob, name):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = os.path.normpath(os.path.join(OUT, name + ".fbx"))
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, axis_forward="-Z", axis_up="Y",
                             apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE", add_leaf_bones=False)
    print("wrote", path)


clear()
export(haze_cone(), "SM_Jet_HazeCone")
