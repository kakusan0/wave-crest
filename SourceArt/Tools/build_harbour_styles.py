"""Blender 5.3 generator for Phase 18 fictional harbour scenery (5 styles x 5 parts = 25 FBX).

All designs are fictional (no real-world buildings, companies, or logos).
Deletes Blender's default objects before building.
Coordinate convention:
  - Input helper uses Unreal-local metres: origin (0,0,0) = quay face centre at waterline,
    +X = along quay, +Y = landward (away from the ship/berth), +Z = up.
  - Converted to Blender coordinates: (x, -y, z) m, exported with axis_forward='-Z', axis_up='Y',
    apply_scale_options='FBX_SCALE_NONE' -> Unreal (x, +y, z) * 100 cm.

Usage:
  blender.exe -b --factory-startup --python SourceArt/Tools/build_harbour_styles.py
"""
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


OUT_DIR = Path(__file__).resolve().parents[1] / "Harbours"
STYLES = ("Metropolis", "Tropical", "Nordic", "Mediterranean", "Industrial")
PARTS = ("Land", "Quay", "Terminal", "Props", "Breakwater")


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        bpy.data.materials.remove(mat)


def make_mat(name: str, rgba, roughness: float = 0.65, metallic: float = 0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is not None:
        bsdf.inputs["Base Color"].default_value = rgba
        bsdf.inputs["Roughness"].default_value = roughness
        bsdf.inputs["Metallic"].default_value = metallic
    return mat


def add_box_ue(bm, cx: float, cy_ue: float, cz: float, sx: float, sy: float, sz: float, mat_idx: int = 0):
    """Add an axis-aligned box in Unreal-local metres (+Y = landward)."""
    mat = Matrix.Translation(Vector((cx, -cy_ue, cz))) @ Matrix.Diagonal(Vector((sx, sy, sz, 1.0)))
    ret = bmesh.ops.create_cube(bm, size=1.0, matrix=mat)
    for v in ret["verts"]:
        for f in v.link_faces:
            f.material_index = mat_idx


def add_cyl_ue(bm, cx: float, cy_ue: float, cz: float, r_bot: float, r_top: float, h: float, segs: int = 12, mat_idx: int = 0):
    """Add a vertical cylinder/cone in Unreal-local metres (+Y = landward)."""
    mat = Matrix.Translation(Vector((cx, -cy_ue, cz)))
    ret = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segs,
        radius1=r_bot,
        radius2=r_top,
        depth=h,
        matrix=mat,
    )
    for v in ret["verts"]:
        for f in v.link_faces:
            f.material_index = mat_idx


def export_part(name: str, bm, mats):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for m in mats:
        mesh.materials.append(m)

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    fbx_path = OUT_DIR / f"{name}.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        axis_forward="-Z",
        axis_up="Y",
        apply_scale_options="FBX_SCALE_NONE",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=True,
    )
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(mesh)
    return fbx_path


