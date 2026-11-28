"""Procedural AI traffic ships (3 fictional, logo-free designs) for WAVE CREST Phase 17.

  blender -b --factory-startup --python SourceArt/Tools/build_traffic_ships.py

Outputs (bow toward +X, origin at waterline z=0 amidships, standard UE FBX axes):
  - SourceArt/Traffic/SM_AI_Container.fbx (~220 m container vessel)
  - SourceArt/Traffic/SM_AI_Tanker.fbx    (~180 m bulk/tanker vessel)
  - SourceArt/Traffic/SM_AI_Cruise.fbx    (~170 m mid-size passenger vessel)
"""
import math
import os
from pathlib import Path

import bmesh
import bpy
import mathutils
from mathutils import Matrix, Vector


OUT_DIR = Path(__file__).resolve().parents[1] / "Traffic"

PALETTE = {
    "HullDark": (0.07, 0.11, 0.16),
    "HullRed": (0.42, 0.08, 0.06),
    "HullWhite": (0.86, 0.87, 0.85),
    "DeckGrey": (0.24, 0.27, 0.28),
    "DeckGreen": (0.14, 0.26, 0.18),
    "SuperWhite": (0.90, 0.90, 0.88),
    "BridgeGlass": (0.06, 0.11, 0.16),
    "FunnelAccent": (0.78, 0.36, 0.08),
    "CargoBlue": (0.14, 0.30, 0.52),
    "CargoRust": (0.58, 0.20, 0.12),
    "CargoTeal": (0.12, 0.42, 0.40),
    "CargoOchre": (0.72, 0.54, 0.14),
    "PipeMetal": (0.45, 0.47, 0.49),
}


def clear_scene():
    """Delete all default/existing objects instead of hiding them."""
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh, do_unlink=True)


def get_material(name):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
    rgb = PALETTE.get(name, (0.6, 0.6, 0.6))
    mat.diffuse_color = (rgb[0], rgb[1], rgb[2], 1.0)
    mat.use_nodes = True
    if mat.node_tree and mat.node_tree.nodes:
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf is not None:
            bsdf.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
            bsdf.inputs["Roughness"].default_value = 0.2 if name == "BridgeGlass" else 0.55
    return mat


class ShipBuilder:
    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []

    def _mat_idx(self, mat_name):
        m = get_material(mat_name)
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag_verts(self, verts, mat_name, smooth=False):
        idx = self._mat_idx(mat_name)
        faces = set()
        for v in verts:
            for f in v.link_faces:
                faces.add(f)
        for f in faces:
            f.material_index = idx
            f.smooth = smooth

    def add_box(self, center, size, mat_name):
        sx, sy, sz = size
        cx, cy, cz = center
        mat = Matrix.Translation(Vector((cx, cy, cz))) @ Matrix.Diagonal((sx, sy, sz, 1.0))
        res = bmesh.ops.create_cube(self.bm, size=1.0, matrix=mat)
        self._tag_verts(res["verts"], mat_name, smooth=False)

    def add_cylinder(self, center, radius, height, mat_name, segments=14):
        cx, cy, cz = center
        mat = Matrix.Translation(Vector((cx, cy, cz)))
        res = bmesh.ops.create_cone(
            self.bm,
            cap_ends=True,
            segments=segments,
            radius1=radius,
            radius2=radius * 0.92,
            depth=height,
            matrix=mat,
        )
        self._tag_verts(res["verts"], mat_name, smooth=True)

    def add_hull(self, length, beam, draft, freeboard, hull_mat, boot_mat, deck_mat):
        """Build a symmetric ship hull along X (bow +X, stern -X) straddling waterline z=0."""
        half_l = length * 0.5
        half_b = beam * 0.5

        # Longitudinal stations: (x_frac, half_beam_frac) — tapered bow at +X, transom stern at -X
        stations = [
            (-1.00, 0.62),
            (-0.85, 0.88),
            (-0.60, 1.00),
            (0.45, 1.00),
            (0.72, 0.78),
            (0.88, 0.42),
            (0.96, 0.16),
            (1.00, 0.03),
        ]

        # Build lower underwater hull (draft to waterline) and upper freeboard hull (waterline to deck)
        def add_hull_band(z0, z1, scale0, scale1, mat_name):
            idx = self._mat_idx(mat_name)
            rings = []
            for z, sc in ((z0, scale0), (z1, scale1)):
                loop = []
                # Starboard (+Y) from stern to bow, then port (-Y) from bow to stern
                for xf, bf in stations:
                    loop.append(self.bm.verts.new((xf * half_l, bf * half_b * sc, z)))
                for xf, bf in reversed(stations):
                    loop.append(self.bm.verts.new((xf * half_l, -bf * half_b * sc, z)))
                rings.append(loop)
            n = len(rings[0])
            for k in range(n):
                kn = (k + 1) % n
                f = self.bm.faces.new((rings[0][k], rings[0][kn], rings[1][kn], rings[1][k]))
                f.material_index = idx
                f.smooth = True
            fb = self.bm.faces.new(list(reversed(rings[0])))
            fb.material_index = idx
            ft = self.bm.faces.new(rings[1])
            ft.material_index = self._mat_idx(deck_mat)

        add_hull_band(-draft, 0.0, 0.78, 1.00, boot_mat)
        add_hull_band(0.0, freeboard, 1.00, 1.02, hull_mat)

    def finalize_object(self):
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        mesh = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        for m in self.mats:
            mesh.materials.append(m)
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        return obj


