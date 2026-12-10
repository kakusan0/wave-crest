// Phase 19b: unit tests for Source/MyProject/CasinoMath.h (no engine needed).
// Build (Windows, VS developer prompt): cl /EHsc /std:c++17 /utf-8 /I ..\..\..\..\Source\MyProject test_casino_math.cpp
#include "CasinoMath.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <random>
#include <vector>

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

	// blackjack: hand values, soft aces, settlement, and a simple strategy keeps close to even
	{
		const int AK[2] = { 0, 12 }, A7[2] = { 0, 6 }, AA9[3] = { 0, 13, 8 }, T6[2] = { 9, 5 }, T6K[3] = { 9, 5, 12 }, T7[2] = { 22, 6 };
		CHECK(HandValue(AK, 2).Total == 21 && IsBlackjack(AK, 2));
		CHECK(HandValue(A7, 2).Total == 18 && HandValue(A7, 2).bSoft);
		CHECK(HandValue(AA9, 3).Total == 21 && !IsBlackjack(AA9, 3));
		CHECK(HandValue(T6K, 3).Total == 26);
		CHECK(DealerHits(T6, 2) && !DealerHits(T7, 2) && !DealerHits(A7, 2));
		CHECK(BjSettle(AK, 2, T7, 2) == 3 && BjSettle(AK, 2, AK, 2) == 0 && BjSettle(AA9, 3, AK, 2) == -2);
		CHECK(BjSettle(T6K, 3, T6K, 3) == -2);      // the player busts first
		CHECK(BjSettle(T7, 2, T6K, 3) == 2 && BjSettle(T6, 2, T7, 2) == -2 && BjSettle(T7, 2, T7, 2) == 0);
		// split: equal point values can split, and 21 on a split hand pays 1:1 (not 3:2)
		CHECK(CanSplit(7, 20) && CanSplit(9, 12) && CanSplit(0, 13) && !CanSplit(0, 12) && !CanSplit(6, 7));
		CHECK(BjSettle(AK, 2, T7, 2, false) == 2 && BjSettle(AK, 2, AK, 2, false) == -2);
		// simulate: hit below 12, 12..16 stand against 2..6 else hit, soft 17 or less hit, double 10/11 against 2..9
		std::mt19937 G(42);
		std::vector<int> Shoe;
		size_t Pos = 0;
		double Net = 0.0;
		const int Hands = 400000;
		for (int H = 0; H < Hands; ++H)
		{
			if (Pos + 20 > Shoe.size())
			{
				Shoe.clear();
				for (int D = 0; D < BjDecks * 52; ++D) { Shoe.push_back(D % 52); }
				std::shuffle(Shoe.begin(), Shoe.end(), G);
				Pos = 0;
			}
			int P[12], D[12], PN = 0, DN = 0;
			P[PN++] = Shoe[Pos++]; D[DN++] = Shoe[Pos++]; P[PN++] = Shoe[Pos++]; D[DN++] = Shoe[Pos++];
			const int Up = CardPoints(D[0]);
			int Mul = 1;
			if (!IsBlackjack(P, PN) && !IsBlackjack(D, DN))
			{
				const FBjValue V0 = HandValue(P, PN);
				if (!V0.bSoft && (V0.Total == 10 || V0.Total == 11) && Up <= 9) { Mul = 2; P[PN++] = Shoe[Pos++]; }
				else
				{
					for (;;)
					{
						const FBjValue V = HandValue(P, PN);
						const bool Hit = V.bSoft ? V.Total <= 17 : (V.Total < 12 || (V.Total <= 16 && Up >= 7));
						if (!Hit || V.Total >= 21) { break; }
						P[PN++] = Shoe[Pos++];
					}
				}
				if (HandValue(P, PN).Total <= 21)
				{
					while (DealerHits(D, DN)) { D[DN++] = Shoe[Pos++]; }
				}
			}
			Net += 0.5 * Mul * BjSettle(P, PN, D, DN);
		}
		const double Rtp = 1.0 + Net / Hands;
		std::printf("blackjack RTP (simple strategy) = %.4f\n", Rtp);
		CHECK(Rtp > 0.97 && Rtp < 1.0);
	}

	// baccarat: card values, naturals, 3rd-card tableau, payouts and 8-deck RTP
	{
		CHECK(BacCardValue(0) == 1 && BacCardValue(8) == 9 && BacCardValue(9) == 0 && BacCardValue(12) == 0);
		const int Nat9[2] = { 0, 7 }, Six[2] = { 9, 5 }, Five[2] = { 1, 2 };
		CHECK(BacTotal(Nat9, 2) == 9 && BacTotal(Six, 2) == 6 && BacTotal(Five, 2) == 5);
		CHECK(BacIsNatural(9, 5) && BacIsNatural(5, 8) && !BacIsNatural(7, 6));
		CHECK(!BacPlayerDraws(5, 8) && BacPlayerDraws(5, 7) && !BacPlayerDraws(6, 5));
		// banker tableau when player stands
		CHECK(BacBankerDraws(6, 5, -1) && !BacBankerDraws(6, 6, -1));
		// banker tableau when player drew a 3rd card (pass card rank = V - 1, or 9 for value 0)
		auto CardOfVal = [](int V) { return V == 0 ? 9 : V - 1; };
		for (int V = 0; V <= 9; ++V)
		{
			const int C = CardOfVal(V);
			CHECK(BacBankerDraws(5, 2, C));
			CHECK(BacBankerDraws(5, 3, C) == (V != 8));
			CHECK(BacBankerDraws(5, 4, C) == (V >= 2 && V <= 7));
			CHECK(BacBankerDraws(5, 5, C) == (V >= 4 && V <= 7));
			CHECK(BacBankerDraws(5, 6, C) == (V == 6 || V == 7));
			CHECK(!BacBankerDraws(5, 7, C));
		}
		// payouts (stake = 100)
		CHECK(BacReturn(EBaccaratBet::Player, EBaccaratWinner::Player, 100) == 200);
		CHECK(BacReturn(EBaccaratBet::Player, EBaccaratWinner::Banker, 100) == 0);
		CHECK(BacReturn(EBaccaratBet::Player, EBaccaratWinner::Tie, 100) == 100);
		CHECK(BacReturn(EBaccaratBet::Banker, EBaccaratWinner::Banker, 100) == 195);
		CHECK(BacReturn(EBaccaratBet::Banker, EBaccaratWinner::Player, 100) == 0);
		CHECK(BacReturn(EBaccaratBet::Banker, EBaccaratWinner::Tie, 100) == 100);
		CHECK(BacReturn(EBaccaratBet::Tie, EBaccaratWinner::Tie, 100) == 900);
		CHECK(BacReturn(EBaccaratBet::Tie, EBaccaratWinner::Banker, 100) == 0);
		// simulate 400,000 hands from an 8-deck shoe: expected RTP ~98.76% (P), ~98.94% (B), ~85.64% (T)
		std::mt19937 G(1906);
		std::vector<int> Shoe;
		size_t Pos = 0;
		double RetP = 0.0, RetB = 0.0, RetT = 0.0;
		const int Hands = 400000;
		for (int H = 0; H < Hands; ++H)
		{
			if (Pos + 16 > Shoe.size())
			{
				Shoe.clear();
				for (int D = 0; D < BacDecks * 52; ++D) { Shoe.push_back(D % 52); }
				std::shuffle(Shoe.begin(), Shoe.end(), G);
				Pos = 0;
			}
			int P[3], B[3], PN = 0, BN = 0;
			P[PN++] = Shoe[Pos++]; B[BN++] = Shoe[Pos++]; P[PN++] = Shoe[Pos++]; B[BN++] = Shoe[Pos++];
			const int P2 = BacTotal(P, 2), B2 = BacTotal(B, 2);
			int P3 = -1;
			if (BacPlayerDraws(P2, B2)) { P3 = Shoe[Pos++]; P[PN++] = P3; }
			if (BacBankerDraws(P2, B2, P3)) { B[BN++] = Shoe[Pos++]; }
			const EBaccaratWinner W = BacWinner(BacTotal(P, PN), BacTotal(B, BN));
			RetP += double(BacReturn(EBaccaratBet::Player, W, 100)) / 100.0;
			RetB += double(BacReturn(EBaccaratBet::Banker, W, 100)) / 100.0;
			RetT += double(BacReturn(EBaccaratBet::Tie, W, 100)) / 100.0;
		}
		const double RtpP = RetP / Hands, RtpB = RetB / Hands, RtpT = RetT / Hands;
		std::printf("baccarat RTP: player=%.4f banker=%.4f tie=%.4f\n", RtpP, RtpB, RtpT);
		CHECK(RtpP > 0.980 && RtpP < 0.995);
		CHECK(RtpB > 0.982 && RtpB < 0.996);
		CHECK(RtpT > 0.840 && RtpT < 0.875);
	}

	// refill: +500, capped at 5,000, never takes chips away
	CHECK(Refill(0) == 500);
	CHECK(Refill(4800) == 5000);
	CHECK(Refill(5000) == 5000);
	CHECK(Refill(7200) == 7200);

	std::printf(Fails ? "%d FAILED\n" : "all passed\n", Fails);
	return Fails ? 1 : 0;
}
