#!/usr/bin/env python3
"""Tier 1: Feature Coverage tests for Phase 17 (F1..F10, >= 5 tests per feature)."""

from __future__ import annotations

import ast
import py_compile
import re
from pathlib import Path
from typing import Dict, List, Tuple

from test_common import (
    CONFIG_DIR,
    CPP_TESTS_DIR,
    PROMPTS_DIR,
    REPO_ROOT,
    SOURCE_DIR,
    TOOLS_DIR,
    TestCaseResult,
    compile_and_run_cpp,
    file_has_patterns,
    list_myproject_cpp_files,
    load_world_graph,
    parse_cpp_case_output,
    read_text_safe,
    run_blender_script_mock,
    run_ue_import_script_mock,
    validate_cpp_encoding,
)


def _run_cpp_suite_once(cpp_name: str) -> Tuple[bool, Dict[str, Tuple[bool, str]], str]:
    ok, stdout, stderr, _rc = compile_and_run_cpp(CPP_TESTS_DIR / cpp_name)
    parsed = parse_cpp_case_output(stdout)
    err = stderr.strip() if not ok and not parsed else ""
    return ok, parsed, err


def _from_cpp_case(
    test_id: str,
    feature: str,
    parsed: Dict[str, Tuple[bool, str]],
    case_key: str,
    compile_err: str,
) -> TestCaseResult:
    if case_key in parsed:
        passed, detail = parsed[case_key]
        return TestCaseResult(test_id, 1, feature, passed, detail)
    detail = compile_err or f"C++ case '{case_key}' did not produce output"
    return TestCaseResult(test_id, 1, feature, False, detail)


