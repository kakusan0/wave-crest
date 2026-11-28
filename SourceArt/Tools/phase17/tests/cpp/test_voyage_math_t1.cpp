#include "VoyageMath.h"

#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace {

struct CaseDef {
    std::string id;
    std::function<bool(std::string&)> fn;
};

bool ApproxEq(double a, double b, double eps = 1e-4) {
    return std::isfinite(a) && std::isfinite(b) && std::fabs(a - b) <= eps;
}

bool AngleApproxEq(double a, double b, double eps = 1e-3) {
    double d = std::fmod(a - b + 540.0, 360.0) - 180.0;
    return std::isfinite(d) && std::fabs(d) <= eps;
}

bool CaseConstants(std::string& msg) {
    static_assert(VoyageMath::kMaxItineraryPorts == 7, "kMaxItineraryPorts must be 7");
    static_assert(VoyageMath::kDefaultFullTankRangeNm >= 8000.0 &&
                  VoyageMath::kDefaultFullTankRangeNm <= 10000.0,
                  "kDefaultFullTankRangeNm must be in [8000, 10000]");
    static_assert(VoyageMath::kDefaultRefCruiseKn == 18.0, "kDefaultRefCruiseKn must be 18.0");
    msg = "kMaxItineraryPorts=7, range=" + std::to_string(VoyageMath::kDefaultFullTankRangeNm) +
          "nm, refKn=" + std::to_string(VoyageMath::kDefaultRefCruiseKn);
    return true;
}

bool CaseEvaluateLegDistance(std::string& msg) {
    VoyageMath::FLegMetrics shortLeg{300.0, 9.0, 9.0, 8.0, 0.5, false, false, 90.0};
    VoyageMath::FLegMetrics longLeg{4500.0, 135.0, 135.0, 8.0, 0.5, false, false, 90.0};
    auto eShort = VoyageMath::EvaluateLeg(shortLeg);
    auto eLong = VoyageMath::EvaluateLeg(longLeg);
    if (!(std::isfinite(eShort.DistanceMul) && std::isfinite(eLong.DistanceMul) &&
          eShort.DistanceMul > 0.0 && eLong.DistanceMul > eShort.DistanceMul)) {
        msg = "expected longLeg.DistanceMul > shortLeg.DistanceMul > 0 (got " +
              std::to_string(eShort.DistanceMul) + " vs " + std::to_string(eLong.DistanceMul) + ")";
        return false;
    }
    if (!(eLong.CombinedRewardMul > eShort.CombinedRewardMul)) {
        msg = "expected longLeg.CombinedRewardMul > shortLeg.CombinedRewardMul";
        return false;
    }
    msg = "shortMul=" + std::to_string(eShort.DistanceMul) +
          ", longMul=" + std::to_string(eLong.DistanceMul);
    return true;
}

bool CaseEvaluateLegEta(std::string& msg) {
    VoyageMath::FLegMetrics onTime{1000.0, 30.0, 30.0, 10.0, 0.8, false, false, 88.0};
    VoyageMath::FLegMetrics delayed{1000.0, 30.0, 60.0, 10.0, 0.8, false, false, 88.0};
    auto eOn = VoyageMath::EvaluateLeg(onTime);
    auto eLate = VoyageMath::EvaluateLeg(delayed);
    if (!(std::isfinite(eOn.EtaMul) && std::isfinite(eLate.EtaMul) &&
          eOn.EtaMul > eLate.EtaMul && eLate.EtaMul > 0.0)) {
        msg = "expected onTime EtaMul > delayed EtaMul > 0 (got " +
              std::to_string(eOn.EtaMul) + " vs " + std::to_string(eLate.EtaMul) + ")";
        return false;
    }
    msg = "onTimeEtaMul=" + std::to_string(eOn.EtaMul) +
          ", delayedEtaMul=" + std::to_string(eLate.EtaMul);
    return true;
}