def build_container_ship():
    """Fictional ~220 m container vessel (bow +X, waterline z=0)."""
    b = ShipBuilder("SM_AI_Container")
    b.add_hull(length=220.0, beam=32.0, draft=9.0, freeboard=12.0,
               hull_mat="HullDark", boot_mat="HullRed", deck_mat="DeckGrey")
    # Aft accommodation block & bridge wings
    b.add_box((-66.0, 0.0, 22.0), (20.0, 26.0, 20.0), "SuperWhite")
    b.add_box((-61.0, 0.0, 33.5), (12.0, 31.0, 4.5), "SuperWhite")
    b.add_box((-55.0, 0.0, 34.0), (1.2, 29.0, 2.2), "BridgeGlass")
    b.add_box((-74.0, 0.0, 34.0), (7.0, 6.0, 10.0), "FunnelAccent")
    # Forward breakwater & mast
    b.add_box((92.0, 0.0, 14.5), (4.0, 14.0, 5.0), "HullDark")
    b.add_cylinder((96.0, 0.0, 21.0), 0.7, 12.0, "SuperWhite", segments=10)
    # Stacked fictional container bays forward and aft of accommodation
    cargo_mats = ["CargoBlue", "CargoRust", "CargoTeal", "CargoOchre"]
    for i, x in enumerate([-92.0, -40.0, -22.0, -4.0, 14.0, 32.0, 50.0, 68.0]):
        tiers = 4 if (-40.0 <= x <= 50.0) else 3
        h = tiers * 2.7
        w = 24.0 if x < 60.0 else 18.0
        b.add_box((x, 0.0, 12.0 + h * 0.5), (14.5, w, h), cargo_mats[i % len(cargo_mats)])
    return b.finalize_object()


def build_tanker_ship():
    """Fictional ~180 m bulk/tanker vessel (bow +X, waterline z=0)."""
    b = ShipBuilder("SM_AI_Tanker")
    b.add_hull(length=180.0, beam=30.0, draft=10.0, freeboard=9.0,
               hull_mat="HullDark", boot_mat="HullRed", deck_mat="DeckGreen")
    # Aft superstructure, bridge, and funnel
    b.add_box((-68.0, 0.0, 17.0), (22.0, 22.0, 16.0), "SuperWhite")
    b.add_box((-63.0, 0.0, 26.5), (10.0, 27.0, 3.8), "SuperWhite")
    b.add_box((-58.0, 0.0, 27.0), (1.2, 25.0, 2.0), "BridgeGlass")
    b.add_box((-76.0, 0.0, 27.0), (7.5, 5.5, 9.0), "FunnelAccent")
    # Long deck manifold pipes & cargo hatches along centerline
    b.add_box((10.0, 0.0, 10.2), (112.0, 4.5, 2.0), "PipeMetal")
    for x in (-36.0, -14.0, 8.0, 30.0, 52.0):
        b.add_box((x, 0.0, 10.4), (14.0, 18.0, 2.2), "DeckGrey")
    # Forecastle & crane mast
    b.add_box((74.0, 0.0, 11.0), (16.0, 14.0, 4.0), "HullDark")
    b.add_cylinder((2.0, 0.0, 16.0), 1.0, 12.0, "PipeMetal", segments=10)
    return b.finalize_object()


def build_cruise_ship():
    """Fictional ~170 m mid-size passenger vessel (bow +X, waterline z=0)."""
    b = ShipBuilder("SM_AI_Cruise")
    b.add_hull(length=170.0, beam=26.0, draft=7.0, freeboard=9.5,
               hull_mat="HullWhite", boot_mat="HullRed", deck_mat="DeckGrey")
    # Terraced multi-deck passenger superstructure
    b.add_box((-8.0, 0.0, 14.5), (120.0, 23.5, 10.0), "SuperWhite")
    b.add_box((-10.0, 0.0, 22.5), (104.0, 21.5, 7.0), "SuperWhite")
    b.add_box((-14.0, 0.0, 28.0), (80.0, 18.0, 4.5), "SuperWhite")
    # Forward navigation bridge & panoramic windows
    b.add_box((46.0, 0.0, 24.0), (12.0, 25.0, 4.0), "SuperWhite")
    b.add_box((52.0, 0.0, 24.5), (1.2, 23.0, 2.0), "BridgeGlass")
    # Twin streamlined funnels
    b.add_box((-26.0, -3.2, 33.5), (11.0, 3.6, 8.0), "FunnelAccent")
    b.add_box((-26.0, 3.2, 33.5), (11.0, 3.6, 8.0), "FunnelAccent")
    # Promenade window bands (port & starboard)
    b.add_box((-8.0, 11.9, 15.0), (110.0, 0.4, 2.2), "BridgeGlass")
    b.add_box((-8.0, -11.9, 15.0), (110.0, 0.4, 2.2), "BridgeGlass")
    return b.finalize_object()


def export_fbx(obj, filepath):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=str(filepath),
        use_selection=True,
        axis_forward="-Z",
        axis_up="Y",
        apply_scale_options="FBX_SCALE_NONE",
        bake_anim=False,
    )


def main():
    clear_scene()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    builders = [
        ("SM_AI_Container", build_container_ship),
        ("SM_AI_Tanker", build_tanker_ship),
        ("SM_AI_Cruise", build_cruise_ship),
    ]
    for name, fn in builders:
        obj = fn()
        export_fbx(obj, OUT_DIR / f"{name}.fbx")
    print(f"[build_traffic_ships] Exported {len(builders)} traffic ship FBX files to {OUT_DIR}")


if __name__ == "__main__":
    main()
