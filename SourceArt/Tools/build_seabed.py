"""Phase 10: seabed with shoals/channels from the same depth() as the sea chart (chartgen.py).

Run in Blender. Builds SM_Seabed (Blender: x = UE X north, y = -UE Y east, z = -depth) in the
"Seabed" collection and exports SourceArt/Port/SM_Seabed.fbx.
"""
import bpy, bmesh, os, sys, importlib

TOOLS = bpy.path.abspath("//Tools")
OUT = bpy.path.abspath("//Port/SM_Seabed.fbx")


def build():
    if TOOLS not in sys.path:
        sys.path.append(TOOLS)
    import chartgen
    importlib.reload(chartgen)
    col = bpy.data.collections.get("Seabed") or bpy.data.collections.new("Seabed")
    if col.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(col)
    old = bpy.data.objects.get("SM_Seabed")
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    me = bpy.data.meshes.new("SM_Seabed")
    ob = bpy.data.objects.new("SM_Seabed", me)
    col.objects.link(ob)
    bm = bmesh.new()
    step = 25.0
    nx = int((chartgen.X1 - chartgen.X0) / step) + 1
    ny = int((chartgen.Y1 - chartgen.Y0) / step) + 1
    vs = []
    for i in range(nx):
        x = chartgen.X0 + i * step
        row = []
        for j in range(ny):
            y = chartgen.Y0 + j * step
            d = chartgen.depth(x, y)
            row.append(bm.verts.new((x, -y, -max(d, -3.0))))
        vs.append(row)
    for i in range(nx - 1):
        for j in range(ny - 1):
            bm.faces.new((vs[i][j], vs[i][j + 1], vs[i + 1][j + 1], vs[i + 1][j]))
    bm.normal_update()
    for f in bm.faces:
        if f.normal.z < 0:
            f.normal_flip()
    bm.to_mesh(me)
    bm.free()
    mat = bpy.data.materials.get("Seabed") or bpy.data.materials.new("Seabed")
    me.materials.append(mat)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=OUT, use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
                             axis_forward='-Z', axis_up='Y', object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False,
                             bake_anim=False)
    return {"verts": nx * ny, "out": OUT}
