CT = "editor_toolset.toolsets.curve_table.CurveTableTools."
ST = "editor_toolset.toolsets.string_table.StringTableTools."
def run():
    out = {}
    out["ct"] = call(CT + "import_file", folder_path="/Game/CruiseShip/Data", asset_name="CT_EngineParts",
                     source_file="C:/UnrealProjects/MyProject/SourceArt/Data/EngineParts.csv", interp_mode="RCIM_Constant")["returnValue"]
    out["st"] = call(ST + "import_file", folder_path="/Game/CruiseShip/Data", asset_name="ST_EngineParts",
                     source_file="C:/UnrealProjects/MyProject/SourceArt/Data/EnginePartNames.csv")["returnValue"]
    ct = ref("/Game/CruiseShip/Data/CT_EngineParts.CT_EngineParts")
    out["rows"] = call(CT + "list_rows", curve_table=ct)["returnValue"]
    out["pr2"] = call(CT + "get_keys", curve_table=ct, row_name="PR2")["returnValue"]
    st = ref("/Game/CruiseShip/Data/ST_EngineParts.ST_EngineParts")
    out["me3"] = call(ST + "get_entry", string_table=st, key="ME3")["returnValue"]
    out["tid"] = call(ST + "get_table_id", string_table=st)["returnValue"]
    return out