bool CaseEvaluateLegWeatherAndComfort(std::string& msg) {
    VoyageMath::FLegMetrics calm{1200.0, 36.0, 36.0, 6.0, 0.4, false, false, 95.0};
    VoyageMath::FLegMetrics storm{1200.0, 36.0, 36.0, 48.0, 6.5, true, true, 95.0};
    VoyageMath::FLegMetrics lowComfort{1200.0, 36.0, 36.0, 6.0, 0.4, false, false, 35.0};

    auto eCalm = VoyageMath::EvaluateLeg(calm);
    auto eStorm = VoyageMath::EvaluateLeg(storm);
    auto eLowC = VoyageMath::EvaluateLeg(lowComfort);

    if (!(std::isfinite(eCalm.WeatherMul) && std::isfinite(eStorm.WeatherMul) &&
          eCalm.WeatherMul > 0.0 && eStorm.WeatherMul > 0.0)) {
        msg = "non-finite or non-positive WeatherMul";
        return false;
    }
    if (std::fabs(eCalm.WeatherMul - eStorm.WeatherMul) < 1e-4) {
        msg = "WeatherMul did not respond to storm+fog (both " +
              std::to_string(eCalm.WeatherMul) + ")";
        return false;
    }
    if (!(eCalm.ComfortScore > eLowC.ComfortScore)) {
        msg = "ComfortScore did not respond to AvgComfort (95 -> " +
              std::to_string(eCalm.ComfortScore) + ", 35 -> " +
              std::to_string(eLowC.ComfortScore) + ")";
        return false;
    }
    if (!(eCalm.Stars >= 1 && eCalm.Stars <= 3 && eLowC.Stars >= 1 && eLowC.Stars <= 3)) {
        msg = "Stars out of [1, 3]";
        return false;
    }
    if (!(eCalm.Stars >= eLowC.Stars)) {
        msg = "expected calm high-comfort stars >= low-comfort stars";
        return false;
    }
    // CombinedRewardMul must NOT double-count BP's comfort term:
    // changing only AvgComfort (95 vs 35) must leave CombinedRewardMul invariant.
    if (!(eLowC.CombinedRewardMul > 0.0 && std::isfinite(eLowC.CombinedRewardMul))) {
        msg = "CombinedRewardMul must be positive finite";
        return false;
    }
    if (!ApproxEq(eCalm.CombinedRewardMul, eLowC.CombinedRewardMul, 1e-4)) {
        msg = "CombinedRewardMul double-counted AvgComfort (calm=" +
              std::to_string(eCalm.CombinedRewardMul) + ", lowComfort=" +
              std::to_string(eLowC.CombinedRewardMul) + ")";
        return false;
    }
    msg = "calmWeatherMul=" + std::to_string(eCalm.WeatherMul) +
          ", stormWeatherMul=" + std::to_string(eStorm.WeatherMul) +
          ", stars=" + std::to_string(eCalm.Stars);
    return true;
}

bool CaseFuelCubicLaw(std::string& msg) {
    const double refKn = VoyageMath::kDefaultRefCruiseKn;
    const double rangeNm = VoyageMath::kDefaultFullTankRangeNm;

    // Full tank range at 18 kn should consume ~100%
    double fullBurn = VoyageMath::ComputeOpenSeaFuelBurnPct(rangeNm, refKn, refKn, rangeNm, 1.0);
    if (!ApproxEq(fullBurn, 100.0, 2.0)) {
        msg = "full tank range burn at ref cruise should be ~100%, got " + std::to_string(fullBurn);
        return false;
    }

    // Cubic law in time == quadratic in distance:
    // Fixed 1000 nm: 24 kn vs 12 kn => (24/12)^2 = 4.0x burn per distance (8x per hour)
    double burn12 = VoyageMath::ComputeOpenSeaFuelBurnPct(1000.0, 12.0, refKn, rangeNm, 1.0);
    double burn24 = VoyageMath::ComputeOpenSeaFuelBurnPct(1000.0, 24.0, refKn, rangeNm, 1.0);
    if (!(burn12 > 0.0 && burn24 > 0.0)) {
        msg = "fuel burn must be positive";
        return false;
    }
    double ratio = burn24 / burn12;
    if (!(ratio >= 3.5 && ratio <= 4.5)) {
        msg = "expected ~4.0x distance burn ratio (24kn/12kn), got " + std::to_string(ratio);
        return false;
    }

    // Engine upgrade factor scales burn linearly
    double burnEco = VoyageMath::ComputeOpenSeaFuelBurnPct(1000.0, refKn, refKn, rangeNm, 0.75);
    double burnBase = VoyageMath::ComputeOpenSeaFuelBurnPct(1000.0, refKn, refKn, rangeNm, 1.0);
    if (!ApproxEq(burnEco / burnBase, 0.75, 0.05)) {
        msg = "EngineFuelFactor=0.75 should scale burn by ~0.75, got " +
              std::to_string(burnEco / burnBase);
        return false;
    }
    msg = "fullBurn=" + std::to_string(fullBurn) + "%, ratio24/12=" + std::to_string(ratio);
    return true;
}

