#pragma once

#include <cmath>
#include <cstdint>

/**
 * Phase 20: the fictional submarine SSN-01 "Abyss" - engine-independent numbers and motion (unit-testable).
 * Speeds in m/s unless the name says Kn, angles in degrees.
 */
namespace SubmarineMath
{
	constexpr float KnToMs = 0.514444f;
	constexpr float MaxSurfacedKn = 14.f;      // wave-making drag keeps the boat slow on the surface
	constexpr float MaxSubmergedKn = 28.f;
	constexpr float MaxRudderDeg = 30.f;
	constexpr float MaxYawRateDegS = 1.6f;     // at full surfaced speed and full rudder
	constexpr int32_t MinOrder = -3, MaxOrder = 3;

	/** Engine order -3..+3 (full astern .. stop .. full ahead) as a share of the maximum speed. */
	inline float OrderShare(int32_t Order)
	{
		static const float Share[7] = { -0.5f, -0.3f, -0.15f, 0.f, 0.25f, 0.55f, 1.f };
		const int32_t I = Order < MinOrder ? 0 : (Order > MaxOrder ? 6 : Order - MinOrder);
		return Share[I];
	}

	inline float TargetSpeedMs(int32_t Order, bool bSurfaced)
	{
		return OrderShare(Order) * (bSurfaced ? MaxSurfacedKn : MaxSubmergedKn) * KnToMs;
	}

	/** An 8000-tonne hull: speed follows the target with a long time constant and a bounded acceleration. */
	inline float StepSpeed(float SpeedMs, float TargetMs, float Dt, float TimeConstS = 40.f, float MaxAccel = 0.12f)
	{
		float A = (TargetMs - SpeedMs) / TimeConstS;
		A = A > MaxAccel ? MaxAccel : (A < -MaxAccel ? -MaxAccel : A);
		const float Next = SpeedMs + A * Dt;
		// never overshoot the target
		return (TargetMs - SpeedMs) * (TargetMs - Next) < 0.f ? TargetMs : Next;
	}

	/** Turn rate: needs water flowing over the rudders (proportional to speed up to a reference speed). */
	inline float YawRateDegS(float SpeedMs, float RudderDeg, float RefSpeedMs = 7.2f)
	{
		float Flow = SpeedMs / RefSpeedMs;
		Flow = Flow > 1.f ? 1.f : (Flow < -1.f ? -1.f : Flow);
		return MaxYawRateDegS * (RudderDeg / MaxRudderDeg) * Flow;
	}

	/** The rudder moves toward the order at a limited rate (degrees per second). */
	inline float StepRudder(float RudderDeg, float OrderDeg, float Dt, float RateDegS = 6.f)
	{
		const float D = OrderDeg - RudderDeg;
		const float Max = RateDegS * Dt;
		return RudderDeg + (D > Max ? Max : (D < -Max ? -Max : D));
	}

	/** Pitch / roll of a floating hull from the water heights under its ends and sides (cm, positive bow up / starboard down). */
	inline float SurfacePitchDeg(float BowZ, float SternZ, float SpanCm)
	{
		return std::atan2(BowZ - SternZ, SpanCm) * 57.2957795f;
	}

	// ---- 20c: diving. Depth = depth of the hull axis below mean sea level (m), positive down.
	constexpr float SurfacedDepthM = 0.f;
	constexpr float PeriscopeDepthM = 18.f;    // the periscope / masts reach above the water
	constexpr float SubmergedFromM = 8.f;      // deeper than this the deck is under and the submerged speed applies
	// Depths of a modern nuclear attack submarine as published estimates give them (12-06 web search; the real values
	// are secret): test depth about 490 m (1,600 ft), collapse depth about 730 m (2,400 ft), i.e. test depth about
	// two-thirds of the collapse depth, as the US Navy's rule is described. The boat is fictional.
	constexpr float TestDepthM = 490.f;        // test (safe) depth: warned beyond it
	constexpr float CrushDepthM = 730.f;       // collapse depth: the boat goes no deeper (the game warns instead of losing the boat)
	constexpr float MaxDivePitchDeg = 15.f;
	constexpr float HullRadiusM = 5.4f;

	/** Depth orders R (deeper) / F (shallower) step through. */
	inline float DepthStop(int32_t I)
	{
		static const float Stops[] = { 0.f, 18.f, 40.f, 80.f, 150.f, 250.f, 350.f, 490.f };   // the last one is the test depth
		const int32_t N = int32_t(sizeof(Stops) / sizeof(Stops[0]));
		return Stops[I < 0 ? 0 : (I >= N ? N - 1 : I)];
	}
	inline int32_t NumDepthStops() { return 8; }
	/** The next order from the current one: Dir +1 deeper, -1 shallower. */
	inline float NextDepthStop(float CurrentOrderM, int32_t Dir)
	{
		if (Dir > 0)
		{
			for (int32_t I = 0; I < NumDepthStops(); ++I)
			{
				if (DepthStop(I) > CurrentOrderM + 0.5f) { return DepthStop(I); }
			}
			return DepthStop(NumDepthStops() - 1);
		}
		for (int32_t I = NumDepthStops() - 1; I >= 0; --I)
		{
			if (DepthStop(I) < CurrentOrderM - 0.5f) { return DepthStop(I); }
		}
		return 0.f;
	}

