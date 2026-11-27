"""Phase 8: bridge rain glass and windscreen wipers.

Run inside Blender (MCP execute or Text Editor). Builds two objects in the
"WeatherProps" collection and exports them to SourceArt/Weather/:
  SM_Bridge_RainGlass  - curved pane 4 cm inside the bridge front windows,
                         vertices in ship coordinates (place at 0,0,0 in BP_CruiseShip)
  SM_CruiseShip_Wiper  - wiper arm + blade, origin at the pivot, sweeps around local +X
"""
import bpy, bmesh, os, math

ROOT = bpy.path.abspath("//")
OUT = os.path.join(ROOT, "Weather")
COL = "WeatherProps"


def pane_x(y):
    # inner surface of the curved front wall (fit to Bridge_Shell vertices), 4 cm inside
    return 90.27 - 0.0089 * y * y - 0.04


def get_col():
    col = bpy.data.collections.get(COL)
    if col is None:
        col = bpy.data.collections.new(COL)
        bpy.context.scene.collection.children.link(col)
    return col


def get_mat(name, rgb):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        for n in m.node_tree.nodes:
            if n.type == 'BSDF_PRINCIPLED':
                n.inputs[0].default_value = (*rgb, 1)
    return m


def replace(name):
    old = bpy.data.objects.get(name)
    if old is not None:
        bpy.data.objects.remove(old, do_unlink=True)
    me = bpy.data.meshes.new(name)
    ob = bpy.data.objects.new(name, me)
    get_col().objects.link(ob)
    return ob, me


def build_glass():
    ob, me = replace("SM_Bridge_RainGlass")
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    ny, z0, z1 = 36, 41.97, 43.58
    ys = [-9.0 + 18.0 * i / ny for i in range(ny + 1)]
    bottom = [bm.verts.new((pane_x(y), y, z0)) for y in ys]
    top = [bm.verts.new((pane_x(y), y, z1)) for y in ys]
    for i in range(ny):
        # face normal points back toward the bridge (-X) so it is visible from inside
        f = bm.faces.new((bottom[i], top[i], top[i + 1], bottom[i + 1]))
        u0, u1 = ys[i] / 1.6, ys[i + 1] / 1.6
        for loop, (u, v) in zip(f.loops, [(u0, 0), (u0, 1), (u1, 1), (u1, 0)]):
            loop[uv].uv = (u, v)
    bm.normal_update()
    for f in bm.faces:
        if f.normal.x > 0:
            f.normal_flip()
    bm.to_mesh(me)
    bm.free()
    me.materials.append(get_mat("RainGlass", (0.8, 0.85, 0.9)))
    return ob


def box(bm, cx, cy, cz, sx, sy, sz):
    r = bmesh.ops.create_cube(bm, size=1.0)
    for v in r["verts"]:
        v.co.x = cx + v.co.x * sx
        v.co.y = cy + v.co.y * sy
        v.co.z = cz + v.co.z * sz


def build_wiper():
    ob, me = replace("SM_CruiseShip_Wiper")
    bm = bmesh.new()
    box(bm, 0.0, 0.0, 0.0, 0.06, 0.08, 0.08)          # pivot boss
    box(bm, -0.02, 0.0, 0.70, 0.025, 0.035, 1.40)      # arm, up along +Z
    box(bm, -0.05, 0.0, 0.78, 0.02, 0.05, 1.20)        # rubber blade on the glass side
    bm.to_mesh(me)
    bm.free()
    me.materials.append(get_mat("Metal", (0.2, 0.2, 0.22)))
    return ob


def export_all():
    os.makedirs(OUT, exist_ok=True)
    opts = dict(use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', global_scale=1.0,
                axis_forward='-Z', axis_up='Y', object_types={'MESH'}, use_mesh_modifiers=True, mesh_smooth_type='FACE',
                add_leaf_bones=False, bake_anim=False, path_mode='AUTO')
    done = []
    for ob in get_col().objects:
        bpy.ops.object.select_all(action='DESELECT')
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, ob.name + ".fbx"), **opts)
        done.append(ob.name)
    return done


def build():
    if bpy.context.object and bpy.context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    build_glass()
    build_wiper()
    return export_all()
