#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

/**
 * Pure C++ (UE-independent) voyage mathematics for WAVE CREST Phase 17.
 * Compiles with both UE 5.8 MSVC and Linux g++ -std=c++20 -Wall -Wextra -Werror.
 */
namespace VoyageMath
{
	static constexpr int32_t kMaxItineraryPorts = 7;
	static constexpr double kDefaultFullTankRangeNm = 9000.0;
	static constexpr double kDefaultRefCruiseKn = 18.0;
	static constexpr double kKmPerNm = 1.852;
	static constexpr double kMinHotelLoadFactor = 0.15;

	struct FLegMetrics
	{
		double DistanceKm = 0.0;
		double PlannedHours = 0.0;
		double ActualHours = 0.0;
		double MaxWindKn = 0.0;
		double MaxWaveM = 0.0;
		bool bHadStorm = false;
		bool bHadFog = false;
		double AvgComfort = 100.0;
	};

	struct FLegEvaluation
	{
		double DistanceMul = 1.0;
		double EtaMul = 1.0;
		double WeatherMul = 1.0;
		double ComfortScore = 1.0;
		double CombinedRewardMul = 1.0;
		int32_t Stars = 1;
	};

	inline double NormalizeDeg360(double Deg)
	{
		if (!std::isfinite(Deg))
		{
			return 0.0;
		}
		double R = std::fmod(Deg, 360.0);
		if (R < 0.0)
		{
			R += 360.0;
		}
		if (R >= 360.0 || R == 0.0)
		{
			R = 0.0;
		}
		return R;
	}

	inline double ShortestAngleDeltaDeg(double FromDeg, double ToDeg)
	{
		if (!std::isfinite(FromDeg) || !std::isfinite(ToDeg))
		{
			return 0.0;
		}
		double D = NormalizeDeg360(ToDeg) - NormalizeDeg360(FromDeg);
		if (D > 180.0)
		{
			D -= 360.0;
		}
		if (D <= -180.0)
		{
			D += 360.0;
		}
		return (D == 0.0) ? 0.0 : D;
	}

	inline double ComputeSkipYawDeg(double CurrentYawDeg, double TargetHeadingDeg, double DeltaSec, double MaxTurnDegPerSec)
	{
		if (!std::isfinite(CurrentYawDeg))
		{
			return 0.0;
		}
		const double Cur = NormalizeDeg360(CurrentYawDeg);
		if (!std::isfinite(TargetHeadingDeg) || !std::isfinite(DeltaSec) || DeltaSec <= 0.0 ||
			!std::isfinite(MaxTurnDegPerSec) || MaxTurnDegPerSec <= 0.0)
		{
			return Cur;
		}
		const double Delta = ShortestAngleDeltaDeg(Cur, TargetHeadingDeg);
		const double MaxStep = MaxTurnDegPerSec * DeltaSec;
		const double Step = std::clamp(Delta, -MaxStep, MaxStep);
		return NormalizeDeg360(Cur + Step);
	}

	/**
	 * Open-sea fuel consumption (% of full tank) for DistanceNm travelled at SpeedKn.
	 * Cubic propeller law in time (~ (Speed/Ref)^3 * Hours) is equivalent to quadratic in distance:
	 *   (DistanceNm / FullTankRangeNm) * 100 * max(kMinHotelLoadFactor, (SpeedKn / RefCruiseKn)^2) * EngineFuelFactor.
	 * Intentionally unclamped at 100% so long-leg estimates can warn when a refuelling port call is needed.
	 */
	inline double ComputeOpenSeaFuelBurnPct(
		double DistanceNm,
		double SpeedKn,
		double RefCruiseKn = kDefaultRefCruiseKn,
		double FullTankRangeNm = kDefaultFullTankRangeNm,
		double EngineFuelFactor = 1.0)
	{
		if (!std::isfinite(DistanceNm) || DistanceNm <= 0.0 ||
			!std::isfinite(FullTankRangeNm) || FullTankRangeNm <= 0.0 ||
			!std::isfinite(EngineFuelFactor) || EngineFuelFactor <= 0.0)
		{
			return 0.0;
		}
		const double SafeRefKn = (std::isfinite(RefCruiseKn) && RefCruiseKn > 0.1) ? RefCruiseKn : kDefaultRefCruiseKn;
		const double SafeSpeedKn = (std::isfinite(SpeedKn) && SpeedKn > 0.0) ? SpeedKn : 0.0;
		const double Ratio = SafeSpeedKn / SafeRefKn;
		const double PropFactor = std::max(kMinHotelLoadFactor, Ratio * Ratio);
		const double Burn = (DistanceNm / FullTankRangeNm) * 100.0 * PropFactor * EngineFuelFactor;
		return std::isfinite(Burn) ? std::max(0.0, Burn) : 0.0;
	}

