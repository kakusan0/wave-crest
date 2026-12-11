// Phase 20c: unit tests for the diving maths in Source/MyProject/SubmarineMath.h (no engine needed).
// Build (Windows, VS developer prompt): cl /EHsc /std:c++17 /I ..\..\..\..\Source\MyProject test_submarine_math.cpp
#include "SubmarineMath.h"
#include <cmath>
#include <cstdio>

using namespace SubmarineMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

int main()
{
	// depth orders step through the stops and stay in range
	CHECK(NextDepthStop(0.f, +1) == 18.f);
	CHECK(NextDepthStop(18.f, +1) == 40.f);
	CHECK(NextDepthStop(490.f, +1) == 490.f);   // the deepest stop is the test depth
	CHECK(NextDepthStop(250.f, +1) == 350.f);
	CHECK(TestDepthM < CrushDepthM && std::fabs(TestDepthM / CrushDepthM - 2.f / 3.f) < 0.02f);
	CHECK(NextDepthStop(40.f, -1) == 18.f);
	CHECK(NextDepthStop(18.f, -1) == 0.f);
	CHECK(NextDepthStop(0.f, -1) == 0.f);
	CHECK(NextDepthStop(25.f, -1) == 18.f);   // between stops: the next one in that direction

	// planes need way on the boat
	CHECK(PlaneEffect(0.f) == 0.f);
	CHECK(PlaneEffect(10.f * KnToMs) == 1.f);
	CHECK(std::fabs(PlaneEffect(2.5f * KnToMs) - 0.5f) < 1e-4f);

	// dive angle: bow down to go deeper, bow up to rise, limited, reversed astern, none on the order
	CHECK(CommandDivePitchDeg(0.f, 100.f, 5.f) == MaxDivePitchDeg);
	CHECK(CommandDivePitchDeg(100.f, 0.f, 5.f) == -MaxDivePitchDeg);
	CHECK(CommandDivePitchDeg(50.f, 50.f, 5.f) == 0.f);
	CHECK(CommandDivePitchDeg(0.f, 100.f, -2.f) == -MaxDivePitchDeg);
	CHECK(CommandDivePitchDeg(40.f, 44.f, 5.f) > 0.f && CommandDivePitchDeg(40.f, 44.f, 5.f) < MaxDivePitchDeg);

	// the hull follows the command at a limited rate, and not at all when stopped
	CHECK(StepDivePitch(0.f, 15.f, 10.f, 1.f) == 2.f);
	CHECK(StepDivePitch(0.f, 15.f, 0.f, 1.f) == 0.f);

	// tanks: flood to leave the surface, blow to come up, emergency blow fast, trim small
	CHECK(BallastRateMs(0.f, 18.f, false) > 0.f);
	CHECK(BallastRateMs(50.f, 0.f, false) < 0.f);
	CHECK(BallastRateMs(50.f, 80.f, true) == -3.f);
	CHECK(BallastRateMs(0.f, 0.f, false) == 0.f);
	CHECK(std::fabs(BallastRateMs(100.f, 300.f, false)) <= 0.25f);

	// depth rate: along the pitched axis plus the tanks
	CHECK(std::fabs(DepthRateMs(10.f, 30.f, 0.f) - 5.f) < 1e-3f);
	CHECK(DepthRateMs(0.f, 15.f, 0.25f) == 0.25f);

	// waves fade with depth
	CHECK(WaveInfluence(0.f) == 1.f);
	CHECK(WaveInfluence(40.f) < 0.05f);

	// a simulated dive from the surface to 80 m at full speed settles near the order without passing the floor of the
	// safe depth, and blowing brings it back to the surface
	float Depth = 0.f, Pitch = 0.f;
	const float Speed = MaxSubmergedKn * KnToMs;
	for (int I = 0; I < 6000; ++I)
	{
		const float Dt = 0.05f;
		Pitch = StepDivePitch(Pitch, CommandDivePitchDeg(Depth, 80.f, Speed), Speed, Dt);
		Depth += DepthRateMs(Speed, Pitch, BallastRateMs(Depth, 80.f, false)) * Dt;
		if (Depth < 0.f) { Depth = 0.f; }
	}
	CHECK(std::fabs(Depth - 80.f) < 2.f);
	CHECK(std::fabs(Pitch) < 2.f);
	for (int I = 0; I < 6000; ++I)
	{
		const float Dt = 0.05f;
		Pitch = StepDivePitch(Pitch, -MaxDivePitchDeg, Speed, Dt);
		Depth += DepthRateMs(Speed, Pitch, BallastRateMs(Depth, 0.f, true)) * Dt;
		if (Depth < 0.f) { Depth = 0.f; }
	}
	CHECK(Depth == 0.f);

	// 20i: escort detection range & enemy torpedo decoy preference
	// 20j: realistic detection
	CHECK(SubNoiseDb(4.f, 100.f) == 0.f);
	CHECK(SubNoiseDb(16.f, 100.f) > SubNoiseDb(10.f, 100.f));
	CHECK(SubNoiseDb(16.f, 20.f) > SubNoiseDb(16.f, 300.f));          // cavitates shallow, not deep
	CHECK(std::fabs(PassiveExcessDb(1500.f, 5.f, 100.f, 150.f, 9.f, 0.f, 0.f)) < 1.5f);   // quiet: ~1.5 km
	{
		const float E15 = PassiveExcessDb(5000.f, 15.f, 150.f, 300.f, 9.f, 0.f, 0.f);
		CHECK(E15 > -2.f && E15 < 2.f);                                // 15 kn: ~5 km
	}
	CHECK(PassiveExcessDb(15000.f, 26.f, 60.f, 150.f, 9.f, 0.f, 0.f) > 0.f);   // flank speed and cavitating: far
	CHECK(PassiveExcessDb(1500.f, 5.f, 200.f, 120.f, 9.f, 0.f, 0.f) < -6.f);   // below the layer
	CHECK(PassiveExcessDb(1500.f, 5.f, 200.f, 120.f, 20.f, 0.f, 0.f) < PassiveExcessDb(1500.f, 5.f, 200.f, 120.f, 9.f, 0.f, 0.f) - 15.f);   // sprinting escort
	CHECK(PassiveExcessDb(3000.f, 12.f, 100.f, 150.f, 9.f, 1.f, 1.f) < PassiveExcessDb(3000.f, 12.f, 100.f, 150.f, 9.f, 0.f, 0.f) - 15.f);  // storm and rain
	CHECK(DetectHazardPerS(0.f) > 0.1f && DetectHazardPerS(0.f) < 0.15f);
	CHECK(DetectHazardPerS(-15.f) < 0.002f);
	CHECK(ChanceIn(0.f, 10.f) == 0.f && ChanceIn(1.f, 10.f) > 0.99f);
	CHECK(ActiveRangeM(true, 0.f) < ActiveRangeM(false, 0.f));
	CHECK(PingChance(5000.f, 9000.f) == 0.8f && PingChance(12000.f, 9000.f) == 0.f && PingChance(10000.f, 9000.f) > 0.f);
	CHECK(ExposureHazardPerS(15000.f, 0.f, 0.f, false, false) > 0.2f);   // surfaced: radar
	CHECK(ExposureHazardPerS(15000.f, 150.f, 0.f, false, false) == 0.f); // deep and quiet: nothing
	CHECK(ExposureHazardPerS(15000.f, 150.f, 0.f, true, false) > 0.4f);  // own ping
	CHECK(ExposureHazardPerS(15000.f, 150.f, 0.f, false, true) > 0.2f);  // launch transient
	CHECK(LayerDepthFor(0.f, 0.f) == 60.f && LayerDepthFor(1.f, 1.f) == 240.f);
	CHECK(EnemyTorpPrefersDecoy(400.f, 350.f, 20.f));
	CHECK(EnemyTorpPrefersDecoy(300.f, 800.f, 8.f));
	CHECK(!EnemyTorpPrefersDecoy(300.f, 800.f, 22.f));
	CHECK(!EnemyTorpPrefersDecoy(300.f, 1500.f, 6.f));

	// hull damage patterns: underwater blast (with depth amplification), deep pressure, collisions, grounding, speed loss
	CHECK(BlastDamagePct(150.f, 120.f, 22.f) == 0.f);
	CHECK(BlastDamagePct(0.f, 120.f, 22.f) == 22.f);
	CHECK(BlastDamagePct(60.f, 120.f, 22.f) > 5.f && BlastDamagePct(60.f, 120.f, 22.f) < 12.f);
	CHECK(BlastDamagePct(60.f, 120.f, 22.f, 490.f) > BlastDamagePct(60.f, 120.f, 22.f, 0.f) * 1.49f);
	CHECK(PressureDamageRatePctS(490.f) == 0.f);
	CHECK(PressureDamageRatePctS(610.f) > 1.f && PressureDamageRatePctS(730.f) == 5.f);
	CHECK(CollisionDamagePct(3.5f) == 0.f);
	CHECK(CollisionDamagePct(16.f) > 10.f && CollisionDamagePct(28.f) == 25.f);
	CHECK(GroundingDamagePct(1.5f) == 0.f);
	CHECK(GroundingDamagePct(5.0f) > 10.f && GroundingDamagePct(8.0f) == 25.f);
	CHECK(ShipCollisionDamagePct(0.f) == 5.f);
	CHECK(ShipCollisionDamagePct(25.f) == 30.f);
	CHECK(DamageSpeedScale(100.f) == 1.f && DamageSpeedScale(50.f) == 1.f);
	CHECK(DamageSpeedScale(25.f) > 0.85f && DamageSpeedScale(0.f) == 0.75f);

	// 20k: listening
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Tanker, 14.f), 30000.f, 5.f, 50.f, 120.f, 0.f, 0.f) > 4.f);
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Tanker, 14.f), 30000.f, 5.f, 50.f, 120.f, 1.f, 1.f) < 0.f);   // a storm masks it
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Warship, 11.f), 18000.f, 5.f, 50.f, 120.f, 0.f, 0.f) > 0.f);
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Warship, 11.f), 28000.f, 5.f, 50.f, 120.f, 0.f, 0.f) < 0.f);
	CHECK(ShipSourceDb(ESonarClass::Warship, 25.f) > ShipSourceDb(ESonarClass::Warship, 11.f) + 20.f);
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Container, 20.f), 15000.f, 28.f, 50.f, 120.f, 0.f, 0.f) < 0.f);   // deaf at flank speed
	CHECK(OwnSonarExcessDb(ShipSourceDb(ESonarClass::Tanker, 14.f), 20000.f, 5.f, 200.f, 120.f, 0.f, 0.f)
		< OwnSonarExcessDb(ShipSourceDb(ESonarClass::Tanker, 14.f), 20000.f, 5.f, 50.f, 120.f, 0.f, 0.f) - 14.f);   // under the layer
	CHECK(OwnSelfNoiseDb(5.f) == 0.f && OwnSelfNoiseDb(-12.f) > 7.f);
	CHECK(ClassifyRate(1.f, true) == 0.f && ClassifyRate(12.f, false) == 1.f && ClassifyRate(12.f, true) == 2.5f);
	CHECK(ClassifyStage(7.f, 20.f, 0) == 0 && ClassifyStage(8.f, 3.f, 0) == 1);
	CHECK(ClassifyStage(30.f, 4.f, 1) == 1 && ClassifyStage(30.f, 6.f, 1) == 2 && ClassifyStage(0.f, 0.f, 2) == 2);

	// 20l: TMA. Target starts 12 km north (x), heads east (y) at 7 m/s. We go north at 4 m/s, then turn.
	{
		auto Make = [](bool bTurn, float NoiseDeg, int Seed, FTmaObs* Out, float& OwnX, float& OwnY, float Dt) {
			unsigned R = unsigned(Seed) * 2654435761u + 1u;
			float ox = 0.f, oy = 0.f;
			int N = 0;
			for (int k = 0; k <= 60; ++k)
			{
				const float t = k * Dt;
				if (k > 0)
				{
					const bool Leg2 = bTurn && t > 30.f * Dt;
					ox += (Leg2 ? 0.f : 4.f) * Dt;
					oy += (Leg2 ? -4.f : 0.f) * Dt;
				}
				const float tx = 12000.f, ty = 7.f * t;
				R = R * 1103515245u + 12345u;
				const float n = (float((R >> 8) & 0xFFFF) / 65535.f - 0.5f) * 2.f * NoiseDeg * 0.0174533f;
				Out[N].T = t; Out[N].Ox = ox; Out[N].Oy = oy;
				Out[N].BrgRad = std::atan2(ty - oy, tx - ox) + n;
				Out[N].SigmaRad = (NoiseDeg > 0.f ? NoiseDeg : 0.1f) * 0.0174533f;
				++N;
			}
			OwnX = ox; OwnY = oy;
			return N;
		};
		FTmaObs O[64];
		float ox, oy;
		int N = Make(true, 0.f, 1, O, ox, oy, 5.f);
		FTmaSolution S = SolveTma(O, N, 300.f, ox, oy);
		float TrueR = std::sqrt((12000.f - ox) * (12000.f - ox) + (2100.f - oy) * (2100.f - oy));
		CHECK(S.bOk && std::fabs(S.RangeM - TrueR) < 0.01f * TrueR);
		CHECK(std::fabs(S.Vy - 7.f) < 0.2f && std::fabs(S.Vx) < 0.2f);
		CHECK(TmaQuality(S) >= 2);
		// 0.5 deg noise, two 5-minute legs: a rough but unbiased range
		N = Make(true, 0.5f, 7, O, ox, oy, 10.f);
		S = SolveTma(O, N, 600.f, ox, oy);
		TrueR = std::sqrt((12000.f - ox) * (12000.f - ox) + (4200.f - oy) * (4200.f - oy));
		CHECK(S.bOk && std::fabs(S.RangeM - TrueR) < 0.2f * TrueR && TmaQuality(S) >= 1);
		N = Make(false, 0.5f, 7, O, ox, oy, 10.f);   // one straight leg: range not observable
		S = SolveTma(O, N, 600.f, ox, oy);
		CHECK(TmaQuality(S) == 0);
		CHECK(!SolveTma(O, 4, 20.f, ox, oy).bOk);
		CHECK(BearingSigmaDeg(0.f) == 2.f && BearingSigmaDeg(30.f) == 0.3f);
	}

	std::printf("%s (%d failures)\n", Fails ? "FAILED" : "all passed", Fails);
	return Fails ? 1 : 0;
}
