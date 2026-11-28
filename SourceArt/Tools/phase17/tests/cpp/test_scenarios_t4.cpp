#include "VoyageMath.h"

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

// Reads leg specifications from stdin, one per line:
//   LEG <distKm> <cruiseKn> <engineFactor> <actualHoursRatio> <maxWindKn> <maxWaveM> <hadStorm:0|1> <hadFog:0|1> <avgComfort>
//   YAW <curYawDeg> <targetHdgDeg> <deltaSec> <maxTurnDegPerSec>
// Outputs structured PASS/FAIL lines and numeric summaries for Python Tier 4 verification.

namespace {

constexpr double kKmPerNm = 1.852;

} // namespace

int main() {
    std::string line;
    int legIndex = 0;
    int yawIndex = 0;
    int failures = 0;

    std::cout << std::fixed << std::setprecision(4);

    while (std::getline(std::cin, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        if (cmd == "LEG") {
            double distKm = 0.0, cruiseKn = 18.0, engFactor = 1.0, actualRatio = 1.0;
            double maxWind = 10.0, maxWave = 0.5, avgComfort = 90.0;
            int stormInt = 0, fogInt = 0;
            if (!(iss >> distKm >> cruiseKn >> engFactor >> actualRatio >> maxWind >> maxWave >>
                  stormInt >> fogInt >> avgComfort)) {
                std::cout << "FAIL leg_" << legIndex << ": malformed LEG input\n";
                ++failures;
                ++legIndex;
                continue;
            }
            double distNm = distKm / kKmPerNm;
            double plannedHrs = (cruiseKn > 0.0) ? (distNm / cruiseKn) : 0.0;
            double actualHrs = plannedHrs * actualRatio;

            double burnPct = VoyageMath::ComputeOpenSeaFuelBurnPct(
                distNm, cruiseKn, VoyageMath::kDefaultRefCruiseKn,
                VoyageMath::kDefaultFullTankRangeNm, engFactor);
            double estPct = VoyageMath::EstimateLegFuelPct(
                distKm, cruiseKn, VoyageMath::kDefaultFullTankRangeNm, engFactor);

            VoyageMath::FLegMetrics m{
                distKm, plannedHrs, actualHrs, maxWind, maxWave,
                stormInt != 0, fogInt != 0, avgComfort
            };
            auto eval = VoyageMath::EvaluateLeg(m);

            bool ok = std::isfinite(burnPct) && burnPct >= 0.0 &&
                      std::isfinite(estPct) && estPct >= 0.0 &&
                      std::isfinite(eval.CombinedRewardMul) && eval.CombinedRewardMul > 0.0 &&
                      eval.Stars >= 1 && eval.Stars <= 3;
            if (ok) {
                std::cout << "PASS leg_" << legIndex
                          << ": burnPct=" << burnPct
                          << " estPct=" << estPct
                          << " distMul=" << eval.DistanceMul
                          << " etaMul=" << eval.EtaMul
                          << " weatherMul=" << eval.WeatherMul
                          << " comfort=" << eval.ComfortScore
                          << " combinedMul=" << eval.CombinedRewardMul
                          << " stars=" << eval.Stars << "\n";
            } else {
                std::cout << "FAIL leg_" << legIndex << ": non-finite or out-of-range result\n";
                ++failures;
            }
            ++legIndex;
        } else if (cmd == "YAW") {
            double curYaw = 0.0, targetHdg = 0.0, dt = 0.0, maxTurn = 10.0;
            if (!(iss >> curYaw >> targetHdg >> dt >> maxTurn)) {
                std::cout << "FAIL yaw_" << yawIndex << ": malformed YAW input\n";
                ++failures;
                ++yawIndex;
                continue;
            }
            double delta = VoyageMath::ShortestAngleDeltaDeg(curYaw, targetHdg);
            double nextYaw = VoyageMath::ComputeSkipYawDeg(curYaw, targetHdg, dt, maxTurn);
            bool ok = std::isfinite(delta) && delta >= -180.0 - 1e-6 && delta <= 180.0 + 1e-6 &&
                      std::isfinite(nextYaw);
            if (ok) {
                std::cout << "PASS yaw_" << yawIndex
                          << ": delta=" << delta
                          << " nextYaw=" << nextYaw << "\n";
            } else {
                std::cout << "FAIL yaw_" << yawIndex << ": non-finite or out-of-range yaw\n";
                ++failures;
            }
            ++yawIndex;
        }
    }

    if (legIndex == 0 && yawIndex == 0) {
        std::cout << "FAIL empty_input: no LEG or YAW commands provided\n";
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
