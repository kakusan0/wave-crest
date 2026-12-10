// Phase 19b: casino rules that need no engine (unit tested in SourceArt/Tools/phase19/tests/test_casino_math.cpp).
#pragma once

#include <cstdint>

namespace CasinoMath
{
	// ------------------------------------------------------------------ slot machine: 3 reels x 1 line
	// symbols (fictional, ship themed): 0 crest (the "7"), 1 ship, 2 anchor, 3 compass, 4 gull, 5 wave
	constexpr int NumSymbols = 6;
	/** stops of each symbol on every reel (22 stops a reel) */
	constexpr int SymbolStops[NumSymbols] = { 1, 2, 3, 4, 5, 7 };
	constexpr int StopsPerReel = 1 + 2 + 3 + 4 + 5 + 7;
	/** pay for three of a kind (times the bet) */
	constexpr int TriplePay[NumSymbols] = { 300, 80, 40, 20, 12, 8 };
	/** two gulls (and a different third symbol) anywhere on the line */
	constexpr int GullSymbol = 4;
	constexpr int TwoGullPay = 2;
	/** bets a player can choose (chips a spin) */
	constexpr int BetSteps[5] = { 10, 20, 50, 100, 200 };
	constexpr int NumBetSteps = 5;

	/** the reel strip: stop -> symbol, the same order on all three reels, symbols spread out (not in runs) */
	inline int StripSymbol(int Stop)
	{
		static const int Strip[StopsPerReel] = { 5, 4, 3, 5, 2, 4, 5, 1, 3, 4, 5, 0, 5, 4, 2, 3, 5, 4, 1, 5, 3, 2 };
		const int S = ((Stop % StopsPerReel) + StopsPerReel) % StopsPerReel;
		return Strip[S];
	}

	/** pay (times the bet) of the three symbols on the line */
	inline int LinePay(int A, int B, int C)
	{
		if (A == B && B == C)
		{
			return (A >= 0 && A < NumSymbols) ? TriplePay[A] : 0;
		}
		const int Gulls = (A == GullSymbol) + (B == GullSymbol) + (C == GullSymbol);
		return Gulls == 2 ? TwoGullPay : 0;
	}

	/** expected return per chip bet, over all 22^3 stop combinations (about 0.948) */
	inline double SlotReturnToPlayer()
	{
		double Sum = 0.0;
		for (int A = 0; A < StopsPerReel; ++A)
		{
			for (int B = 0; B < StopsPerReel; ++B)
			{
				for (int C = 0; C < StopsPerReel; ++C)
				{
					Sum += LinePay(StripSymbol(A), StripSymbol(B), StripSymbol(C));
				}
			}
		}
		return Sum / (double(StopsPerReel) * StopsPerReel * StopsPerReel);
	}

	// ------------------------------------------------------------------ chips
	constexpr int StartChips = 1000;
	constexpr int RefillChips = 500;
	constexpr int RefillCap = 5000;

	/** chips after a refill: +500 but not above 5,000 (a balance already above the cap is kept) */
	inline int64_t Refill(int64_t Chips)
	{
		if (Chips >= RefillCap)
		{
			return Chips;
		}
		const int64_t N = Chips + RefillChips;
		return N > RefillCap ? RefillCap : N;
	}
}
