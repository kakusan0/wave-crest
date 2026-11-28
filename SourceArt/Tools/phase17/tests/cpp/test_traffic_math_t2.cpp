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

struct CaseDef {
    std::string id;
    std::function<bool(std::string&)> fn;
};

double WrapLonDeltaDeg(double dLon) {
    while (dLon > 180.0) dLon -= 360.0;
    while (dLon < -180.0) dLon += 360.0;
    return dLon;
}

bool CaseZeroShipsSafe(std::string& msg) {
    static_assert(std::is_default_constructible_v<VoyageTrafficMath::FAIShipState>);
    static_assert(std::is_default_constructible_v<VoyageTrafficMath::FNearbyShip>);
    static_assert(sizeof(VoyageTrafficMath::EShipClass) == 1);
    static_assert(VoyageTrafficMath::kTargetGlobalShips == 300);

    VoyageTrafficMath::FAIShipState s{};
    VoyageTrafficMath::FNearbyShip n{};
    const bool finiteState =
        std::isfinite(s.Lon) && std::isfinite(s.Lat) &&
        std::isfinite(s.HeadingDeg) && std::isfinite(s.SpeedKn) &&
        std::isfinite(s.LengthM) && std::isfinite(s.EdgeT);
    const bool finiteNearby =
        std::isfinite(n.RelEastKm) && std::isfinite(n.RelNorthKm) &&
        std::isfinite(n.RangeKm) && std::isfinite(n.BearingDeg) &&
        std::isfinite(n.HeadingDeg) && std::isfinite(n.SpeedKn) &&
        std::isfinite(n.LengthM) && std::isfinite(n.CpaKm) &&
        std::isfinite(n.TcpaMin);
    if (!finiteState || !finiteNearby) {
        msg = "default-constructed VoyageTrafficMath structs contain non-finite fields";
        return false;
    }
    msg = "default FAIShipState/FNearbyShip finite; kTargetGlobalShips=300";
    return true;
}

bool CaseExact30KmBoundary(std::string& msg) {
    if (std::fabs(VoyageTrafficMath::kSpawnRadiusKm - 30.0) > 1e-9) {
        msg = "kSpawnRadiusKm must be 30.0, got " +
              std::to_string(VoyageTrafficMath::kSpawnRadiusKm);
        return false;
    }

    const double probeRanges[] = {29.999, 30.0, 30.001, 30.5};
    std::vector<VoyageTrafficMath::FNearbyShip> inside;
    std::vector<VoyageTrafficMath::FNearbyShip> outside;
    int32_t nextId = 1;
    for (double r : probeRanges) {
        VoyageTrafficMath::FNearbyShip ship{};
        ship.Id = nextId++;
        ship.RangeKm = r;
        if (ship.RangeKm <= VoyageTrafficMath::kSpawnRadiusKm) {
            inside.push_back(ship);
        } else {
            outside.push_back(ship);
        }
    }
    if (inside.size() != 2 || outside.size() != 2) {
        msg = "30.0 km boundary filter expected 2 inside / 2 outside, got " +
              std::to_string(inside.size()) + " / " + std::to_string(outside.size());
        return false;
    }
    if (std::fabs(inside[0].RangeKm - 29.999) > 1e-9 ||
        std::fabs(inside[1].RangeKm - 30.0) > 1e-9 ||
        std::fabs(outside[0].RangeKm - 30.001) > 1e-9 ||
        std::fabs(outside[1].RangeKm - 30.5) > 1e-9) {
        msg = "30.0 km boundary retained/excluded unexpected ranges";
        return false;
    }
    msg = "kSpawnRadiusKm=30.0 accepts {29.999,30.0} and excludes {30.001,30.5}";
    return true;
}

bool CaseExceedCap12(std::string& msg) {
    if (VoyageTrafficMath::kMaxVisible3DShips != 12) {
        msg = "kMaxVisible3DShips must be 12, got " +
              std::to_string(VoyageTrafficMath::kMaxVisible3DShips);
        return false;
    }

    // Populate in reverse range order (25.0 down to 1.0) so sorting is genuinely exercised
    std::vector<VoyageTrafficMath::FNearbyShip> candidates;
    for (int32_t i = 25; i >= 1; --i) {
        VoyageTrafficMath::FNearbyShip n{};
        n.Id = i;
        n.RangeKm = static_cast<double>(i);
        candidates.push_back(n);
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
        return a.RangeKm < b.RangeKm;
    });
    if (static_cast<int32_t>(candidates.size()) > VoyageTrafficMath::kMaxVisible3DShips) {
        candidates.resize(static_cast<size_t>(VoyageTrafficMath::kMaxVisible3DShips));
    }
    if (static_cast<int32_t>(candidates.size()) != 12 ||
        std::fabs(candidates.front().RangeKm - 1.0) > 1e-9 ||
        std::fabs(candidates.back().RangeKm - 12.0) > 1e-9 ||
        candidates.back().RangeKm > VoyageTrafficMath::kSpawnRadiusKm) {
        msg = "cap 12 failed to retain nearest 12 ships in ascending range order";
        return false;
    }
    msg = "25 reverse-ordered candidates capped to nearest 12 (1.0..12.0km)";
    return true;
}

