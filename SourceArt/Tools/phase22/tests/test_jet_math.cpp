// Phase 22b: unit tests for the F-35B flight model in Source/MyProject/JetMath.h (no engine needed).
#include "JetMath.h"
#include "JetCircuitTest.h"
#include "JetRings.h"
#include "JetCollision.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace JetMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

static FState Hovering(float AltM, float FuelKg, float StoresKg)
{
	FState s;
	s.Pos = { 0, 0, AltM };
	s.bStovl = true;
	s.DoorsOpen = 1.f;
	s.NozzleDeg = 90.f;
	s.bOnGround = false;
	s.FuelKg = FuelKg;
	s.StoresKg = StoresKg;
	return s;
}

static float AngDiff(float a, float b)
{
	float d = std::fmod(std::fabs(a - b), 360.f);
	return d > 180.f ? 360.f - d : d;
}

static void Run(FState& s, const FInput& in, const FGround& g, float Seconds)
{
	for (float t = 0; t < Seconds; t += 1.f / 60.f)
	{
		Step(s, in, g, 1.f / 60.f);
	}
}

int main()
{
    const JetCollision::Plane box[] = {
        {{-1,0,0},0}, {{1,0,0},40}, {{0,-1,0},-9.3f}, {{0,1,0},15.9f},
        {{0,0,-1},-20}, {{0,0,1},32}
    };
    float t = 1;
    CHECK(!JetCollision::Sweep(box, {-100,-4,22}, {100,-4,22}, 5.4f, t));
    CHECK(!JetCollision::Sweep(box, {-100,12,35}, {100,12,35}, 1, t));
    CHECK(JetCollision::Sweep(box, {-100,12,22}, {100,12,22}, 1, t));
    CHECK(std::abs(t-.495f)<.0001f);
    CHECK(!JetCollision::Sweep(box, {-150,12,22}, {50,12,22}, 1, t));
    CHECK(JetCollision::Sweep(box, {10,12,35}, {10,12,15}, 1, t));
    CHECK(std::abs(t-.1f)<.0001f);
    CHECK(JetCollision::Sweep(box, {10,12,22}, {10,12,22}, 0, t) && t==0);
	{
		FJetRings r;
		r.Advance({1600,0,50});
		CHECK(r.Next==0 && r.Score==0);
		r.Start({0,0,30});
		r.Advance({1400,0,88});
		CHECK(r.Next==3 && r.Score==300);
		r.Advance({0,0,30});
		r.Advance({1400,0,88});
		CHECK(r.Score==300);
		r.Start({0,48,43});
		r.Advance({380,48,43});
		CHECK(r.Score==50);
		r.Advance({800,49,68});
		CHECK(r.Next==2 && r.Score==50);
	}
	// engine and aerodynamics
	CHECK(std::fabs(EngineThrustN(1.f, 0.f) - MilThrustN) < 1.f);
	CHECK(std::fabs(EngineThrustN(1.15f, 0.f) - ABThrustN) < 1.f);
	CHECK(EngineThrustN(1.f, 10000.f) < MilThrustN * 0.6f);
	CHECK(LiftCoef(ToRad(10.f)) > 0.5f && LiftCoef(ToRad(10.f)) < 0.7f);
	CHECK(LiftCoef(ToRad(35.f)) < LiftCoef(ToRad(28.f)));
	CHECK(IsStalled(ToRad(30.f)) && !IsStalled(ToRad(20.f)));
	CHECK(DragCoef(0.3f, 1.0f, false, 0.f, false) > DragCoef(0.3f, 0.6f, false, 0.f, false));
	CHECK(DragCoef(0.3f, 0.6f, true, 1.f, false) > DragCoef(0.3f, 0.6f, false, 0.f, false));
	CHECK(MaxHoverKg() > 17500.f && MaxHoverKg() < 18300.f);

	// the lift system split: straight down in the hover, the cap at 180 kN
	{
		const FSplit a = SplitLift(170000.f, 0.f, 1.f);
		CHECK(a.Met == 1.f && std::fabs(a.NozzleDeg - 90.f) < 0.5f);
		CHECK(std::fabs(a.FanN - 170000.f * 0.49f) < 1.f);
		const FSplit b = SplitLift(200000.f, 0.f, 1.f);
		CHECK(b.Met < 1.f && std::fabs(b.TotalN - VertThrustN) < 1.f);
		const FSplit c = SplitLift(100000.f, 20000.f, 1.f);
		CHECK(c.NozzleDeg > 60.f && c.NozzleDeg < 90.f);
	}

	FGround open;   // nothing below (high over the sea)
	// a light aircraft hovers: holds its height and stays put with the controls let go
	{
		FState s = Hovering(60.f, 1500.f, 540.f);
		FInput in;
		Run(s, in, open, 20.f);
		CHECK(std::fabs(s.Pos.Z - 60.f) < 1.5f);
		CHECK(V3(s.Vel.X, s.Vel.Y, 0).Len() < 1.f);
		CHECK(s.LiftMet > 0.999f);
		CHECK(std::fabs(s.BankDeg()) < 3.f);
		// pull: climbs at about 5 m/s
		in.Pitch = 1.f;
		Run(s, in, open, 5.f);
		CHECK(s.Vel.Z > 4.f && s.Vel.Z < 6.f);
		// a speed command of 30 kn: gets there, still level
		in.Pitch = 0.f;
		in.SpeedCmdKn = 30.f;
		const float z0 = s.Pos.Z;
		Run(s, in, open, 20.f);
		const float fwd = s.Vel.Dot(V3(s.Fwd().X, s.Fwd().Y, 0).Norm()) / KnToMs;
		CHECK(std::fabs(fwd - 30.f) < 3.f);
		CHECK(std::fabs(s.Pos.Z - z0) < 4.f);   // the climb stops within ~3.5 m
		// sideways stick: slides left / right without turning
		const float h0 = s.HeadingDeg();
		in.SpeedCmdKn = 0.f;
		in.Roll = 1.f;
		Run(s, in, open, 12.f);
		const V3 side = V3(0, 0, 1).Cross(V3(s.Fwd().X, s.Fwd().Y, 0).Norm());
		CHECK(s.Vel.Dot(side) < -5.f);   // to the right (= -left)
		CHECK(AngDiff(s.HeadingDeg(), h0) < 2.f);
		// pedals: turn on the spot
		in.Roll = 0.f;
		in.Yaw = 1.f;
		Run(s, in, open, 3.f);
		CHECK(AngDiff(s.HeadingDeg(), h0) > 30.f);
	}
	// too heavy to hover: sinks, the lift system at its limit
	{
		FState s = Hovering(100.f, FuelMaxKg, 1450.f);
		FInput in;
		Run(s, in, open, 6.f);
		CHECK(s.Vel.Z < -1.f);
		CHECK(s.LiftMet < 1.f);
	}
	// touchdowns: gentle on the gear is a landing, hard / gear up / water is a crash
	{
		FGround deck;
		deck.bHas = true;
		deck.Z = 20.f;
		FState s = Hovering(20.f + GearHeightM + 3.f, 1500.f, 0.f);
		FInput in;
		in.Pitch = -0.4f;   // down at 2 m/s
		Run(s, in, deck, 6.f);
		CHECK(s.bOnGround && !s.bCrashed);
		CHECK(s.TouchdownMs > 0.5f && s.TouchdownMs < 3.f);
		CHECK(std::fabs(s.Pos.Z - (20.f + GearHeightM)) < 0.05f);
		FState h = Hovering(20.f + GearHeightM + 1.f, 1500.f, 0.f);
		h.Vel.Z = -9.f;
		Run(h, FInput(), deck, 0.5f);
		CHECK(h.bCrashed);
		FState u = Hovering(20.f + GearHeightM + 2.f, 1500.f, 0.f);
		u.bGearDown = false;
		in.Pitch = -0.4f;
		Run(u, in, deck, 5.f);
		CHECK(u.bCrashed);
		FGround sea;
		sea.bHas = true;
		sea.Z = 0.f;
		sea.bWater = true;
		FState w = Hovering(GearHeightM + 2.f, 1500.f, 0.f);
		Run(w, in, sea, 5.f);
		CHECK(w.bCrashed);
	}
	// A vertical hop, hands-off hover and return to the same moving spot.
	for (float Speed : {0.f, 7.7f})
	{
		FGround deck;
		deck.bHas = true;
		deck.Z = 20.f;
		deck.Vel = deck.RefVel = {Speed,0,0};
		FState s;
		s.Pos.Z = deck.Z + GearHeightM;
		s.Vel = deck.Vel;
		s.bStovl = true;
		s.DoorsOpen = 1;
		s.NozzleDeg = 90;
		FInput in;
		in.Pitch = 1;
		Run(s,in,deck,5.f);
		CHECK(!s.bOnGround && s.Pos.Z > 25.f);
		in.Pitch = 0;
		Run(s,in,deck,6.f);
		CHECK(std::fabs(s.Vel.Z) < 0.2f);
		in.Pitch = -1;
		Run(s,in,deck,8.f);
		CHECK(s.bOnGround && !s.bCrashed);
		CHECK(std::fabs(s.Pos.X - Speed*19.f) < 2.f);
	}
	// on a moving deck with the brakes on, the aircraft goes along with the ship
	{
		FGround deck;
		deck.bHas = true;
		deck.Z = 20.f;
		deck.Vel = { 7.7f, 0.f, 0.f };
		FState s;
		s.Pos = { 0, 0, 20.f + GearHeightM };
		s.Vel = { 0, 0, 0 };
		s.bOnGround = true;
		FInput in;
		in.bBrake = true;
		Run(s, in, deck, 5.f);
		CHECK(std::fabs(s.Vel.X - 7.7f) < 0.2f);
		CHECK(s.bOnGround && !s.bCrashed);
	}
	// short take-off from the deck, heavy (too heavy to hover): full power along a 230 m deck, off the bow the wing and
	// the vectored thrust carry it (a little sink is allowed, the deck is 20 m up)
	{
		FGround deck;
		deck.bHas = true;
		deck.Z = 20.f;
		FGround sea;
		sea.bHas = true;
		sea.Z = 0.f;
		sea.bWater = true;
		FState s;
		s.Pos = { 0, 0, 20.f + GearHeightM };
		s.bOnGround = true;
		s.bStovl = true;
		s.DoorsOpen = 1.f;
		s.FuelKg = FuelMaxKg * 0.6f;
		s.StoresKg = 1450.f;
		CHECK(s.MassKg() > MaxHoverKg());
		FInput in;
		in.SpeedCmdKn = 120.f;
		float minZ = 1e9f;
		for (float t = 0; t < 25.f; t += 1.f / 60.f)
		{
			in.Pitch = s.Pos.X > 200.f ? 0.6f : 0.f;
			Step(s, in, s.Pos.X < 230.f ? deck : sea, 1.f / 60.f);
			if (s.Pos.X > 230.f) minZ = std::fmin(minZ, s.Pos.Z);
		}
		std::printf("  STO: lowest %.1f m after the bow, now %.0f m up at %.0f kn\n", minZ, s.Pos.Z, s.Vel.X / KnToMs);
		CHECK(!s.bCrashed && minZ > 8.f);
		CHECK(s.Pos.Z > 25.f);
	}
	// conventional take-off and climb on afterburner, then the stick commands a roll rate
	{
		FGround rwy;
		rwy.bHas = true;
		rwy.Z = 0.f;
		FState s;
		s.Pos = { 0, 0, GearHeightM };
		s.FuelKg = 3000.f;
		FInput in;
		in.Throttle = 1.15f;
		float t = 0.f;
		while (s.bOnGround && t < 60.f)
		{
			in.Pitch = s.Vel.X > 150.f * KnToMs ? 0.6f : 0.f;
			Step(s, in, rwy, 1.f / 60.f);
			t += 1.f / 60.f;
		}
		std::printf("  CTOL: airborne after %.0f m at %.0f kn\n", s.Pos.X, s.Vel.Len() / KnToMs);
		CHECK(!s.bOnGround && s.Pos.X < 1200.f);
		in.Pitch = 0.f;
		Run(s, in, open, 10.f);
		CHECK(s.Pos.Z > 100.f);
		CHECK(!s.bStall);
		in.Roll = 1.f;
		Run(s, in, open, 0.5f);
		CHECK(std::fabs(s.BankDeg()) > 30.f);
	}
	// STOVL at speed: the throttle keys set the speed, the stick the flight path; slow down into the hover
	{
		FState s = Hovering(300.f, 1500.f, 540.f);
		s.Vel = { 80.f, 0, 0 };
		s.Att = Q4::FromHPB(0.f, 4.f, 0.f);
		FInput in;
		in.SpeedCmdKn = 0.f;
		Run(s, in, open, 40.f);
		CHECK(s.Vel.Len() < 2.f);
		CHECK(std::fabs(s.Pos.Z - 300.f) < 25.f);
		CHECK(s.NozzleDeg > 80.f);
	}
	// Hover right is right-wing-down (+ bank).  This guards the y-left frame's sign convention.
	{
		FState s = Hovering(80.f, 1500.f, 540.f);
		FInput in;
		in.Roll = 1.f;
		Run(s, in, open, 0.7f);
		CHECK(s.BankDeg() > 0.5f);
	}
	// A long frame is split into substeps; an early touchdown must not be cleared by the later substeps.
	{
		FGround deck;
		deck.bHas = true;
		deck.Z = 0.f;
		FState s = Hovering(GearHeightM + 0.03f, 1500.f, 0.f);
		s.Vel.Z = -2.f;
		Step(s, FInput(), deck, 0.05f);
		CHECK(s.bLanded && s.bOnGround);
		const FState before = s;
		Step(s, FInput(), deck, 0.f);
		CHECK(std::isfinite(s.Pos.X) && std::isfinite(s.Vel.X));
		CHECK(std::fabs(s.Pos.Z - before.Pos.Z) < 1e-6f);
	}
	for (float Speed : {0.f,7.7f})
	{
		FState s = Hovering(96.f,FuelMaxKg*.47f,0.f);
		s.Pos.X = 1750.f;
		s.Pos.Y = -300.f;
		s.Vel = {90.f,-15.f,10.f};
		s.Att = Q4::FromHPB(10,7,0);
		s.DoorsOpen = 0;
		s.NozzleDeg = 0;
		FJetCircuitTest replay;
		FGround g;
		g.bHas = true;
		FInput cmd;
		const float dt = 1.f/60.f;
		for (int i=0; i<60*240 && !s.bOnGround; ++i)
		{
			const V3 spot(Speed*i*dt,0,20);
			const V3 offset = spot-s.Pos;
			g.bWater = std::fabs(offset.X)>110.f || std::fabs(offset.Y)>12.f;
			g.Z = g.bWater ? 0.f : 20.f;
			g.RefVel = std::hypot(offset.X,offset.Y)<400.f ? V3(Speed,0,0) : V3();
			g.Vel = g.bWater ? V3() : V3(Speed,0,0);
			replay.Input(s,cmd,spot,g.RefVel,dt);
			Step(s,cmd,g,dt);
		}
		std::printf("return %.1f t=%.1f delta=%.2f %.2f height=%.2f speed=%.2f\n",Speed,replay.Elapsed,s.Pos.X-Speed*replay.Elapsed,s.Pos.Y,s.Pos.Z,s.Vel.Len());
		CHECK(replay.Descending && s.bOnGround && !s.bCrashed && !g.bWater);
	}
	// fuel burns, faster on afterburner
	CHECK(FuelFlowKgS(178000.f, true, false) > 2.f * FuelFlowKgS(125000.f, false, false));
	if (Fails == 0)
	{
		std::printf("test_jet_math: all passed\n");
	}
	return Fails ? 1 : 0;
}
