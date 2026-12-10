"""Phase 20 film look: torpedo bubbles that show under the sea.

M_BubbleParticle was a translucent copy of M_SprayParticle drawn after DOF. The underwater post process (M_PP_Underwater)
fogs every pixel by the OPAQUE depth behind it, so a translucent bubble 10 m away was fogged as if it were the far
water behind it, and vanished. Masked particles write depth: they are fogged at their own distance.
This switches M_BubbleParticle (same asset, so NS_SubBubbles keeps pointing at it) to Masked and feeds the old opacity
into the opacity mask (without the DepthFade, which a masked material cannot use). Commandlet:
  UnrealEditor-Cmd.exe WaveCrest.uproject -run=pythonscript -script=SourceArt/Tools/phase20/p20_bubble_masked.py -unattended -nosplash -nop4
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
m = unreal.load_asset("/Game/CruiseShip/FX/M_BubbleParticle")
src = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_OPACITY)
out = MEL.get_material_property_input_node_output_name(m, unreal.MaterialProperty.MP_OPACITY) if src else ""
if src is None:
    unreal.log_error("P20BUBBLEMASK no opacity input")
else:
    if isinstance(src, unreal.MaterialExpressionDepthFade):
        # DepthFade reads scene depth, which an opaque/masked material cannot: take what it fades instead
        ins = MEL.get_inputs_for_material_expression(m, src)
        src, out = ins[0], ""
    MEL.connect_material_property(src, out, unreal.MaterialProperty.MP_OPACITY_MASK)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.3)
    m.set_editor_property("used_with_niagara_sprites", True)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    unreal.log_warning("P20BUBBLEMASK done (output '%s')" % out)
