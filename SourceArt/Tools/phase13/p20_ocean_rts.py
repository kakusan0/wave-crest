"""FFT ocean render targets (/Game/CruiseShip/Ocean/RT_OceanDisp0..2, RT_OceanNorm0..2): 256x256 RGBA16F, UAV, wrap."""
import unreal
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
F = "/Game/CruiseShip/Ocean"
out = []
for kind in ("Disp", "Norm"):
    for c in range(3):
        n = "RT_Ocean%s%d" % (kind, c)
        p = F + "/" + n
        rt = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, F, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
        rt.set_editor_property("size_x", 256)
        rt.set_editor_property("size_y", 256)
        rt.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA16F)
        rt.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
        rt.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
        rt.set_editor_property("clear_color", unreal.LinearColor(0, 0, 0, 0))
        rt.set_editor_property("auto_generate_mips", kind == "Norm")
        EAL.save_loaded_asset(rt)
        out.append(n)
open("C:/UnrealProjects/MyProject/Saved/p20.log", "w").write("\n".join(out))
