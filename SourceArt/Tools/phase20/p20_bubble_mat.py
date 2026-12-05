"""Phase 20: M_BubbleParticle = a copy of M_SprayParticle drawn after DOF, i.e. after the underwater fog post process
(M_PP_Underwater fogs by the opaque depth, which would paint over translucent bubbles in front). Commandlet.
"""
import unreal
EAL = unreal.EditorAssetLibrary
SRC, DST = "/Game/CruiseShip/FX/M_SprayParticle", "/Game/CruiseShip/FX/M_BubbleParticle"
if not EAL.does_asset_exist(DST):
    EAL.duplicate_asset(SRC, DST)
m = unreal.load_asset(DST)
m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)
unreal.MaterialEditingLibrary.recompile_material(m)
EAL.save_loaded_asset(m)
unreal.log_warning("P20BUBBLEMAT done")
