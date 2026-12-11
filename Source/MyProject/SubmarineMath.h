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

	// ---- 20j: realistic detection (a simple sonar equation; the figures are game assumptions built on the public
	//      principles: radiated noise rises with speed and cavitation, the thermal layer hides a boat from hull sonar,
	//      a fast escort is deaf to its own noise, a ping is heard much farther than it echoes. Prompts/Phase20_Submarine.md 20j)

	/** The submarine's radiated noise above its quiet (≤6 kn) level, dB: flow noise 1.5 dB/kn over 6 kn, and the
	 *  propeller cavitating (+6 dB, then +1 dB/kn) above an inception speed that rises with depth (11 kn at the
	 *  surface, 15 kn at 100 m, 23 kn at 300 m). */
	inline float SubNoiseDb(float SpeedKn, float DepthM)
	{
		const float V = SpeedKn < 0.f ? -SpeedKn : SpeedKn;
		const float Flow = V > 6.f ? (V - 6.f) * 1.5f : 0.f;
		const float CavStart = 11.f + (DepthM > 0.f ? DepthM : 0.f) / 25.f;
		const float Cav = V > CavStart ? 6.f + (V - CavStart) : 0.f;
		return Flow + Cav;
	}

	/** Transmission loss (dB) to range RangeM: spherical spreading plus 0.8 dB/km for absorption and the rest. */
	inline float TransmissionLossDb(float RangeM)
	{
		const float R = RangeM > 1.f ? RangeM : 1.f;
		return 20.f * std::log10(R) + 0.0008f * R;
	}

	/** Loss (dB) for hull sonar at the surface hearing a boat below the thermal layer: rises over the first 30 m
	 *  under the layer to 15 dB (8 dB for a slow escort streaming its towed array, which can reach below it). */
	inline float LayerLossDb(float SubDepthM, float LayerDepthM, bool bEscortSlow)
	{
		const float Below = SubDepthM - LayerDepthM;
		if (Below <= 0.f) { return 0.f; }
		const float Full = bEscortSlow ? 8.f : 15.f;
		return Below >= 30.f ? Full : Full * Below / 30.f;
	}

	/** Sea noise (dB above calm): rougher sea (SeaState01 0 calm .. 1 storm) up to +12 dB, rain +4 dB. */
	inline float AmbientNoiseDb(float SeaState01, float Rain01)
	{
		const float S = SeaState01 < 0.f ? 0.f : (SeaState01 > 1.f ? 1.f : SeaState01);
		const float Rn = Rain01 < 0.f ? 0.f : (Rain01 > 1.f ? 1.f : Rain01);
		return 12.f * S + 4.f * Rn;
	}

	/** The escort's own noise on its sonar (dB): nothing up to 12 kn, then 2.5 dB/kn (deaf when sprinting). */
	inline float EscortSelfNoiseDb(float EscortKn)
	{
		return EscortKn > 12.f ? (EscortKn - 12.f) * 2.5f : 0.f;
	}

	/** Passive signal excess (dB) of the submarine on an escort's sonar. 0 dB = just detectable: a quiet boat
	 *  (≤6 kn) above the layer in a calm sea, to a drifting escort, at about 1.5 km. */
	inline float PassiveExcessDb(float RangeM, float SubSpeedKn, float SubDepthM, float LayerDepthM, float EscortKn, float SeaState01, float Rain01)
	{
		return 64.f + SubNoiseDb(SubSpeedKn, SubDepthM) - TransmissionLossDb(RangeM) - AmbientNoiseDb(SeaState01, Rain01)
			- EscortSelfNoiseDb(EscortKn) - LayerLossDb(SubDepthM, LayerDepthM, EscortKn <= 12.f);
	}

	/** Chance per second that a signal excess becomes a detection (a contact held, not a single blip). */
	inline float DetectHazardPerS(float ExcessDb)
	{
		return 0.25f / (1.f + std::exp(-ExcessDb / 1.5f));
	}

	/** Chance of a detection within Dt seconds at a hazard per second. */
	inline float ChanceIn(float HazardPerS, float Dt)
	{
		return 1.f - std::exp(-(HazardPerS > 0.f ? HazardPerS : 0.f) * (Dt > 0.f ? Dt : 0.f));
	}

	/** The escort's active sonar: the range at which one ping gets an echo (9 km above the layer, 3.5 km below it,
	 *  less in a rough sea), and the chance a ping at RangeM finds the boat. */
	inline float ActiveRangeM(bool bBelowLayer, float SeaState01)
	{
		const float S = SeaState01 < 0.f ? 0.f : (SeaState01 > 1.f ? 1.f : SeaState01);
		return (bBelowLayer ? 3500.f : 9000.f) * (1.f - 0.35f * S);
	}
	inline float PingChance(float RangeM, float ActiveRange)
	{
		if (RangeM <= ActiveRange) { return 0.8f; }
		if (RangeM >= ActiveRange * 1.3f) { return 0.f; }
		return 0.8f * (ActiveRange * 1.3f - RangeM) / (ActiveRange * 0.3f);
	}
	/** Counter-detection: the boat hears a ping (one way) about 2.5 times farther than the ping can find it. */
	constexpr float PingHeardFactor = 2.5f;

	/** What gives the boat away regardless of its quietness, as a chance per second: radar on a surfaced boat
	 *  (18 km in a calm sea) or on masts at periscope depth (4 km), its own active sonar (20 km), and the launch
	 *  transient of a weapon (18 km, while RecentFire runs). */
	inline float ExposureHazardPerS(float RangeM, float SubDepthM, float SeaState01, bool bSubPinging, bool bFiredRecently)
	{
		const float S = SeaState01 < 0.f ? 0.f : (SeaState01 > 1.f ? 1.f : SeaState01);
		float H = 0.f;
		if (SubDepthM < SubmergedFromM && RangeM < 18000.f * (1.f - 0.4f * S)) { H += 0.3f; }
		else if (SubDepthM < 20.f && RangeM < 4000.f * (1.f - 0.5f * S)) { H += 0.05f; }
		if (bSubPinging && RangeM < 20000.f) { H += 0.5f; }
		if (bFiredRecently && RangeM < 18000.f) { H += 0.3f; }
		return H;
	}

	/** How long an escort keeps a contact it no longer hears, and then searches the last position (datum). */
	constexpr float ContactHoldS = 60.f;
	constexpr float DatumSearchS = 480.f;

	/** The thermal layer for a stretch of open sea: 60..180 m by Random01, mixed deeper by a rough sea. */
	inline float LayerDepthFor(float Random01, float SeaState01)
	{
		const float R = Random01 < 0.f ? 0.f : (Random01 > 1.f ? 1.f : Random01);
		const float S = SeaState01 < 0.f ? 0.f : (SeaState01 > 1.f ? 1.f : SeaState01);
		return 60.f + 120.f * R + 60.f * S;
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

	// ------------------------------------------------------------------------------------------ 20k: listening
	// What our own passive sonar hears (Urick; Ross): a ship's radiated noise rises with its speed (cavitation), falls
	// with range (TransmissionLossDb), and has to stand above the sea's noise and our own flow noise. An operator first
	// hears "something" (broadband), then the blade-rate beat and the machinery lines tell the kind of ship (DEMON and
	// narrowband analysis), which takes time and a clear signal.

	enum class ESonarClass : uint8_t { Tanker, Container, Passenger, Warship, SmallCraft };

	/** The ship's noise (dB, with the detection threshold folded in) at SpeedKn. Calibrated so that a tanker at
	 *  14 kn is held at about 30 km by a quiet boat in a calm sea, and a warship patrolling at 11 kn at about 20 km.
	 *  Faster is louder: 1.5 dB/kn (a warship sprinting at 25 kn is heard from far beyond the towed array's reach). */
	inline float ShipSourceDb(ESonarClass C, float SpeedKn)
	{
		float Base = 119.5f, Ref = 14.f;
		switch (C)
		{
		case ESonarClass::Tanker: Base = 119.5f; Ref = 14.f; break;
		case ESonarClass::Container: Base = 122.f; Ref = 20.f; break;
		case ESonarClass::Passenger: Base = 118.f; Ref = 18.f; break;
		case ESonarClass::Warship: Base = 104.f; Ref = 11.f; break;
		case ESonarClass::SmallCraft: Base = 100.f; Ref = 10.f; break;
		}
		const float V = SpeedKn < 0.f ? -SpeedKn : SpeedKn;
		return Base + 1.5f * (V - Ref);
	}

	/** Our own flow noise on our sonar (dB): nothing up to 6 kn, 1.2 dB/kn to 20 kn, then 2 dB/kn more (deaf). */
	inline float OwnSelfNoiseDb(float OwnKn)
	{
		const float V = OwnKn < 0.f ? -OwnKn : OwnKn;
		return (V > 6.f ? (V - 6.f) * 1.2f : 0.f) + (V > 20.f ? (V - 20.f) * 2.f : 0.f);
	}

	/** Signal excess (dB) of a ship on our passive sonar. A contact is held above 0 dB (and kept down to -2 dB). */
	inline float OwnSonarExcessDb(float SourceDb, float RangeM, float OwnKn, float OwnDepthM, float LayerDepthM, float SeaState01, float Rain01)
	{
		return SourceDb - TransmissionLossDb(RangeM) - AmbientNoiseDb(SeaState01, Rain01) - OwnSelfNoiseDb(OwnKn)
			- LayerLossDb(OwnDepthM, LayerDepthM, false);
	}

	/** Seconds of classification gained per second: nothing below 2 dB, 0.4..1 with a clearer signal, and 2.5 times
	 *  as fast while the operator listens to it on the headphones. */
	inline float ClassifyRate(float ExcessDb, bool bListening)
	{
		if (ExcessDb < 2.f) { return 0.f; }
		const float T = (ExcessDb - 2.f) / 10.f;
		const float R = 0.4f + 0.6f * (T > 1.f ? 1.f : T);
		return bListening ? R * 2.5f : R;
	}

	/** 0 = unknown (broadband only), 1 = the kind (merchant / warship / small craft) after 8 s of listening,
	 *  2 = the type after 24 s with at least 5 dB. Never goes back while the contact is held. */
	inline int32_t ClassifyStage(float ProgressS, float ExcessDb, int32_t Was)
	{
		int32_t S = Was;
		if (S < 1 && ProgressS >= 8.f) { S = 1; }
		if (S < 2 && ProgressS >= 24.f && ExcessDb >= 5.f) { S = 2; }
		return S;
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