def run_tier1() -> List[TestCaseResult]:
    results: List[TestCaseResult] = []

    # Pre-run C++ T1 binaries once each for speed and clean mapping
    _vm_ok, vm_cases, vm_err = _run_cpp_suite_once("test_voyage_math_t1.cpp")
    _tm_ok, tm_cases, tm_err = _run_cpp_suite_once("test_traffic_math_t1.cpp")

    # =========================================================================
    # F1: Git ブランチ & Phase 17 設計書 (5 tests)
    # =========================================================================
    p17_doc = PROMPTS_DIR / "Phase17_VoyagePolish.md"
    doc_exists, doc_text = read_text_safe(p17_doc)

    results.append(TestCaseResult(
        "T1_F1_01_design_doc_exists", 1, "F1",
        doc_exists and len(doc_text.strip()) > 200,
        f"{p17_doc.name} ({len(doc_text)} chars)" if doc_exists else "Prompts/Phase17_VoyagePolish.md missing",
    ))

    has_jp = bool(re.search(r"[\u3040-\u30ff\u4e00-\u9fff]", doc_text))
    has_headings = len(re.findall(r"^##\s+", doc_text, flags=re.MULTILINE)) >= 3
    results.append(TestCaseResult(
        "T1_F1_02_design_doc_japanese", 1, "F1",
        doc_exists and has_jp and has_headings,
        "Japanese prose and >=3 level-2 headings present" if (doc_exists and has_jp and has_headings)
        else "missing design doc, Japanese prose, or >=3 '## ' sections",
    ))

    five_decision_checks = [
        ("multi-port/7", r"(7\s*港|寄港)"),
        ("subtotal/eval", r"(小計|評価)"),
        ("fuel/cubic", r"(3\s*乗|三乗|8,?000|9,?000|10,?000)"),
        ("skip/3d", r"(早送り|Skip|スキップ)"),
        ("ai-traffic/300", r"(300\s*隻|レーダー|PPI)"),
    ]
    missing_dec = [name for name, pat in five_decision_checks if not re.search(pat, doc_text)]
    results.append(TestCaseResult(
        "T1_F1_03_design_doc_five_decisions", 1, "F1",
        doc_exists and not missing_dec,
        "all 5 user decisions documented" if (doc_exists and not missing_dec)
        else f"missing decision coverage: {missing_dec}",
    ))

    has_p16_ref = bool(re.search(r"(Phase\s*16|フェーズ\s*16)", doc_text, flags=re.IGNORECASE))
    has_ship_dims = all(k in doc_text for k in ("220", "180", "170"))
    results.append(TestCaseResult(
        "T1_F1_04_design_doc_phase16_and_ships", 1, "F1",
        doc_exists and has_p16_ref and has_ship_dims,
        "Phase 16 continuity and 220m/180m/170m AI ship specs documented"
        if (doc_exists and has_p16_ref and has_ship_dims)
        else "missing Phase 16 reference or 220/180/170m ship specs",
    ))

    has_unverified = ("未確認" in doc_text) and bool(re.search(r"(Windows|UE\s*5\.8|Blender)", doc_text))
    results.append(TestCaseResult(
        "T1_F1_05_design_doc_unverified_section", 1, "F1",
        doc_exists and has_unverified,
        "explicitly separates unverified Windows/UE/Blender items"
        if (doc_exists and has_unverified)
        else "missing explicit '未確認' section for Windows/UE/Blender items",
    ))

    # =========================================================================
    # F2: 寄港地マルチレグ航路（最大 7 港） (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T1_F2_01_voyage_math_constants", "F2", vm_cases, "constants", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["ItineraryPorts", "Legs", "CurrentLeg", "SetItinerary", "PlanItinerary",
         "TotalItineraryKm", "ItineraryRemainingKm"],
    )
    results.append(TestCaseResult("T1_F2_02_subsystem_itinerary_api", 1, "F2", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["UVoyageSaveGame", "ItineraryPorts", "CurrentLeg", "SavedFuelPct"],
    )
    results.append(TestCaseResult("T1_F2_03_savegame_itinerary_fields", 1, "F2", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageWeatherSubsystem.cpp",
        [r"(CurrentLeg|LegIndex|Legs)"],
        regex=True,
    )
    results.append(TestCaseResult("T1_F2_04_weather_leg_aware_key", 1, "F2", ok, detail))

    wm_h_ok, wm_h_txt = read_text_safe(SOURCE_DIR / "WorldMapWidget.h")
    wm_c_ok, wm_c_txt = read_text_safe(SOURCE_DIR / "WorldMapWidget.cpp")
    wm_both = wm_h_txt + "\n" + wm_c_txt
    wm_multi = wm_h_ok and wm_c_ok and any(
        tok in wm_both for tok in ("SetItinerary", "PlanItinerary", "ItineraryPorts", "SelPorts")
    )
    results.append(TestCaseResult(
        "T1_F2_05_worldmap_multi_port_selection", 1, "F2",
        wm_multi,
        "WorldMapWidget supports multi-port itinerary selection" if wm_multi
        else "WorldMapWidget missing multi-port itinerary API usage",
    ))

    # =========================================================================
    # F3: 寄港地入港・着岸・再出港フロー (5 tests)
    # =========================================================================
    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["HasNextLeg", "AdvanceToNextLeg"],
    )
    results.append(TestCaseResult("T1_F3_01_subsystem_leg_transition_api", 1, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.cpp",
        ["AdvanceToNextLeg", "CurrentLeg", "EVoyageState::Planned"],
    )
    results.append(TestCaseResult("T1_F3_02_subsystem_advance_leg_impl", 1, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipHarbourComponent.h",
        ["ResetForNextLeg"],
    )
    results.append(TestCaseResult("T1_F3_03_harbour_reset_decl", 1, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipHarbourComponent.cpp",
        ["ResetForNextLeg", "bArrivalDone", "bDepartureDone", "DockedTimer", "LastMission"],
    )
    results.append(TestCaseResult("T1_F3_04_harbour_reset_impl", 1, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["HasNextLeg", "AdvanceToNextLeg", "ResetForNextLeg"],
    )
    results.append(TestCaseResult("T1_F3_05_ship_voyage_multileg_flow", 1, "F3", ok, detail))

    # =========================================================================
    # F4: 航海の評価と寄港地ごとの小計報酬 (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T1_F4_01_cpp_eval_distance", "F4", vm_cases, "eval_distance", vm_err))
    results.append(_from_cpp_case("T1_F4_02_cpp_eval_eta", "F4", vm_cases, "eval_eta", vm_err))
    results.append(_from_cpp_case("T1_F4_03_cpp_eval_weather_comfort", "F4", vm_cases, "eval_weather_comfort", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["PlannedLegHours", "LegMaxWindKn", "LegMaxWaveM", "bLegHadStorm",
         "bLegHadFog", "LegComfortSum", "LegComfortWeight"],
    )
    results.append(TestCaseResult("T1_F4_04_subsystem_leg_telemetry_fields", 1, "F4", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "RoutePlanner.cpp",
        ["FinishVoyage", "UShipVoyageComponent", "VoyageRewardMul"],
    )
    results.append(TestCaseResult("T1_F4_05_route_planner_finish_voyage_hook", 1, "F4", ok, detail))

    # =========================================================================
    # F5: 外洋の燃料消費・自動補給・非常低速 (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T1_F5_01_cpp_fuel_cubic_law", "F5", vm_cases, "fuel_cubic_law", vm_err))
    results.append(_from_cpp_case("T1_F5_02_cpp_estimate_leg_fuel", "F5", vm_cases, "estimate_leg_fuel", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["ComputeOpenSeaFuelBurnPct", "FuelUsePerMin"],
    )
    results.append(TestCaseResult("T1_F5_03_ship_voyage_open_sea_fuel_burn", 1, "F5", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["SavedFuelPct", r"100(\.0?f)?"],
        regex=True,
    )
    results.append(TestCaseResult("T1_F5_04_ship_voyage_auto_refuel_and_save", 1, "F5", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "WorldMapWidget.cpp",
        ["EstimateLegFuelPct"],
    )
    results.append(TestCaseResult("T1_F5_05_worldmap_fuel_estimate_display", 1, "F5", ok, detail))

    # =========================================================================
    # F6: 早送り中（×10 以上）の 3D 船自動追従 (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T1_F6_01_cpp_skip_yaw_and_angle", "F6", vm_cases, "skip_yaw_and_angle", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["ComputeSkipYawDeg", "HeadingDeg"],
    )
    results.append(TestCaseResult("T1_F6_02_ship_voyage_skip_heading_control", 1, "F6", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        [
            r"ComputeSkipYawDeg",
            r"SkipThreshold",
            r"(CruiseKn|SkipSpeed|SkipCruise|SetShipNum\s*\(\s*TEXT\s*\(\s*\"(CurrentSpeed|SpeedKnots)\"\s*\)\s*,\s*(?!0\.?0?f?\s*\))|SetShipNum\s*\(\s*TEXT\s*\(\s*\"OrderL\"\s*\)\s*,\s*(?!2\.?0?f?\s*\)))",
        ],
        regex=True,
    )
    results.append(TestCaseResult("T1_F6_03_ship_voyage_skip_constant_speed", 1, "F6", ok, detail))

    ap_ok, ap_txt = read_text_safe(SOURCE_DIR / "ShipAutopilotComponent.cpp")
    sv_ok, sv_txt = read_text_safe(SOURCE_DIR / "ShipVoyageComponent.cpp")
    ap_guards_skip = ap_ok and bool(
        re.search(r"UVoyageSubsystem", ap_txt)
        and re.search(r"(SkipThreshold|GetWarp|IsSkipping|bSkip|EVoyageStage::OpenSea)", ap_txt)
    )
    # Strip ResetShipForDeparture() body so pre-existing Phase 16 departure reset cannot false-pass
    sv_without_reset = sv_txt
    if sv_ok:
        m_reset = re.search(r"ResetShipForDeparture\s*\([^)]*\)\s*\{", sv_txt)
        if m_reset:
            depth = 0
            end_idx = m_reset.end()
            for idx in range(m_reset.end() - 1, len(sv_txt)):
                if sv_txt[idx] == "{":
                    depth += 1
                elif sv_txt[idx] == "}":
                    depth -= 1
                    if depth == 0:
                        end_idx = idx + 1
                        break
            sv_without_reset = sv_txt[:m_reset.start()] + sv_txt[end_idx:]
    sv_guards_skip = sv_ok and ("ComputeSkipYawDeg" in sv_txt) and bool(
        re.search(r"(UShipAutopilotComponent|AllOff|ReleaseRudder|bHeadingHold|bRouteFollow)", sv_without_reset)
    )
    has_ap_guard = ap_guards_skip or sv_guards_skip
    results.append(TestCaseResult(
        "T1_F6_04_autopilot_skip_interference_guard", 1, "F6",
        has_ap_guard,
        "autopilot/skip-mode interference guard found" if has_ap_guard
        else "neither ShipAutopilotComponent.cpp nor ShipVoyageComponent.cpp (outside ResetShipForDeparture) guards skip-mode autopilot interference",
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["SkipThreshold", "HeadingDeg", "AdvanceAlongRoute"],
    )
    results.append(TestCaseResult("T1_F6_05_subsystem_skip_threshold_contract", 1, "F6", ok, detail))

    # =========================================================================
    # F7: 外洋の AI 船（300 隻）＆ 3D 表示（最大 10〜12 隻） (5 tests)
    # =========================================================================
    c1_ok = tm_cases.get("contract_constants_enum", (False, ""))[0]
    c2_ok = tm_cases.get("struct_fields_contract", (False, ""))[0]
    results.append(TestCaseResult(
        "T1_F7_01_cpp_traffic_constants_and_structs", 1, "F7",
        c1_ok and c2_ok,
        f"{tm_cases.get('contract_constants_enum', (False, tm_err))[1]}; "
        f"{tm_cases.get('struct_fields_contract', (False, tm_err))[1]}",
    ))

    p_ok = tm_cases.get("tangent_projection", (False, ""))[0]
    cpa_ok = tm_cases.get("cpa_tcpa_head_on", (False, ""))[0]
    fl_ok = tm_cases.get("global_fleet_300_cap_12", (False, ""))[0]
    results.append(TestCaseResult(
        "T1_F7_02_cpp_traffic_projection_cpa_fleet", 1, "F7",
        p_ok and cpa_ok and fl_ok,
        "tangent projection, CPA/TCPA, and 300-ship/12-cap verified"
        if (p_ok and cpa_ok and fl_ok)
        else (tm_err or "one or more traffic math C++ cases failed"),
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["GetSeaNodeCount", "GetSeaEdgeCount", "GetSeaEdgeEndpoints",
         "GetSeaEdgePolyline", "GetPortCount"],
    )
    results.append(TestCaseResult("T1_F7_03_subsystem_sea_lane_graph_api", 1, "F7", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageTrafficSubsystem.h",
        ["UVoyageTrafficSubsystem", "GetNearbyShips"],
    )
    results.append(TestCaseResult("T1_F7_04_traffic_subsystem_contract", 1, "F7", ok, detail))

    ai_ok, ai_det = file_has_patterns(SOURCE_DIR / "AIShipActor.h", ["AAIShipActor", "public AActor"])
    tc_ok, tc_det = file_has_patterns(
        SOURCE_DIR / "ShipTrafficComponent.cpp",
        ["SM_AI_Container", "SM_AI_Tanker", "SM_AI_Cruise", "/Game/CruiseShip/Meshes/Traffic"],
    )
    results.append(TestCaseResult(
        "T1_F7_05_ai_ship_actor_and_component", 1, "F7",
        ai_ok and tc_ok,
        f"{ai_det}; {tc_det}",
    ))

    # =========================================================================
    # F8: AI 船 3 船種 Blender 生成 & UE インポート (5 tests)
    # =========================================================================
    blender_script = TOOLS_DIR / "build_traffic_ships.py"
    ue_import_script = TOOLS_DIR / "phase17" / "p17_import_traffic_ships.py"

    b_ast_ok = False
    b_ast_detail = ""
    if not blender_script.is_file():
        b_ast_detail = f"missing {blender_script.relative_to(REPO_ROOT)}"
    else:
        try:
            py_compile.compile(str(blender_script), doraise=True)
            src = blender_script.read_text(encoding="utf-8-sig")
            tree = ast.parse(src)
            imports = set()
            for node in ast.walk(tree):
                if isinstance(node, ast.Import):
                    for alias in node.names:
                        imports.add(alias.name.split(".")[0])
                elif isinstance(node, ast.ImportFrom) and node.module:
                    imports.add(node.module.split(".")[0])
            req_imp = {"bpy", "bmesh", "mathutils"}
            req_ships = ("SM_AI_Container", "SM_AI_Tanker", "SM_AI_Cruise")
            miss_imp = sorted(req_imp - imports)
            miss_ships = [s for s in req_ships if s not in src]
            if not miss_imp and not miss_ships:
                b_ast_ok = True
                b_ast_detail = "py_compile + AST ok (bpy/bmesh/mathutils + 3 ships)"
            else:
                b_ast_detail = f"missing imports={miss_imp}, missing ships={miss_ships}"
        except Exception as exc:
            b_ast_detail = f"syntax/AST error: {exc}"
    results.append(TestCaseResult("T1_F8_01_blender_script_py_compile_ast", 1, "F8", b_ast_ok, b_ast_detail))

    b_mock = run_blender_script_mock(blender_script) if blender_script.is_file() else {
        "ok": False, "error": "build_traffic_ships.py missing", "exports": []
    }
    exports = b_mock.get("exports", [])
    ship_names = ("SM_AI_Container", "SM_AI_Tanker", "SM_AI_Cruise")
    matched_exports: Dict[str, dict] = {}
    for ex in exports:
        fp = ex.get("filepath", "")
        for sn in ship_names:
            if sn in fp or ex.get("object_name") == sn or ex.get("mesh_name") == sn:
                matched_exports[sn] = ex

    fbx_ok = b_mock.get("ok", False) and len(matched_exports) == 3
    fbx_issues: List[str] = []
    if not b_mock.get("ok", False):
        fbx_issues.append(b_mock.get("error", "mock exec failed"))
    for sn in ship_names:
        if sn not in matched_exports:
            fbx_issues.append(f"missing FBX export for {sn}")
            continue
        kw = matched_exports[sn].get("kwargs", {})
        if kw.get("axis_forward") != "-Z" or kw.get("axis_up") != "Y":
            fbx_issues.append(f"{sn}: wrong FBX axes ({kw.get('axis_forward')}, {kw.get('axis_up')})")
        if kw.get("apply_scale_options") != "FBX_SCALE_NONE":
            fbx_issues.append(f"{sn}: apply_scale_options != FBX_SCALE_NONE")
        if kw.get("use_selection") is not True or kw.get("bake_anim") is not False:
            fbx_issues.append(f"{sn}: use_selection/bake_anim mismatch")
    fbx_ok = fbx_ok and not fbx_issues
    results.append(TestCaseResult(
        "T1_F8_02_blender_mock_exec_exports_and_fbx", 1, "F8",
        fbx_ok,
        "3 FBX exports verified with standard UE axis/scale settings" if fbx_ok else "; ".join(fbx_issues),
    ))

    expected_ranges = {
        "SM_AI_Container": (195.0, 245.0),
        "SM_AI_Tanker": (155.0, 205.0),
        "SM_AI_Cruise": (145.0, 195.0),
    }
    dim_issues: List[str] = []
    for sn, (lo, hi) in expected_ranges.items():
        ex = matched_exports.get(sn)
        if not ex or not ex.get("bbox"):
            dim_issues.append(f"{sn}: no vertex bbox")
            continue
        min_x, max_x, min_y, max_y, min_z, max_z = ex["bbox"]
        span_x = max_x - min_x
        span_y = max_y - min_y
        if not (lo <= span_x <= hi):
            dim_issues.append(f"{sn}: length X={span_x:.1f}m not in [{lo},{hi}]")
        if span_x <= span_y:
            dim_issues.append(f"{sn}: bow not along +X (spanX={span_x:.1f} <= spanY={span_y:.1f})")
        if not (min_z < 0.0 < max_z):
            dim_issues.append(f"{sn}: origin not at waterline z=0 (z in [{min_z:.1f},{max_z:.1f}])")
    dim_ok = len(matched_exports) == 3 and not dim_issues
    results.append(TestCaseResult(
        "T1_F8_03_blender_mock_ship_dimensions_and_bow", 1, "F8",
        dim_ok,
        "3 ships verified ~220m/180m/170m, +X bow, waterline z=0" if dim_ok else "; ".join(dim_issues),
    ))

    ue_ast_ok = False
    ue_ast_detail = ""
    if not ue_import_script.is_file():
        ue_ast_detail = f"missing {ue_import_script.relative_to(REPO_ROOT)}"
    else:
        try:
            py_compile.compile(str(ue_import_script), doraise=True)
            src = ue_import_script.read_text(encoding="utf-8-sig")
            tree = ast.parse(src)
            has_unreal = any(
                (isinstance(n, ast.Import) and any(a.name == "unreal" for a in n.names))
                or (isinstance(n, ast.ImportFrom) and n.module == "unreal")
                for n in ast.walk(tree)
            )
            req_tokens = ("/Game/CruiseShip/Meshes/Traffic", "SM_AI_Container", "SM_AI_Tanker", "SM_AI_Cruise")
            miss_tok = [t for t in req_tokens if t not in src]
            if has_unreal and not miss_tok:
                ue_ast_ok = True
                ue_ast_detail = "py_compile + AST ok (unreal + Traffic path + 3 ships)"
            else:
                ue_ast_detail = f"has_unreal={has_unreal}, missing={miss_tok}"
        except Exception as exc:
            ue_ast_detail = f"syntax/AST error: {exc}"
    results.append(TestCaseResult("T1_F8_04_ue_import_script_py_compile_ast", 1, "F8", ue_ast_ok, ue_ast_detail))

    ue_mock = run_ue_import_script_mock(ue_import_script) if ue_import_script.is_file() else {
        "ok": False, "error": "p17_import_traffic_ships.py missing", "tasks": [], "saved_assets": []
    }
    ue_tasks = ue_mock.get("tasks", [])
    ue_issues: List[str] = []
    if not ue_mock.get("ok", False):
        ue_issues.append(ue_mock.get("error", "mock exec failed"))
    task_by_name = {t["destination_name"]: t for t in ue_tasks}
    for sn in ship_names:
        if sn not in task_by_name:
            ue_issues.append(f"missing import task for {sn}")
            continue
        t = task_by_name[sn]
        if t["destination_path"].rstrip("/") != "/Game/CruiseShip/Meshes/Traffic":
            ue_issues.append(f"{sn}: dest_path={t['destination_path']}")
        if not (t["automated"] and t["replace_existing"] and t["combine_meshes"]):
            ue_issues.append(f"{sn}: automated/replace_existing/combine_meshes not all True")
    saved = ue_mock.get("saved_assets", [])
    for sn in ship_names:
        if not any(sn in s for s in saved):
            ue_issues.append(f"{sn}: not saved via EditorAssetLibrary")
    ue_exec_ok = ue_mock.get("ok", False) and not ue_issues
    results.append(TestCaseResult(
        "T1_F8_05_ue_import_mock_exec", 1, "F8",
        ue_exec_ok,
        "3 AssetImportTasks executed and saved to /Game/CruiseShip/Meshes/Traffic"
        if ue_exec_ok else "; ".join(ue_issues),
    ))

    # =========================================================================
    # F9: 簡易 PPI レーダー HUD & 世界地図他船表示 (5 tests)
    # =========================================================================
    ok, detail = file_has_patterns(
        SOURCE_DIR / "RadarWidget.h",
        ["URadarWidget", "UUserWidget", "NativePaint"],
    )
    results.append(TestCaseResult("T1_F9_01_radar_widget_nativepaint", 1, "F9", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "RadarWidget.cpp",
        ["NativePaint", r"(CpaKm|CPA|BearingDeg|RelEastKm)", r"(Toggle|SetVisibility|bVisible|ESlateVisibility)"],
        regex=True,
    )
    results.append(TestCaseResult("T1_F9_02_radar_widget_toggle_and_draw", 1, "F9", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipKeyGuideComponent.cpp",
        ["UShipTrafficComponent", "URadarWidget"],
    )
    results.append(TestCaseResult("T1_F9_03_key_guide_attaches_traffic_and_radar", 1, "F9", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "WorldMapWidget.cpp",
        ["UVoyageTrafficSubsystem", "GetNearbyShips"],
    )
    results.append(TestCaseResult("T1_F9_04_worldmap_draws_nearby_ai_ships", 1, "F9", ok, detail))

    r_ok, r_det = file_has_patterns(SOURCE_DIR / "RadarWidget.cpp", ["UVoyageTrafficSubsystem"])
    st_ok, st_det = file_has_patterns(SOURCE_DIR / "ShipTrafficComponent.cpp", ["UVoyageTrafficSubsystem", "GetNearbyShips"])
    results.append(TestCaseResult(
        "T1_F9_05_radar_and_traffic_component_binding", 1, "F9",
        r_ok and st_ok,
        f"{r_det}; {st_det}",
    ))

    # =========================================================================
    # F10: E2E 検証・BOM/CRLF・ドキュメント整合 (5 tests)
    # =========================================================================
    cpp_files = list_myproject_cpp_files()
    bom_bad: List[str] = []
    crlf_bad: List[str] = []
    for f in cpp_files:
        raw = f.read_bytes()
        try:
            txt = raw.decode("utf-8-sig")
        except UnicodeDecodeError:
            bom_bad.append(f"{f.name}(invalid-utf8)")
            continue
        if any(ord(c) > 127 for c in txt) and not raw.startswith(b"\xef\xbb\xbf"):
            bom_bad.append(f.name)
        for idx, b in enumerate(raw):
            if b == 0x0A and (idx == 0 or raw[idx - 1] != 0x0D):
                crlf_bad.append(f.name)
                break

    results.append(TestCaseResult(
        "T1_F10_01_all_cpp_utf8_bom_when_non_ascii", 1, "F10",
        len(cpp_files) > 0 and not bom_bad,
        f"checked {len(cpp_files)} C++ files, all non-ASCII files have UTF-8 BOM"
        if not bom_bad else f"missing UTF-8 BOM: {bom_bad}",
    ))

    results.append(TestCaseResult(
        "T1_F10_02_all_cpp_crlf_line_endings", 1, "F10",
        len(cpp_files) > 0 and not crlf_bad,
        f"checked {len(cpp_files)} C++ files, all CRLF"
        if not crlf_bad else f"bare LF found in: {crlf_bad}",
    ))

    try:
        wg = load_world_graph()
        csv_ok = (
            len(wg.ports) == 250
            and len(wg.nodes) == 14034
            and len(wg.edges) == 29562
            and all(0 <= p.node < len(wg.nodes) for p in wg.ports)
        )
        csv_det = f"ports={len(wg.ports)}, nodes={len(wg.nodes)}, edges={len(wg.edges)}"
    except Exception as exc:
        csv_ok = False
        csv_det = f"CSV load failed: {exc}"
    results.append(TestCaseResult("T1_F10_03_world_csv_data_integrity", 1, "F10", csv_ok, csv_det))

    ok, detail = file_has_patterns(
        CONFIG_DIR / "DefaultGame.ini",
        ['+DirectoriesToAlwaysCook=(Path="/Game/CruiseShip/Meshes")'],
    )
    results.append(TestCaseResult("T1_F10_04_always_cook_covers_traffic_meshes", 1, "F10", ok, detail))

    ho_ok, ho_txt = read_text_safe(PROMPTS_DIR / "HANDOFF.md")
    ho_p17 = ho_ok and bool(re.search(r"(フェーズ\s*17|Phase\s*17)", ho_txt, flags=re.IGNORECASE)) and ("未確認" in ho_txt)
    results.append(TestCaseResult(
        "T1_F10_05_handoff_doc_phase17_updated", 1, "F10",
        ho_p17,
        "HANDOFF.md updated with Phase 17 status & unverified items" if ho_p17
        else "HANDOFF.md does not yet record Phase 17 results and '未確認' items",
    ))

    return results
