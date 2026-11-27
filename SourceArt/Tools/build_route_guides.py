"""Phase 10: sea guide meshes for the planned route.

SM_RouteMarker : floating waypoint marker (ring buoy + pole + flag), origin at the water line
SM_RouteLine   : 1 m long strip along +X (origin at its start), scaled in Unreal to the leg length
Exports to SourceArt/Weather/ (shared FBX folder for gameplay props).
"""
import bpy, bmesh, math, os

OUT = bpy.path.abspath("//Weather")
COL = "RouteGuides"


def col():
    c = bpy.data.collections.get(COL)
    if c is None:
        c = bpy.data.collections.new(COL)
        bpy.context.scene.collection.children.link(c)
    return c


def new(name, matname):
    o = bpy.data.objects.get(name)
    if o:
        bpy.data.objects.remove(o, do_unlink=True)
    me = bpy.data.meshes.new(name)
    ob = bpy.data.objects.new(name, me)
    col().objects.link(ob)
    m = bpy.data.materials.get(matname) or bpy.data.materials.new(matname)
    me.materials.append(m)
    return ob, me


def build():
    ob, me = new("SM_RouteMarker", "Route_Mark")
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=24, radius1=4.0, radius2=4.0, depth=1.2,
                          matrix=__import__("mathutils").Matrix.Translation((0, 0, 0.3)))
    bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=0.35, radius2=0.35, depth=14.0,
                          matrix=__import__("mathutils").Matrix.Translation((0, 0, 7.5)))
    r = bmesh.ops.create_cube(bm, size=1.0)
    for v in r["verts"]:
        v.co.x *= 0.15; v.co.y = v.co.y * 4.0 + 2.2; v.co.z = v.co.z * 2.6 + 12.8
    bm.to_mesh(me); bm.free()
    ob2, me2 = new("SM_RouteLine", "Route_Line")
    bm = bmesh.new()
    r = bmesh.ops.create_cube(bm, size=1.0)
    for v in r["verts"]:
        v.co.x += 0.5; v.co.z = v.co.z * 0.3 + 0.15
    bm.to_mesh(me2); bm.free()
    os.makedirs(OUT, exist_ok=True)
    done = []
    for o in (ob, ob2):
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, apply_unit_scale=True,
                                 apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', object_types={'MESH'},
                                 mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False)
        done.append(o.name)
    return done
