"""Offline UE 5.8 commandlet script to import Phase 18 harbour style FBX meshes.

Run with Unreal Editor closed:
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase18/p18_import_harbours.py -unattended -nosplash -nop4
"""
from pathlib import Path

import unreal


DEST_PATH = "/Game/CruiseShip/Meshes/Harbours"
HARBOURS_DIR = Path(__file__).resolve().parents[2] / "Harbours"
STYLES = ("Metropolis", "Tropical", "Nordic", "Mediterranean", "Industrial")
PARTS = ("Land", "Quay", "Terminal", "Props", "Breakwater")


def make_import_task(fbx_path: Path, asset_name: str, with_collision: bool):
    task = unreal.AssetImportTask()
    task.filename = str(fbx_path)
    task.destination_path = DEST_PATH
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = True

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_textures = False
    opts.import_materials = True
    opts.import_as_skeletal = False
    opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = with_collision
    task.options = opts
    return task


def main():
    tasks = []
    names = []
    for style in STYLES:
        for part in PARTS:
            name = f"SM_Harbour_{style}_{part}"
            fbx_path = HARBOURS_DIR / f"{name}.fbx"
            # Quay meshes need simple collision so UShipHarbourComponent::QuaySide() detects the quay wall
            tasks.append(make_import_task(fbx_path, name, with_collision=(part == "Quay")))
            names.append(name)

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks(tasks)

    for name in names:
        asset_path = f"{DEST_PATH}/{name}"
        unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
        unreal.log(f"[p18_import_harbours] Imported and saved {asset_path}")


if __name__ == "__main__":
    main()
