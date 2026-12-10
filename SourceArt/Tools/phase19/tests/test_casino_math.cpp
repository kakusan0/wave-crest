// Phase 19b: unit tests for Source/MyProject/CasinoMath.h (no engine needed).
// Build (Windows, VS developer prompt): cl /EHsc /std:c++17 /utf-8 /I ..\..\..\..\Source\MyProject test_casino_math.cpp
#include "CasinoMath.h"
#include <cmath>
#include <cstdio>

using namespace CasinoMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

int main()
{
	// the strip holds each symbol as many times as SymbolStops says
	int Count[NumSymbols] = {};
	for (int S = 0; S < StopsPerReel; ++S) { ++Count[StripSymbol(S)]; }
	for (int I = 0; I < NumSymbols; ++I) { CHECK(Count[I] == SymbolStops[I]); }
	CHECK(StripSymbol(-1) == StripSymbol(StopsPerReel - 1));
	CHECK(StripSymbol(StopsPerReel) == StripSymbol(0));

	// pays
	CHECK(LinePay(0, 0, 0) == 300);
	CHECK(LinePay(5, 5, 5) == 8);
	CHECK(LinePay(4, 4, 4) == 12);
	CHECK(LinePay(4, 1, 4) == 2);
	CHECK(LinePay(4, 1, 2) == 0);
	CHECK(LinePay(0, 0, 1) == 0);

	// return to player about 95 %
	const double Rtp = SlotReturnToPlayer();
	std::printf("slot RTP = %.4f\n", Rtp);
	CHECK(Rtp > 0.94 && Rtp < 0.96);

	// roulette: the wheel holds 0..36 once each, 18 red, every bet keeps 1/37 for the house
	{
		int Seen[37] = {};
		for (int I = 0; I < 37; ++I) { ++Seen[WheelOrder[I]]; }
		for (int I = 0; I < 37; ++I) { CHECK(Seen[I] == 1); }
		int Reds = 0;
		for (int N = 1; N <= 36; ++N) { Reds += IsRed(N); }
		CHECK(Reds == 18);
		// neighbours on the wheel alternate red and black
		for (int I = 1; I < 36; ++I) { CHECK(IsRed(WheelOrder[I]) != IsRed(WheelOrder[I + 1])); }
		CHECK(PocketOf(17) == 8 && WheelOrder[PocketOf(26)] == 26);
		for (int B = 0; B < int(ERouletteBet::Count); ++B)
		{
			const double E = RouletteExpectation(ERouletteBet(B), 17);
			CHECK(std::fabs(E + 1.0 / 37.0) < 1e-9);
		}
		CHECK(RoulettePay(ERouletteBet::Straight, 17, 17) == 35);
		CHECK(RoulettePay(ERouletteBet::Red, 0, 0) == -1 && RoulettePay(ERouletteBet::Black, 0, 0) == -1);
		CHECK(RoulettePay(ERouletteBet::Dozen2, 0, 13) == 2 && RoulettePay(ERouletteBet::Dozen2, 0, 25) == -1);
		CHECK(RoulettePay(ERouletteBet::Column1, 0, 34) == 2 && RoulettePay(ERouletteBet::Column3, 0, 36) == 2);
		CHECK(RoulettePay(ERouletteBet::High, 0, 19) == 1 && RoulettePay(ERouletteBet::Low, 0, 19) == -1);
	}

	// refill: +500, capped at 5,000, never takes chips away
	CHECK(Refill(0) == 500);
	CHECK(Refill(4800) == 5000);
	CHECK(Refill(5000) == 5000);
	CHECK(Refill(7200) == 7200);

	std::printf(Fails ? "%d FAILED\n" : "all passed\n", Fails);
	return Fails ? 1 : 0;
}