bool CaseEstimateLegFuel(std::string& msg) {
    const double distKm = 1852.0; // exactly 1000 nm
    const double refKn = VoyageMath::kDefaultRefCruiseKn;
    const double rangeNm = VoyageMath::kDefaultFullTankRangeNm;
    double est = VoyageMath::EstimateLegFuelPct(distKm, refKn, rangeNm, 1.0);
    double direct = VoyageMath::ComputeOpenSeaFuelBurnPct(1000.0, refKn, refKn, rangeNm, 1.0);
    if (!ApproxEq(est, direct, 0.5)) {
        msg = "EstimateLegFuelPct(1852km) != ComputeOpenSeaFuelBurnPct(1000nm): " +
              std::to_string(est) + " vs " + std::to_string(direct);
        return false;
    }
    msg = "est1000nm=" + std::to_string(est) + "%";
    return true;
}

bool CaseSkipYawAndAngleDelta(std::string& msg) {
    double d1 = VoyageMath::ShortestAngleDeltaDeg(10.0, 50.0);
    double d2 = VoyageMath::ShortestAngleDeltaDeg(50.0, 10.0);
    double d3 = VoyageMath::ShortestAngleDeltaDeg(350.0, 20.0);
    if (!ApproxEq(d1, 40.0, 1e-3) || !ApproxEq(d2, -40.0, 1e-3) || !ApproxEq(d3, 30.0, 1e-3)) {
        msg = "ShortestAngleDeltaDeg mismatch: " + std::to_string(d1) + ", " +
              std::to_string(d2) + ", " + std::to_string(d3);
        return false;
    }

    // Turn from 10 deg toward 50 deg at 15 deg/s for 1.0s => 25 deg
    double nextYaw = VoyageMath::ComputeSkipYawDeg(10.0, 50.0, 1.0, 15.0);
    if (!AngleApproxEq(nextYaw, 25.0, 0.1)) {
        msg = "ComputeSkipYawDeg(10->50, 1s, 15deg/s) expected 25, got " + std::to_string(nextYaw);
        return false;
    }

    // Turn large enough to reach target exactly
    double snapped = VoyageMath::ComputeSkipYawDeg(10.0, 20.0, 2.0, 15.0);
    if (!AngleApproxEq(snapped, 20.0, 0.1)) {
        msg = "ComputeSkipYawDeg snap expected 20, got " + std::to_string(snapped);
        return false;
    }
    msg = "stepYaw=" + std::to_string(nextYaw) + ", snapped=" + std::to_string(snapped);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<CaseDef> cases = {
        {"constants", CaseConstants},
        {"eval_distance", CaseEvaluateLegDistance},
        {"eval_eta", CaseEvaluateLegEta},
        {"eval_weather_comfort", CaseEvaluateLegWeatherAndComfort},
        {"fuel_cubic_law", CaseFuelCubicLaw},
        {"estimate_leg_fuel", CaseEstimateLegFuel},
        {"skip_yaw_and_angle", CaseSkipYawAndAngleDelta},
    };

    std::string filter;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--case" && i + 1 < argc) {
            filter = argv[++i];
        }
    }

    int failures = 0;
    int ran = 0;
    for (const auto& c : cases) {
        if (!filter.empty() && c.id != filter) {
            continue;
        }
        ++ran;
        std::string msg;
        bool ok = c.fn(msg);
        if (ok) {
            std::cout << "PASS " << c.id << ": " << msg << "\n";
        } else {
            std::cout << "FAIL " << c.id << ": " << msg << "\n";
            ++failures;
        }
    }

    if (ran == 0) {
        std::cout << "FAIL unknown_case: no case matched '" << filter << "'\n";
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
