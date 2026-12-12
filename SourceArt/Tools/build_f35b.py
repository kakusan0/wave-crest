"""Phase 22a: build the F-35B (see f35b_common.py for the frame, UV and material slots).

Run: D:\\software\\steamapps\\common\\Blender\\blender.exe -b --factory-startup --python SourceArt/Tools/build_f35b.py [-- --only body,stovl]
Units (each its own file, its own FBX and Content/CruiseShip/Jet/Data/F35B_parts_<unit>.json):
  body     f35b_body.py     fuselage, wings, tails, stabilisers
  stovl    f35b_stovl.py    lift fan / inlet / bay / roll post doors, the swivel nozzle, the gear
  cockpit  f35b_cockpit.py  canopy, tub, panoramic display, seat, stick, throttle
  stores   f35b_stores.py   gun pod, missiles, bombs, target drone
"""
import os, sys, importlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import f35b_common

UNITS = ["body", "stovl", "cockpit", "stores"]
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
only = UNITS
if "--only" in argv:
    only = [u.strip() for u in argv[argv.index("--only") + 1].split(",") if u.strip()]
for u in only:
    f35b_common.reset_scene()
    mod = importlib.import_module("f35b_" + u)
    mod.build()
    f35b_common.write_pivots(u)
