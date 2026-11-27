"""Fade the 180 m and 32 m FFT cascades out of the vertex displacement with camera distance (the far water mesh is
coarse; displacing it with short waves shows its flat triangles as facets)."""
import unreal
MEL = unreal.MaterialEditingLibrary
m = unreal.load_asset("/Game/CruiseShip/Materials/Water/M_WaterWhitecap")
nodes = {}
def walk(n):
    if not n or n.get_name() in nodes: return
    nodes[n.get_name()] = n
    for e in MEL.get_inputs_for_material_expression(m, n): walk(e)
walk(MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES))
samples = {}
for n in nodes.values():
    if isinstance(n, unreal.MaterialExpressionTextureSample):
        t = n.get_editor_property("texture")
        if t and t.get_name() in ("RT_OceanDisp1", "RT_OceanDisp2"):
            samples[t.get_name()] = n
log = ["samples %s" % list(samples)]
def node(cls, x, y, **p):
    e = MEL.create_material_expression(m, cls, x, y)
    for k, v in p.items(): e.set_editor_property(k, v)
    return e
wp = node(unreal.MaterialExpressionWorldPosition, -3200, 3400)
try:
    wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
except Exception:
    pass
cam = node(unreal.MaterialExpressionCameraPositionWS, -3200, 3550)
dist = node(unreal.MaterialExpressionDistance, -3000, 3450)
MEL.connect_material_expressions(wp, "", dist, "A"); MEL.connect_material_expressions(cam, "", dist, "B")
def fade(start, length, y):
    s = node(unreal.MaterialExpressionSubtract, -2850, y, const_b=start); MEL.connect_material_expressions(dist, "", s, "A")
    d = node(unreal.MaterialExpressionMultiply, -2700, y, const_b=1.0 / length); MEL.connect_material_expressions(s, "", d, "A")
    sat = node(unreal.MaterialExpressionSaturate, -2550, y); MEL.connect_material_expressions(d, "", sat, "")
    om = node(unreal.MaterialExpressionOneMinus, -2400, y); MEL.connect_material_expressions(sat, "", om, "")
    return om
fades = {"RT_OceanDisp1": fade(40000.0, 60000.0, 3400), "RT_OceanDisp2": fade(6000.0, 10000.0, 3550)}
for n in list(nodes.values()):
    if not isinstance(n, unreal.MaterialExpressionAdd):
        continue
    ins = MEL.get_inputs_for_material_expression(m, n)
    for pin, src in zip(("A", "B"), ins):
        if src is not None and src.get_name() in [s.get_name() for s in samples.values()]:
            tex = src.get_editor_property("texture").get_name()
            mul = node(unreal.MaterialExpressionMultiply, -2200, 3400)
            MEL.connect_material_expressions(src, "RGB", mul, "A")
            MEL.connect_material_expressions(fades[tex], "", mul, "B")
            MEL.connect_material_expressions(mul, "", n, pin)
            log.append("faded %s into %s.%s" % (tex, n.get_name(), pin))
MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_loaded_asset(m)
open("C:/UnrealProjects/MyProject/Saved/p21_fade.log", "w").write("\n".join(log))
