// Phase 22: unit tests for the STOVL conversion sequence in Source/MyProject/JetStovlMath.h (no engine needed).
#include "JetStovlMath.h"
#include <cmath>
#include <cstdio>

using namespace JetStovlMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

static float W(EGroup G, float Blend, float Extra = 0.f)
{
	return GroupWeight(G, Blend, Extra, 0.f, 0.f, 0.f, false);
}

static bool Near(float A, float B, float Eps = 1e-4f)
{
	return std::fabs(A - B) < Eps;
}

int main()
{
	const EGroup Stovl[] = { EGroup::FanDoor, EGroup::FanLow, EGroup::Nozzle, EGroup::RollPost, EGroup::AuxInlet };

	// ease: ends, middle, symmetric, clamped
	CHECK(Ease(0.f) == 0.f && Ease(1.f) == 1.f && Near(Ease(0.5f), 0.5f));
	CHECK(Near(Ease(0.25f) + Ease(0.75f), 1.f));
	CHECK(Ease(-1.f) == 0.f && Ease(2.f) == 1.f);

	// the ends: everything closed at 0, everything fully open at 1 (nozzle 90 of 95 deg without Extra)
	for (EGroup G : Stovl)
	{
		CHECK(W(G, 0.f) == 0.f);
		CHECK(W(G, -0.5f) == 0.f);
	}
	CHECK(W(EGroup::FanDoor, 1.f) == 1.f && W(EGroup::FanLow, 1.f) == 1.f && W(EGroup::RollPost, 1.f) == 1.f && W(EGroup::AuxInlet, 1.f) == 1.f);
	CHECK(Near(NozzleDeg(1.f, 0.f), 90.f));
	CHECK(Near(NozzleDeg(1.f, 1.f), 95.f));
	CHECK(Near(NozzleDeg(2.f, 1.f), 95.f));
	CHECK(NozzleDeg(0.f, 1.f) == 0.f);   // Extra alone does not move a stowed nozzle

	// window edges
	CHECK(W(EGroup::FanDoor, FanDoorWin.End) == 1.f);
	CHECK(W(EGroup::FanLow, FanLowWin.Start) == 0.f && W(EGroup::FanLow, FanLowWin.End) == 1.f);
	CHECK(W(EGroup::Nozzle, NozzleWin.Start) == 0.f && Near(NozzleDeg(NozzleWin.End, 0.f), 90.f));
	CHECK(W(EGroup::RollPost, RollPostWin.Start) == 0.f && W(EGroup::RollPost, RollPostWin.End) == 1.f);
	CHECK(W(EGroup::AuxInlet, AuxInletWin.Start) == 0.f);
	CHECK(Near(NozzleDeg(0.5f, 0.f), 45.f));   // nozzle window is centred on 0.5

	// the order: door -> lower doors -> nozzle -> roll posts -> aux inlets (starts and ends in order, windows overlap)
	CHECK(FanDoorWin.Start <= FanLowWin.Start && FanLowWin.Start < NozzleWin.Start && NozzleWin.Start < RollPostWin.Start && RollPostWin.Start < AuxInletWin.Start);
	CHECK(FanDoorWin.End < FanLowWin.End && FanLowWin.End < NozzleWin.End && NozzleWin.End < RollPostWin.End && RollPostWin.End < AuxInletWin.End);
	CHECK(FanLowWin.Start < FanDoorWin.End && NozzleWin.Start < FanLowWin.End && RollPostWin.Start < NozzleWin.End && AuxInletWin.Start < RollPostWin.End);
	// snapshots at 0.2 / 0.4 / 0.6 / 0.8 (the e2e shots)
	CHECK(W(EGroup::FanDoor, 0.2f) > 0.5f && W(EGroup::FanLow, 0.2f) > 0.f && W(EGroup::Nozzle, 0.2f) == 0.f && W(EGroup::AuxInlet, 0.2f) == 0.f);
	CHECK(W(EGroup::FanDoor, 0.4f) == 1.f && W(EGroup::FanLow, 0.4f) == 1.f && NozzleDeg(0.4f, 0.f) > 10.f && NozzleDeg(0.4f, 0.f) < 45.f && W(EGroup::RollPost, 0.4f) == 0.f);
	CHECK(NozzleDeg(0.6f, 0.f) > 45.f && NozzleDeg(0.6f, 0.f) < 90.f && W(EGroup::RollPost, 0.6f) > 0.f && W(EGroup::RollPost, 0.6f) < 0.5f && W(EGroup::AuxInlet, 0.6f) == 0.f);
	CHECK(Near(NozzleDeg(0.8f, 0.f), 90.f) && W(EGroup::RollPost, 0.8f) > 0.5f && W(EGroup::AuxInlet, 0.8f) > 0.f && W(EGroup::AuxInlet, 0.8f) < 0.5f);

	// monotonic in the blend (open on the way up, close on the way down = the same curve backwards)
	for (EGroup G : Stovl)
	{
		float Prev = -1.f;
		bool bMono = true;
		for (int i = 0; i <= 1000; ++i)
		{
			const float V = W(G, i / 1000.f);
			if (V < Prev - 1e-6f || V < 0.f || V > 1.f) { bMono = false; }
			Prev = V;
		}
		CHECK(bMono);
	}

	// backwards: 1 -> 0 runs the reverse order (aux inlets close first, the fan door last)
	{
		const float B = 0.9f;   // on the way down from 1
		CHECK(W(EGroup::AuxInlet, B) < 1.f && W(EGroup::RollPost, B) == 1.f && W(EGroup::FanDoor, B) == 1.f);
		const float B2 = 0.15f;   // nearly closed
		CHECK(W(EGroup::AuxInlet, B2) == 0.f && W(EGroup::Nozzle, B2) == 0.f && W(EGroup::FanDoor, B2) > 0.f);
	}

	// the nozzle chain: every segment takes its own rot x weight, the sum is the JSON design
	{
		const float SegA = 47.5f, SegB = 47.5f;
		const float Wt = W(EGroup::Nozzle, 1.f, 1.f);
		CHECK(Near(SegA * Wt + SegB * Wt, 95.f, 1e-3f));
	}

	// timed conversion: constant speed, exact landing, both directions
	{
		float B = 0.f;
		int Steps = 0;
		while (B < 1.f && Steps < 100000) { B = StepToward(B, 1.f, DefaultConversionS, 1.f / 60.f); ++Steps; }
		CHECK(B == 1.f);
		CHECK(std::abs(Steps - int(DefaultConversionS * 60.f)) <= 1);
		CHECK(StepToward(1.f, 0.f, 9.f, 4.5f) == 0.5f);
		CHECK(StepToward(0.9f, 0.3f, 9.f, 100.f) == 0.3f);   // does not overshoot
		CHECK(StepToward(0.2f, 0.7f, 0.f, 0.01f) == 0.7f);    // zero time = at once
		CHECK(StepToward(0.4f, 0.4f, 9.f, 1.f) == 0.4f);
		// the default speed keeps the 3BSM under its real rate (95 deg / 2.5 s): smoothstep peak slope is 1.5
		const float PeakDegS = 1.5f * NozzleMainDeg / (NozzleWin.End - NozzleWin.Start) / DefaultConversionS;
		CHECK(PeakDegS <= NozzleMaxRateDegS);
		// numerically too
		float MaxRate = 0.f;
		for (int i = 0; i < 900; ++i)
		{
			const float t0 = i / 100.f, t1 = (i + 1) / 100.f;
			const float r = (NozzleDeg(t1 / DefaultConversionS, 0.f) - NozzleDeg(t0 / DefaultConversionS, 0.f)) / 0.01f;
			if (r > MaxRate) { MaxRate = r; }
		}
		CHECK(MaxRate <= NozzleMaxRateDegS && MaxRate > 20.f);
	}

	// gear: without doors a plain ease; with doors: open -> leg up -> close
	{
		CHECK(GroupWeight(EGroup::Gear, 0.f, 0.f, 0.5f, 0.f, 0.f, false) == 0.5f);
		CHECK(GroupWeight(EGroup::Gear, 0.f, 0.f, 1.f, 0.f, 0.f, false) == 1.f);
		CHECK(GearDoorWeight(0.f) == 0.f && GearDoorWeight(1.f) == 0.f);
		CHECK(GearDoorWeight(0.25f) == 1.f && GearDoorWeight(0.5f) == 1.f && GearDoorWeight(0.75f) == 1.f);
		CHECK(GearLegWeight(0.2f, true) == 0.f && GearLegWeight(0.8f, true) == 1.f);   // legs only move while the doors are open
		CHECK(GearLegWeight(0.1f, true) == 0.f && GearDoorWeight(0.1f) > 0.f);
		CHECK(GearLegWeight(0.9f, true) == 1.f && GearDoorWeight(0.9f) < 1.f);
	}

	// bay and canopy: eased only
	CHECK(GroupWeight(EGroup::Bay, 0.f, 0.f, 0.f, 0.5f, 0.f, false) == 0.5f);
	CHECK(GroupWeight(EGroup::Bay, 0.f, 0.f, 0.f, 0.25f, 0.f, false) < 0.25f);
	CHECK(GroupWeight(EGroup::Canopy, 0.f, 0.f, 0.f, 0.f, 1.f, false) == 1.f);

	// names from the JSON; unknown groups follow the blend linearly
	CHECK(GroupFromName("FanDoor") == EGroup::FanDoor && GroupFromName("Nozzle") == EGroup::Nozzle && GroupFromName("GearDoor") == EGroup::GearDoor);
	CHECK(GroupFromName("Gear") == EGroup::Gear && GroupFromName("AuxInlet") == EGroup::AuxInlet && GroupFromName("Canopy") == EGroup::Canopy);
	CHECK(GroupFromName("Fan") == EGroup::Other && GroupFromName("FanDoorX") == EGroup::Other && GroupFromName(nullptr) == EGroup::Other);
	CHECK(Near(W(EGroup::Other, 0.3f), 0.3f));

	if (Fails == 0)
	{
		std::printf("test_jet_stovl: all passed\n");
	}
	return Fails == 0 ? 0 : 1;
}
