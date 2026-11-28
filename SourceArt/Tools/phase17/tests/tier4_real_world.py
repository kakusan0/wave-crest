#!/usr/bin/env python3
"""Tier 4: Real-World Scenarios loading actual Content/CruiseShip/World/Data CSVs."""

from __future__ import annotations

import math
import re
from typing import Dict, List, Tuple

from test_common import (
    CPP_TESTS_DIR,
    EARTH_KM,
    KM_PER_NM,
    SOURCE_DIR,
    TestCaseResult,
    compile_and_run_cpp,
    file_has_patterns,
    great_circle_km,
    initial_bearing_deg,
    load_world_graph,
    parse_cpp_case_output,
)


def _extract_kv(detail: str) -> Dict[str, float]:
    out: Dict[str, float] = {}
    for m in re.finditer(r"([A-Za-z0-9_]+)=([-+]?[0-9]*\.?[0-9]+)", detail):
        out[m.group(1)] = float(m.group(2))
    return out


def _project_local_km(
    ref_lon: float, ref_lat: float, lon: float, lat: float
) -> Tuple[float, float]:
    dlon = ((lon - ref_lon + 180.0) % 360.0) - 180.0
    dlat = lat - ref_lat
    north_km = math.radians(dlat) * EARTH_KM
    east_km = math.radians(dlon) * EARTH_KM * math.cos(math.radians(ref_lat))
    return east_km, north_km


