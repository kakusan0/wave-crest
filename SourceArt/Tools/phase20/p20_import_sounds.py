"""Phase 20: import the synthesised torpedo-tube sounds (p20_sub_sounds.py) as SoundWaves.

    UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_import_sounds.py -unattended -nosplash -nop4

SourceArt/Audio/Submarine/*.wav -> /Game/CruiseShip/Audio/Sub/ (re-imports over the old ones). The *Run, *Boost, *Cruise and *Loop sounds and every SW_Sonar_* (p20_sonar_sounds.py) loop.
"""
import glob
import os

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "Audio", "Submarine"))
DEST = "/Game/CruiseShip/Audio/Sub"

tasks = []
for f in sorted(glob.glob(os.path.join(ROOT, "*.wav"))):
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = DEST
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

fails = 0
for t in tasks:
    name = os.path.splitext(os.path.basename(t.filename))[0]
    w = unreal.load_asset(DEST + "/" + name)
    if not w:
        unreal.log_error("P20SND missing " + name)
        fails += 1
        continue
    w.set_editor_property("looping", name in ("SW_Sub_TorpedoRun", "SW_Sub_MissileBoost", "SW_Sub_MissileCruise", "SW_Sub_FireLoop", "SW_Sub_DecoyLoop") or name.startswith("SW_Sonar_"))
    unreal.EditorAssetLibrary.save_loaded_asset(w)
    unreal.log("P20SND %s %.2f s" % (name, w.get_editor_property("duration")))
unreal.log("P20SND done, %d failures" % fails)