def build_style(style: str):
    # Shared materials
    m_concrete = make_mat(f"H_{style}_Concrete", (0.58, 0.59, 0.60, 1.0), 0.78)
    m_asphalt = make_mat(f"H_{style}_Asphalt", (0.24, 0.25, 0.27, 1.0), 0.85)
    m_glass = make_mat(f"H_{style}_Glass", (0.12, 0.24, 0.34, 1.0), 0.15, 0.2)
    m_white = make_mat(f"H_{style}_White", (0.88, 0.87, 0.84, 1.0), 0.55)
    m_accent = make_mat(f"H_{style}_Accent", (0.76, 0.22, 0.16, 1.0), 0.45)

    # 1. Quay (common berth clearance: X in [-200, 200], Y_UE in [0, 30], Z in [-6, 4.2])
    bm_q = bmesh.new()
    add_box_ue(bm_q, 0.0, 15.0, -0.9, 420.0, 30.0, 10.2, 0)
    add_box_ue(bm_q, 0.0, 16.0, 4.35, 416.0, 26.0, 0.3, 1)
    # Bollards & fenders along the quay face (Y_UE = 0..2)
    for bx in range(-180, 181, 30):
        add_box_ue(bm_q, float(bx), 0.6, 2.0, 2.2, 1.2, 3.6, 1)
        add_cyl_ue(bm_q, float(bx), 2.5, 4.9, 0.55, 0.65, 1.1, 8, 2)
    export_part(f"SM_Harbour_{style}_Quay", bm_q, [m_concrete, m_asphalt, m_accent])

    # 2. Land / Terrain
    bm_l = bmesh.new()
    if style == "Metropolis":
        m_land = make_mat("H_Metro_Ground", (0.36, 0.38, 0.40, 1.0), 0.88)
        m_hill = make_mat("H_Metro_Park", (0.24, 0.40, 0.22, 1.0), 0.90)
        add_box_ue(bm_l, 0.0, 360.0, 2.0, 1500.0, 660.0, 12.0, 0)
        add_box_ue(bm_l, -420.0, 480.0, 18.0, 460.0, 320.0, 32.0, 1)
        export_part(f"SM_Harbour_{style}_Land", bm_l, [m_land, m_hill])
    elif style == "Tropical":
        m_sand = make_mat("H_Trop_Sand", (0.86, 0.78, 0.58, 1.0), 0.85)
        m_green = make_mat("H_Trop_Green", (0.16, 0.46, 0.18, 1.0), 0.85)
        add_box_ue(bm_l, 0.0, 260.0, 1.5, 1300.0, 460.0, 10.0, 0)
        add_cyl_ue(bm_l, -260.0, 460.0, 65.0, 320.0, 60.0, 130.0, 14, 1)
        add_cyl_ue(bm_l, 320.0, 520.0, 85.0, 360.0, 45.0, 170.0, 14, 1)
        export_part(f"SM_Harbour_{style}_Land", bm_l, [m_sand, m_green])
    elif style == "Nordic":
        m_rock = make_mat("H_Nordic_Rock", (0.28, 0.30, 0.33, 1.0), 0.88)
        m_snow = make_mat("H_Nordic_Snow", (0.90, 0.93, 0.96, 1.0), 0.60)
        add_box_ue(bm_l, 0.0, 320.0, 2.0, 1500.0, 580.0, 12.0, 0)
        # Steep fjord walls & snow-capped peaks
        for fx, fy, r, h in [(-420, 420, 260, 240), (0, 560, 340, 310), (460, 440, 280, 260)]:
            add_cyl_ue(bm_l, float(fx), float(fy), h * 0.45, float(r), r * 0.25, float(h), 10, 0)
            add_cyl_ue(bm_l, float(fx), float(fy), h * 0.82, r * 0.42, r * 0.08, h * 0.32, 10, 1)
        export_part(f"SM_Harbour_{style}_Land", bm_l, [m_rock, m_snow])
    elif style == "Mediterranean":
        m_ochre = make_mat("H_Med_Hill", (0.62, 0.54, 0.40, 1.0), 0.88)
        m_olive = make_mat("H_Med_Olive", (0.28, 0.38, 0.22, 1.0), 0.88)
        add_box_ue(bm_l, 0.0, 280.0, 2.0, 1400.0, 500.0, 12.0, 0)
        # Terraced coastal hills
        add_box_ue(bm_l, 0.0, 380.0, 22.0, 1100.0, 260.0, 36.0, 0)
        add_box_ue(bm_l, -80.0, 520.0, 52.0, 860.0, 240.0, 64.0, 1)
        export_part(f"SM_Harbour_{style}_Land", bm_l, [m_ochre, m_olive])
    else:  # Industrial
        m_yard = make_mat("H_Ind_Yard", (0.32, 0.33, 0.35, 1.0), 0.86)
        m_berm = make_mat("H_Ind_Berm", (0.40, 0.39, 0.36, 1.0), 0.90)
        add_box_ue(bm_l, 0.0, 340.0, 2.0, 1450.0, 620.0, 12.0, 0)
        add_box_ue(bm_l, 0.0, 620.0, 14.0, 1400.0, 120.0, 20.0, 1)
        export_part(f"SM_Harbour_{style}_Land", bm_l, [m_yard, m_berm])

    # 3. Terminal
    bm_t = bmesh.new()
    if style == "Metropolis":
        add_box_ue(bm_t, 0.0, 58.0, 14.0, 210.0, 34.0, 20.0, 0)
        add_box_ue(bm_t, 0.0, 40.5, 14.0, 196.0, 2.0, 14.0, 1)
        add_box_ue(bm_t, 0.0, 58.0, 25.5, 226.0, 42.0, 3.0, 2)
    elif style == "Tropical":
        for tx in (-70.0, 0.0, 70.0):
            add_box_ue(bm_t, tx, 50.0, 9.0, 54.0, 26.0, 10.0, 0)
            add_cyl_ue(bm_t, tx, 50.0, 17.0, 32.0, 2.0, 7.0, 4, 2)
    elif style == "Nordic":
        m_wood = make_mat("H_Nordic_Timber", (0.58, 0.16, 0.12, 1.0), 0.72)
        for tx in (-65.0, 0.0, 65.0):
            add_box_ue(bm_t, tx, 52.0, 11.0, 52.0, 28.0, 14.0, 2)
            add_cyl_ue(bm_t, tx, 52.0, 21.5, 28.0, 1.5, 8.0, 4, 1)
        export_part(f"SM_Harbour_{style}_Terminal", bm_t, [m_white, m_asphalt, m_wood])
        bm_t = None
    elif style == "Mediterranean":
        m_terra = make_mat("H_Med_Terra", (0.72, 0.34, 0.22, 1.0), 0.74)
        add_box_ue(bm_t, 0.0, 54.0, 11.0, 170.0, 30.0, 14.0, 0)
        add_box_ue(bm_t, 0.0, 54.0, 19.5, 178.0, 34.0, 3.0, 2)
        export_part(f"SM_Harbour_{style}_Terminal", bm_t, [m_white, m_glass, m_terra])
        bm_t = None
    else:  # Industrial
        m_steel = make_mat("H_Ind_Steel", (0.42, 0.46, 0.50, 1.0), 0.50, 0.45)
        add_box_ue(bm_t, -40.0, 58.0, 12.0, 150.0, 34.0, 16.0, 2)
        add_box_ue(bm_t, 95.0, 58.0, 10.0, 70.0, 28.0, 12.0, 0)
        export_part(f"SM_Harbour_{style}_Terminal", bm_t, [m_concrete, m_glass, m_steel])
        bm_t = None
    if bm_t is not None:
        export_part(f"SM_Harbour_{style}_Terminal", bm_t, [m_white, m_glass, m_accent])

    # 4. Props (Skyline / Palms / Village / Tanks / Cranes)
    bm_p = bmesh.new()
    if style == "Metropolis":
        m_tower = make_mat("H_Metro_Tower", (0.46, 0.52, 0.58, 1.0), 0.35, 0.35)
        # Fictional high-rise skyline behind the terminal
        towers = [
            (-360, 210, 48, 44, 130), (-250, 240, 54, 48, 185), (-130, 200, 46, 42, 155),
            (-20, 250, 58, 52, 220), (110, 220, 50, 44, 170), (230, 240, 56, 46, 195),
            (360, 210, 48, 42, 135), (-180, 330, 62, 54, 240), (160, 320, 58, 50, 210),
        ]
        for tx, ty, sx, sy, h in towers:
            add_box_ue(bm_p, float(tx), float(ty), h * 0.5 + 4.0, float(sx), float(sy), float(h), 0)
        # 4 gantry cranes along adjacent cargo quay
        for cx in (-340.0, -280.0, 280.0, 340.0):
            add_box_ue(bm_p, cx, 26.0, 26.0, 8.0, 22.0, 44.0, 2)
            add_box_ue(bm_p, cx, 14.0, 42.0, 6.0, 56.0, 4.0, 2)
        export_part(f"SM_Harbour_{style}_Props", bm_p, [m_tower, m_glass, m_accent])
    elif style == "Tropical":
        m_trunk = make_mat("H_Trop_Trunk", (0.42, 0.30, 0.18, 1.0), 0.85)
        m_frond = make_mat("H_Trop_Frond", (0.14, 0.50, 0.18, 1.0), 0.72)
        for px in range(-280, 281, 40):
            for py in (105.0, 165.0):
                h = 15.0 + ((abs(px) * 7) % 8)
                add_cyl_ue(bm_p, float(px), py, h * 0.5 + 4.0, 0.9, 0.45, h, 6, 0)
                add_cyl_ue(bm_p, float(px), py, h + 4.5, 7.5, 0.8, 4.0, 7, 1)
        export_part(f"SM_Harbour_{style}_Props", bm_p, [m_trunk, m_frond, m_white])
    elif style == "Nordic":
        m_pine = make_mat("H_Nordic_Pine", (0.10, 0.26, 0.16, 1.0), 0.86)
        m_ochre = make_mat("H_Nordic_Ochre", (0.76, 0.56, 0.22, 1.0), 0.70)
        for hx in range(-240, 241, 48):
            add_box_ue(bm_p, float(hx), 120.0, 10.0, 28.0, 18.0, 12.0, 1 if (hx // 48) % 2 == 0 else 2)
        for px in range(-420, 421, 55):
            add_cyl_ue(bm_p, float(px), 210.0, 16.0, 9.0, 0.5, 24.0, 7, 0)
        export_part(f"SM_Harbour_{style}_Props", bm_p, [m_pine, m_ochre, m_accent])
    elif style == "Mediterranean":
        m_terra = make_mat("H_Med_Roof", (0.74, 0.34, 0.20, 1.0), 0.75)
        for row, (ry, rz) in enumerate([(125.0, 10.0), (220.0, 24.0), (310.0, 42.0)]):
            for hx in range(-320, 321, 52):
                add_box_ue(bm_p, float(hx + row * 16), ry, rz, 34.0, 22.0, 14.0, 0)
                add_box_ue(bm_p, float(hx + row * 16), ry, rz + 8.2, 36.0, 24.0, 2.4, 1)
        export_part(f"SM_Harbour_{style}_Props", bm_p, [m_white, m_terra, m_concrete])
    else:  # Industrial
        m_tank = make_mat("H_Ind_Tank", (0.76, 0.78, 0.80, 1.0), 0.42, 0.35)
        m_crane = make_mat("H_Ind_Crane", (0.82, 0.54, 0.12, 1.0), 0.45, 0.30)
        for tx in (-260.0, -180.0, -100.0, 140.0, 220.0):
            add_cyl_ue(bm_p, tx, 150.0, 18.0, 24.0, 24.0, 28.0, 14, 0)
        for cx in (-310.0, -230.0, 240.0, 320.0):
            add_box_ue(bm_p, cx, 28.0, 28.0, 9.0, 22.0, 48.0, 1)
            add_box_ue(bm_p, cx, 14.0, 46.0, 6.0, 58.0, 4.0, 1)
        export_part(f"SM_Harbour_{style}_Props", bm_p, [m_tank, m_crane, m_concrete])

    # 5. Breakwater + Lighthouse (offset to +X end of the berth, clear of the ship channel)
    bm_b = bmesh.new()
    add_box_ue(bm_b, 320.0, -260.0, 2.0, 220.0, 22.0, 14.0, 0)
    add_cyl_ue(bm_b, 425.0, -260.0, 18.0, 6.0, 3.8, 24.0, 12, 1)
    add_cyl_ue(bm_b, 425.0, -260.0, 31.5, 4.5, 4.5, 3.5, 12, 2)
    export_part(f"SM_Harbour_{style}_Breakwater", bm_b, [m_concrete, m_white, m_accent])


def main():
    clear_scene()
    exported = []
    for style in STYLES:
        build_style(style)
        for part in PARTS:
            exported.append(OUT_DIR / f"SM_Harbour_{style}_{part}.fbx")
    print(f"[build_harbour_styles] Exported {len(exported)} harbour FBX files to {OUT_DIR}")


if __name__ == "__main__":
    main()