	/** How well the planes bite: water flowing over them (full from about 5 kn). */
	inline float PlaneEffect(float SpeedMs)
	{
		const float E = std::fabs(SpeedMs) / (5.f * KnToMs);
		return E > 1.f ? 1.f : E;
	}

	/** Dive angle the planesmen ask for (degrees, positive = bow down) to reach the ordered depth. Going astern the
	 *  boat moves the other way along its axis, so the angle is reversed. Near the order it eases off (no overshoot). */
	inline float CommandDivePitchDeg(float DepthM, float OrderM, float SpeedMs)
	{
		float P = (OrderM - DepthM) * 0.5f;
		P = P > MaxDivePitchDeg ? MaxDivePitchDeg : (P < -MaxDivePitchDeg ? -MaxDivePitchDeg : P);
		return SpeedMs < 0.f ? -P : P;
	}

	/** The hull's dive angle follows the command slowly (a long boat). */
	inline float StepDivePitch(float PitchDeg, float CmdDeg, float SpeedMs, float Dt, float RateDegS = 2.f)
	{
		const float Target = CmdDeg * PlaneEffect(SpeedMs);
		const float D = Target - PitchDeg;
		const float Max = RateDegS * Dt;
		return PitchDeg + (D > Max ? Max : (D < -Max ? -Max : D));
	}

	/** Vertical speed from the tanks (m/s, positive = deeper): flooding the main ballast to leave the surface, blowing it
	 *  to come up, and a little trim near the order so the boat can change depth slowly even when stopped. */
	inline float BallastRateMs(float DepthM, float OrderM, bool bEmergencyBlow)
	{
		if (bEmergencyBlow)
		{
			return DepthM > 0.f ? -3.f : 0.f;
		}
		if (OrderM <= 0.f)
		{
			return DepthM > 0.f ? -0.8f : 0.f;   // main ballast blown: up to the surface
		}
		if (DepthM < SubmergedFromM && OrderM > DepthM)
		{
			return 0.5f;                          // vents open: the boat settles below the surface
		}
		float T = (OrderM - DepthM) * 0.02f;     // trim
		return T > 0.25f ? 0.25f : (T < -0.25f ? -0.25f : T);
	}

	/** Depth change per second: the boat moving along its pitched axis, plus the tanks. */
	inline float DepthRateMs(float SpeedMs, float DivePitchDeg, float BallastMs)
	{
		return SpeedMs * std::sin(DivePitchDeg / 57.2957795f) + BallastMs;
	}

	/** How much the surface waves still move the boat at this depth (1 on the surface, ~0 below 40 m). */
	inline float WaveInfluence(float DepthM)
	{
		return DepthM <= 0.f ? 1.f : std::exp(-DepthM / 12.f);
	}

	// ---- 20i: escort destroyer detection & enemy ASW torpedo decoy logic
	constexpr float EscortMaxSpeedKn = 26.f;
	constexpr float EnemyTorpSpeedKn = 42.f;
	constexpr float EnemyTorpRangeM = 8000.f;
	constexpr float EnemyTorpDamagePct = 40.f;

	/** Range (m) at which an escort destroyer detects the submarine.
	 *  Surfaced: radar/visual 9 km. Submerged: quiet & deep is hard to hear; fast, active sonar or recent launch gives it away. */
	inline float EscortDetectRangeM(float SubSpeedKn, float SubDepthM, bool bSubActiveSonar, bool bSubFiredRecently)
	{
		float R = 0.f;
		if (SubDepthM < SubmergedFromM)
		{
			R = 9000.f;
		}
		else
		{
			const float FastNoise = SubSpeedKn > 6.f ? (SubSpeedKn - 6.f) * 260.f : 0.f;
			const float DepthShield = SubDepthM > 80.f ? (SubDepthM - 80.f) * 3.f : 0.f;
			const float ClampedShield = DepthShield > 800.f ? 800.f : DepthShield;
			R = 1800.f + FastNoise - ClampedShield;
		}
		if (bSubActiveSonar && R < 8500.f) { R = 8500.f; }
		if (bSubFiredRecently && R < 7500.f) { R = 7500.f; }
		if (R < 600.f) { R = 600.f; }
		if (R > 12000.f) { R = 12000.f; }
		return R;
	}

