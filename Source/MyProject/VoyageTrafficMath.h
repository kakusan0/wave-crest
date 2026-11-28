#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

/**
 * Pure C++ (UE-independent) AI traffic mathematics for WAVE CREST Phase 17.
 * Compiles with both UE 5.8 MSVC and Linux g++ -std=c++20 -Wall -Wextra -Werror.
 */
namespace VoyageTrafficMath
{
	static constexpr int32_t kTargetGlobalShips = 300;
	static constexpr double kSpawnRadiusKm = 30.0;
	static constexpr int32_t kMaxVisible3DShips = 12;
	static constexpr double kEarthRadiusKm = 6371.0;
	static constexpr double kKmPerNm = 1.852;
	static constexpr double kPi = 3.14159265358979323846;

	enum class EShipClass : uint8_t
	{
		Container = 0,
		Tanker = 1,
		Cruise = 2
	};

	struct FAIShipState
	{
		int32_t Id = 0;
		EShipClass ShipClass = EShipClass::Container;
		double Lon = 0.0;
		double Lat = 0.0;
		double HeadingDeg = 0.0;
		double SpeedKn = 14.0;
		double LengthM = 220.0;
		int32_t EdgeIdx = -1;
		double EdgeT = 0.0;
		int8_t Dir = 1;
	};

	struct FNearbyShip
	{
		int32_t Id = 0;
		EShipClass ShipClass = EShipClass::Container;
		double RelEastKm = 0.0;
		double RelNorthKm = 0.0;
		double RangeKm = 0.0;
		double BearingDeg = 0.0;
		double HeadingDeg = 0.0;
		double SpeedKn = 0.0;
		double LengthM = 200.0;
		double CpaKm = 0.0;
		double TcpaMin = 0.0;
		bool bVisibleByLookout = false;
	};

	inline double DefaultLengthM(EShipClass C)
	{
		switch (C)
		{
		case EShipClass::Container: return 220.0;
		case EShipClass::Tanker:    return 180.0;
		case EShipClass::Cruise:    return 170.0;
		default:                    return 200.0;
		}
	}

	inline double DefaultSpeedKn(EShipClass C)
	{
		switch (C)
		{
		case EShipClass::Container: return 18.0;
		case EShipClass::Tanker:    return 13.5;
		case EShipClass::Cruise:    return 17.0;
		default:                    return 15.0;
		}
	}

	inline double WrapLonDeltaDeg(double DLon)
	{
		if (!std::isfinite(DLon))
		{
			return 0.0;
		}
		while (DLon > 180.0) { DLon -= 360.0; }
		while (DLon < -180.0) { DLon += 360.0; }
		return DLon;
	}

	inline double NormalizeDeg360(double Deg)
	{
		if (!std::isfinite(Deg))
		{
			return 0.0;
		}
		double R = std::fmod(Deg, 360.0);
		if (R < 0.0) { R += 360.0; }
		if (R >= 360.0 || R == 0.0) { R = 0.0; }
		return R;
	}

	inline void ProjectLocalKm(
		double RefLon, double RefLat,
		double Lon, double Lat,
		double& OutEastKm, double& OutNorthKm)
	{
		if (!std::isfinite(RefLon) || !std::isfinite(RefLat) || !std::isfinite(Lon) || !std::isfinite(Lat))
		{
			OutEastKm = 0.0;
			OutNorthKm = 0.0;
			return;
		}
		const double ClampedRefLat = std::clamp(RefLat, -89.9, 89.9);
		const double DLatRad = (Lat - RefLat) * (kPi / 180.0);
		const double DLonRad = WrapLonDeltaDeg(Lon - RefLon) * (kPi / 180.0);
		const double CosLat = std::cos(ClampedRefLat * (kPi / 180.0));
		OutNorthKm = DLatRad * kEarthRadiusKm;
		OutEastKm = DLonRad * kEarthRadiusKm * CosLat;
	}

	inline double ComputeBearingDeg(double EastKm, double NorthKm)
	{
		if (!std::isfinite(EastKm) || !std::isfinite(NorthKm))
		{
			return 0.0;
		}
		return NormalizeDeg360(std::atan2(EastKm, NorthKm) * (180.0 / kPi));
	}

	inline void ComputeCpaTcpa(
		double RelEastKm, double RelNorthKm,
		double PlayerHdgDeg, double PlayerKn,
		double TargetHdgDeg, double TargetKn,
		double& OutCpaKm, double& OutTcpaMin)
	{
		if (!std::isfinite(RelEastKm) || !std::isfinite(RelNorthKm))
		{
			OutCpaKm = 0.0;
			OutTcpaMin = 0.0;
			return;
		}
		const double SafePKn = (std::isfinite(PlayerKn) && PlayerKn > 0.0) ? PlayerKn : 0.0;
		const double SafeTKn = (std::isfinite(TargetKn) && TargetKn > 0.0) ? TargetKn : 0.0;
		const double PSpdKmMin = (SafePKn * kKmPerNm) / 60.0;
		const double TSpdKmMin = (SafeTKn * kKmPerNm) / 60.0;
		const double PRad = NormalizeDeg360(PlayerHdgDeg) * (kPi / 180.0);
		const double TRad = NormalizeDeg360(TargetHdgDeg) * (kPi / 180.0);

		const double VRelE = TSpdKmMin * std::sin(TRad) - PSpdKmMin * std::sin(PRad);
		const double VRelN = TSpdKmMin * std::cos(TRad) - PSpdKmMin * std::cos(PRad);
		const double VSq = VRelE * VRelE + VRelN * VRelN;
		if (VSq < 1e-12)
		{
			OutTcpaMin = 0.0;
			OutCpaKm = std::hypot(RelEastKm, RelNorthKm);
			return;
		}
		double Tcpa = -(RelEastKm * VRelE + RelNorthKm * VRelN) / VSq;
		if (Tcpa < 0.0)
		{
			Tcpa = 0.0;
		}
		const double CE = RelEastKm + VRelE * Tcpa;
		const double CN = RelNorthKm + VRelN * Tcpa;
		OutTcpaMin = Tcpa;
		OutCpaKm = std::hypot(CE, CN);
	}

	/**
	 * Visual lookout detection range (km) based on meteorological visibility (m) and solar elevation (deg).
	 * Returns 0.0 in dense zero-visibility fog; radar continues to detect ships up to kSpawnRadiusKm.
	 */
	inline double ComputeLookoutRangeKm(double VisibilityM, double SunElevDeg)
	{
		if (!std::isfinite(VisibilityM) || VisibilityM <= 0.0)
		{
			return 0.0;
		}
		const double VisKm = std::clamp(VisibilityM / 1000.0, 0.0, kSpawnRadiusKm);
		// Horizon distance for a ~35 m cruise-ship bridge eye height plus ~25 m target superstructure is ~35 km;
		// night reduces visual silhouette range (navigation lights still visible up to ~12 km in clear air).
		double LightFactor = 1.0;
		if (std::isfinite(SunElevDeg) && SunElevDeg < 2.0)
		{
			const double Night = std::clamp((2.0 - SunElevDeg) / 12.0, 0.0, 1.0);
			LightFactor = 1.0 - 0.55 * Night;
		}
		return std::clamp(VisKm * LightFactor, 0.0, kSpawnRadiusKm);
	}
}
