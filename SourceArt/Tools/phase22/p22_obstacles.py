"""Blender -b --factory-startup --python p22_obstacles.py. Local UE metres."""
import bpy
import bmesh
import json
from mathutils import Vector
from pathlib import Path

root = Path(__file__).resolve().parents[3]
art = root / "SourceArt"
files = [art / "Jet/SM_AssaultShip.fbx"]
for folder in ("Port", "Harbours"):
    for part in ("Land", "Quay", "Breakwater", "Terminal", "Lighthouse"):
        files.extend(sorted((art / folder).glob(f"*_{part}.fbx")))

data = {}
for path in files:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path))
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active = bpy.context.selected_objects[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    hulls = []
    for obj in bpy.context.scene.objects:
        pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
        for v in pts:
            v.y = -v.y  # Blender to UE
        # The original port has two single-quad beaches. Close them downwards
        # so their supporting planes cannot extend across the harbour.
        if path.stem == "SM_Land" and len(pts) == 4:
            pts += [v + Vector((0, 0, -12)) for v in pts]
        if path.stem == "SM_AssaultShip" and (max(v.z for v in pts) < 21 or min(v.x for v in pts) < -1 or max(v.x for v in pts) > 41):
            continue

        bm = bmesh.new()
        verts = [bm.verts.new(p) for p in pts]
        faces = bmesh.ops.convex_hull(bm, input=verts)["geom"]
        bm.normal_update()
        planes = set()
        for f in faces:
            if not isinstance(f, bmesh.types.BMFace):
                continue
            n = f.normal
            d = max(n.dot(v) for v in pts)
            planes.add(tuple(round(x, 6) for x in (*n, d)))
        bm.free()
        if len(planes) >= 4:
            hulls.append(sorted(planes))
    print("HULLS", path.stem, len(hulls))
    assert hulls
    data[path.stem] = sorted(hulls)
(root / "Content/CruiseShip/Jet/Data/Obstacles.json").write_text(
    json.dumps(data, separators=(",", ":")) + "\n", encoding="utf-8")
