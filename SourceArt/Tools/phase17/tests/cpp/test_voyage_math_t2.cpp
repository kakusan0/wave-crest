#include "VoyageMath.h"

#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct CaseDef {
    std::string id;
    std::function<bool(std::string&)> fn;
};

bool AngleApproxEq(double a, double b, double eps = 1e-2) {
    double d = std::fmod(a - b + 540.0, 360.0) - 180.0;
    return std::isfinite(d) && std::fabs(d) <= eps;
}

bool CaseZeroDistanceEval(std::string& msg) {
    VoyageMath::FLegMetrics m{0.0, 0.0, 0.0, 0.0, 0.0, false, false, 100.0};
    auto e = VoyageMath::EvaluateLeg(m);
    if (!std::isfinite(e.DistanceMul) || !std::isfinite(e.EtaMul) ||
        !std::isfinite(e.WeatherMul) || !std::isfinite(e.ComfortScore) ||
        !std::isfinite(e.CombinedRewardMul)) {
        msg = "NaN/Inf on zero-distance leg";
        return false;
    }
    if (e.CombinedRewardMul <= 0.0 || e.Stars < 1 || e.Stars > 3) {
        msg = "invalid CombinedRewardMul or Stars on zero-distance leg";
        return false;
    }
    msg = "zero-dist eval finite, mul=" + std::to_string(e.CombinedRewardMul);
    return true;
}

bool CaseExtremeEta(std::string& msg) {
    VoyageMath::FLegMetrics veryEarly{500.0, 20.0, 5.0, 10.0, 0.5, false, false, 90.0};
    VoyageMath::FLegMetrics veryLate{500.0, 20.0, 200.0, 10.0, 0.5, false, false, 90.0};
    auto eEarly = VoyageMath::EvaluateLeg(veryEarly);
    auto eLate = VoyageMath::EvaluateLeg(veryLate);
    if (!std::isfinite(eEarly.EtaMul) || !std::isfinite(eLate.EtaMul) ||
        eEarly.EtaMul <= 0.0 || eLate.EtaMul <= 0.0) {
        msg = "non-finite or non-positive EtaMul on extreme ETA";
        return false;
    }
    if (!(eEarly.EtaMul >= eLate.EtaMul)) {
        msg = "expected veryEarly.EtaMul >= veryLate.EtaMul";
        return false;
    }
    msg = "early=" + std::to_string(eEarly.EtaMul) + ", late=" + std::to_string(eLate.EtaMul);
    return true;
}

bool CaseStormAndFogCombined(std::string& msg) {
    VoyageMath::FLegMetrics m{2000.0, 60.0, 75.0, 75.0, 12.0, true, true, 10.0};
    auto e = VoyageMath::EvaluateLeg(m);
    if (!std::isfinite(e.WeatherMul) || !std::isfinite(e.CombinedRewardMul) ||
        e.WeatherMul <= 0.0 || e.CombinedRewardMul <= 0.0 ||
        e.Stars < 1 || e.Stars > 3) {
        msg = "extreme storm+fog evaluation out of bounds";
        return false;
    }
    msg = "extreme storm+fog WeatherMul=" + std::to_string(e.WeatherMul) +
          ", stars=" + std::to_string(e.Stars);
    return true;
}

