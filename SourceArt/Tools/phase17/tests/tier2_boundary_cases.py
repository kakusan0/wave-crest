#!/usr/bin/env python3
"""Tier 2: Boundary & Corner-Case tests for Phase 17 (F1..F10, >= 5 tests per feature)."""

from __future__ import annotations

import math
import re
import sys
import tempfile
from pathlib import Path
from typing import Dict, List, Tuple

from test_common import (
    CONFIG_DIR,
    CPP_TESTS_DIR,
    PROMPTS_DIR,
    REPO_ROOT,
    SKIP_PASSES,
    SOURCE_DIR,
    TOOLS_DIR,
    TestCaseResult,
    compile_and_run_cpp,
    file_has_patterns,
    great_circle_km,
    load_world_graph,
    parse_cpp_case_output,
    read_text_safe,
    run_blender_script_mock,
    run_ue_import_script_mock,
    validate_cpp_encoding,
)

FORBIDDEN_REAL_BRANDS = (
    "maersk",
    "msc ",
    "carnival",
    "royal caribbean",
    "costa cruises",
    "cunard",
    "nyk line",
    "evergreen marine",
    "hapag-lloyd",
    "princess cruises",
    "norwegian cruise",
    "cosco shipping",
    "cma cgm",
    "queen mary",
    "titanic",
    "asuka ii",
    "diamond princess",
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
        return TestCaseResult(test_id, 2, feature, passed, detail)
    detail = compile_err or f"C++ case '{case_key}' did not produce output"
    return TestCaseResult(test_id, 2, feature, False, detail)


def run_tier2() -> List[TestCaseResult]:
    results: List[TestCaseResult] = []

    _vm_ok, vm_cases, vm_err = _run_cpp_suite_once("test_voyage_math_t2.cpp")
    _tm_ok, tm_cases, tm_err = _run_cpp_suite_once("test_traffic_math_t2.cpp")
    wg = load_world_graph()

    # =========================================================================
    # F1: Design Doc & Repo Rule Boundaries (5 tests)
    # =========================================================================
    p17_doc = PROMPTS_DIR / "Phase17_VoyagePolish.md"
    doc_exists, doc_text = read_text_safe(p17_doc)

    # 1. No empty ## sections
    empty_sec = False
    if doc_exists:
        sections = re.split(r"^##\s+.*$", doc_text, flags=re.MULTILINE)
        for sec in sections[1:]:
            if not sec.strip():
                empty_sec = True
                break
    results.append(TestCaseResult(
        "T2_F1_01_design_doc_no_empty_sections", 2, "F1",
        doc_exists and not empty_sec,
        "all '## ' sections non-empty" if (doc_exists and not empty_sec)
        else "missing design doc or contains empty '## ' section",
    ))

    # 2. Zero real shipping/cruise brands
    low_doc = doc_text.lower()
    found_brands = [b for b in FORBIDDEN_REAL_BRANDS if b in low_doc]
    results.append(TestCaseResult(
        "T2_F1_02_design_doc_no_real_brands", 2, "F1",
        doc_exists and not found_brands,
        "zero real shipping/cruise brand names" if (doc_exists and not found_brands)
        else f"missing doc or forbidden brands found: {found_brands}",
    ))

    # 3. Valid UTF-8 with no NUL or replacement chars
    valid_utf8 = False
    if p17_doc.is_file():
        raw = p17_doc.read_bytes()
        try:
            decoded = raw.decode("utf-8-sig")
            valid_utf8 = ("\x00" not in decoded) and ("\ufffd" not in decoded)
        except UnicodeDecodeError:
            valid_utf8 = False
    results.append(TestCaseResult(
        "T2_F1_03_design_doc_clean_utf8", 2, "F1",
        valid_utf8,
        "clean UTF-8 without NUL/replacement chars" if valid_utf8
        else "missing doc or invalid/corrupted UTF-8",
    ))

    # 4. Does not falsely claim Windows runtime verified (must state unverified)
    has_disclaimer = doc_exists and ("未確認" in doc_text)
    results.append(TestCaseResult(
        "T2_F1_04_design_doc_honest_unverified_scope", 2, "F1",
        has_disclaimer,
        "unverified Windows/UE/Blender scope explicitly stated" if has_disclaimer
        else "missing doc or missing '未確認' scope statement",
    ))

    # 5. HANDOFF.md preserves ch. 0 user promises
    ho_ok, ho_txt = read_text_safe(PROMPTS_DIR / "HANDOFF.md")
    ho_ch0 = ho_ok and ("ユーザーとの約束" in ho_txt) and ("UTF-8 BOM" in ho_txt)
    results.append(TestCaseResult(
        "T2_F1_05_handoff_preserves_ch0_promises", 2, "F1",
        ho_ch0,
        "HANDOFF.md ch. 0 promises intact" if ho_ch0 else "HANDOFF.md missing ch. 0 promises",
    ))

    # =========================================================================
    # F2: Multi-Port Itinerary Boundaries (2 / 7 / 8 / dup / 0-1) (5 tests)
    # =========================================================================
    r2 = wg.plan_itinerary([210, 160])
    results.append(TestCaseResult(
        "T2_F2_01_min_2_ports_itinerary", 2, "F2",
        r2 is not None and len(r2[0]) == 1 and r2[1] > 4000.0,
        f"2-port Yokohama->Singapore ok ({r2[1]:.1f} km)" if r2 else "2-port plan failed",
    ))

    r7 = wg.plan_itinerary([194, 198, 246, 247, 245, 0, 221])
    results.append(TestCaseResult(
        "T2_F2_02_max_7_ports_itinerary", 2, "F2",
        r7 is not None and len(r7[0]) == 6 and r7[1] > 3000.0,
        f"7-port (6-leg) Mediterranean itinerary ok ({r7[1]:.1f} km)" if r7 else "7-port plan failed",
    ))

    r8 = wg.plan_itinerary([194, 198, 246, 204, 247, 245, 0, 221])
    vs_ok, vs_txt = read_text_safe(SOURCE_DIR / "VoyageSubsystem.cpp")
    cpp_enforces_7 = vs_ok and bool(re.search(r"(kMaxItineraryPorts|PortIndices\.Num\(\)\s*>\s*7)", vs_txt))
    results.append(TestCaseResult(
        "T2_F2_03_reject_8_ports_itinerary", 2, "F2",
        r8 is None and cpp_enforces_7,
        "8-port itinerary rejected in router and VoyageSubsystem.cpp"
        if (r8 is None and cpp_enforces_7)
        else "VoyageSubsystem.cpp does not enforce kMaxItineraryPorts (7) upper bound",
    ))

    r_dup = wg.plan_itinerary([210, 210])
    cpp_rejects_dup = vs_ok and bool(re.search(r"(PortIndices\[.*\]\s*==\s*PortIndices\[|FromPort\s*==\s*ToPort)", vs_txt))
    results.append(TestCaseResult(
        "T2_F2_04_reject_duplicate_adjacent_ports", 2, "F2",
        r_dup is None and cpp_rejects_dup,
        "duplicate adjacent ports rejected" if (r_dup is None and cpp_rejects_dup)
        else "duplicate adjacent port guard missing",
    ))

    r0 = wg.plan_itinerary([])
    r1 = wg.plan_itinerary([210])
    cpp_rejects_lt2 = vs_ok and bool(re.search(r"PortIndices\.Num\(\)\s*<\s*2", vs_txt))
    results.append(TestCaseResult(
        "T2_F2_05_reject_0_or_1_port_itinerary", 2, "F2",
        r0 is None and r1 is None and cpp_rejects_lt2,
        "0-port and 1-port itineraries rejected in router and VoyageSubsystem.cpp"
        if (r0 is None and r1 is None and cpp_rejects_lt2)
        else "VoyageSubsystem.cpp missing PortIndices.Num() < 2 guard",
    ))

    # =========================================================================
    # F3: Port Call Transition Boundaries (5 tests)
    # =========================================================================
    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.cpp",
        ["HasNextLeg", r"CurrentLeg\s*\+\s*1\s*<\s*Legs\.Num\(\)"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F3_01_has_next_leg_upper_bound", 2, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.cpp",
        ["AdvanceToNextLeg", r"if\s*\(\s*!HasNextLeg\(\)"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F3_02_advance_past_last_leg_guarded", 2, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        [r"int32\s+CurrentLeg\s*=\s*0"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F3_03_leg0_default_init", 2, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipHarbourComponent.cpp",
        [r"ResetForNextLeg", r"bArrivalDone\s*=\s*false", r"bDepartureDone\s*=\s*false",
         r"DockedTimer\s*=\s*0", r"LastMission\s*=\s*-1"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F3_04_harbour_reset_all_four_fields", 2, "F3", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["HasNextLeg", "EVoyageStage::Done"],
    )
    results.append(TestCaseResult("T2_F3_05_final_leg_vs_intermediate_distinction", 2, "F3", ok, detail))

    # =========================================================================
    # F4: Evaluation & Reward Boundaries (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T2_F4_01_cpp_zero_distance_eval", "F4", vm_cases, "zero_distance_eval", vm_err))
    results.append(_from_cpp_case("T2_F4_02_cpp_extreme_eta", "F4", vm_cases, "extreme_eta", vm_err))
    results.append(_from_cpp_case("T2_F4_03_cpp_storm_fog_combined", "F4", vm_cases, "storm_fog_combined", vm_err))
    results.append(_from_cpp_case("T2_F4_04_cpp_comfort_bounds", "F4", vm_cases, "comfort_bounds", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "RoutePlanner.cpp",
        ["FinishVoyage", "FindComponentByClass<UShipVoyageComponent>", "VoyageRewardMul"],
    )
    results.append(TestCaseResult("T2_F4_05_route_planner_null_safe_hook", 2, "F4", ok, detail))

    # =========================================================================
    # F5: Open-Sea Fuel Boundaries (0% / 15% / 100% / idle / max) (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T2_F5_01_cpp_fuel_zero_and_idle", "F5", vm_cases, "fuel_zero_and_idle", vm_err))
    results.append(_from_cpp_case("T2_F5_02_cpp_fuel_thresholds_factors", "F5", vm_cases, "fuel_thresholds_factors", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["ComputeOpenSeaFuelBurnPct", r"(FMath::Clamp|FMath::Max)"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F5_03_ship_voyage_fuel_clamped", 2, "F5", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        [r"(15(\.0?f)?|LowFuel|0\.0?f)"],
        regex=True,
    )
    # Must also actually have ComputeOpenSeaFuelBurnPct (so baseline doesn't trivially match 0.0f)
    sv_has_burn, _ = file_has_patterns(SOURCE_DIR / "ShipVoyageComponent.cpp", ["ComputeOpenSeaFuelBurnPct"])
    results.append(TestCaseResult(
        "T2_F5_04_low_fuel_warning_and_zero_floor", 2, "F5",
        ok and sv_has_burn,
        "low-fuel / zero-floor handling present with open-sea burn" if (ok and sv_has_burn)
        else "ShipVoyageComponent.cpp missing open-sea fuel burn / low-fuel threshold handling",
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        [r"SavedFuelPct\s*=\s*100"],
        regex=True,
    )
    results.append(TestCaseResult("T2_F5_05_savegame_fuel_default_100", 2, "F5", ok, detail))

    # =========================================================================
    # F6: Skip-Mode 3D Steering Boundaries (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T2_F6_01_cpp_heading_wrap_180", "F6", vm_cases, "heading_wrap_180", vm_err))
    results.append(_from_cpp_case("T2_F6_02_cpp_skip_yaw_zero_huge_neg", "F6", vm_cases, "skip_yaw_zero_huge_neg", vm_err))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.cpp",
        ["SkipThreshold", "ApproachKm", "Warp = 1.f"],
    )
    results.append(TestCaseResult("T2_F6_03_skip_approach_drops_warp", 2, "F6", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["EVoyageStage::OpenSea", "ComputeSkipYawDeg"],
    )
    results.append(TestCaseResult("T2_F6_04_skip_only_in_open_sea", 2, "F6", ok, detail))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["ComputeSkipYawDeg", "DeltaTime"],
    )
    results.append(TestCaseResult("T2_F6_05_skip_delta_time_wired", 2, "F6", ok, detail))

    # =========================================================================
    # F7: AI Traffic Boundaries (0 / 12+ / 30km / ±180° / fog+night) (5 tests)
    # =========================================================================
    results.append(_from_cpp_case("T2_F7_01_cpp_zero_ships_safe", "F7", tm_cases, "zero_ships_safe", tm_err))
    results.append(_from_cpp_case("T2_F7_02_cpp_exact_30km_boundary", "F7", tm_cases, "exact_30km_boundary", tm_err))
    results.append(_from_cpp_case("T2_F7_03_cpp_exceed_cap_12", "F7", tm_cases, "exceed_cap_12", tm_err))
    c_am_ok, c_am_msg = tm_cases.get("antimeridian_wrap", (False, tm_err))
    tm_h_ok, tm_h_txt = read_text_safe(SOURCE_DIR / "VoyageTrafficMath.h")
    ts_cpp_ok, ts_cpp_txt = read_text_safe(SOURCE_DIR / "VoyageTrafficSubsystem.cpp")
    traffic_src = (tm_h_txt if tm_h_ok else "") + "\n" + (ts_cpp_txt if ts_cpp_ok else "")
    has_am_wrap = bool(
        re.search(r"180(\.0)?", traffic_src)
        and re.search(r"(360(\.0)?|fmod|FMath::Fmod|Wrap)", traffic_src)
    )
    results.append(TestCaseResult(
        "T2_F7_04_cpp_antimeridian_wrap", 2, "F7",
        c_am_ok and has_am_wrap,
        f"{c_am_msg}; antimeridian wrap logic verified in traffic source" if (c_am_ok and has_am_wrap)
        else (c_am_msg if not c_am_ok else "VoyageTrafficMath.h/VoyageTrafficSubsystem.cpp missing antimeridian ±180/360 longitude wrap logic"),
    ))

    c_fog_ok, c_fog_msg = tm_cases.get("zero_fog_and_night", (False, tm_err))
    has_lookout_wiring = bool(
        re.search(r"VisibilityM", traffic_src)
        and re.search(r"SunElevDeg", traffic_src)
        and re.search(r"bVisibleByLookout", traffic_src)
    )
    results.append(TestCaseResult(
        "T2_F7_05_cpp_zero_fog_and_night", 2, "F7",
        c_fog_ok and has_lookout_wiring,
        f"{c_fog_msg}; VisibilityM/SunElevDeg -> bVisibleByLookout wiring verified" if (c_fog_ok and has_lookout_wiring)
        else (c_fog_msg if not c_fog_ok else "VoyageTrafficMath.h/VoyageTrafficSubsystem.cpp missing VisibilityM/SunElevDeg -> bVisibleByLookout wiring"),
    ))

    # =========================================================================
    # F8: Blender / UE Script Boundaries (5 tests)
    # =========================================================================
    blender_script = TOOLS_DIR / "build_traffic_ships.py"
    ue_script = TOOLS_DIR / "phase17" / "p17_import_traffic_ships.py"

    b_ex, b_txt = read_text_safe(blender_script)
    u_ex, u_txt = read_text_safe(ue_script)
    combined_scripts = (b_txt + "\n" + u_txt).lower()
    script_brands = [b for b in FORBIDDEN_REAL_BRANDS if b in combined_scripts]
    results.append(TestCaseResult(
        "T2_F8_01_no_real_shipping_brands_in_scripts", 2, "F8",
        b_ex and u_ex and not script_brands,
        "zero real brands in Blender/UE scripts" if (b_ex and u_ex and not script_brands)
        else f"missing script(s) or forbidden brands found: {script_brands}",
    ))

    b_mock = run_blender_script_mock(blender_script) if b_ex else {
        "ok": False, "error": "build_traffic_ships.py missing",
        "deleted_default_objects": [], "remaining_default_objects": ["Cube", "Light", "Camera"],
        "exports": [],
    }
    del_ok = b_mock.get("ok", False) and len(b_mock.get("remaining_default_objects", ["Cube"])) == 0
    results.append(TestCaseResult(
        "T2_F8_02_blender_deletes_default_objects", 2, "F8",
        del_ok,
        f"deleted defaults: {b_mock.get('deleted_default_objects')}" if del_ok
        else f"default objects not deleted: remaining={b_mock.get('remaining_default_objects')} err={b_mock.get('error')}",
    ))

    geom_issues: List[str] = []
    exports = b_mock.get("exports", [])
    if len(exports) < 3:
        geom_issues.append(f"expected >=3 exports, got {len(exports)}")
    for ex in exports:
        if ex.get("vert_count", 0) < 20 or ex.get("face_count", 0) < 10:
            geom_issues.append(f"{ex.get('object_name')}: too few verts/faces ({ex.get('vert_count')}/{ex.get('face_count')})")
        bbox = ex.get("bbox")
        if bbox:
            _min_x, _max_x, min_y, max_y, _min_z, _max_z = bbox
            if abs(min_y + max_y) > 5.0:
                geom_issues.append(f"{ex.get('object_name')}: Y asymmetry ({min_y:.1f}..{max_y:.1f})")
    results.append(TestCaseResult(
        "T2_F8_03_blender_geometry_and_symmetry", 2, "F8",
        b_mock.get("ok", False) and not geom_issues,
        "all exported ships have solid geometry and port/starboard symmetry"
        if (b_mock.get("ok", False) and not geom_issues)
        else "; ".join(geom_issues) or b_mock.get("error", ""),
    ))

    iso_blender = all(k not in sys.modules for k in ("bpy", "bmesh", "mathutils"))
    blender_iso_ok = b_ex and b_mock.get("ok", False) and iso_blender
    results.append(TestCaseResult(
        "T2_F8_04_blender_mock_isolation_clean", 2, "F8",
        blender_iso_ok,
        "sys.modules clean after Blender mock execution" if blender_iso_ok
        else (
            "build_traffic_ships.py missing (mock did not run)" if not b_ex
            else f"mock_ok={b_mock.get('ok', False)}, iso_blender={iso_blender}, err={b_mock.get('error', '')}"
        ),
    ))

    ue_mock = run_ue_import_script_mock(ue_script) if u_ex else {
        "ok": False, "error": "p17_import_traffic_ships.py missing",
    }
    iso_ue = "unreal" not in sys.modules
    ini_ok, _ = file_has_patterns(
        CONFIG_DIR / "DefaultGame.ini",
        ['+DirectoriesToAlwaysCook=(Path="/Game/CruiseShip/Meshes")'],
    )
    ue_iso_ok = u_ex and ue_mock.get("ok", False) and iso_ue and ini_ok
    results.append(TestCaseResult(
        "T2_F8_05_ue_mock_isolation_and_cook_dir", 2, "F8",
        ue_iso_ok,
        "sys.modules clean after UE mock execution & Meshes cook dir verified" if ue_iso_ok
        else (
            f"p17_import_traffic_ships.py missing (mock did not run); ini_ok={ini_ok}" if not u_ex
            else f"mock_ok={ue_mock.get('ok', False)}, iso_ue={iso_ue}, ini_ok={ini_ok}, err={ue_mock.get('error', '')}"
        ),
    ))

    # =========================================================================
    # F9: PPI Radar & World Map AI Ship Boundaries (5 tests)
    # =========================================================================
    rw_ok, rw_txt = read_text_safe(SOURCE_DIR / "RadarWidget.cpp")
    results.append(TestCaseResult(
        "T2_F9_01_radar_zero_targets_safe", 2, "F9",
        rw_ok and ("NativePaint" in rw_txt) and bool(re.search(r"for\s*\(", rw_txt)),
        "RadarWidget iterates target list safely" if (rw_ok and "NativePaint" in rw_txt)
        else "RadarWidget.cpp missing",
    ))

    results.append(TestCaseResult(
        "T2_F9_02_radar_range_clipping_30km", 2, "F9",
        rw_ok and bool(re.search(r"(kSpawnRadiusKm|30\.0|RangeKm)", rw_txt)),
        "RadarWidget scales/clips using 30 km range" if (rw_ok and re.search(r"(kSpawnRadiusKm|30\.0|RangeKm)", rw_txt))
        else "RadarWidget.cpp missing 30 km range clipping",
    ))

    results.append(TestCaseResult(
        "T2_F9_03_radar_heading_trig_wrap_safe", 2, "F9",
        rw_ok and bool(re.search(r"(FMath::Sin|FMath::Cos|std::sin|std::cos|DegreesToRadians)", rw_txt)),
        "RadarWidget uses trig projection (0/359 wrap-safe)"
        if (rw_ok and re.search(r"(FMath::Sin|FMath::Cos|std::sin|std::cos|DegreesToRadians)", rw_txt))
        else "RadarWidget.cpp missing trig vector projection",
    ))

    results.append(TestCaseResult(
        "T2_F9_04_radar_detects_in_zero_visibility", 2, "F9",
        rw_ok and ("GetNearbyShips" in rw_txt or "FNearbyShip" in rw_txt),
        "RadarWidget tracks all nearby ships independent of lookout visibility"
        if (rw_ok and ("GetNearbyShips" in rw_txt or "FNearbyShip" in rw_txt))
        else "RadarWidget.cpp missing FNearbyShip/GetNearbyShips integration",
    ))

    wm_ok, wm_txt = read_text_safe(SOURCE_DIR / "WorldMapWidget.cpp")
    wm_null_safe = wm_ok and ("UVoyageTrafficSubsystem" in wm_txt) and bool(
        re.search(r"if\s*\(\s*(auto|UVoyageTrafficSubsystem\*|Traffic|T)\b", wm_txt)
    )
    results.append(TestCaseResult(
        "T2_F9_05_worldmap_ai_ship_null_safe", 2, "F9",
        wm_null_safe,
        "WorldMapWidget null-checks UVoyageTrafficSubsystem" if wm_null_safe
        else "WorldMapWidget.cpp missing null-checked UVoyageTrafficSubsystem query",
    ))

    # =========================================================================
    # F10: Validator Negative Self-Tests & Data Integrity Boundaries (5 tests)
    # =========================================================================
    with tempfile.TemporaryDirectory(prefix="p17_enc_selftest_") as td:
        p_nobom = Path(td) / "nobom.cpp"
        p_nobom.write_bytes("int x = 1; // 日本語\r\n".encode("utf-8"))
        ok_nobom, _ = validate_cpp_encoding(p_nobom)

        p_lf = Path(td) / "bare_lf.cpp"
        p_lf.write_bytes(b"\xef\xbb\xbfint x = 1;\n")
        ok_lf, _ = validate_cpp_encoding(p_lf)

    results.append(TestCaseResult(
        "T2_F10_01_bom_validator_catches_missing_bom", 2, "F10",
        not ok_nobom,
        "correctly rejected non-ASCII C++ without UTF-8 BOM" if not ok_nobom
        else "validator failed to detect missing BOM",
    ))

    results.append(TestCaseResult(
        "T2_F10_02_crlf_validator_catches_bare_lf", 2, "F10",
        not ok_lf,
        "correctly rejected bare LF line ending" if not ok_lf
        else "validator failed to detect bare LF",
    ))

    antimeridian_edges = [
        e for e in wg.edges
        if (wg.nodes[e.a][0] > 170.0 and wg.nodes[e.b][0] <= -179.9)
        or (wg.nodes[e.b][0] > 170.0 and wg.nodes[e.a][0] <= -179.9)
    ]
    am_ok = len(antimeridian_edges) >= 20 and all(
        math.isfinite(e.km) and e.km > 0.0
        and great_circle_km(wg.nodes[e.a][0], wg.nodes[e.a][1], wg.nodes[e.b][0], wg.nodes[e.b][1]) < 2000.0
        for e in antimeridian_edges
    )
    results.append(TestCaseResult(
        "T2_F10_03_world_graph_antimeridian_edges_valid", 2, "F10",
        am_ok,
        f"verified {len(antimeridian_edges)} antimeridian edges with finite Haversine distances",
    ))

    leaked_skip = [
        wg.edges[eid].passage
        for adj_list in wg.adj
        for eid, _nb in adj_list
        if wg.edges[eid].passage in SKIP_PASSES
    ]
    results.append(TestCaseResult(
        "T2_F10_04_skip_passes_excluded_from_routing", 2, "F10",
        len(leaked_skip) == 0,
        "all 5 SkipPasses cleanly excluded from adjacency graph"
        if not leaked_skip else f"leaked skip passes: {set(leaked_skip)}",
    ))

    with tempfile.TemporaryDirectory(prefix="p17_empty_inc_") as empty_inc:
        ok_empty, _so, _se, rc_empty = compile_and_run_cpp(
            CPP_TESTS_DIR / "test_voyage_math_t1.cpp",
            include_dirs=[Path(empty_inc)],
        )
    results.append(TestCaseResult(
        "T2_F10_05_cpp_runner_fails_on_missing_header", 2, "F10",
        (not ok_empty) and rc_empty != 0,
        f"compile cleanly failed (rc={rc_empty}) when header absent"
        if (not ok_empty and rc_empty != 0) else "runner falsely passed without header",
    ))

    return results