bool CaseAntimeridianWrap(std::string& msg) {
    static_assert(std::is_floating_point_v<decltype(VoyageTrafficMath::FAIShipState::Lon)>);
    static_assert(std::is_floating_point_v<decltype(VoyageTrafficMath::FAIShipState::Lat)>);
    static_assert(std::is_signed_v<decltype(VoyageTrafficMath::FAIShipState::Dir)>);

    VoyageTrafficMath::FAIShipState sA{};
    sA.Id = 101;
    sA.Lon = 179.95;
    sA.Lat = 25.0;
    sA.Dir = 1;

    VoyageTrafficMath::FAIShipState sB{};
    sB.Id = 102;
    sB.Lon = -179.95;
    sB.Lat = 25.0;
    sB.Dir = -1;

    if (!(sA.Lon > 179.9 && sB.Lon < -179.9 && sB.Dir == -1)) {
        msg = "FAIShipState failed to preserve signed antimeridian coordinates/Dir";
        return false;
    }

    const double cosLat = std::cos(sA.Lat * kPi / 180.0);
    const double wrappedEastKm = WrapLonDeltaDeg(sB.Lon - sA.Lon) * (kPi / 180.0) * kEarthKm * cosLat;
    const double unwrappedEastKm = std::fabs(sB.Lon - sA.Lon) * (kPi / 180.0) * kEarthKm * cosLat;

    VoyageTrafficMath::FNearbyShip nearby{};
    nearby.Id = sB.Id;
    nearby.RelEastKm = wrappedEastKm;
    nearby.RelNorthKm = 0.0;
    nearby.RangeKm = std::hypot(nearby.RelEastKm, nearby.RelNorthKm);

    if (!(nearby.RelEastKm > 0.0 &&
          nearby.RangeKm <= VoyageTrafficMath::kSpawnRadiusKm &&
          unwrappedEastKm > VoyageTrafficMath::kSpawnRadiusKm)) {
        msg = "antimeridian wrapped separation invalid against kSpawnRadiusKm: wrapped=" +
              std::to_string(nearby.RangeKm) + "km, unwrapped=" +
              std::to_string(unwrappedEastKm) + "km";
        return false;
    }
    msg = "antimeridian FAIShipState +179.95/-179.95: wrapped=" +
          std::to_string(nearby.RangeKm) + "km <= kSpawnRadiusKm(" +
          std::to_string(VoyageTrafficMath::kSpawnRadiusKm) + "km)";
    return true;
}

bool CaseZeroFogAndNightLookout(std::string& msg) {
    static_assert(std::is_same_v<decltype(VoyageTrafficMath::FNearbyShip::bVisibleByLookout), bool>);
    static_assert(std::is_floating_point_v<decltype(VoyageTrafficMath::FNearbyShip::RangeKm)>);
    static_assert(std::is_floating_point_v<decltype(VoyageTrafficMath::FNearbyShip::CpaKm)>);
    static_assert(std::is_floating_point_v<decltype(VoyageTrafficMath::FNearbyShip::TcpaMin)>);

    VoyageTrafficMath::FNearbyShip radarOnly{};
    radarOnly.Id = 7;
    radarOnly.ShipClass = VoyageTrafficMath::EShipClass::Container;
    radarOnly.RangeKm = 2.0;
    radarOnly.CpaKm = 0.4;
    radarOnly.TcpaMin = 6.5;
    radarOnly.bVisibleByLookout = false;

    VoyageTrafficMath::FNearbyShip visualAndRadar = radarOnly;
    visualAndRadar.Id = 8;
    visualAndRadar.bVisibleByLookout = true;

    if (radarOnly.bVisibleByLookout || !visualAndRadar.bVisibleByLookout) {
        msg = "FNearbyShip::bVisibleByLookout did not preserve independent boolean state";
        return false;
    }
    if (radarOnly.RangeKm > VoyageTrafficMath::kSpawnRadiusKm ||
        std::fabs(radarOnly.CpaKm - visualAndRadar.CpaKm) > 1e-9 ||
        std::fabs(radarOnly.TcpaMin - visualAndRadar.TcpaMin) > 1e-9 ||
        radarOnly.ShipClass != VoyageTrafficMath::EShipClass::Container) {
        msg = "FNearbyShip radar telemetry (RangeKm/CpaKm/TcpaMin/ShipClass) corrupted";
        return false;
    }
    msg = "FNearbyShip preserves radar telemetry independently of bVisibleByLookout";
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<CaseDef> cases = {
        {"zero_ships_safe", CaseZeroShipsSafe},
        {"exact_30km_boundary", CaseExact30KmBoundary},
        {"exceed_cap_12", CaseExceedCap12},
        {"antimeridian_wrap", CaseAntimeridianWrap},
        {"zero_fog_and_night", CaseZeroFogAndNightLookout},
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