bool CaseComfortBounds(std::string& msg) {
    VoyageMath::FLegMetrics c0{1000.0, 30.0, 30.0, 10.0, 1.0, false, false, 0.0};
    VoyageMath::FLegMetrics c100{1000.0, 30.0, 30.0, 10.0, 1.0, false, false, 100.0};
    VoyageMath::FLegMetrics cNeg{1000.0, 30.0, 30.0, 10.0, 1.0, false, false, -25.0};
    VoyageMath::FLegMetrics cOver{1000.0, 30.0, 30.0, 10.0, 1.0, false, false, 150.0};
    auto e0 = VoyageMath::EvaluateLeg(c0);
    auto e100 = VoyageMath::EvaluateLeg(c100);
    auto eNeg = VoyageMath::EvaluateLeg(cNeg);
    auto eOver = VoyageMath::EvaluateLeg(cOver);
    if (!(std::isfinite(e0.ComfortScore) && std::isfinite(e100.ComfortScore) &&
          std::isfinite(eNeg.ComfortScore) && std::isfinite(eOver.ComfortScore))) {
        msg = "non-finite ComfortScore";
        return false;
    }
    if (!(e100.ComfortScore > e0.ComfortScore)) {
        msg = "ComfortScore(100) must exceed ComfortScore(0)";
        return false;
    }
    if (eNeg.ComfortScore < e0.ComfortScore - 1e-4 || eOver.ComfortScore > e100.ComfortScore + 1e-4) {
        msg = "out-of-range AvgComfort was not clamped to [0, 100]";
        return false;
    }
    msg = "c0=" + std::to_string(e0.ComfortScore) + ", c100=" + std::to_string(e100.ComfortScore);
    return true;
}

bool CaseFuelZeroAndIdleFloor(std::string& msg) {
    const double refKn = VoyageMath::kDefaultRefCruiseKn;
    const double rangeNm = VoyageMath::kDefaultFullTankRangeNm;

    double zeroDist = VoyageMath::ComputeOpenSeaFuelBurnPct(0.0, refKn, refKn, rangeNm, 1.0);
    if (!std::isfinite(zeroDist) || std::fabs(zeroDist) > 1e-6) {
        msg = "zero distance must burn 0% fuel, got " + std::to_string(zeroDist);
        return false;
    }

    const double pureQuad05 = (100.0 / rangeNm) * 100.0 * (0.5 / refKn) * (0.5 / refKn);
    double ultraLow = VoyageMath::ComputeOpenSeaFuelBurnPct(100.0, 0.5, refKn, rangeNm, 1.0);
    double zeroSpeed = VoyageMath::ComputeOpenSeaFuelBurnPct(100.0, 0.0, refKn, rangeNm, 1.0);
    double maxSpeed = VoyageMath::ComputeOpenSeaFuelBurnPct(100.0, 28.0, refKn, rangeNm, 1.0);
    if (!std::isfinite(ultraLow) || ultraLow <= pureQuad05 * 5.0) {
        msg = "ultra-low speed (0.5kn) lacks idle/hotel load floor: got " +
              std::to_string(ultraLow) + "%, pureQuad=" + std::to_string(pureQuad05) + "%";
        return false;
    }
    if (!std::isfinite(zeroSpeed) || zeroSpeed <= 0.0) {
        msg = "0 kn speed with positive distance must still apply positive hotel load floor, got " +
              std::to_string(zeroSpeed);
        return false;
    }
    if (!std::isfinite(maxSpeed) || maxSpeed <= ultraLow) {
        msg = "max speed burn must exceed ultra-low burn";
        return false;
    }
    msg = "zeroDist=0, zeroSpeed=" + std::to_string(zeroSpeed) +
          "%, ultraLow(0.5kn)=" + std::to_string(ultraLow) +
          "%, max(28kn)=" + std::to_string(maxSpeed) + "%";
    return true;
}

bool CaseFuelThresholdsAndFactors(std::string& msg) {
    const double refKn = VoyageMath::kDefaultRefCruiseKn;
    const double rangeNm = VoyageMath::kDefaultFullTankRangeNm;

    double bNegDist = VoyageMath::ComputeOpenSeaFuelBurnPct(-50.0, refKn, refKn, rangeNm, 1.0);
    if (!std::isfinite(bNegDist) || bNegDist < 0.0) {
        msg = "negative distance produced negative or non-finite fuel burn";
        return false;
    }

    // 15% warning threshold leg vs 100% tank
    double est15 = VoyageMath::EstimateLegFuelPct(rangeNm * 0.15 * 1.852, refKn, rangeNm, 1.0);
    if (!std::isfinite(est15) || std::fabs(est15 - 15.0) > 1.5) {
        msg = "15% range leg should estimate ~15% fuel, got " + std::to_string(est15);
        return false;
    }
    msg = "negDist=" + std::to_string(bNegDist) + ", est15=" + std::to_string(est15) + "%";
    return true;
}

