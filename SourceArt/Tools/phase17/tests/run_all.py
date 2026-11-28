#!/usr/bin/env python3
"""Unified CLI runner for WAVE CREST Phase 17 4-Tier E2E Test Suite.

Usage:
    python3 SourceArt/Tools/phase17/tests/run_all.py --all
    python3 SourceArt/Tools/phase17/tests/run_all.py --tier 1 --tier 2 -v
"""

from __future__ import annotations

import argparse
import sys
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Sequence

# Ensure sibling test modules are importable regardless of CWD
_THIS_DIR = Path(__file__).resolve().parent
if str(_THIS_DIR) not in sys.path:
    sys.path.insert(0, str(_THIS_DIR))

from test_common import TestCaseResult
from tier1_feature_coverage import run_tier1
from tier2_boundary_cases import run_tier2
from tier3_pairwise import run_tier3
from tier4_real_world import run_tier4


TIER_RUNNERS = {
    1: ("Tier 1: Feature Coverage", run_tier1),
    2: ("Tier 2: Boundary & Corner Cases", run_tier2),
    3: ("Tier 3: Cross-Feature Pairwise", run_tier3),
    4: ("Tier 4: Real-World Scenarios", run_tier4),
}


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="run_all.py",
        description="WAVE CREST Phase 17 4-Tier Requirement-Driven E2E Test Runner",
    )
    parser.add_argument(
        "--tier",
        type=int,
        choices=[1, 2, 3, 4],
        action="append",
        dest="tiers",
        help="Run a specific tier (repeatable, e.g. --tier 1 --tier 2).",
    )
    parser.add_argument(
        "--all",
        action="store_true",
        dest="run_all",
        help="Run all 4 tiers (default if no --tier is specified).",
    )
    parser.add_argument(
        "-v",
        "--verbose",
        action="store_true",
        help="Print detailed status for every individual test case.",
    )
    return parser


def print_summary(results: Sequence[TestCaseResult], verbose: bool) -> None:
    if verbose:
        print("\n--- Detailed Test Results ---")
        for r in results:
            tag = "PASS" if r.passed else "FAIL"
            print(f"[{tag}] T{r.tier} ({r.feature}) {r.test_id}: {r.detail}")
    else:
        failed = [r for r in results if not r.passed]
        if failed:
            print(f"\n--- Failed Tests ({len(failed)}) ---")
            for r in failed:
                print(f"[FAIL] T{r.tier} ({r.feature}) {r.test_id}: {r.detail}")

    # Per-tier summary table
    tier_stats: Dict[int, List[int]] = defaultdict(lambda: [0, 0])  # [pass, fail]
    feat_stats: Dict[str, List[int]] = defaultdict(lambda: [0, 0])
    for r in results:
        idx = 0 if r.passed else 1
        tier_stats[r.tier][idx] += 1
        feat_stats[r.feature][idx] += 1

    print("\n=== Per-Tier Summary ===")
    print(f"{'Tier':<34} {'PASS':>6} {'FAIL':>6} {'TOTAL':>6}")
    print("-" * 56)
    total_pass = 0
    total_fail = 0
    for t in sorted(tier_stats.keys()):
        p, f = tier_stats[t]
        total_pass += p
        total_fail += f
        label = TIER_RUNNERS[t][0]
        print(f"{label:<34} {p:>6} {f:>6} {p + f:>6}")
    print("-" * 56)
    print(f"{'OVERALL':<34} {total_pass:>6} {total_fail:>6} {total_pass + total_fail:>6}")

    print("\n=== Per-Feature Summary ===")
    print(f"{'Feature':<20} {'PASS':>6} {'FAIL':>6} {'TOTAL':>6}")
    print("-" * 42)
    def _feat_sort_key(key: str) -> tuple:
        if key.startswith("F") and key[1:].isdigit():
            return (0, int(key[1:]), key)
        return (1, 0, key)

    for feat in sorted(feat_stats.keys(), key=_feat_sort_key):
        p, f = feat_stats[feat]
        print(f"{feat:<20} {p:>6} {f:>6} {p + f:>6}")


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_arg_parser()
    args = parser.parse_args(argv)

    if args.run_all or not args.tiers:
        selected_tiers = [1, 2, 3, 4]
    else:
        selected_tiers = sorted(set(args.tiers))

    all_results: List[TestCaseResult] = []
    for t in selected_tiers:
        label, fn = TIER_RUNNERS[t]
        print(f"Running {label}...")
        tier_res = fn()
        all_results.extend(tier_res)

    print_summary(all_results, verbose=args.verbose)

    all_passed = len(all_results) > 0 and all(r.passed for r in all_results)
    return 0 if all_passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
