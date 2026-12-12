"""Phase 22: shared names for the F-35B / assault ship import scripts (p22_textures, p22_materials, p22_import_jet).

Each Blender material slot <slot> gets the instance MI_<slot>, with "Jet_" written "F35B_" (Jet_Skin -> MI_F35B_Skin,
Cockpit_PcdGlass -> MI_Cockpit_PcdGlass, Ship_Deck -> MI_Ship_Deck). The slots are listed in SourceArt/Tools/f35b_common.py
(SLOTS) and build_assault_ship.py.
"""
import os

DST = "/Game/CruiseShip/Meshes/Jet"
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")).replace("\\", "/") \
    if "__file__" in globals() else os.getcwd().replace("\\", "/")
SRC_MESH = ROOT + "/SourceArt/Jet/"
SRC_TEX = ROOT + "/SourceArt/Textures/Jet/"
# texture name -> kind (c colour, n normal, m mask)
TEXTURES = [("T_F35B_Skin_BC", "c"), ("T_F35B_Skin_N", "n"), ("T_F35B_Skin_ORM", "m"), ("T_Grain_N", "n"), ("T_Weave_N", "n"),
            ("T_Grain_M", "m"), ("T_NonSkid_N", "n"), ("T_ShipPlate_BC", "c"), ("T_ShipPlate_N", "n"), ("T_ShipPlate_ORM", "m"),
            ("T_Deck_BC", "c"), ("T_Deck_ORM", "m"), ("T_F35B_Skin_Mask", "m")]


def mi_name(slot):
    return "MI_" + (slot.replace("Jet_", "F35B_", 1) if slot.startswith("Jet_") else slot)


def fallback_mi(slot):
    """an existing instance for a slot whose own MI is not made yet"""
    if slot.startswith("Cockpit_"):
        return "MI_Cockpit_Plastic"
    if slot.startswith("Ship_"):
        return "MI_Ship_Hull"
    return "MI_F35B_Skin"
