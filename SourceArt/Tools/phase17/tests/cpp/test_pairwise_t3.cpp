#include "VoyageMath.h"

#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr double kKmPerNm = 1.852;

struct CaseDef {
    std::string id;
    std::function<bool(std::string&)> fn;
};

// P1: Multi-leg itinerary + per-leg subtotal reward + auto-refuel on berth
bool CaseMultiLegSubtotalAndRefuel(std::string& msg) {
    const std::vector<double> legKm = {2400.0, 4800.0, 1500.0};
    double fuelPct = 100.0;
    double totalRewardMul = 0.0;

    for (size_t i = 0; i < legKm.size(); ++i) {
        double burn = VoyageMath::EstimateLegFuelPct(
            legKm[i], VoyageMath::kDefaultRefCruiseKn,
            VoyageMath::kDefaultFullTankRangeNm, 1.0);
        if (!std::isfinite(burn) || burn <= 0.0) {
            msg = "invalid burn on leg " + std::to_string(i);
            return false;
        }
        fuelPct = std::max(0.0, fuelPct - burn);
        if (fuelPct >= 100.0) {
            msg = "fuel did not decrease on leg " + std::to_string(i);
            return false;
        }

        double plannedHrs = (legKm[i] / kKmPerNm) / VoyageMath::kDefaultRefCruiseKn;
        VoyageMath::FLegMetrics m{legKm[i], plannedHrs, plannedHrs * 1.02, 14.0, 1.2, false, false, 88.0};
        auto eval = VoyageMath::EvaluateLeg(m);
        if (!std::isfinite(eval.CombinedRewardMul) || eval.CombinedRewardMul <= 0.0 ||
            eval.Stars < 1 || eval.Stars > 3) {
            msg = "invalid subtotal evaluation on leg " + std::to_string(i);
            return false;
        }
        totalRewardMul += eval.CombinedRewardMul;

        // Auto-refuel on berthing at intermediate/final port
        fuelPct = 100.0;
    }

    if (totalRewardMul <= 0.0 || fuelPct != 100.0) {
        msg = "multi-leg subtotal/refuel invariant broken";
        return false;
    }
    msg = "3 legs evaluated, sumMul=" + std::to_string(totalRewardMul) + ", finalFuel=100%";
    return true;
}

// P2: Skip-mode heading turn + cubic fuel burn across speed regimes
bool CaseSkipSteeringAndCubicFuel(std::string& msg) {
    double yaw = 350.0;
    const double target = 20.0;
    double fuelSlow = 100.0;
    double fuelFast = 100.0;

    for (int step = 0; step < 10; ++step) {
        yaw = VoyageMath::ComputeSkipYawDeg(yaw, target, 0.5, 10.0);
        double distSlowNm = 14.0 * (1.0 / 60.0); // 1 min at 14 kn
        double distFastNm = 22.0 * (1.0 / 60.0); // 1 min at 22 kn
        fuelSlow -= VoyageMath::ComputeOpenSeaFuelBurnPct(
            distSlowNm, 14.0, VoyageMath::kDefaultRefCruiseKn,
            VoyageMath::kDefaultFullTankRangeNm, 1.0);
        fuelFast -= VoyageMath::ComputeOpenSeaFuelBurnPct(
            distFastNm, 22.0, VoyageMath::kDefaultRefCruiseKn,
            VoyageMath::kDefaultFullTankRangeNm, 1.0);
    }

    double err = std::fabs(VoyageMath::ShortestAngleDeltaDeg(yaw, target));
    if (err > 0.1) {
        msg = "skip yaw failed to converge across 350->20, err=" + std::to_string(err);
        return false;
    }
    double burnSlow = 100.0 - fuelSlow;
    double burnFast = 100.0 - fuelFast;
    // Cubic in time: (22/14)^3 ≈ 3.88
    double timeRatio = burnFast / burnSlow;
    if (!(timeRatio >= 3.2 && timeRatio <= 4.6)) {
        msg = "cubic time burn ratio (22/14)^3 expected ~3.88, got " + std::to_string(timeRatio);
        return false;
    }
    msg = "yaw converged to " + std::to_string(yaw) + ", cubicRatio=" + std::to_string(timeRatio);
    return true;
}

// P3: Bad weather + comfort drop + ETA delay + EvaluateLeg
bool CaseBadWeatherComfortDelayEval(std::string& msg) {
    VoyageMath::FLegMetrics smooth{2500.0, 75.0, 74.0, 8.0, 0.6, false, false, 95.0};
    VoyageMath::FLegMetrics roughDelayed{2500.0, 75.0, 105.0, 45.0, 5.5, true, true, 42.0};

    auto eSmooth = VoyageMath::EvaluateLeg(smooth);
    auto eRough = VoyageMath::EvaluateLeg(roughDelayed);

    if (!(eSmooth.EtaMul > eRough.EtaMul)) {
        msg = "delayed rough leg must have lower EtaMul than on-time smooth leg";
        return false;
    }
    if (!(eSmooth.ComfortScore > eRough.ComfortScore)) {
        msg = "rough low-comfort leg must have lower ComfortScore";
        return false;
    }
    if (std::fabs(eSmooth.WeatherMul - eRough.WeatherMul) < 1e-4) {
        msg = "storm+fog must affect WeatherMul";
        return false;
    }
    if (!(eRough.Stars >= 1 && eRough.Stars <= 3 && eSmooth.Stars >= eRough.Stars)) {
        msg = "Stars ordering failed for smooth vs roughDelayed";
        return false;
    }
    msg = "smooth(stars=" + std::to_string(eSmooth.Stars) + ") vs roughDelayed(stars=" +
          std::to_string(eRough.Stars) + ")";
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<CaseDef> cases = {
        {"p1_multileg_subtotal_refuel", CaseMultiLegSubtotalAndRefuel},
        {"p2_skip_steering_cubic_fuel", CaseSkipSteeringAndCubicFuel},
        {"p3_weather_comfort_delay_eval", CaseBadWeatherComfortDelayEval},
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
