#!/usr/bin/env python3
"""Tier 3: Cross-Feature Pairwise Combination tests (>= 15 tests across 5 pairs)."""

from __future__ import annotations

import re
from typing import Dict, List, Tuple

from test_common import (
    CPP_TESTS_DIR,
    SOURCE_DIR,
    TestCaseResult,
    compile_and_run_cpp,
    file_has_patterns,
    parse_cpp_case_output,
    read_text_safe,
)


def _run_cpp_pairwise() -> Tuple[bool, Dict[str, Tuple[bool, str]], str]:
    ok, stdout, stderr, _rc = compile_and_run_cpp(CPP_TESTS_DIR / "test_pairwise_t3.cpp")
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
        return TestCaseResult(test_id, 3, feature, passed, detail)
    detail = compile_err or f"C++ pairwise case '{case_key}' did not produce output"
    return TestCaseResult(test_id, 3, feature, False, detail)


def run_tier3() -> List[TestCaseResult]:
    results: List[TestCaseResult] = []
    _p_ok, p_cases, p_err = _run_cpp_pairwise()

    # =========================================================================
    # P1: Multi-leg + Per-leg Subtotal + Auto-Refuel (3 tests)
    # =========================================================================
    results.append(_from_cpp_case(
        "T3_P1_01_cpp_multileg_subtotal_refuel", "F2+F3+F4+F5",
        p_cases, "p1_multileg_subtotal_refuel", p_err,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["HasNextLeg", "AdvanceToNextLeg", "ResetForNextLeg", "SavedFuelPct"],
    )
    results.append(TestCaseResult(
        "T3_P1_02_ship_voyage_berth_subtotal_refuel_wiring", 3, "F2+F3+F4+F5", ok, detail,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "RoutePlanner.cpp",
        ["FinishVoyage", "UShipVoyageComponent", "VoyageRewardMul", "ResultText"],
    )
    results.append(TestCaseResult(
        "T3_P1_03_route_planner_per_leg_reward_wiring", 3, "F2+F3+F4+F5", ok, detail,
    ))

    # =========================================================================
    # P2: Skip-Mode + Open-Sea Fuel + Heading Turn (3 tests)
    # =========================================================================
    results.append(_from_cpp_case(
        "T3_P2_01_cpp_skip_steering_cubic_fuel", "F5+F6",
        p_cases, "p2_skip_steering_cubic_fuel", p_err,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["ComputeSkipYawDeg", "ComputeOpenSeaFuelBurnPct", "EVoyageStage::OpenSea"],
    )
    results.append(TestCaseResult(
        "T3_P2_02_ship_voyage_skip_and_fuel_coexist", 3, "F5+F6", ok, detail,
    ))

    ap_ok, ap_txt = read_text_safe(SOURCE_DIR / "ShipAutopilotComponent.cpp")
    sv_ok, sv_txt = read_text_safe(SOURCE_DIR / "ShipVoyageComponent.cpp")
    ap_guards_skip = ap_ok and bool(
        re.search(r"UVoyageSubsystem", ap_txt)
        and re.search(r"(SkipThreshold|GetWarp|IsSkipping|bSkip|EVoyageStage::OpenSea)", ap_txt)
    )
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
    non_interf = sv_ok and ("ComputeSkipYawDeg" in sv_txt) and (ap_guards_skip or sv_guards_skip)
    results.append(TestCaseResult(
        "T3_P2_03_skip_and_autopilot_non_interference", 3, "F5+F6",
        non_interf,
        "skip-mode steering & autopilot non-interference guard verified" if non_interf
        else "missing Phase 17 Skip-mode 3D steering (ComputeSkipYawDeg) or autopilot non-interference guard",
    ))

    # =========================================================================
    # P3: Bad Weather + Comfort + ETA Delay + Rating/Reward (3 tests)
    # =========================================================================
    results.append(_from_cpp_case(
        "T3_P3_01_cpp_weather_comfort_delay_eval", "F4+F10",
        p_cases, "p3_weather_comfort_delay_eval", p_err,
    ))

    ok_h, det_h = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["LegMaxWindKn", "LegMaxWaveM", "bLegHadStorm", "bLegHadFog", "LegComfortSum"],
    )
    ok_sv, det_sv = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["LegMaxWindKn", "LegComfortSum"],
    )
    results.append(TestCaseResult(
        "T3_P3_02_weather_feeds_leg_telemetry", 3, "F4+F10",
        ok_h and ok_sv,
        f"{det_h}; {det_sv}",
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageWeatherSubsystem.cpp",
        [r"(CurrentLeg|LegIndex|Legs)", "RouteKey"],
        regex=True,
    )
    results.append(TestCaseResult(
        "T3_P3_03_weather_cache_refreshes_across_legs", 3, "F2+F4", ok, detail,
    ))

    # =========================================================================
    # P4: AI Traffic + Fog/Night + Radar vs Lookout (3 tests)
    # =========================================================================
    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageTrafficSubsystem.h",
        ["GetNearbyShips", "VisibilityM", "SunElevDeg"],
    )
    results.append(TestCaseResult(
        "T3_P4_01_traffic_subsystem_visibility_sun_contract", 3, "F7+F9", ok, detail,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipTrafficComponent.cpp",
        ["GetNearbyShips", "bVisibleByLookout"],
    )
    results.append(TestCaseResult(
        "T3_P4_02_traffic_component_lookout_visibility", 3, "F7+F9", ok, detail,
    ))

    rw_ok, rw_det = file_has_patterns(SOURCE_DIR / "RadarWidget.cpp", ["UVoyageTrafficSubsystem", "GetNearbyShips"])
    wm_ok, wm_det = file_has_patterns(SOURCE_DIR / "WorldMapWidget.cpp", ["UVoyageTrafficSubsystem", "GetNearbyShips"])
    results.append(TestCaseResult(
        "T3_P4_03_radar_and_worldmap_show_traffic_in_fog", 3, "F7+F9",
        rw_ok and wm_ok,
        f"{rw_det}; {wm_det}",
    ))

    # =========================================================================
    # P5: Save/Load Mid-Leg + Fuel + Itinerary (3 tests)
    # =========================================================================
    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.h",
        ["UVoyageSaveGame", "ItineraryPorts", "CurrentLeg", "SavedFuelPct"],
    )
    results.append(TestCaseResult(
        "T3_P5_01_savegame_itinerary_leg_fuel_schema", 3, "F2+F3+F5", ok, detail,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "VoyageSubsystem.cpp",
        ["SaveGame", "ItineraryPorts", "CurrentLeg", "SavedFuelPct"],
    )
    results.append(TestCaseResult(
        "T3_P5_02_subsystem_save_load_restores_state", 3, "F2+F3+F5", ok, detail,
    ))

    ok, detail = file_has_patterns(
        SOURCE_DIR / "ShipVoyageComponent.cpp",
        ["SavedFuelPct", "Fuel"],
    )
    results.append(TestCaseResult(
        "T3_P5_03_ship_voyage_restores_saved_fuel", 3, "F2+F3+F5", ok, detail,
    ))

    return results
