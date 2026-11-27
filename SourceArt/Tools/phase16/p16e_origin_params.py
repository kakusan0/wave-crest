"""Phase 16e: let the open-sea world be re-centred without a visible jump.
M_WaterWhitecap: the FFT ocean's sampling position becomes (world xy in m) + "FFT Origin" (vector param, metres), so when the ship is
moved back by D (cm) the game adds D/100 to FFT Origin and the waves under it stay the same.
Run as a pythonscript commandlet with the editor closed. (The clouds get "CloudOriginKm" in phase13/p22_clouds.py.)
"""
import unreal
MEL = unreal.MaterialEditingLibrary
W = "/Game/CruiseShip/Materials/Water/M_WaterWhitecap"
m = unreal.load_asset(W)
log = []
if "FFT Origin" in [str(x) for x in MEL.get_vector_parameter_names(m)]:
    log.append("already has FFT Origin")
else:
    nodes = {}
    def walk(n):
        if not n or n.get_name() in nodes:
            return
        nodes[n.get_name()] = n
        for e in MEL.get_inputs_for_material_expression(m, n):
            walk(e)
    walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
    # the uv multiplies that feed the FFT render targets: Multiply(xym, 1/patch)
    uvs = {}
    for n in nodes.values():
        if isinstance(n, unreal.MaterialExpressionTextureSample):
            t = n.get_editor_property("texture")
            if t and t.get_name().startswith("RT_Ocean"):
                ins = MEL.get_inputs_for_material_expression(m, n)
                if ins and ins[0]:
                    uvs[ins[0].get_name()] = ins[0]
    xym = None
    for u in uvs.values():
        a = MEL.get_inputs_for_material_expression(m, u)[0]
        if xym is None:
            xym = a
        elif a.get_name() != xym.get_name():
            log.append("WARN different xym %s %s" % (a.get_name(), xym.get_name()))
    log.append("uv nodes %d, xym %s" % (len(uvs), xym.get_name() if xym else None))
    org = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -3500, 2300)
    org.set_editor_property("parameter_name", "FFT Origin")
    org.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
    org.set_editor_property("group", "Voyage")
    org2 = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -3350, 2300)
    for k, v in (("r", True), ("g", True), ("b", False), ("a", False)):
        org2.set_editor_property(k, v)
    MEL.connect_material_expressions(org, "", org2, "")
    add = MEL.create_material_expression(m, unreal.MaterialExpressionAdd, -3200, 2250)
    MEL.connect_material_expressions(xym, "", add, "A")
    MEL.connect_material_expressions(org2, "", add, "B")
    for u in uvs.values():
        if not MEL.connect_material_expressions(add, "", u, "A"):
            log.append("FAILED reconnect %s" % u.get_name())
    log.append("FFT Origin wired")
MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
open("C:/UnrealProjects/MyProject/Saved/p16e_origin.log", "w").write("\n".join(log))
