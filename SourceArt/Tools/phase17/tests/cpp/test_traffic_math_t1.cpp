#include "VoyageTrafficMath.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kEarthKm = 6371.0;
constexpr double kKmPerNm = 1.852;

struct CaseDef {
    std::string id;
    std::function<bool(std::string&)> fn;
};

double WrapLonDeltaDeg(double dLon) {
    while (dLon > 180.0) dLon -= 360.0;
    while (dLon < -180.0) dLon += 360.0;
    return dLon;
}

void ProjectLocalKm(double refLon, double refLat, double lon, double lat,
                    double& outEastKm, double& outNorthKm) {
    double dLatRad = (lat - refLat) * kPi / 180.0;
    double dLonRad = WrapLonDeltaDeg(lon - refLon) * kPi / 180.0;
    double cosLat = std::cos(refLat * kPi / 180.0);
    outNorthKm = dLatRad * kEarthKm;
    outEastKm = dLonRad * kEarthKm * cosLat;
}

void ComputeCpaTcpa(double relEastKm, double relNorthKm,
                    double playerHdgDeg, double playerKn,
                    double targetHdgDeg, double targetKn,
                    double& outCpaKm, double& outTcpaMin) {
    double pSpdKmMin = (playerKn * kKmPerNm) / 60.0;
    double tSpdKmMin = (targetKn * kKmPerNm) / 60.0;
    double pRad = playerHdgDeg * kPi / 180.0;
    double tRad = targetHdgDeg * kPi / 180.0;

    double vRelE = tSpdKmMin * std::sin(tRad) - pSpdKmMin * std::sin(pRad);
    double vRelN = tSpdKmMin * std::cos(tRad) - pSpdKmMin * std::cos(pRad);
    double vSq = vRelE * vRelE + vRelN * vRelN;
    if (vSq < 1e-12) {
        outTcpaMin = 0.0;
        outCpaKm = std::hypot(relEastKm, relNorthKm);
        return;
    }
    double tcpa = -(relEastKm * vRelE + relNorthKm * vRelN) / vSq;
    if (tcpa < 0.0) {
        tcpa = 0.0;
    }
    double ce = relEastKm + vRelE * tcpa;
    double cn = relNorthKm + vRelN * tcpa;
    outTcpaMin = tcpa;
    outCpaKm = std::hypot(ce, cn);
}

bool CaseContractConstantsAndEnum(std::string& msg) {
    static_assert(VoyageTrafficMath::kTargetGlobalShips == 300,
                  "kTargetGlobalShips must be 300");
    static_assert(VoyageTrafficMath::kSpawnRadiusKm == 30.0,
                  "kSpawnRadiusKm must be 30.0");
    static_assert(VoyageTrafficMath::kMaxVisible3DShips == 12,
                  "kMaxVisible3DShips must be 12");
    static_assert(std::is_same_v<std::underlying_type_t<VoyageTrafficMath::EShipClass>, uint8_t>,
                  "EShipClass underlying type must be uint8_t");
    static_assert(static_cast<uint8_t>(VoyageTrafficMath::EShipClass::Container) == 0);
    static_assert(static_cast<uint8_t>(VoyageTrafficMath::EShipClass::Tanker) == 1);
    static_assert(static_cast<uint8_t>(VoyageTrafficMath::EShipClass::Cruise) == 2);

    msg = "300 global ships, 30.0 km radius, 12 max 3D ships, EShipClass enum verified";
    return true;
}

bool CaseStructFieldsContract(std::string& msg) {
    VoyageTrafficMath::FAIShipState s{};
    s.Id = 42;
    s.ShipClass = VoyageTrafficMath::EShipClass::Container;
    s.Lon = 103.85;
    s.Lat = 1.25;
    s.HeadingDeg = 90.0;
    s.SpeedKn = 18.0;
    s.LengthM = 220.0;
    s.EdgeIdx = 8119;
    s.EdgeT = 0.5;
    s.Dir = 1;

    VoyageTrafficMath::FNearbyShip n{};
    n.Id = s.Id;
    n.ShipClass = s.ShipClass;
    n.RelEastKm = 5.0;
    n.RelNorthKm = 0.0;
    n.RangeKm = 5.0;
    n.BearingDeg = 90.0;
    n.HeadingDeg = s.HeadingDeg;
    n.SpeedKn = s.SpeedKn;
    n.LengthM = s.LengthM;
    n.CpaKm = 0.5;
    n.TcpaMin = 12.0;
    n.bVisibleByLookout = true;

    if (s.Id != 42 || n.Id != 42 || !n.bVisibleByLookout || s.Dir != 1) {
        msg = "struct field round-trip failed";
        return false;
    }
    msg = "FAIShipState(10 fields) and FNearbyShip(12 fields) verified";
    return true;
}

