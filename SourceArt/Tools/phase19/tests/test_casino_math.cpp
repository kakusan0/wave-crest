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

	// refill: +500, capped at 5,000, never takes chips away
	CHECK(Refill(0) == 500);
	CHECK(Refill(4800) == 5000);
	CHECK(Refill(5000) == 5000);
	CHECK(Refill(7200) == 7200);

	std::printf(Fails ? "%d FAILED\n" : "all passed\n", Fails);
	return Fails ? 1 : 0;
}
