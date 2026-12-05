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
