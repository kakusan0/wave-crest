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

	// ------------------------------------------------------------------ roulette (European: one zero, 37 pockets)
	/** the numbers in wheel order, clockwise from the zero (pocket i of SM_Casino_RouletteRotor holds WheelOrder[i]) */
	constexpr int WheelOrder[37] = { 0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10, 5, 24, 16, 33, 1, 20, 14,
		31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26 };

	inline bool IsRed(int N)
	{
		static const int Red[18] = { 1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36 };
		for (int R : Red) { if (R == N) { return true; } }
		return false;
	}

	inline int PocketOf(int Number)
	{
		for (int I = 0; I < 37; ++I) { if (WheelOrder[I] == Number) { return I; } }
		return 0;
	}

	enum class ERouletteBet : int { Straight, Red, Black, Odd, Even, Low, High, Dozen1, Dozen2, Dozen3, Column1, Column2, Column3, Count };

	/** what a winning bet returns on top of the stake (35, 2 or 1 times); -1 when it loses. Arg = the number of a straight bet */
	inline int RoulettePay(ERouletteBet Bet, int Arg, int N)
	{
		const bool Z = N == 0;
		bool Win = false;
		int Pay = 1;
		switch (Bet)
		{
		case ERouletteBet::Straight: Win = N == Arg; Pay = 35; break;
		case ERouletteBet::Red: Win = !Z && IsRed(N); break;
		case ERouletteBet::Black: Win = !Z && !IsRed(N); break;
		case ERouletteBet::Odd: Win = !Z && N % 2 == 1; break;
		case ERouletteBet::Even: Win = !Z && N % 2 == 0; break;
		case ERouletteBet::Low: Win = N >= 1 && N <= 18; break;
		case ERouletteBet::High: Win = N >= 19; break;
		case ERouletteBet::Dozen1: case ERouletteBet::Dozen2: case ERouletteBet::Dozen3:
			Win = !Z && (N - 1) / 12 == int(Bet) - int(ERouletteBet::Dozen1); Pay = 2; break;
		case ERouletteBet::Column1: case ERouletteBet::Column2: case ERouletteBet::Column3:
			Win = !Z && (N - 1) % 3 == int(Bet) - int(ERouletteBet::Column1); Pay = 2; break;
		default: break;
		}
		return Win ? Pay : -1;
	}

	/** expected result per chip bet (stake lost = -1), over the 37 numbers: -1/37 for every bet */
	inline double RouletteExpectation(ERouletteBet Bet, int Arg)
	{
		double S = 0.0;
		for (int N = 0; N <= 36; ++N) { S += RoulettePay(Bet, Arg, N); }
		return S / 37.0;
	}

	// ------------------------------------------------------------------ blackjack (6 decks, dealer stands on all 17s, blackjack pays 3:2,
	// double on the first two cards, no split or insurance). Cards 0..51: rank = c % 13 (0 = A, 9 = 10, 10..12 = J Q K), suit = c / 13
	constexpr int BjDecks = 6;

	inline int CardPoints(int C)
	{
		const int R = C % 13;
		return R == 0 ? 11 : (R >= 9 ? 10 : R + 1);
	}

	struct FBjValue { int Total = 0; bool bSoft = false; };

	inline FBjValue HandValue(const int* Cards, int N)
	{
		int T = 0, Aces = 0;
		for (int I = 0; I < N; ++I)
		{
			T += CardPoints(Cards[I]);
			Aces += Cards[I] % 13 == 0;
		}
		while (T > 21 && Aces > 0) { T -= 10; --Aces; }
		return { T, Aces > 0 };
	}

	inline bool IsBlackjack(const int* Cards, int N) { return N == 2 && HandValue(Cards, N).Total == 21; }

	/** two initial cards of equal point value can be split once */
	inline bool CanSplit(int C0, int C1) { return CardPoints(C0) == CardPoints(C1); }

	/** the dealer draws below 17 and stands on every 17 (soft ones too) */
	inline bool DealerHits(const int* Cards, int N) { return HandValue(Cards, N).Total < 17; }

	/** the player's result in half bets: +3 blackjack (3:2), +2 win, 0 push, -2 lose (a doubled hand: times two).
	 *  bAllowPlayerBj is false on a split hand (a 21 after splitting pays 1:1). */
	inline int BjSettle(const int* P, int PN, const int* D, int DN, bool bAllowPlayerBj = true)
	{
		const int Pt = HandValue(P, PN).Total, Dt = HandValue(D, DN).Total;
		const bool PB = bAllowPlayerBj && IsBlackjack(P, PN), DB = IsBlackjack(D, DN);
		if (PB || DB) { return PB && DB ? 0 : (PB ? 3 : -2); }
		if (Pt > 21) { return -2; }
		if (Dt > 21 || Pt > Dt) { return 2; }
		return Pt == Dt ? 0 : -2;
	}

	// ------------------------------------------------------------------ baccarat (8 decks, punto banco: player 1:1, banker 0.95:1, tie 8:1)
	constexpr int BacDecks = 8;

	enum class EBaccaratBet : int { Player, Banker, Tie, Count };
	enum class EBaccaratWinner : int { Player, Banker, Tie };

	/** baccarat pip value of a card 0..51: A = 1, 2..9 = face value, 10/J/Q/K = 0 */
	inline int BacCardValue(int C)
	{
		const int R = C % 13;
		return R >= 9 ? 0 : R + 1;
	}

	inline int BacTotal(const int* Cards, int N)
	{
		int T = 0;
		for (int I = 0; I < N; ++I) { T += BacCardValue(Cards[I]); }
		return T % 10;
	}

	inline bool BacIsNatural(int PTotal, int BTotal) { return PTotal >= 8 || BTotal >= 8; }

	/** player draws a 3rd card on 0..5 unless either side has a natural 8 or 9 */
	inline bool BacPlayerDraws(int PTotal, int BTotal)
	{
		return !BacIsNatural(PTotal, BTotal) && PTotal <= 5;
	}

	/** banker 3rd card tableau; PlayerThirdCard < 0 when the player stood on two cards */
	inline bool BacBankerDraws(int PTotal, int BTotal, int PlayerThirdCard)
	{
		if (BacIsNatural(PTotal, BTotal)) { return false; }
		if (PlayerThirdCard < 0) { return BTotal <= 5; }
		const int V = BacCardValue(PlayerThirdCard);
		switch (BTotal)
		{
		case 0: case 1: case 2: return true;
		case 3: return V != 8;
		case 4: return V >= 2 && V <= 7;
		case 5: return V >= 4 && V <= 7;
		case 6: return V == 6 || V == 7;
		default: return false;
		}
	}

	inline EBaccaratWinner BacWinner(int PTotal, int BTotal)
	{
		if (PTotal > BTotal) { return EBaccaratWinner::Player; }
		if (BTotal > PTotal) { return EBaccaratWinner::Banker; }
		return EBaccaratWinner::Tie;
	}

	/** total chips returned (including stake; 0 on loss, Stake on tie push for Player/Banker bets) */
	inline int64_t BacReturn(EBaccaratBet Bet, EBaccaratWinner Win, int64_t Stake)
	{
		if (Win == EBaccaratWinner::Tie)
		{
			return Bet == EBaccaratBet::Tie ? Stake * 9 : Stake;
		}
		if (Win == EBaccaratWinner::Player)
		{
			return Bet == EBaccaratBet::Player ? Stake * 2 : 0;
		}
		return Bet == EBaccaratBet::Banker ? Stake + (Stake * 19) / 20 : 0;
	}

	// ------------------------------------------------------------------ caribbean stud poker (5-card vs dealer)
	enum class EStudHand : int
	{
		HighCard, OnePair, TwoPair, ThreeOfAKind, Straight, Flush, FullHouse, FourOfAKind, StraightFlush, RoyalFlush
	};

	struct FStudEval
	{
		EStudHand Hand = EStudHand::HighCard;
		uint32_t Score = 0;   // comparable across any two 5-card hands
	};

	/** poker rank strength: 2..K -> 2..13, A -> 14 */
	inline int StudRank(int C)
	{
		const int R = C % 13;
		return R == 0 ? 14 : R + 1;
	}

	inline FStudEval EvaluateStud(const int Cards[5])
	{
		int Counts[15] = {};
		int Suit0 = (Cards[0] / 13) % 4;
		bool bFlush = true;
		for (int I = 0; I < 5; ++I)
		{
			++Counts[StudRank(Cards[I])];
			if (((Cards[I] / 13) % 4) != Suit0) { bFlush = false; }
		}
		// group ranks sorted by (count desc, rank desc)
		int GroupR[5] = {}, GroupC[5] = {}, NumG = 0;
		for (int Cnt = 4; Cnt >= 1; --Cnt)
		{
			for (int R = 14; R >= 2; --R)
			{
				if (Counts[R] == Cnt)
				{
					GroupR[NumG] = R;
					GroupC[NumG] = Cnt;
					++NumG;
				}
			}
		}
		bool bStraight = false;
		int StraightHigh = 0;
		if (NumG == 5)
		{
			if (GroupR[0] - GroupR[4] == 4)
			{
				bStraight = true;
				StraightHigh = GroupR[0];
			}
			else if (GroupR[0] == 14 && GroupR[1] == 5 && GroupR[4] == 2)
			{
				// wheel straight A-2-3-4-5
				bStraight = true;
				StraightHigh = 5;
			}
		}
		EStudHand Hand = EStudHand::HighCard;
		if (bStraight && bFlush) { Hand = StraightHigh == 14 ? EStudHand::RoyalFlush : EStudHand::StraightFlush; }
		else if (GroupC[0] == 4) { Hand = EStudHand::FourOfAKind; }
		else if (GroupC[0] == 3 && GroupC[1] == 2) { Hand = EStudHand::FullHouse; }
		else if (bFlush) { Hand = EStudHand::Flush; }
		else if (bStraight) { Hand = EStudHand::Straight; }
		else if (GroupC[0] == 3) { Hand = EStudHand::ThreeOfAKind; }
		else if (GroupC[0] == 2 && GroupC[1] == 2) { Hand = EStudHand::TwoPair; }
		else if (GroupC[0] == 2) { Hand = EStudHand::OnePair; }

		uint32_t Score = uint32_t(Hand) << 20;
		if (bStraight)
		{
			Score |= uint32_t(StraightHigh) << 16;
		}
		else
		{
			int Shift = 16;
			for (int G = 0; G < NumG && Shift >= 0; ++G)
			{
				for (int K = 0; K < GroupC[G] && Shift >= 0; ++K)
				{
					Score |= uint32_t(GroupR[G]) << Shift;
					Shift -= 4;
				}
			}
		}
		return { Hand, Score };
	}

	/** dealer qualifies with A-K high or better */
	inline bool StudDealerQualifies(const int Cards[5])
	{
		const FStudEval E = EvaluateStud(Cards);
		if (E.Hand >= EStudHand::OnePair) { return true; }
		const int R0 = int((E.Score >> 16) & 0xF);
		const int R1 = int((E.Score >> 12) & 0xF);
		return R0 == 14 && R1 == 13;
	}

	/** raise profit multiplier (on top of stake) when player beats a qualifying dealer */
	inline int StudRaisePay(EStudHand H)
	{
		static const int Pay[10] = { 1, 1, 2, 3, 4, 5, 7, 20, 50, 100 };
		return Pay[int(H)];
	}

	/** total chips returned (including Ante + Raise; Raise = 2 * Ante when bRaised) */
	inline int64_t StudReturn(const int P[5], const int D[5], int64_t Ante, bool bRaised)
	{
		if (!bRaised) { return 0; }
		const int64_t Raise = Ante * 2;
		if (!StudDealerQualifies(D))
		{
			return Ante * 2 + Raise;   // ante pays 1:1, raise pushes
		}
		const FStudEval PE = EvaluateStud(P);
		const FStudEval DE = EvaluateStud(D);
		if (PE.Score > DE.Score)
		{
			return Ante * 2 + Raise * (1 + StudRaisePay(PE.Hand));
		}
		if (PE.Score == DE.Score)
		{
			return Ante + Raise;       // push
		}
		return 0;
	}

	/** NPC raise/fold decision: Personality 0 = basic strategy, 1 = cautious, 2 = bold */
	inline bool StudNpcRaises(const int Cards[5], int DealerUpCard, int Personality)
	{
		const FStudEval E = EvaluateStud(Cards);
		if (Personality == 1)
		{
			// cautious: folds weak pairs (2..5) and all high cards
			if (E.Hand >= EStudHand::TwoPair) { return true; }
			if (E.Hand == EStudHand::OnePair) { return int((E.Score >> 16) & 0xF) >= 6; }
			return false;
		}
		if (E.Hand >= EStudHand::OnePair) { return true; }
		const int R0 = int((E.Score >> 16) & 0xF);
		const int R1 = int((E.Score >> 12) & 0xF);
		if (Personality == 2)
		{
			return R0 == 14 && R1 >= 12;   // bold: raises A-Q high or better
		}
		// basic strategy: A-K high raises when matching dealer's up card or holding A-K-Q
		if (R0 == 14 && R1 == 13)
		{
			const int Up = StudRank(DealerUpCard);
			for (int I = 0; I < 5; ++I) { if (StudRank(Cards[I]) == Up) { return true; } }
			return int((E.Score >> 8) & 0xF) >= 12;
		}
		return false;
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