	inline double EstimateLegFuelPct(
		double DistanceKm,
		double CruiseKn = kDefaultRefCruiseKn,
		double FullTankRangeNm = kDefaultFullTankRangeNm,
		double EngineFuelFactor = 1.0)
	{
		if (!std::isfinite(DistanceKm) || DistanceKm <= 0.0)
		{
			return 0.0;
		}
		return ComputeOpenSeaFuelBurnPct(DistanceKm / kKmPerNm, CruiseKn, kDefaultRefCruiseKn, FullTankRangeNm, EngineFuelFactor);
	}

	/**
	 * Evaluates a completed voyage leg across distance, ETA adherence, worst weather, and passenger comfort.
	 * CombinedRewardMul intentionally excludes ComfortScore because BP_CruiseShip::GrantReward()
	 * already multiplies reward by (Comfort * 0.004 + 0.6).
	 */
	inline FLegEvaluation EvaluateLeg(const FLegMetrics& M)
	{
		FLegEvaluation Out;

		const double DistKm = (std::isfinite(M.DistanceKm) && M.DistanceKm > 0.0) ? M.DistanceKm : 0.0;
		const double PlannedH = (std::isfinite(M.PlannedHours) && M.PlannedHours > 0.0) ? M.PlannedHours : 0.0;
		const double ActualH = (std::isfinite(M.ActualHours) && M.ActualHours >= 0.0) ? M.ActualHours : PlannedH;
		const double MaxWind = (std::isfinite(M.MaxWindKn) && M.MaxWindKn > 0.0) ? M.MaxWindKn : 0.0;
		const double MaxWave = (std::isfinite(M.MaxWaveM) && M.MaxWaveM > 0.0) ? M.MaxWaveM : 0.0;
		const double Comfort = std::isfinite(M.AvgComfort) ? std::clamp(M.AvgComfort, 0.0, 100.0) : 100.0;

		const double DistNm = DistKm / kKmPerNm;
		Out.DistanceMul = std::clamp(1.0 + 0.55 * std::log1p(DistNm / 400.0), 1.0, 4.0);

		if (PlannedH <= 1e-6)
		{
			Out.EtaMul = 1.0;
		}
		else
		{
			const double RelErr = (ActualH - PlannedH) / PlannedH;
			if (std::abs(RelErr) <= 0.10)
			{
				Out.EtaMul = 1.15;
			}
			else if (RelErr < -0.10)
			{
				Out.EtaMul = 1.05;
			}
			else
			{
				Out.EtaMul = std::clamp(1.0 - 0.625 * (RelErr - 0.10), 0.75, 1.0);
			}
		}

		double Wx = 1.0;
		if (MaxWind >= 34.0)
		{
			Wx += 0.25;
		}
		else if (MaxWind >= 22.0)
		{
			Wx += 0.10;
		}
		if (MaxWave >= 4.0)
		{
			Wx += 0.20;
		}
		else if (MaxWave >= 2.5)
		{
			Wx += 0.08;
		}
		if (M.bHadStorm)
		{
			Wx += 0.15;
		}
		if (M.bHadFog)
		{
			Wx += 0.10;
		}
		Out.WeatherMul = std::clamp(Wx, 1.0, 1.60);

		Out.ComfortScore = Comfort / 100.0;
		Out.CombinedRewardMul = std::clamp(Out.DistanceMul * Out.EtaMul * Out.WeatherMul, 0.5, 6.0);

		const double EtaNorm = std::clamp((Out.EtaMul - 0.75) / (1.15 - 0.75), 0.0, 1.0);
		const double WeatherBonus = (Out.WeatherMul >= 1.2 && Out.ComfortScore >= 0.6) ? 0.05 : 0.0;
		const double Score = 0.5 * Out.ComfortScore + 0.5 * EtaNorm + WeatherBonus;
		Out.Stars = (Score >= 0.75) ? 3 : (Score >= 0.45 ? 2 : 1);

		return Out;
	}
}