bool CaseHeadingWrapAnd180(std::string& msg) {
    double d1 = VoyageMath::ShortestAngleDeltaDeg(359.0, 1.0);
    double d2 = VoyageMath::ShortestAngleDeltaDeg(1.0, 359.0);
    double d180 = VoyageMath::ShortestAngleDeltaDeg(0.0, 180.0);
    double dNeg = VoyageMath::ShortestAngleDeltaDeg(-10.0, 10.0);

    if (std::fabs(d1 - 2.0) > 1e-3 || std::fabs(d2 + 2.0) > 1e-3) {
        msg = "359<->1 wrap failed: " + std::to_string(d1) + ", " + std::to_string(d2);
        return false;
    }
    if (std::fabs(std::fabs(d180) - 180.0) > 1e-3) {
        msg = "0->180 delta must have |delta|==180, got " + std::to_string(d180);
        return false;
    }
    if (std::fabs(dNeg - 20.0) > 1e-3) {
        msg = "negative angle delta (-10->10) expected +20, got " + std::to_string(dNeg);
        return false;
    }

    double yWrap = VoyageMath::ComputeSkipYawDeg(359.0, 1.0, 0.1, 10.0); // max step 1 deg => 0 deg
    if (!AngleApproxEq(yWrap, 0.0, 0.1)) {
        msg = "ComputeSkipYawDeg 359->1 step 1deg expected 0, got " + std::to_string(yWrap);
        return false;
    }
    msg = "359->1 wrap=" + std::to_string(yWrap) + ", d180=" + std::to_string(d180);
    return true;
}

bool CaseSkipYawZeroDeltaAndHugeRate(std::string& msg) {
    double y0 = VoyageMath::ComputeSkipYawDeg(123.5, 250.0, 0.0, 15.0);
    if (!AngleApproxEq(y0, 123.5, 1e-2)) {
        msg = "DeltaSec==0 must preserve CurrentYawDeg, got " + std::to_string(y0);
        return false;
    }

    double yHuge = VoyageMath::ComputeSkipYawDeg(10.0, 275.0, 1.0, 10000.0);
    if (!AngleApproxEq(yHuge, 275.0, 1e-2)) {
        msg = "huge MaxTurnDegPerSec must snap to target 275, got " + std::to_string(yHuge);
        return false;
    }

    double yNeg = VoyageMath::ComputeSkipYawDeg(-45.0, 45.0, 1.0, 20.0);
    if (!AngleApproxEq(yNeg, 335.0, 0.2)) {
        msg = "negative CurrentYawDeg (-45->45, +20deg) expected 335/-25, got " +
              std::to_string(yNeg);
        return false;
    }
    msg = "y0=" + std::to_string(y0) + ", yHuge=" + std::to_string(yHuge) +
          ", yNeg=" + std::to_string(yNeg);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<CaseDef> cases = {
        {"zero_distance_eval", CaseZeroDistanceEval},
        {"extreme_eta", CaseExtremeEta},
        {"storm_fog_combined", CaseStormAndFogCombined},
        {"comfort_bounds", CaseComfortBounds},
        {"fuel_zero_and_idle", CaseFuelZeroAndIdleFloor},
        {"fuel_thresholds_factors", CaseFuelThresholdsAndFactors},
        {"heading_wrap_180", CaseHeadingWrapAnd180},
        {"skip_yaw_zero_huge_neg", CaseSkipYawZeroDeltaAndHugeRate},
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
