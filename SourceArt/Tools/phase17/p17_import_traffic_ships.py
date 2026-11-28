"""Offline UE 5.8 commandlet script to import Phase 17 AI traffic ship FBX meshes.

Run with Unreal Editor closed:
  UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=SourceArt/Tools/phase17/p17_import_traffic_ships.py -unattended -nosplash -nop4
"""
from pathlib import Path

import unreal


DEST_PATH = "/Game/CruiseShip/Meshes/Traffic"
TRAFFIC_DIR = Path(__file__).resolve().parents[2] / "Traffic"
SHIP_NAMES = (
    "SM_AI_Container",
    "SM_AI_Tanker",
    "SM_AI_Cruise",
)


def make_import_task(fbx_path: Path, asset_name: str):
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
    opts.static_mesh_import_data.auto_generate_collision = False
    task.options = opts
    return task


def main():
    tasks = []
    for name in SHIP_NAMES:
        fbx_path = TRAFFIC_DIR / f"{name}.fbx"
        tasks.append(make_import_task(fbx_path, name))

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks(tasks)

    for name in SHIP_NAMES:
        asset_path = f"{DEST_PATH}/{name}"
        unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
        unreal.log(f"[p17_import_traffic_ships] Imported and saved {asset_path}")


if __name__ == "__main__":
    main()