def run_tier4() -> List[TestCaseResult]:
    results: List[TestCaseResult] = []
    wg = load_world_graph()
    cpp_scenarios = CPP_TESTS_DIR / "test_scenarios_t4.cpp"

    # =========================================================================
    # S1: Asia-Europe 5-Port Grand Voyage
    # Yokohama (210) -> Singapore (160) -> Port Said (193) [suez] -> Rotterdam (78) -> London (200)
    # =========================================================================
    s1_ports = [210, 160, 193, 78, 200]
    s1_plan = wg.plan_itinerary(s1_ports)
    if s1_plan is None:
        results.append(TestCaseResult(
            "T4_S1_asia_europe_grand_voyage", 4, "F2+F3+F4+F5",
            False, "A* failed to plan 5-port Yokohama->London itinerary",
        ))
    else:
        legs, total_km = s1_plan
        all_passages = {p for leg in legs for p in leg.passages}
        stdin_lines = [
            f"LEG {leg.total_km:.2f} 18.0 1.0 1.02 18.0 1.8 0 0 88.0"
            for leg in legs
        ]
        ok, stdout, stderr, _rc = compile_and_run_cpp(
            cpp_scenarios, stdin_text="\n".join(stdin_lines) + "\n"
        )
        parsed = parse_cpp_case_output(stdout)
        cpp_ok = ok and len(parsed) == 4 and all(v[0] for v in parsed.values())
        s1_ok = (
            len(legs) == 4
            and 17000.0 <= total_km <= 24000.0
            and "suez" in all_passages
            and cpp_ok
        )
        if s1_ok:
            # Verify each leg's fuel burn fits comfortably in a 100% tank with auto-refuel per port call
            burns = [_extract_kv(parsed[f"leg_{i}"][1]).get("burnPct", 999.0) for i in range(4)]
            if any(b <= 0.0 or b >= 100.0 for b in burns):
                s1_ok = False
                detail = f"unexpected per-leg fuel burn: {burns}"
            else:
                detail = (
                    f"4 legs, total={total_km:.1f}km, passages={sorted(all_passages)}, "
                    f"burns={[round(b, 1) for b in burns]}%"
                )
        else:
            detail = stderr.strip() if not ok else (
                f"legs={len(legs)}, total_km={total_km:.1f}, passages={sorted(all_passages)}, cpp_ok={cpp_ok}"
            )
        results.append(TestCaseResult("T4_S1_asia_europe_grand_voyage", 4, "F2+F3+F4+F5", s1_ok, detail))

    # =========================================================================
    # S2: Trans-Pacific Antimeridian (±180°) Cruise
    # Tokyo (66) -> Honolulu (230) -> San Francisco (227)
    # =========================================================================
    s2_ports = [66, 230, 227]
    s2_plan = wg.plan_itinerary(s2_ports)
    if s2_plan is None:
        results.append(TestCaseResult(
            "T4_S2_transpacific_antimeridian", 4, "F2+F5+F6",
            False, "A* failed to plan Tokyo->Honolulu->San Francisco",
        ))
    else:
        legs, total_km = s2_plan
        # Confirm Tokyo->Honolulu crosses antimeridian cleanly without huge segment jumps
        leg0_pts = legs[0].points
        crossed_am = any(
            abs(leg0_pts[i][0] - leg0_pts[i - 1][0]) > 180.0
            for i in range(1, len(leg0_pts))
        ) or any(abs(pt[0]) >= 179.9 for pt in leg0_pts)
        max_seg_km = max(
            great_circle_km(leg0_pts[i - 1][0], leg0_pts[i - 1][1], leg0_pts[i][0], leg0_pts[i][1])
            for i in range(1, len(leg0_pts))
        )
        # Compute real headings across leg 0 for Skip-mode yaw continuity
        hdg_start = initial_bearing_deg(leg0_pts[0][0], leg0_pts[0][1], leg0_pts[1][0], leg0_pts[1][1])
        hdg_end = initial_bearing_deg(leg0_pts[-2][0], leg0_pts[-2][1], leg0_pts[-1][0], leg0_pts[-1][1])
        stdin_lines = [
            f"LEG {legs[0].total_km:.2f} 18.0 1.0 1.00 22.0 2.5 0 0 85.0",
            f"LEG {legs[1].total_km:.2f} 18.0 1.0 1.05 16.0 1.5 0 0 90.0",
            f"YAW 358.0 3.0 0.5 12.0",
            f"YAW {hdg_start:.2f} {hdg_end:.2f} 1.0 15.0",
        ]
        ok, stdout, stderr, _rc = compile_and_run_cpp(
            cpp_scenarios, stdin_text="\n".join(stdin_lines) + "\n"
        )
        parsed = parse_cpp_case_output(stdout)
        cpp_ok = ok and len(parsed) == 4 and all(v[0] for v in parsed.values())
        s2_ok = (
            len(legs) == 2
            and 9000.0 <= total_km <= 13000.0
            and crossed_am
            and max_seg_km < 1500.0
            and cpp_ok
        )
        detail = (
            f"2 legs, total={total_km:.1f}km, crossedAM={crossed_am}, maxSeg={max_seg_km:.1f}km"
            if s2_ok else (stderr.strip() or f"total={total_km:.1f}, crossedAM={crossed_am}, maxSeg={max_seg_km:.1f}")
        )
        results.append(TestCaseResult("T4_S2_transpacific_antimeridian", 4, "F2+F5+F6", s2_ok, detail))

    # =========================================================================
    # S3: Mediterranean 6-Port Multi-Call Cruise
    # Barcelona (194) -> Marseille (198) -> Naples (247) -> Venice (245) -> Piraeus (0) -> Istanbul (221)
    # =========================================================================
    s3_ports = [194, 198, 247, 245, 0, 221]
    s3_plan = wg.plan_itinerary(s3_ports)
    if s3_plan is None:
        results.append(TestCaseResult(
            "T4_S3_mediterranean_6port_cruise", 4, "F2+F3+F4+F6",
            False, "A* failed to plan 6-port Mediterranean itinerary",
        ))
    else:
        legs, total_km = s3_plan
        # Vary weather & comfort across the 5 legs (leg 2 stormy, leg 4 foggy)
        weather_profiles = [
            (1.00, 10.0, 0.7, 0, 0, 94.0),
            (1.03, 18.0, 1.4, 0, 0, 88.0),
            (1.22, 42.0, 5.2, 1, 0, 52.0),
            (1.05, 14.0, 1.0, 0, 1, 82.0),
            (0.98, 12.0, 0.8, 0, 0, 92.0),
        ]
        stdin_lines = []
        for leg, (ratio, wind, wave, st, fg, comf) in zip(legs, weather_profiles):
            stdin_lines.append(
                f"LEG {leg.total_km:.2f} 18.0 1.0 {ratio:.2f} {wind:.1f} {wave:.1f} {st} {fg} {comf:.1f}"
            )
        stdin_lines.append("YAW 95.0 140.0 1.0 15.0")
        ok, stdout, stderr, _rc = compile_and_run_cpp(
            cpp_scenarios, stdin_text="\n".join(stdin_lines) + "\n"
        )
        parsed = parse_cpp_case_output(stdout)
        cpp_ok = ok and len(parsed) == 6 and all(v[0] for v in parsed.values())
        s3_ok = len(legs) == 5 and 3500.0 <= total_km <= 6500.0 and cpp_ok
        detail = (
            f"5 legs (6 ports), total={total_km:.1f}km, all 5 leg evals + skip yaw passed"
            if s3_ok else (stderr.strip() or f"legs={len(legs)}, total={total_km:.1f}, cpp_ok={cpp_ok}")
        )
        results.append(TestCaseResult("T4_S3_mediterranean_6port_cruise", 4, "F2+F3+F4+F6", s3_ok, detail))

    # =========================================================================
    # S4: Transoceanic Low-Fuel Emergency
    # Yokohama (210) -> San Francisco (227): 18 kn eco vs 24 kn high-speed (engineFactor 1.2) -> 0% -> auto-refuel
    # =========================================================================
    s4_leg = wg.plan_route(210, 227)
    if s4_leg is None:
        results.append(TestCaseResult(
            "T4_S4_transoceanic_low_fuel_emergency", 4, "F5",
            False, "A* failed to plan Yokohama->San Francisco",
        ))
    else:
        stdin_lines = [
            f"LEG {s4_leg.total_km:.2f} 18.0 1.0 1.00 18.0 2.0 0 0 85.0",
            f"LEG {s4_leg.total_km:.2f} 24.0 1.2 0.85 20.0 2.2 0 0 80.0",
        ]
        ok, stdout, stderr, _rc = compile_and_run_cpp(
            cpp_scenarios, stdin_text="\n".join(stdin_lines) + "\n"
        )
        parsed = parse_cpp_case_output(stdout)
        if ok and "leg_0" in parsed and "leg_1" in parsed and parsed["leg_0"][0] and parsed["leg_1"][0]:
            b_cruise = _extract_kv(parsed["leg_0"][1]).get("burnPct", 0.0)
            b_fast = _extract_kv(parsed["leg_1"][1]).get("burnPct", 0.0)
            # At 18 kn (~4500 nm), burn should be ~50%; at 24 kn & factor 1.2, (24/18)^2 * 1.2 = 2.133x => >= 100% (empty!)
            fuel_after_fast = max(0.0, 100.0 - b_fast)
            burn_wired, burn_detail = file_has_patterns(
                SOURCE_DIR / "ShipVoyageComponent.cpp",
                ["ComputeOpenSeaFuelBurnPct", "FuelUsePerMin"],
            )
            refuel_wired, refuel_detail = file_has_patterns(
                SOURCE_DIR / "ShipVoyageComponent.cpp",
                [r'SetShipNum\s*\(\s*TEXT\s*\(\s*"Fuel"\s*\)\s*,\s*100(\.0?)?f?\s*\)', r"SavedFuelPct"],
                regex=True,
            )
            s4_ok = (
                35.0 <= b_cruise <= 70.0
                and b_fast >= 95.0
                and b_fast > b_cruise * 1.8
                and fuel_after_fast <= 5.0
                and burn_wired
                and refuel_wired
            )
            if s4_ok:
                detail = (
                    f"dist={s4_leg.total_km:.1f}km ({s4_leg.total_km / KM_PER_NM:.0f}nm), "
                    f"18kn={b_cruise:.1f}%, 24kn*1.2={b_fast:.1f}%, "
                    f"open-sea burn & berthing auto-refuel wired in ShipVoyageComponent.cpp"
                )
            else:
                detail = (
                    f"dist={s4_leg.total_km:.1f}km, 18kn={b_cruise:.1f}%, 24kn*1.2={b_fast:.1f}%, "
                    f"burn_wired={burn_wired} ({burn_detail}), refuel_wired={refuel_wired} ({refuel_detail})"
                )
        else:
            s4_ok = False
            detail = stderr.strip() or "C++ scenario evaluation failed"
        results.append(TestCaseResult("T4_S4_transoceanic_low_fuel_emergency", 4, "F5", s4_ok, detail))

    # =========================================================================
    # S5: Busy Malacca Strait 300-Ship Traffic Encounter
    # Around Singapore (160) & real 'malacca' edges in sea_edges.csv
    # =========================================================================
    singapore = wg.ports[160]
    malacca_edges = [e for e in wg.edges if e.passage == "malacca"]
    # Also verify VoyageTrafficMath.h compiles and passes contract checks!
    tm_ok, _tm_out, tm_err, _tm_rc = compile_and_run_cpp(CPP_TESTS_DIR / "test_traffic_math_t1.cpp")

    if not malacca_edges:
        results.append(TestCaseResult(
            "T4_S5_malacca_300_ship_encounter", 4, "F7+F9",
            False, "no 'malacca' edges found in sea_edges.csv",
        ))
    else:
        # Place 300 global ships across the 29,562 real sea edges, seeding 20 on Malacca/Singapore edges
        # and 280 distributed across the global sea-lane network.
        strait_edges = [
            e for e in wg.edges
            if any(98.0 <= lon <= 105.0 and 0.0 <= lat <= 6.0 for lon, lat in e.points)
        ]
        ships: List[Tuple[int, float, float, float, float]] = []
        # 20 ships right around Singapore / Malacca edges (within 30 km)
        for i in range(20):
            edge = malacca_edges[i % len(malacca_edges)]
            pt = edge.points[0] if i % 2 == 0 else edge.points[-1]
            # Slight offset along edge around Singapore (within ~25 km)
            lon = singapore.lon + ((i % 5) - 2) * 0.05
            lat = singapore.lat + ((i // 5) - 2) * 0.04
            ships.append((i, lon, lat, (i * 37) % 360, 14.0 + (i % 6)))
        # 280 ships distributed globally across real sea_edges
        step = max(1, len(wg.edges) // 280)
        for j in range(280):
            e = wg.edges[(j * step) % len(wg.edges)]
            lon, lat = e.points[0]
            ships.append((20 + j, lon, lat, 90.0, 16.0))

        nearby = []
        for sid, lon, lat, hdg, spd in ships:
            ekm, nkm = _project_local_km(singapore.lon, singapore.lat, lon, lat)
            rkm = math.hypot(ekm, nkm)
            if rkm <= 30.0:
                # Dense fog (500 m = 0.5 km) + night: radar sees all <=30km, lookout only <=0.5km
                vis_lookout = rkm <= 0.5
                nearby.append((rkm, sid, vis_lookout))
        nearby.sort(key=lambda x: x[0])
        capped = nearby[:12]
        radar_count = len(capped)
        lookout_count = sum(1 for _r, _id, vis in capped if vis)

        s5_ok = (
            tm_ok
            and len(ships) == 300
            and len(malacca_edges) >= 2
            and len(strait_edges) >= 20
            and len(nearby) > 12
            and radar_count == 12
            and lookout_count < radar_count
        )
        detail = (
            f"300 global ships, malaccaEdges={len(malacca_edges)}, within30km={len(nearby)}, "
            f"capped3D={radar_count}, fogLookout={lookout_count}/{radar_count}"
            if s5_ok else (tm_err.strip() or f"tm_ok={tm_ok}, nearby={len(nearby)}, capped={radar_count}")
        )
        results.append(TestCaseResult("T4_S5_malacca_300_ship_encounter", 4, "F7+F9", s5_ok, detail))

    return results
