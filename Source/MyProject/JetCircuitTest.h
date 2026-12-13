#pragma once
#include "JetMath.h"

// Editor/standalone regression test. Drives only the input struct, never the actor transform.
struct FJetCircuitTest
{
	bool Returning = false;
	bool Descending = false;
	float Elapsed = 0;
	void Input(const JetMath::FState& S, JetMath::FInput& Cmd, JetMath::V3 Spot, JetMath::V3 Reference, float Dt)
	{
		using namespace JetMath;
		Elapsed += Dt;
		const V3 Delta = Spot - S.Pos;
		const V3 Rel = S.Vel - Reference;
		const float D = std::hypot(Delta.X,Delta.Y);
		const float Speed = std::hypot(Rel.X,Rel.Y);
		const float Error = std::remainder(ToDeg(std::atan2(-Delta.Y,Delta.X))-S.HeadingDeg(),360.f);
		const float H = -Delta.Z - GearHeightM;
		Cmd = FInput();
		if (Elapsed < 5.f) return;
		if (!Returning && Speed < 12.f) Returning = true;
		if (Returning && !Descending)
		{
			Cmd.Yaw = D > 1.f ? Clamp(Error/22.f,-1.f,1.f) : 0.f;
			if (std::fabs(Error) < 34.f)
				Cmd.SpeedCmdKn = Clamp((D - 1.f)*.26f,0.f,std::fmin(130.f,std::sqrt(D*3.5f))) / KnToMs;
			if (D < 5.f && Speed < .6f) Descending = true;
		}
		if (Descending)
		{
			Cmd.SpeedCmdKn = 0;
			Cmd.Pitch = H > 4.f ? -.75f : -.32f;
		}
		else Cmd.Pitch = Clamp((50.f-H)*.035f,-.5f,.6f);
	}
};