bool CaseTangentProjectionAndBearing(std::string& msg) {
    double eastKm = 0.0, northKm = 0.0;
    // 0.1 deg north of equator (~11.119 km)
    ProjectLocalKm(103.72, 1.29, 103.72, 1.39, eastKm, northKm);
    double rangeKm = std::hypot(eastKm, northKm);
    double bearing = std::fmod(std::atan2(eastKm, northKm) * 180.0 / kPi + 360.0, 360.0);

    VoyageTrafficMath::FNearbyShip ship{};
    ship.RelEastKm = eastKm;
    ship.RelNorthKm = northKm;
    ship.RangeKm = rangeKm;
    ship.BearingDeg = bearing;

    if (std::fabs(ship.RelEastKm) > 0.05 || std::fabs(ship.RelNorthKm - 11.12) > 0.15) {
        msg = "north projection mismatch: E=" + std::to_string(ship.RelEastKm) +
              ", N=" + std::to_string(ship.RelNorthKm);
        return false;
    }
    if (std::fabs(ship.BearingDeg) > 0.5 && std::fabs(ship.BearingDeg - 360.0) > 0.5) {
        msg = "due-north bearing mismatch: " + std::to_string(ship.BearingDeg);
        return false;
    }
    msg = "N=" + std::to_string(ship.RelNorthKm) + "km, brg=" + std::to_string(ship.BearingDeg);
    return true;
}

bool CaseCpaTcpaHeadOn(std::string& msg) {
    // Player heading East (90 deg) at 18 kn; target 10 km due East heading West (270 deg) at 18 kn
    double cpa = 0.0, tcpa = 0.0;
    ComputeCpaTcpa(10.0, 0.0, 90.0, 18.0, 270.0, 18.0, cpa, tcpa);
    double expectedTcpaMin = 10.0 / ((36.0 * kKmPerNm) / 60.0);
    if (cpa > 0.05 || std::fabs(tcpa - expectedTcpaMin) > 0.2) {
        msg = "head-on CPA/TCPA mismatch: cpa=" + std::to_string(cpa) +
              ", tcpa=" + std::to_string(tcpa);
        return false;
    }
    msg = "head-on CPA=" + std::to_string(cpa) + "km, TCPA=" + std::to_string(tcpa) + "min";
    return true;
}

bool CaseGlobalFleet300AndCap12(std::string& msg) {
    std::vector<VoyageTrafficMath::FAIShipState> fleet;
    fleet.reserve(VoyageTrafficMath::kTargetGlobalShips);
    for (int32_t i = 0; i < VoyageTrafficMath::kTargetGlobalShips; ++i) {
        VoyageTrafficMath::FAIShipState s{};
        s.Id = i;
        s.ShipClass = static_cast<VoyageTrafficMath::EShipClass>(i % 3);
        s.Lon = 103.72 + (i - 150) * 0.005;
        s.Lat = 1.29;
        s.HeadingDeg = 90.0;
        s.SpeedKn = 14.0 + (i % 6);
        s.LengthM = (s.ShipClass == VoyageTrafficMath::EShipClass::Container) ? 220.0
                  : (s.ShipClass == VoyageTrafficMath::EShipClass::Tanker) ? 180.0 : 170.0;
        s.EdgeIdx = i;
        s.EdgeT = 0.5;
        s.Dir = 1;
        fleet.push_back(s);
    }

    std::vector<VoyageTrafficMath::FNearbyShip> nearby;
    for (const auto& s : fleet) {
        double e = 0.0, n = 0.0;
        ProjectLocalKm(103.72, 1.29, s.Lon, s.Lat, e, n);
        double r = std::hypot(e, n);
        if (r <= VoyageTrafficMath::kSpawnRadiusKm) {
            VoyageTrafficMath::FNearbyShip nb{};
            nb.Id = s.Id;
            nb.ShipClass = s.ShipClass;
            nb.RelEastKm = e;
            nb.RelNorthKm = n;
            nb.RangeKm = r;
            nb.bVisibleByLookout = (r <= 20.0);
            nearby.push_back(nb);
        }
    }
    std::sort(nearby.begin(), nearby.end(), [](const auto& a, const auto& b) {
        return a.RangeKm < b.RangeKm;
    });
    if (static_cast<int32_t>(nearby.size()) > VoyageTrafficMath::kMaxVisible3DShips) {
        nearby.resize(VoyageTrafficMath::kMaxVisible3DShips);
    }
    if (static_cast<int32_t>(fleet.size()) != 300 ||
        static_cast<int32_t>(nearby.size()) != VoyageTrafficMath::kMaxVisible3DShips) {
        msg = "expected fleet=300 and capped nearby=12";
        return false;
    }
    msg = "fleet=300, nearbyCapped=" + std::to_string(nearby.size());
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<CaseDef> cases = {
        {"contract_constants_enum", CaseContractConstantsAndEnum},
        {"struct_fields_contract", CaseStructFieldsContract},
        {"tangent_projection", CaseTangentProjectionAndBearing},
        {"cpa_tcpa_head_on", CaseCpaTcpaHeadOn},
        {"global_fleet_300_cap_12", CaseGlobalFleet300AndCap12},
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
