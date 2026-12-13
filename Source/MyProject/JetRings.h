#pragma once
#include <cmath>

// Arcade course in local game metres. Crossings are swept so a slow frame cannot skip a gate.
struct FJetRings
{
	struct FPoint { float X, Y, Z; };
	static constexpr int Count = 3;
	static constexpr float Radius = 48.f;
	static constexpr FPoint Gates[Count] = {{380,0,43},{800,0,68},{1350,0,86}};
	bool Active = false;
	int Next = 0;
	int Score = 0;
	FPoint Last{};
	void Start(FPoint P)
	{
		Active = true;
		Next = Score = 0;
		Last = P;
	}
	void Advance(FPoint P)
	{
		if (!Active) return;
		while (Next < Count && Last.X < Gates[Next].X && P.X >= Gates[Next].X)
		{
			const auto Gate = Gates[Next++];
			const float T = (Gate.X-Last.X)/(P.X-Last.X);
			const float Y = Last.Y + T*(P.Y-Last.Y) - Gate.Y;
			const float Z = Last.Z + T*(P.Z-Last.Z) - Gate.Z;
			const float D = std::hypot(Y,Z);
			if (D <= Radius) Score += D <= Radius*.4f ? 100 : 50;
		}
		Last = P;
	}
};