	/** Whether an enemy ASW torpedo homes on an active acoustic decoy instead of the submarine. */
	inline bool EnemyTorpPrefersDecoy(float DistToSubM, float DistToDecoyM, float SubSpeedKn)
	{
		if (DistToDecoyM < 0.f || DistToDecoyM > 1200.f) { return false; }
		if (DistToDecoyM < DistToSubM * 1.35f) { return true; }
		return SubSpeedKn <= 10.f && DistToDecoyM < 900.f;
	}

	/** Shockwave damage (%) from a nearby underwater explosion (e.g. enemy torpedo detonating on a decoy, or own weapon).
	 *  Decays smoothly to 0 at MaxRadiusM. Deeper water amplifies shock damage (pre-stressed hull: up to 1.5x at TestDepthM). */
	inline float BlastDamagePct(float DistM, float MaxRadiusM, float MaxDamagePct, float DepthM = 0.f)
	{
		if (DistM < 0.f || MaxRadiusM <= 0.f || DistM >= MaxRadiusM || MaxDamagePct <= 0.f) { return 0.f; }
		const float U = 1.f - DistM / MaxRadiusM;
		const float DepthRatio = DepthM > 0.f ? (DepthM / TestDepthM > 1.f ? 1.f : DepthM / TestDepthM) : 0.f;
		const float DepthMul = 1.f + 0.5f * DepthRatio;
		return MaxDamagePct * U * std::sqrt(U) * DepthMul;
	}

	/** Hull pressure damage rate (%/s) when diving past TestDepthM (490 m) toward CrushDepthM (730 m). */
	inline float PressureDamageRatePctS(float DepthM)
	{
		if (DepthM <= TestDepthM) { return 0.f; }
		const float Span = CrushDepthM - TestDepthM;
		const float U = (DepthM - TestDepthM) / (Span > 1.f ? Span : 1.f);
		const float Clamped = U > 1.f ? 1.f : U;
		return 5.f * Clamped * Clamped;
	}

	/** Impact damage (%) when striking a quay or land at speed (> 4 kn; gentle low-speed bumps cause no damage). */
	inline float CollisionDamagePct(float ImpactSpeedKn)
	{
		const float Spd = std::fabs(ImpactSpeedKn);
		if (Spd <= 4.f) { return 0.f; }
		const float U = (Spd - 4.f) / 24.f;
		const float Clamped = U > 1.f ? 1.f : U;
		return 3.f + 22.f * Clamped;
	}

	/** Seabed hard-grounding damage (%) when descending into the seabed faster than 2.0 m/s (gentle bottoming is safe). */
	inline float GroundingDamagePct(float SinkRateMs)
	{
		if (SinkRateMs <= 2.f) { return 0.f; }
		const float U = (SinkRateMs - 2.f) / 6.f;
		const float Clamped = U > 1.f ? 1.f : U;
		return 4.f + 21.f * Clamped;
	}

	/** Shallow-depth collision damage (%) when colliding with a surface ship's hull or screws (depth < 22 m). */
	inline float ShipCollisionDamagePct(float RelSpeedKn)
	{
		const float Spd = std::fabs(RelSpeedKn);
		const float U = Spd / 25.f;
		const float Clamped = U > 1.f ? 1.f : U;
		return 5.f + 25.f * Clamped;
	}

	/** Maximum speed multiplier due to flooding/hull damage (1.0 above 50% hull, down to 0.75 at 0%). */
	inline float DamageSpeedScale(float HullIntegrityPct)
	{
		if (HullIntegrityPct >= 50.f) { return 1.f; }
		const float U = HullIntegrityPct <= 0.f ? 0.f : HullIntegrityPct / 50.f;
		return 0.75f + 0.25f * U;
	}

	inline const char* OrderNameUtf8(int32_t Order)
	{
		static const char* Names[7] = {
			"\xE5\xBE\x8C\xE9\x80\xB2\xE5\x85\xA8\xE9\x80\x9F",   // 後進全速
			"\xE5\xBE\x8C\xE9\x80\xB2\xE5\x8D\x8A\xE9\x80\x9F",   // 後進半速
			"\xE5\xBE\x8C\xE9\x80\xB2\xE5\xBE\xAE\xE9\x80\x9F",   // 後進微速
			"\xE5\x81\x9C\xE6\xAD\xA2",                           // 停止
			"\xE5\x89\x8D\xE9\x80\xB2\xE5\xBE\xAE\xE9\x80\x9F",   // 前進微速
			"\xE5\x89\x8D\xE9\x80\xB2\xE5\x8D\x8A\xE9\x80\x9F",   // 前進半速
			"\xE5\x89\x8D\xE9\x80\xB2\xE5\x85\xA8\xE9\x80\x9F",   // 前進全速
		};
		const int32_t I = Order < MinOrder ? 0 : (Order > MaxOrder ? 6 : Order - MinOrder);
		return Names[I];
	}
}
