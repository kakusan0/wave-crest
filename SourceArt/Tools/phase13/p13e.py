TX = "editor_toolset.toolsets.texture.TextureTools."
MI = "editor_toolset.toolsets.material_instance.MaterialInstanceTools."
AS = "editor_toolset.toolsets.asset.AssetTools."
OB = "editor_toolset.toolsets.object.ObjectTools."
F = "/Game/CruiseShip/Materials"
TF = F + "/Textures"
SRC = "C:/UnrealProjects/MyProject/SourceArt/Textures/Ship/"
OLD, NEW = "HullPlate", "HullPlateB"


def run():
    out = {}
    for s, kind in (("BC", None), ("N", "TC_Normalmap"), ("ORM", "TC_Masks")):
        n = "T_%s_%s" % (NEW, s)
        if not call(AS + "exists", path=TF + "/" + n)["returnValue"]:
            call(TX + "import_file", folder_path=TF, asset_name=n, source_file=SRC + "T_%s_%s.png" % (OLD, s))
        if kind:
            call(OB + "set_properties", instance=ref(TF + "/%s.%s" % (n, n)), values=json.dumps({"SRGB": False, "CompressionSettings": kind}))
    for mi in ("MI_Ship_HullWhite", "MI_Ship_HullRed"):
        inst = ref(F + "/%s.%s" % (mi, mi))
        for s, p in (("BC", "BaseColorTex"), ("N", "NormalTex"), ("ORM", "ORMTex")):
            n = "T_%s_%s" % (NEW, s)
            call(MI + "set_texture_parameter", instance=inst, name=p, value=ref(TF + "/%s.%s" % (n, n)))
    # the material defaults still point at the old set: repoint them before deleting
    m = ref(F + "/M_ShipPBR.M_ShipPBR")
    for e in call("editor_toolset.toolsets.material.MaterialTools.get_expressions", material_or_function=m)["returnValue"]:
        if "TextureSample" not in e["refPath"]:
            continue
        try:
            t = json.loads(call(OB + "get_properties", instance=e, properties=["Texture"])["returnValue"]).get("Texture")
        except Exception:
            continue
        if t and isinstance(t, dict) and ("T_%s_" % OLD) in t.get("refPath", ""):
            nn = t["refPath"].split(".")[-1].replace(OLD, NEW)
            call(OB + "set_properties", instance=e, values=json.dumps({"Texture": TF + "/%s.%s" % (nn, nn)}))
    call("editor_toolset.toolsets.material.MaterialTools.recompile", material_or_function=m)
    call(AS + "save_assets", asset_paths=[F + "/M_ShipPBR", F + "/MI_Ship_HullWhite", F + "/MI_Ship_HullRed"] + [TF + "/T_%s_%s" % (NEW, s) for s in ("BC", "N", "ORM")])
    refs = {}
    for s in ("BC", "N", "ORM"):
        p = TF + "/T_%s_%s" % (OLD, s)
        refs[s] = call(AS + "get_referencers", asset_path=p)["returnValue"]
        if not refs[s]:
            call(AS + "delete", path=p)
    out["old_refs"] = refs
    return out
