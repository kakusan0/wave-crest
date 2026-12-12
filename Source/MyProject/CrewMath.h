#pragma once

#include "SubmarineMath.h"
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <string>
#include <vector>

/**
 * Phase 21a: the AI crew's orders - engine-independent (unit-tested in SourceArt/Tools/phase21/tests).
 * An order from the captain (spoken, typed with Crew.Say, or produced by the local LLM as JSON) becomes FCmd values;
 * Validate checks them against the boat's state before ASubmarinePawn::ExecuteCrewCommand carries them out.
 * Text is wchar_t (TCHAR on Windows). Angles in degrees, depths in metres.
 */
namespace CrewMath
{
	/** Intent: the captain's standing orders for the AI captain (Text). Approve: bOn = the captain approves the XO's
	 *  proposal (「よし、やれ」), false = rejects it (「却下」). */
	/** v0.31 Course: the set course (設定針路). Value < 0 = take / return to the set course (the world map's destination),
	 *  Value 0..360 = make that heading the set course (「針路 090 に設定」). */
	enum class ECmd : uint8_t { None, Engine, Rudder, Heading, Depth, EmergencyBlow, Sonar, Target, Fire, Decoy, Report, Cancel, Task, Voyage, Mode, Intent, Approve, Course };
	enum class EWeapon : uint8_t { Torpedo, Missile, Mine };
	/** 21f: work handed to the crew (Phase21_SubAICrew.md 8). patrol: a box of 4 km legs; follow: keep 3 km astern of a
	 *  contact at 100 m; evade: away from a contact, fast and deep; go_to_port: the voyage's course to its next port;
	 *  dive_when_deep: sail out to water deep enough for Value metres (default 40 m), then dive automatically. */
	enum class ETask : uint8_t { None, Patrol, Follow, Evade, GoToPort, DiveWhenDeep };

	struct FCmd
	{
		ECmd Type = ECmd::None;
		/** Engine: order -3..+3. Rudder: degrees, + = starboard (面舵). Heading: 0..360, < 0 = steady on the present
		 *  heading (ヨーソロー). Depth: metres (0 = surface). */
		float Value = 0.f;
		/** Heading: +1 come right, -1 come left, 0 the shorter way. */
		int32_t Turn = 0;
		/** Target: contact number from 0 (S1), -1 = the next one. */
		int32_t Index = -1;
		EWeapon Weapon = EWeapon::Torpedo;
		/** Sonar: true = active (ping), false = passive. */
		bool bOn = true;
		/** Fire at a point instead of the target: AimKm > 0 is the range (km), AimBearing the true bearing
		 *  (0..360; < 0 = straight ahead on the present heading). */
		float AimBearing = -1.f;
		float AimKm = -1.f;
		/** Task: what to do (Index: the contact for follow / evade, -1 = the selected or nearest one) */
		ETask Task = ETask::None;
		/** Voyage: destination port name (English port name from ports.csv, resolved from Japanese/English speech). */
		std::wstring PortName;
		/** Intent: the standing orders in a few words (「隠密で釜山へ」). */
		std::wstring Text;
	};

	/** How far each weapon may be sent to a point (km): the torpedo's run, the missile's fuel, the mine's own motor. */
	constexpr float TorpedoAimMaxKm = 20.f;
	constexpr float MissileAimMaxKm = 30.f;
	constexpr float MineAimMaxKm = 5.f;
	constexpr float AimMinKm = 0.3f;

	/** What the crew needs to know to accept an order. */
	struct FBoatState
	{
		float DepthM = 0.f;
		float ReachM = 10000.f;   // the deepest the sea floor lets the boat go here
		bool bEmergencyBlow = false;
		int32_t NumContacts = 0;
		bool bTubeFree = true;    // a loaded tube and no drill in progress
	};

	enum class EVerdict : uint8_t { Ok, Clamped, Unknown, TooDeepForFloor, BelowCrush, Blowing, MissileTooDeep, NoTarget, NoContact, TubesBusy };

	constexpr float MissileMaxDepthM = 30.f;

	inline bool Accepted(EVerdict V) { return V == EVerdict::Ok || V == EVerdict::Clamped; }

	/** Checks an order and brings numbers into range (Clamped). Orders that cannot be carried out are refused. */
	inline EVerdict Validate(FCmd& C, const FBoatState& S)
	{
		using namespace SubmarineMath;
		auto Clamp = [](float V, float Lo, float Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); };
		switch (C.Type)
		{
		case ECmd::Engine:
		{
			const float V = std::round(Clamp(C.Value, float(MinOrder), float(MaxOrder)));
			const EVerdict R = V != C.Value ? EVerdict::Clamped : EVerdict::Ok;
			C.Value = V;
			return R;
		}
		case ECmd::Rudder:
		{
			const float V = Clamp(C.Value, -MaxRudderDeg, MaxRudderDeg);
			const EVerdict R = V != C.Value ? EVerdict::Clamped : EVerdict::Ok;
			C.Value = V;
			return R;
		}
		case ECmd::Heading:
			if (C.Value >= 0.f)
			{
				C.Value = std::fmod(C.Value, 360.f);
			}
			C.Turn = C.Turn > 0 ? 1 : (C.Turn < 0 ? -1 : 0);
			return EVerdict::Ok;
		case ECmd::Course:
			// whether there is a set course to return to is up to the voyage (ASubmarinePawn::SetCourseNow)
			if (C.Value >= 0.f)
			{
				C.Value = std::fmod(C.Value, 360.f);
			}
			C.Turn = 0;
			return EVerdict::Ok;
		case ECmd::Depth:
			if (C.Value < 0.f)
			{
				return EVerdict::Unknown;
			}
			if (S.bEmergencyBlow && C.Value > 0.f)
			{
				return EVerdict::Blowing;
			}
			if (C.Value > CrushDepthM)
			{
				return EVerdict::BelowCrush;
			}
			if (C.Value > S.ReachM + 3.f)
			{
				return EVerdict::TooDeepForFloor;
			}
			return EVerdict::Ok;
		case ECmd::EmergencyBlow:
			return S.DepthM <= 0.5f ? EVerdict::Unknown : EVerdict::Ok;
		case ECmd::Target:
			// whether S<n> is held is up to the sonar's contact list (ASubmarinePawn::ContactByNo)
			return S.NumContacts <= 0 ? EVerdict::NoContact : EVerdict::Ok;
		case ECmd::Fire:
		{
			bool bClamped = false;
			if (C.AimKm > 0.f)
			{
				const float Max = C.Weapon == EWeapon::Missile ? MissileAimMaxKm : (C.Weapon == EWeapon::Mine ? MineAimMaxKm : TorpedoAimMaxKm);
				const float Km = Clamp(C.AimKm, AimMinKm, Max);
				bClamped = Km != C.AimKm;
				C.AimKm = Km;
				if (C.AimBearing >= 0.f)
				{
					C.AimBearing = std::fmod(std::fmod(C.AimBearing, 360.f) + 360.f, 360.f);
				}
			}
			if (C.Weapon == EWeapon::Missile)
			{
				if (S.DepthM > MissileMaxDepthM)
				{
					return EVerdict::MissileTooDeep;
				}
				if (C.AimKm <= 0.f && S.NumContacts <= 0)
				{
					return EVerdict::NoTarget;
				}
				return bClamped ? EVerdict::Clamped : EVerdict::Ok;
			}
			if (!S.bTubeFree)
			{
				return EVerdict::TubesBusy;
			}
			return bClamped ? EVerdict::Clamped : EVerdict::Ok;
		}
		case ECmd::Sonar:
		case ECmd::Decoy:
		case ECmd::Report:
		case ECmd::Cancel:
		case ECmd::Mode:
		case ECmd::Approve:
			return EVerdict::Ok;
		case ECmd::Intent:
			return C.Text.empty() ? EVerdict::Unknown : EVerdict::Ok;
		case ECmd::Task:
			if (C.Task == ETask::None)
			{
				return EVerdict::Unknown;
			}
			if ((C.Task == ETask::Follow || C.Task == ETask::Evade) && S.NumContacts <= 0)
			{
				return EVerdict::NoContact;
			}
			if (C.Task == ETask::DiveWhenDeep)
			{
				if (C.Value <= 0.f)
				{
					C.Value = 40.f;
				}
				if (C.Value > CrushDepthM)
				{
					return EVerdict::BelowCrush;
				}
			}
			return S.bEmergencyBlow ? EVerdict::Blowing : EVerdict::Ok;
		case ECmd::Voyage:
			return C.PortName.empty() ? EVerdict::Unknown : EVerdict::Ok;
		default:
			return EVerdict::Unknown;
		}
	}

	// ------------------------------------------------------------------------------------------ the helmsman

	/** Degrees to turn from Cur to Want (+ = to starboard). With a turn direction ordered, the long way round is kept
	 *  until the boat is within 10 degrees. */
	inline float HeadingErrorDeg(float CurDeg, float WantDeg, int32_t Turn)
	{
		float D = std::fmod(WantDeg - CurDeg, 360.f);
		if (D > 180.f) { D -= 360.f; }
		else if (D <= -180.f) { D += 360.f; }
		if (Turn > 0 && D < -10.f) { D += 360.f; }
		else if (Turn < 0 && D > 10.f) { D -= 360.f; }
		return D;
	}

	/** Rudder the helmsman orders: full rudder far off, easing off over the last ~10 degrees (no overshoot with this hull's
	 *  rudder-rate-limited turn), checked by the rate of turn. */
	inline float HelmRudderDeg(float ErrDeg, float YawRateDegS, float Kp = 3.f, float Kd = 2.f)
	{
		const float R = Kp * ErrDeg - Kd * YawRateDegS;
		const float M = SubmarineMath::MaxRudderDeg;
		return R > M ? M : (R < -M ? -M : R);
	}

	// ------------------------------------------------------------------------------------------ v0.31: the set course

	/** The set course (設定針路): the course to where the world map (or the captain's voice) sends the boat. Along a
	 *  route the helmsman steers for the point this far ahead on it, so a boat pushed off the route comes back onto it. */
	constexpr float CourseLookAheadKm = 6.f;
	/** a point at sea set on the submarine's map is reached this close */
	constexpr float MarkReachedKm = 0.5f;
	/** the set course swings this much (a bend in the route): the helmsman turns to it with a readback */
	constexpr float CourseBendDeg = 10.f;
	/** the helmsman moves the ordered rudder as the A / D keys do (degrees per second) */
	constexpr float HelmOrderRateDegS = 20.f;

	/** how far along the route to steer for: CourseLookAheadKm past the progress, never past the end */
	inline float CourseAimAlongKm(float AlongKm, float TotalKm)
	{
		const float A = AlongKm + CourseLookAheadKm;
		return A > TotalKm ? TotalKm : (A < 0.f ? 0.f : A);
	}

	/** The rudder the helmsman takes for a turn to a new course given by voice: 10 degrees for a few degrees, 15 up to 45,
	 *  20 up to 90, 30 beyond. + = starboard (面舵). */
	inline float CourseTurnRudderDeg(float ErrDeg)
	{
		const float A = std::fabs(ErrDeg);
		const float R = A <= 10.f ? 10.f : (A <= 45.f ? 15.f : (A <= 90.f ? 20.f : SubmarineMath::MaxRudderDeg));
		return ErrDeg < 0.f ? -R : R;
	}

	/** The rudder during that turn: the rudder taken, eased off as the bow comes onto the course (the helm's own easing,
	 *  never more than the rudder taken), so the boat steadies on the course without overshooting. */
	inline float CourseTurnHelmDeg(float ErrDeg, float YawRateDegS, float TakenRudderDeg)
	{
		const float M = std::fabs(TakenRudderDeg) < 1.f ? SubmarineMath::MaxRudderDeg : std::fabs(TakenRudderDeg);
		const float R = HelmRudderDeg(ErrDeg, YawRateDegS);
		return R > M ? M : (R < -M ? -M : R);
	}

	/** The turn is over (the helmsman says 「よーそろ」): on the course and hardly turning. */
	inline bool CourseTurnDone(float ErrDeg, float YawRateDegS)
	{
		return std::fabs(ErrDeg) < 1.f && std::fabs(YawRateDegS) < 0.15f;
	}

	/** Whether the helmsman steers by the set course himself: he was told to keep it, there is one, and no task of the
	 *  crew's steers instead (go_to_port steers by the set course itself; follow / evade / patrol steer their own). */
	inline bool HelmKeepsSetCourse(bool bKeepOrdered, bool bHasCourse, ETask Task)
	{
		return bKeepOrdered && bHasCourse && Task == ETask::None;
	}

	// ------------------------------------------------------------------------------------------ 21f: tasks

	constexpr float PatrolLegKm = 4.f;
	constexpr float FollowKm = 3.f;
	constexpr float TaskDepthM = 100.f;
	constexpr float EvadeDepthM = 250.f;
	constexpr float EvadeDoneKm = 8.f;
	constexpr float EvadeAlertDoneKm = 16.f;   // an escort still hunting us
	constexpr float CloseKm = 2.f;       // a contact this close and closing: the AI captain evades
	constexpr float EscortEvadeKm = 6.5f;   // an escort destroyer this close (or alert): the AI captain evades
	constexpr float TorpDecoyTriggerM = 2400.f;
	constexpr float TorpEvadeDepthM = 380.f;
	constexpr float FireRangeKm = 5.f;   // following inside this: torpedo range

	/** engine order to keep FollowKm astern: run up from far off, ease off near, stop when too close */
	inline int32_t FollowEngineOrder(float RangeKm)
	{
		return RangeKm > 6.f ? 3 : (RangeKm > FollowKm + 0.6f ? 2 : (RangeKm > FollowKm - 0.6f ? 1 : 0));
	}

	/** patrol: each leg turns 90 degrees to starboard */
	inline float PatrolLegHeading(float FirstDeg, int32_t Leg)
	{
		return std::fmod(std::fmod(FirstDeg + 90.f * float(Leg % 4), 360.f) + 360.f, 360.f);
	}

	/** 20l: TMA legs. Bearings alone give no range until the boat changes course, so a captain without a plot
	 *  on the contact runs legs across the line of sight: 50 deg off the bearing (40 off the route when making
	 *  for a port), alternating sides, 3 minutes each, slow and quiet. */
	constexpr float TmaLegS = 180.f;
	inline float TmaLegHeading(float BaseDeg, int32_t Leg, float OffsetDeg)
	{
		const float Side = (Leg % 2 == 0) ? 1.f : -1.f;
		return std::fmod(std::fmod(BaseDeg + Side * OffsetDeg, 360.f) + 360.f, 360.f);
	}
	/** a plot good enough to steer by: TMA quality fair (2) or good (3) */
	inline bool TmaGoodEnough(int32_t Quality) { return Quality >= 2; }

	/** where to steer to sit FollowKm astern of a plotted track (positions in m relative to us, velocity m/s);
	 *  a target hardly moving is closed straight */
	inline float TrailHeadingDeg(float RelX, float RelY, float Vx, float Vy)
	{
		const float V = std::sqrt(Vx * Vx + Vy * Vy);
		float Tx = RelX, Ty = RelY;
		if (V > 1.f)
		{
			Tx -= Vx / V * FollowKm * 1000.f;
			Ty -= Vy / V * FollowKm * 1000.f;
		}
		const float D = std::atan2(Ty, Tx) * 57.2957795f;
		return std::fmod(D + 360.f, 360.f);
	}

	/** depth for a task: TaskDeg where the sea is deep enough, else stay where the boat is told to be */
	inline float TaskDepth(float WantM, float ReachM, float OrderedM)
	{
		if (ReachM < 40.f)
		{
			return OrderedM;   // shallow water (a harbour): no diving for a task
		}
		const float D = ReachM - 10.f;
		return WantM < D ? WantM : D;
	}

	/** the AI captain's choice:
	 *  1. survival: evade an enemy torpedo, an escort threat, or a close closing contact;
	 *  2. captain's destination: if a voyage destination is set, navigate to that port (GoToPort) instead of chasing contacts or patrolling;
	 *  3. free operations: follow a contact if any; else patrol. */
	inline ETask CaptainChoice(int32_t NumContacts, float NearestKm, bool bClosing, bool bEscortThreat = false, bool bEnemyTorp = false, bool bHasDestination = false)
	{
		if (bEnemyTorp || bEscortThreat)
		{
			return ETask::Evade;
		}
		if (NumContacts > 0 && NearestKm < CloseKm && bClosing)
		{
			return ETask::Evade;
		}
		if (bHasDestination)
		{
			return ETask::GoToPort;
		}
		if (NumContacts <= 0)
		{
			return ETask::Patrol;
		}
		return ETask::Follow;
	}

	// ------------------------------------------------------------------------------------------ v0.24: XO proposals and the LLM captain

	constexpr float TacticalPeriodS = 30.f;     // the LLM captain looks round at least this often while it has standing orders
	constexpr float ProposalLifeS = 20.f;       // an XO proposal not approved by then is withdrawn
	constexpr float ProposalCooldownS = 30.f;   // no new proposal this soon after the last one (rate limit)
	constexpr float TacticalFailPauseS = 60.f;  // after the LLM fails or times out, the rule captain runs this long

	/** The reflex layer's check on a depth the tactical layer wants: never past the test depth, and never deeper than now
	 *  ordered while the hull is flooding. */
	inline float TacticalDepthGuard(float WantM, float OrderedM, bool bFlooding)
	{
		float M = WantM < 0.f ? 0.f : WantM;
		M = M > SubmarineMath::TestDepthM ? SubmarineMath::TestDepthM : M;
		if (bFlooding && M > OrderedM)
		{
			M = OrderedM;
		}
		return M;
	}

	/** Whether to ask the local AI for a tactical decision now. Captain mode with standing orders: on any event, or every
	 *  TacticalPeriodS. XO mode: only on an event, when nothing is waiting for the captain's answer and the cooldown is over. */
	inline bool TacticalShouldAsk(bool bCaptainMode, bool bHasIntent, bool bEvent, float SinceLastS, bool bProposalPending, float CooldownS)
	{
		if (bCaptainMode)
		{
			return bHasIntent && (bEvent || SinceLastS >= TacticalPeriodS);
		}
		return bEvent && !bProposalPending && CooldownS <= 0.f;
	}

	/** What the LLM captain may do with one of its own orders: run it, turn it into a proposal for the captain (weapons
	 *  always need the player's leave), or drop it (the AI captain cannot change the mode or its own orders). */
	enum class ETierUse : uint8_t { Run, Propose, Drop };
	inline ETierUse CaptainTierUse(const FCmd& C)
	{
		switch (C.Type)
		{
		case ECmd::Fire: return ETierUse::Propose;
		case ECmd::Mode:
		case ECmd::Intent:
		case ECmd::Approve:
		case ECmd::Cancel:
		case ECmd::None: return ETierUse::Drop;
		default: return ETierUse::Run;
		}
	}

	/** The XO's ready-made answer to an incoming enemy torpedo (no time to ask the AI): decoy, beam the torpedo, full ahead,
	 *  deep. Returns how many orders were written (4). */
	inline int TorpProposal(float TorpBearingDeg, float ReachM, FCmd* Out)
	{
		Out[0] = FCmd(); Out[0].Type = ECmd::Decoy;
		Out[1] = FCmd(); Out[1].Type = ECmd::Heading; Out[1].Value = std::fmod(std::fmod(TorpBearingDeg + 90.f, 360.f) + 360.f, 360.f);
		Out[2] = FCmd(); Out[2].Type = ECmd::Engine; Out[2].Value = 3.f;
		const float Deep = ReachM - 10.f;
		Out[3] = FCmd(); Out[3].Type = ECmd::Depth; Out[3].Value = Deep < 380.f ? (Deep > 0.f ? Deep : 0.f) : 380.f;
		return 4;
	}

	/** whether the AI captain should launch an acoustic decoy against an incoming enemy torpedo */
	inline bool CaptainShouldDropDecoy(float NearestEnemyTorpM, float DecoyCooldownS)
	{
		return NearestEnemyTorpM >= 0.f && NearestEnemyTorpM <= TorpDecoyTriggerM && DecoyCooldownS <= 0.f;
	}

	/** beam-evasion heading (90 deg off the incoming torpedo bearing) so the decoy draws the seeker away */
	inline float CaptainTorpEvadeHeadingDeg(float TorpBearingDeg)
	{
		return std::fmod(std::fmod(TorpBearingDeg + 90.f, 360.f) + 360.f, 360.f);
	}

	// ------------------------------------------------------------------------------------------ quick parser

	namespace Detail
	{
		inline bool At(const std::wstring& S, size_t I, const wchar_t* K)
		{
			const size_t N = std::wcslen(K);
			return S.compare(I, N, K) == 0;
		}

		inline std::wstring Normalise(const wchar_t* Text)
		{
			std::wstring S;
			for (const wchar_t* P = Text; *P; ++P)
			{
				wchar_t C = *P;
				if (C >= L'０' && C <= L'９') { C = wchar_t(L'0' + (C - L'０')); }
				else if (C >= L'Ａ' && C <= L'Ｚ') { C = wchar_t(L'A' + (C - L'Ａ')); }
				else if (C >= L'ａ' && C <= L'ｚ') { C = wchar_t(L'A' + (C - L'ａ')); }
				else if (C >= L'a' && C <= L'z') { C = wchar_t(L'A' + (C - L'a')); }
				else if (C == L'　') { C = L' '; }
				S.push_back(C);
			}
			return S;
		}

		inline int KanjiDigit(wchar_t C)
		{
			static const wchar_t* D = L"〇一二三四五六七八九";
			for (int I = 0; I < 10; ++I) { if (D[I] == C) { return I; } }
			return C == L'零' ? 0 : -1;
		}

		/** Reads a number after a keyword: 090 / ０９０ / 一五〇 / 百五十 / まるきゅうまる. Returns characters used (0 = none). */
		inline size_t ReadNumber(const std::wstring& S, size_t I0, float& Out)
		{
			size_t I = I0;
			// skip spaces and particles
			while (I < S.size() && (S[I] == L' ' || S[I] == L'を' || S[I] == L'に' || S[I] == L'へ' || S[I] == L'は' || S[I] == L'、' || S[I] == L':' || S[I] == L'：'))
			{
				++I;
			}
			// ASCII digits
			size_t J = I;
			while (J < S.size() && ((S[J] >= L'0' && S[J] <= L'9') || (S[J] == L'.' && J > I)))
			{
				++J;
			}
			if (J > I)
			{
				Out = float(std::wcstod(S.substr(I, J - I).c_str(), nullptr));
				return J - I0;
			}
			// kanji: positional (百五十) or digit by digit (一五〇)
			J = I;
			bool bPos = false;
			while (J < S.size() && (KanjiDigit(S[J]) >= 0 || S[J] == L'十' || S[J] == L'百'))
			{
				bPos |= S[J] == L'十' || S[J] == L'百';
				++J;
			}
			if (J > I)
			{
				int Total = 0, Cur = 0;
				for (size_t K = I; K < J; ++K)
				{
					const int D = KanjiDigit(S[K]);
					if (!bPos) { Total = Total * 10 + D; continue; }
					if (D >= 0) { Cur = D; }
					else if (S[K] == L'百') { Total += (Cur ? Cur : 1) * 100; Cur = 0; }
					else { Total += (Cur ? Cur : 1) * 10; Cur = 0; }
				}
				Out = float(Total + (bPos ? Cur : 0));
				return J - I0;
			}
			// kana digits as read out on the bridge
			static const wchar_t* Words[] = { L"まる", L"ゼロ", L"ひと", L"いち", L"ふた", L"さん", L"よん", L"ご", L"ろく", L"なな", L"はち", L"きゅう" };
			static const int Vals[] = { 0, 0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
			int Total = 0, N = 0;
			for (bool bMore = true; bMore;)
			{
				bMore = false;
				for (int W = 0; W < 12; ++W)
				{
					if (At(S, J, Words[W]))
					{
						Total = Total * 10 + Vals[W];
						J += std::wcslen(Words[W]);
						++N;
						bMore = true;
						break;
					}
				}
			}
			if (N >= 2)
			{
				Out = float(Total);
				return J - I0;
			}
			return 0;
		}
	}

	/** Map Japanese (kanji / kana) place names to English port names in Content/CruiseShip/World/Data/ports.csv. */
	inline std::wstring ResolvePortAlias(const wchar_t* Raw)
	{
		if (!Raw || !*Raw)
		{
			return std::wstring();
		}
		const std::wstring S(Raw);
		struct FAlias { const wchar_t* Jp; const wchar_t* En; };
		static const FAlias Table[] = {
			// Japan (civilian & naval)
			{ L"横須賀", L"Yokosuka" }, { L"よこすか", L"Yokosuka" }, { L"ヨコスカ", L"Yokosuka" },
			{ L"横浜", L"Yokohama" }, { L"よこはま", L"Yokohama" }, { L"ヨコハマ", L"Yokohama" },
			{ L"東京", L"Tokyo" }, { L"とうきょう", L"Tokyo" }, { L"トウキョウ", L"Tokyo" },
			{ L"大阪", L"Osaka" }, { L"おおさか", L"Osaka" }, { L"オオサカ", L"Osaka" },
			{ L"神戸", L"Kobe" }, { L"こうべ", L"Kobe" }, { L"コウベ", L"Kobe" },
			{ L"呉", L"Kure" }, { L"くれ", L"Kure" },
			{ L"舞鶴", L"Maizuru" }, { L"まいづる", L"Maizuru" },
			{ L"福岡", L"Fukuoka" }, { L"博多", L"Fukuoka" }, { L"ふくおか", L"Fukuoka" }, { L"はかた", L"Fukuoka" },
			{ L"函館", L"Hakodate" }, { L"はこだて", L"Hakodate" },
			{ L"鹿児島", L"Kagoshima" }, { L"かごしま", L"Kagoshima" },
			{ L"那覇", L"Naha" }, { L"沖縄", L"Naha" }, { L"なは", L"Naha" }, { L"おきなわ", L"Naha" },
			// East Asia / Pacific / Indian Ocean
			{ L"釜山", L"Busan" }, { L"プサン", L"Busan" }, { L"ぷさん", L"Busan" },
			{ L"鎮海", L"Jinhae" }, { L"チンヘ", L"Jinhae" },
			{ L"上海", L"Shanghai" }, { L"シャンハイ", L"Shanghai" },
			{ L"香港", L"Hong Kong" }, { L"ホンコン", L"Hong Kong" },
			{ L"基隆", L"Keelung" }, { L"台北", L"Keelung" }, { L"台湾", L"Keelung" },
			{ L"寧波", L"Ningbo" }, { L"廈門", L"Xiamen" }, { L"アモイ", L"Xiamen" },
			{ L"シンガポール", L"Singapore" }, { L"チャンギ", L"Changi" },
			{ L"グアム", L"Apra Harbor" }, { L"アプラ", L"Apra Harbor" },
			{ L"シドニー", L"Sydney" }, { L"ケアンズ", L"Cairns" },
			{ L"ウラジオストク", L"Vladivostok" },
			{ L"バンコク", L"Laem Chabang" }, { L"レムチャバン", L"Laem Chabang" },
			{ L"ムンバイ", L"Bombay" }, { L"ボンベイ", L"Bombay" },
			{ L"ドバイ", L"Dubai" }, { L"アブダビ", L"Abu Dhabi" },
			{ L"ディエゴガルシア", L"Diego Garcia" },
			// Americas
			{ L"真珠湾", L"Pearl Harbor" }, { L"パールハーバー", L"Pearl Harbor" },
			{ L"ホノルル", L"Honolulu" }, { L"ハワイ", L"Honolulu" },
			{ L"サンディエゴ", L"San Diego" }, { L"ポイントロマ", L"Point Loma" },
			{ L"ロサンゼルス", L"Los Angeles" }, { L"シアトル", L"Seattle" },
			{ L"ニューヨーク", L"New York" }, { L"ノーフォーク", L"Norfolk" },
			{ L"ハリファックス", L"Halifax" }, { L"サントス", L"Santos" },
			{ L"グロトン", L"Groton" }, { L"キングスベイ", L"Kings Bay" },
			// Europe / Africa
			{ L"ロンドン", L"London" }, { L"ドーバー", L"Dover" }, { L"ベルファスト", L"Belfast" },
			{ L"ロッテルダム", L"Rotterdam" }, { L"ハンブルク", L"Hamburg" }, { L"ブレーメン", L"Bremen" },
			{ L"アントワープ", L"Antwerpen" },
			{ L"マルセイユ", L"Marseille" }, { L"トゥーロン", L"Toulon" }, { L"カレー", L"Calais" }, { L"ボルドー", L"Bordeaux" },
			{ L"バルセロナ", L"Barcelona" }, { L"バレンシア", L"Valencia" }, { L"ビルバオ", L"Bilbao" }, { L"ロタ", L"Rota" },
			{ L"ピレウス", L"Piraeus" }, { L"アテネ", L"Piraeus" }, { L"タラント", L"Taranto" }, { L"ラスペツィア", L"La Spezia" },
			{ L"ケープタウン", L"Cape Town" }, { L"ジブチ", L"Djibouti" },
			{ L"ファスレーン", L"Faslane" }, { L"デボンポート", L"Devonport" }, { L"セヴェロモルスク", L"Severomorsk" },
		};
		for (const FAlias& A : Table)
		{
			if (S.find(A.Jp) != std::wstring::npos)
			{
				return std::wstring(A.En);
			}
		}
		return std::wstring();
	}

	/** Extract a destination port name from a spoken/typed utterance (e.g. 「横浜に向かえ」「シンガポールへ航海」「Yokohama」).
	 *  Checks Japanese aliases first, then falls back to ASCII port names (length >= 3, excluding units like km/kn). */
	inline std::wstring ExtractVoyagePort(const wchar_t* Raw)
	{
		if (!Raw || !*Raw)
		{
			return std::wstring();
		}
		if (std::wstring Alias = ResolvePortAlias(Raw); !Alias.empty())
		{
			return Alias;
		}
		std::wstring Run, Best;
		auto Flush = [&]()
		{
			while (!Run.empty() && Run.back() == L' ') { Run.pop_back(); }
			bool bHasLower = false;
			for (wchar_t C : Run) { if (C >= L'a' && C <= L'z') { bHasLower = true; break; } }
			if (Run.size() >= 4 && bHasLower)
			{
				if (Run.size() > Best.size()) { Best = Run; }
			}
			Run.clear();
		};
		for (const wchar_t* P = Raw; *P; ++P)
		{
			const wchar_t Ch = *P;
			const bool bAlpha = (Ch >= L'A' && Ch <= L'Z') || (Ch >= L'a' && Ch <= L'z') || Ch == L'-';
			if (bAlpha) { Run.push_back(Ch); }
			else if (Ch == L' ' && !Run.empty()) { Run.push_back(L' '); }
			else { Flush(); }
		}
		Flush();
		return Best;
	}

	/** Understands the common bridge orders without the LLM. Returns how many orders were written to Out (0 = not
	 *  understood: hand the sentence to the LLM). Examples: 「面舵、針路 090、深さ 150、強速」「潜望鏡深度」「魚雷発射」.
	 *  bWhole (optional) tells whether every word of the sentence was understood; when it is false (「全速で南へ」 gives only
	 *  the engine order) the game hands the whole sentence to the LLM and uses these orders only if the LLM is not there. */
	inline int ParseQuick(const wchar_t* Text, FCmd* Out, int MaxOut, bool* bWhole = nullptr)
	{
		using namespace Detail;
		const std::wstring S = Normalise(Text);
		std::wstring Covered(S.size(), L'0');
		FCmd Found[16];
		int N = 0;
		EWeapon Weapon = EWeapon::Torpedo;
		bool bDecoyFired = false;
		bool bExplicitDepth = false;
		// a point to fire at: 「方位 090、距離 5 km」「北東 3 キロ」
		float RangeKm = -1.f, CompassDeg = -1.f;
		int BearingAt = -1;
		int ShotCount = 1;   // 「2 本ずつ」
		bool bCountSaid = false, bWeaponSaid = false;
		auto Add = [&](const FCmd& C) { if (N < 16) { Found[N++] = C; } };
		// a number with a unit of distance after it (km by default when bUnitOptional): returns characters used
		auto ReadRange = [&](size_t I0, bool bUnitOptional, float& OutKm) -> size_t
		{
			float V = 0.f;
			const size_t U = ReadNumber(S, I0, V);
			if (!U)
			{
				return 0;
			}
			size_t K = I0 + U;
			while (K < S.size() && S[K] == L' ') { ++K; }
			struct FUnit { const wchar_t* W; float Km; };
			static const FUnit Units[] = { { L"キロメートル", 1.f }, { L"キロ", 1.f }, { L"KM", 1.f }, { L"海里", 1.852f }, { L"マイル", 1.852f },
				{ L"メートル", 0.001f }, { L"M", 0.001f } };
			for (const FUnit& Un : Units)
			{
				if (At(S, K, Un.W))
				{
					OutKm = V * Un.Km;
					return K + std::wcslen(Un.W) - I0;
				}
			}
			if (!bUnitOptional)
			{
				return 0;
			}
			OutKm = V;
			return U;
		};

		struct FWord { const wchar_t* W; int Kind; float V; };
		// longest first where words share a beginning
		enum { kRudderR, kRudderL, kMid, kSteady, kHeading, kDepth, kDepthTo, kBlow, kEngine, kActive, kPassive, kNext, kContact,
			kWeapon, kFireWord, kDecoy, kReport, kCancel, kBearing, kRange, kCompass, kTask, kMode, kApprove, kCourse, kSetWord, kCount };
		static const FWord Words[] = {
			{ L"緊急浮上", kBlow, 0.f }, { L"メインタンクブロー", kBlow, 0.f },
			{ L"潜望鏡深度", kDepthTo, SubmarineMath::PeriscopeDepthM }, { L"潜望鏡", kDepthTo, SubmarineMath::PeriscopeDepthM },
			{ L"浮上", kDepthTo, 0.f }, { L"ふじょう", kDepthTo, 0.f }, { L"潜航", kDepthTo, 40.f }, { L"潜行", kDepthTo, 40.f }, { L"せんこう", kDepthTo, 40.f },
			{ L"深さ", kDepth, 0.f }, { L"深度", kDepth, 0.f }, { L"ふかさ", kDepth, 0.f },
			{ L"面舵", kRudderR, 0.f }, { L"おもかじ", kRudderR, 0.f }, { L"オモカジ", kRudderR, 0.f },
			{ L"取舵", kRudderL, 0.f }, { L"とりかじ", kRudderL, 0.f }, { L"トリカジ", kRudderL, 0.f },
			{ L"舵中央", kMid, 0.f }, { L"舵戻せ", kMid, 0.f }, { L"もどせ", kMid, 0.f }, { L"戻せ", kMid, 0.f },
			{ L"ヨーソロー", kSteady, 0.f }, { L"ヨーソロ", kSteady, 0.f }, { L"ようそろ", kSteady, 0.f }, { L"宜候", kSteady, 0.f },
			{ L"針路", kHeading, 0.f }, { L"しんろ", kHeading, 0.f }, { L"方位", kBearing, 0.f },
			// v0.31: the set course of the world map (設定針路に戻せ・設定針路をとれ・設定針路 090), and 「針路 090 に設定」
			{ L"設定針路", kCourse, 0.f }, { L"設定進路", kCourse, 0.f }, { L"せっていしんろ", kCourse, 0.f }, { L"予定針路", kCourse, 0.f },
			{ L"予定進路", kCourse, 0.f }, { L"計画針路", kCourse, 0.f }, { L"航路に戻", kCourse, 0.f }, { L"航路へ戻", kCourse, 0.f },
			{ L"設定", kSetWord, 0.f }, { L"せってい", kSetWord, 0.f },
			{ L"距離", kRange, 0.f }, { L"きょり", kRange, 0.f },
			{ L"北東", kCompass, 45.f }, { L"南東", kCompass, 135.f }, { L"南西", kCompass, 225.f }, { L"北西", kCompass, 315.f },
			{ L"北", kCompass, 0.f }, { L"東", kCompass, 90.f }, { L"南", kCompass, 180.f }, { L"西", kCompass, 270.f },
			{ L"後進一杯", kEngine, -3.f }, { L"後進いっぱい", kEngine, -3.f }, { L"後進全速", kEngine, -3.f }, { L"後進半速", kEngine, -2.f }, { L"後進微速", kEngine, -1.f }, { L"後進", kEngine, -1.f },
			{ L"前進一杯", kEngine, 3.f }, { L"前進いっぱい", kEngine, 3.f }, { L"前進全速", kEngine, 3.f }, { L"前進強速", kEngine, 3.f }, { L"前進原速", kEngine, 2.f },
			{ L"前進半速", kEngine, 2.f }, { L"前進微速", kEngine, 1.f }, { L"前進", kEngine, 1.f },
			{ L"全速", kEngine, 3.f }, { L"強速", kEngine, 3.f }, { L"原速", kEngine, 2.f }, { L"半速", kEngine, 2.f }, { L"微速", kEngine, 1.f },
			{ L"機関停止", kEngine, 0.f }, { L"停止", kEngine, 0.f },
			{ L"アクティブ", kActive, 0.f }, { L"探信", kActive, 0.f }, { L"ピン", kActive, 0.f }, { L"パッシブ", kPassive, 0.f },
			{ L"次の目標", kNext, 0.f }, { L"目標変更", kNext, 0.f }, { L"目標切り替え", kNext, 0.f }, { L"エス", kContact, 0.f }, { L"S", kContact, 0.f },
			{ L"魚雷", kWeapon, float(int(EWeapon::Torpedo)) }, { L"ミサイル", kWeapon, float(int(EWeapon::Missile)) }, { L"機雷", kWeapon, float(int(EWeapon::Mine)) },
			{ L"発射", kFireWord, 0.f }, { L"撃て", kFireWord, 0.f }, { L"うて", kFireWord, 0.f }, { L"敷設", kFireWord, 0.f },
			{ L"デコイ", kDecoy, 0.f },
			// v0.31: shots per target (「S3 と S5 に魚雷 1 本ずつ」「S4 に 2 本」「それぞれ 2 発」)
			{ L"本ずつ", kCount, 1.f }, { L"発ずつ", kCount, 1.f }, { L"本", kCount, 1.f }, { L"発", kCount, 1.f },
			{ L"それぞれ", kCount, 0.f }, { L"各", kCount, 0.f },
			{ L"報告", kReport, 0.f }, { L"状況", kReport, 0.f }, { L"現状", kReport, 0.f },
			{ L"哨戒", kTask, float(int(ETask::Patrol)) }, { L"しょうかい", kTask, float(int(ETask::Patrol)) },
			{ L"追尾", kTask, float(int(ETask::Follow)) }, { L"追跡", kTask, float(int(ETask::Follow)) }, { L"ついび", kTask, float(int(ETask::Follow)) },
			{ L"回避", kTask, float(int(ETask::Evade)) }, { L"かいひ", kTask, float(int(ETask::Evade)) },
			{ L"帰港", kTask, float(int(ETask::GoToPort)) }, { L"入港", kTask, float(int(ETask::GoToPort)) },
			{ L"艦長モード", kMode, 1.f }, { L"副長モード", kMode, 0.f },
			{ L"よし、やれ", kApprove, 1.f }, { L"よしやれ", kApprove, 1.f }, { L"許可する", kApprove, 1.f }, { L"許可", kApprove, 1.f },
			{ L"承認", kApprove, 1.f }, { L"実行せよ", kApprove, 1.f }, { L"実行しろ", kApprove, 1.f }, { L"やってくれ", kApprove, 1.f },
			{ L"実行", kApprove, 1.f }, { L"その案で", kApprove, 1.f },
			{ L"却下", kApprove, 0.f }, { L"不許可", kApprove, 0.f }, { L"待て", kApprove, 0.f }, { L"まて", kApprove, 0.f },
			{ L"取り消し", kCancel, 0.f }, { L"とりけし", kCancel, 0.f }, { L"中止", kCancel, 0.f }, { L"撃ち方やめ", kCancel, 0.f }, { L"やめ", kCancel, 0.f },
		};

		for (size_t I = 0; I < S.size();)
		{
			const FWord* Hit = nullptr;
			for (const FWord& W : Words)
			{
				if (At(S, I, W.W) && (!Hit || std::wcslen(W.W) > std::wcslen(Hit->W)))
				{
					Hit = &W;
				}
			}
			if (!Hit)
			{
				++I;
				continue;
			}
			const size_t Start = I;
			I += std::wcslen(Hit->W);
			float Num = 0.f;
			FCmd C;
			switch (Hit->Kind)
			{
			case kRudderR:
			case kRudderL:
			{
				const float Sign = Hit->Kind == kRudderR ? 1.f : -1.f;
				size_t K = I;
				while (K < S.size() && S[K] == L' ') { ++K; }
				float Deg = 15.f;
				if (At(S, K, L"一杯") || At(S, K, L"いっぱい")) { Deg = SubmarineMath::MaxRudderDeg; I = K + (At(S, K, L"一杯") ? 2 : 4); }
				else if (const size_t U = ReadNumber(S, I, Num)) { Deg = Num; I += U; }
				C.Type = ECmd::Rudder;
				C.Value = Sign * Deg;
				Add(C);
				break;
			}
			case kMid:
				C.Type = ECmd::Rudder;
				C.Value = 0.f;
				Add(C);
				break;
			case kSteady:
				C.Type = ECmd::Heading;
				C.Value = -1.f;
				Add(C);
				break;
			case kHeading:
				if (const size_t U = ReadNumber(S, I, Num)) { I += U; C.Type = ECmd::Heading; C.Value = Num; Add(C); }
				break;
			case kCourse:
			{
				// 「設定針路 090」 sets it; otherwise take / return to it. The verb after it is part of the order, so
				// 「戻せ」 is not read as 「舵戻せ」 (midships).
				size_t K = I;
				while (K < S.size() && (S[K] == L' ' || S[K] == L'、' || S[K] == L'を' || S[K] == L'に' || S[K] == L'へ' || S[K] == L'は')) { ++K; }
				C.Type = ECmd::Course;
				C.Value = -1.f;
				if (const size_t U = ReadNumber(S, K, Num)) { C.Value = Num; I = K + U; }
				else
				{
					static const wchar_t* Verbs[] = { L"戻せ", L"戻れ", L"戻し", L"戻る", L"もどせ", L"もどれ", L"もどし", L"もどる",
						L"とれ", L"取れ", L"とる", L"取る", L"乗せろ", L"乗れ", L"のせろ", L"のれ", L"向け", L"むけ", L"復帰", L"せ", L"れ", L"し", L"る" };
					size_t Best = 0;
					for (const wchar_t* Vb : Verbs)
					{
						if (At(S, K, Vb) && std::wcslen(Vb) > Best) { Best = std::wcslen(Vb); }
					}
					if (Best > 0) { I = K + Best; }
				}
				Add(C);
				break;
			}
			case kSetWord:
				// 「針路 090 に設定」「針路を 090 に設定しろ」: the heading just read becomes the set course
				if (N > 0 && Found[N - 1].Type == ECmd::Heading && Found[N - 1].Value >= 0.f)
				{
					Found[N - 1].Type = ECmd::Course;
					Found[N - 1].Turn = 0;
				}
				break;
			case kBearing:
				// 方位 090: a heading, or with a range and a fire order the bearing of the point to fire at
				if (const size_t U = ReadNumber(S, I, Num))
				{
					I += U;
					C.Type = ECmd::Heading;
					C.Value = Num;
					BearingAt = N;
					Add(C);
					float Km = 0.f;
					if (const size_t R = ReadRange(I, false, Km)) { I += R; RangeKm = Km; }
				}
				break;
			case kRange:
			{
				float Km = 0.f;
				if (const size_t R = ReadRange(I, true, Km)) { I += R; RangeKm = Km; }
				break;
			}
			case kCompass:
			{
				CompassDeg = Hit->V;
				float Km = 0.f;
				if (const size_t R = ReadRange(I, false, Km)) { I += R; RangeKm = Km; }
				break;
			}
			case kDepth:
				if (const size_t U = ReadNumber(S, I, Num)) { I += U; C.Type = ECmd::Depth; C.Value = Num; bExplicitDepth = true; Add(C); }
				break;
			case kDepthTo:
				if (Hit->V == 40.f && bExplicitDepth) { break; }   // 「深さ 150 まで潜航しろ」: keep 150, not 潜航's default 40
				C.Type = ECmd::Depth;
				C.Value = Hit->V;
				Add(C);
				break;
			case kBlow:
				C.Type = ECmd::EmergencyBlow;
				Add(C);
				break;
			case kEngine:
				C.Type = ECmd::Engine;
				C.Value = Hit->V;
				Add(C);
				break;
			case kActive:
			case kPassive:
				C.Type = ECmd::Sonar;
				C.bOn = Hit->Kind == kActive;
				Add(C);
				break;
			case kNext:
				C.Type = ECmd::Target;
				C.Index = -1;
				Add(C);
				break;
			case kContact:
			{
				// S2 / エス2: only with a number right after it
				size_t K = I;
				float V = 0.f;
				if (K < S.size() && S[K] >= L'0' && S[K] <= L'9' && ReadNumber(S, K, V) && V >= 1.f)
				{
					I += ReadNumber(S, K, V);
					C.Type = ECmd::Target;
					C.Index = int32_t(V) - 1;
					Add(C);
				}
				break;
			}
			case kWeapon:
				Weapon = EWeapon(int(Hit->V));
				bWeaponSaid = true;
				break;
			case kFireWord:
				if (bDecoyFired)
				{
					bDecoyFired = false;   // デコイ発射: the decoy, not a torpedo
					break;
				}
				C.Type = ECmd::Fire;
				C.Weapon = Weapon;
				Add(C);
				break;
			case kDecoy:
				C.Type = ECmd::Decoy;
				Add(C);
				bDecoyFired = true;
				break;
			case kReport:
				C.Type = ECmd::Report;
				Add(C);
				break;
			case kCancel:
				C.Type = ECmd::Cancel;
				Add(C);
				break;
			case kTask:
				C.Type = ECmd::Task;
				C.Task = ETask(int(Hit->V));
				Add(C);
				break;
			case kMode:
				C.Type = ECmd::Mode;
				C.bOn = Hit->V > 0.5f;
				Add(C);
				break;
			case kApprove:
				C.Type = ECmd::Approve;
				C.bOn = Hit->V > 0.5f;
				Add(C);
				break;
			case kCount:
			{
				// the number just before 本／発 (「2 本」「二発」): how many each target gets
				if (Hit->V <= 0.f) { break; }
				size_t K = Start;
				while (K > 0 && S[K - 1] == L' ') { --K; }
				int Shots = 0;
				if (K > 0)
				{
					const wchar_t Ch = S[K - 1];
					if (Ch >= L'1' && Ch <= L'9') { Shots = int(Ch - L'0'); }
					else if (Ch == L'一') { Shots = 1; } else if (Ch == L'二') { Shots = 2; } else if (Ch == L'三') { Shots = 3; } else if (Ch == L'四') { Shots = 4; }
					const bool bDigitBefore = K >= 2 && S[K - 2] >= L'0' && S[K - 2] <= L'9';   // 「12 本」: not ours
					if (Shots > 0 && !bDigitBefore)
					{
						ShotCount = Shots < 4 ? Shots : 4;
						bCountSaid = true;
						Covered[K - 1] = L'1';
					}
				}
				break;
			}
			}
			for (size_t K = Start; K < I && K < S.size(); ++K)
			{
				Covered[K] = L'1';
			}
		}
		if (bWhole)
		{
			// what is left may only be particles, order endings and units: 「針路を 090 にしろ」「深さ百メートルだ」
			static const wchar_t* Filler = L" 、。，,.!！?？・ーをにへはでのとがだよろせしてくれさいなるまで度メトルM";
			*bWhole = N > 0;
			for (size_t K = 0; K < S.size() && *bWhole; ++K)
			{
				*bWhole = Covered[K] == L'1' || std::wcschr(Filler, S[K]) != nullptr;
			}
		}

		// 「S2 に魚雷 2 本」: a weapon and how many is an order to fire, even without 発射・撃て
		if (bCountSaid && bWeaponSaid)
		{
			bool bFire = false;
			for (int K = 0; K < N; ++K) { bFire |= Found[K].Type == ECmd::Fire; }
			if (!bFire)
			{
				FCmd F;
				F.Type = ECmd::Fire;
				F.Weapon = Weapon;
				Add(F);
			}
		}
		// a fire order with a range: the weapon goes to that point. 方位 then gives the point's bearing, not a new heading.
		bool bAimed = false;
		if (RangeKm > 0.f)
		{
			for (int K = 0; K < N; ++K)
			{
				if (Found[K].Type == ECmd::Fire)
				{
					Found[K].AimKm = RangeKm;
					Found[K].AimBearing = CompassDeg >= 0.f ? CompassDeg : (BearingAt >= 0 ? Found[BearingAt].Value : -1.f);
					bAimed = true;
				}
			}
			if (bAimed && BearingAt >= 0)
			{
				Found[BearingAt].Type = ECmd::None;
			}
		}
		if (bWhole && *bWhole && (CompassDeg >= 0.f || RangeKm > 0.f) && !bAimed)
		{
			*bWhole = false;   // 「北東へ」「5 km 進め」: not ours to read; the AI may
		}
		// 「面舵、針路 090」: the rudder word gives the direction of the turn to the new heading
		int HeadingAt = -1;
		for (int K = 0; K < N; ++K)
		{
			if (Found[K].Type == ECmd::Heading && Found[K].Value >= 0.f) { HeadingAt = K; }
		}
		int M = 0;
		FCmd Merged[16];
		for (int K = 0; K < N; ++K)
		{
			FCmd C = Found[K];
			if (C.Type == ECmd::None)
			{
				continue;
			}
			if (HeadingAt >= 0 && C.Type == ECmd::Rudder && C.Value != 0.f)
			{
				Found[HeadingAt].Turn = C.Value > 0.f ? 1 : -1;
				continue;
			}
			if (HeadingAt >= 0 && C.Type == ECmd::Heading && C.Value < 0.f)
			{
				continue;   // 「針路 090 ヨーソロー」
			}
			Merged[M++] = C;
		}
		// copy the turn set above into the merged heading, then keep only the last of each kind of setting
		for (int K = 0; K < M; ++K)
		{
			if (Merged[K].Type == ECmd::Heading && Merged[K].Value >= 0.f && HeadingAt >= 0) { Merged[K].Turn = Found[HeadingAt].Turn; }
		}
		int Count = 0;
		for (int K = 0; K < M; ++K)
		{
			const ECmd T = Merged[K].Type;
			bool bLater = false;
			if (T == ECmd::Engine || T == ECmd::Depth || T == ECmd::Heading || T == ECmd::Rudder || T == ECmd::Sonar || T == ECmd::Course
				|| T == ECmd::Report || T == ECmd::Cancel || T == ECmd::EmergencyBlow || T == ECmd::Task || T == ECmd::Mode || T == ECmd::Approve)   // 「状況報告」 is one report
			{
				for (int L = K + 1; L < M; ++L) { bLater |= Merged[L].Type == T; }
			}
			if (!bLater && Count < MaxOut)
			{
				Out[Count++] = Merged[K];
			}
		}
		// conditional dive: 「潜行可能な水域まで行って潜行して」「沖に出て潜れ」 -> move to deep water first, then dive
		{
			bool bMoveDeep = false;
			for (const wchar_t* Cue : { L"水域", L"海域", L"沖", L"深い所", L"深いところ", L"潜行可能", L"潜航可能", L"潜れる" })
			{
				if (S.find(Cue) != std::wstring::npos) { bMoveDeep = true; break; }
			}
			if (bMoveDeep)
			{
				int DepthIdx = -1;
				for (int K = 0; K < Count; ++K)
				{
					if (Out[K].Type == ECmd::Depth && Out[K].Value > 0.f) { DepthIdx = K; break; }
				}
				const bool bDiveVerb = S.find(L"潜れ") != std::wstring::npos || S.find(L"もぐれ") != std::wstring::npos
					|| S.find(L"潜って") != std::wstring::npos || S.find(L"もぐって") != std::wstring::npos;
				if (DepthIdx >= 0)
				{
					FCmd D;
					D.Type = ECmd::Task;
					D.Task = ETask::DiveWhenDeep;
					D.Value = Out[DepthIdx].Value;
					Out[DepthIdx] = D;
				}
				else if (bDiveVerb && Count < MaxOut)
				{
					FCmd D;
					D.Type = ECmd::Task;
					D.Task = ETask::DiveWhenDeep;
					D.Value = 40.f;
					Out[Count++] = D;
				}
			}
		}
		// v0.31: several targets for one fire order (「S3 と S5 に魚雷発射」): one target and one fire order each, in the
		// order said. Value of a fire order is how many it sends (「2 本ずつ」), 0 = one.
		{
			FCmd Res[16];
			int R = 0;
			int TgtAt[4];
			int NT = 0;
			bool bExpand = false;
			for (int K = 0; K < Count; ++K)
			{
				bExpand |= Out[K].Type == ECmd::Fire && Out[K].AimKm <= 0.f;
			}
			if (bExpand)
			{
				for (int K = 0; K < Count && R < 16; ++K)
				{
					const FCmd& C = Out[K];
					if (C.Type == ECmd::Target && C.Index >= 0)
					{
						bool bSeen = false;
						for (int L = 0; L < NT; ++L) { bSeen |= Out[TgtAt[L]].Index == C.Index; }
						if (!bSeen && NT < 4) { TgtAt[NT++] = K; }
						continue;
					}
					if (C.Type == ECmd::Fire && C.AimKm <= 0.f)
					{
						FCmd F = C;
						F.Value = ShotCount > 1 ? float(ShotCount) : 0.f;
						if (NT == 0) { Res[R++] = F; }
						for (int L = 0; L < NT && R + 1 < 16; ++L)
						{
							Res[R++] = Out[TgtAt[L]];
							Res[R++] = F;
						}
						NT = 0;
						continue;
					}
					Res[R++] = C;
				}
				for (int L = 0; L < NT && R < 16; ++L) { Res[R++] = Out[TgtAt[L]]; }   // a target with no fire order: just selected
				Count = 0;
				for (int K = 0; K < R && Count < MaxOut; ++K) { Out[Count++] = Res[K]; }
			}
		}
		if ((Count == 0 || (Count == 1 && Out[0].Type == ECmd::Task && Out[0].Task == ETask::GoToPort)) && MaxOut > 0)
		{
			if (const std::wstring Port = ExtractVoyagePort(Text); !Port.empty())
			{
				FCmd V;
				V.Type = ECmd::Voyage;
				V.PortName = Port;
				Out[0] = V;
				if (bWhole) { *bWhole = true; }
				return 1;
			}
		}
		return Count;
	}

	// ------------------------------------------------------------------ 21e: fixing what speech recognition misheard

	namespace Reading
	{
		/** consonant class and vowel of a katakana mora: voiced and unvoiced share a class (カ/ガ, ス/ズ, ハ/バ/パ) */
		struct FMoraSound { wchar_t C = 0; wchar_t V = 0; };

		inline FMoraSound SoundOf(wchar_t Ch)
		{
			// rows of the kana table: consonant class, then the five vowels in order
			struct FRow { wchar_t C; const wchar_t* Kana; };
			static const FRow Rows[] = {
				{ L'-', L"アイウエオ" }, { L'-', L"ァィゥェォ" },
				{ L'k', L"カキクケコ" }, { L'k', L"ガギグゲゴ" },
				{ L's', L"サシスセソ" }, { L's', L"ザジズゼゾ" },
				{ L't', L"タチツテト" }, { L't', L"ダヂヅデド" },
				{ L'n', L"ナニヌネノ" }, { L'h', L"ハヒフヘホ" }, { L'h', L"バビブベボ" }, { L'h', L"パピプペポ" },
				{ L'm', L"マミムメモ" }, { L'y', L"ヤ\0ユ\0ヨ" }, { L'y', L"ャ\0ュ\0ョ" }, { L'r', L"ラリルレロ" }, { L'w', L"ワ\0\0\0ヲ" },
			};
			static const wchar_t Vowels[] = L"aiueo";
			for (const FRow& R : Rows)
			{
				for (int I = 0; I < 5; ++I)
				{
					if (R.Kana[I] == Ch && Ch != 0)
					{
						return { R.C, Vowels[I] };
					}
				}
			}
			if (Ch == L'ヴ') { return { L'h', L'u' }; }
			if (Ch == L'ン') { return { L'N', L'N' }; }
			if (Ch == L'ッ') { return { L'Q', L'Q' }; }
			if (Ch == L'ー') { return { L'R', L'R' }; }
			return { Ch, Ch };
		}

		inline bool IsSmall(wchar_t Ch)
		{
			return Ch == L'ャ' || Ch == L'ュ' || Ch == L'ョ' || Ch == L'ァ' || Ch == L'ィ' || Ch == L'ゥ' || Ch == L'ェ' || Ch == L'ォ';
		}

		/** hiragana -> katakana, then cut into morae (キョ is one mora) */
		inline std::vector<std::wstring> Morae(const std::wstring& Text)
		{
			std::vector<std::wstring> Out;
			for (wchar_t Ch : Text)
			{
				if (Ch >= 0x3041 && Ch <= 0x3096)
				{
					Ch = wchar_t(Ch + 0x60);
				}
				if (IsSmall(Ch) && !Out.empty())
				{
					Out.back().push_back(Ch);
				}
				else
				{
					Out.push_back(std::wstring(1, Ch));
				}
			}
			return Out;
		}

		/** 0 the same, 0.5 the same consonant class or the same vowel (トリ / オリ, オウ / コウ), 1 otherwise */
		inline float MoraCost(const std::wstring& A, const std::wstring& B)
		{
			if (A == B)
			{
				return 0.f;
			}
			const FMoraSound SA = SoundOf(A[0]), SB = SoundOf(B[0]);
			const wchar_t VA = A.size() > 1 ? SoundOf(A.back()).V : SA.V;
			const wchar_t VB = B.size() > 1 ? SoundOf(B.back()).V : SB.V;
			if (SA.C == L'N' || SA.C == L'Q' || SA.C == L'R' || SB.C == L'N' || SB.C == L'Q' || SB.C == L'R')
			{
				return 1.f;
			}
			return (SA.C == SB.C || VA == VB) ? 0.5f : 1.f;
		}

		/** weighted edit distance between two runs of morae; an extra ッ / ン / ー / ウ / イ in what was heard costs half */
		inline float Distance(const std::vector<std::wstring>& A, size_t A0, size_t ALen, const std::vector<std::wstring>& B)
		{
			auto Soft = [](const std::wstring& M) { const wchar_t C = M[0]; return C == L'ッ' || C == L'ン' || C == L'ー' || C == L'ウ' || C == L'イ'; };
			const size_t N = ALen, M = B.size();
			std::vector<float> Prev(M + 1), Cur(M + 1);
			// a mora of the word that was not heard costs 1 (シロ is not シンロ); an extra soft mora heard costs 0.5
			for (size_t J = 0; J <= M; ++J) { Prev[J] = float(J); }
			for (size_t I = 1; I <= N; ++I)
			{
				const std::wstring& X = A[A0 + I - 1];
				Cur[0] = Prev[0] + (Soft(X) ? 0.5f : 1.f);
				for (size_t J = 1; J <= M; ++J)
				{
					const float Sub = Prev[J - 1] + MoraCost(X, B[J - 1]);
					const float Del = Prev[J] + (Soft(X) ? 0.5f : 1.f);
					const float Ins = Cur[J - 1] + 1.f;
					Cur[J] = std::fmin(Sub, std::fmin(Del, Ins));
				}
				std::swap(Prev, Cur);
			}
			return Prev[M];
		}

		struct FWord { const wchar_t* Kana; const wchar_t* Word; bool bDigitAfter; bool bExact = false; };   // bExact: only as heard, never "corrected" into

		/** the words of the orders, read the way the speech engine reads them (long vowels as オ / ウ) */
		inline const std::vector<FWord>& Words()
		{
			static const std::vector<FWord> W = {
				{ L"オモカジ", L"面舵", false }, { L"トリカジ", L"取舵", false }, { L"カジチュウオオ", L"舵中央", false },
				{ L"ヨオソロオ", L"ヨーソロー", false }, { L"ヨオソロ", L"ヨーソロー", false },
				{ L"シンロ", L"針路", false }, { L"ケイロ", L"針路", false }, { L"ホオイ", L"方位", false }, { L"ヘンシン", L"変針", false }, { L"ハンテン", L"反転", false },
				{ L"フカサ", L"深さ", false }, { L"センボオキョオシンド", L"潜望鏡深度", false }, { L"センボオキョオ", L"潜望鏡", false },
				{ L"キンキュウフジョオ", L"緊急浮上", false }, { L"フジョオ", L"浮上", false }, { L"センコオ", L"潜航", false },
				{ L"ゼンシン", L"前進", false }, { L"コオシン", L"後進", false }, { L"ゼンソク", L"全速", false }, { L"キョオソク", L"強速", false },
				{ L"ハンソク", L"半速", false }, { L"ビソク", L"微速", false }, { L"テイシ", L"停止", false }, { L"イッパイ", L"いっぱい", false },
				{ L"アクティブ", L"アクティブ", false }, { L"パッシブ", L"パッシブ", false }, { L"ソナア", L"ソナー", false },
				{ L"ギョライ", L"魚雷", false }, { L"ミサイル", L"ミサイル", false }, { L"キライ", L"機雷", false }, { L"デコイ", L"デコイ", false },
				{ L"ハッシャ", L"発射", false }, { L"フセツ", L"敷設", false }, { L"モクヒョオ", L"目標", false }, { L"エス", L"S", true },
				{ L"ジョオキョオ", L"状況", false }, { L"ホオコク", L"報告", false }, { L"トリケシ", L"取り消し", false },
				// a point to fire at: 「方位 090、距離 5 キロ」「北東 3 キロ」
				{ L"キョリ", L"距離", false }, { L"キロ", L"キロ", false, true }, { L"メエトル", L"メートル", false },
				{ L"ホクトオ", L"北東", false }, { L"ナントオ", L"南東", false }, { L"ナンセイ", L"南西", false }, { L"ホクセイ", L"北西", false },
				{ L"キタ", L"北", false, true }, { L"ヒガシ", L"東", false, true }, { L"ミナミ", L"南", false, true }, { L"ニシ", L"西", false, true },
				// near words with another meaning are words too, so they are not "corrected" into an order (減速 is not 全速)
				{ L"ゲンソク", L"減速", false }, { L"カソク", L"加速", false }, { L"タンシン", L"探信", false }, { L"ハンタイ", L"反対", false },
				{ L"ジュンコオ", L"巡航", false }, { L"スイチョク", L"垂直", false },   // 巡航ミサイル is not 潜航 (heard with a real microphone)
				{ L"タンカア", L"タンカー", false }, { L"キャクセン", L"客船", false }, { L"コンテナセン", L"コンテナ船", false },
				{ L"ゴエイカン", L"護衛艦", false }, { L"クチクカン", L"駆逐艦", false }, { L"センスイカン", L"潜水艦", false },
				{ L"ショオカイ", L"哨戒", false }, { L"ツイビ", L"追尾", false }, { L"カイヒ", L"回避", false },
				// common bridge / navigation words kept exact so near-homophones are never mutated into order words
				// (変更/進行/成功 != 潜航, 方向 != 報告, 非常/通常 != 浮上, 高速 != 強速, 潜行可能 != 潜望鏡)
				{ L"ヘンコオ", L"変更", false, true }, { L"シンコオ", L"進行", false, true }, { L"セイコオ", L"成功", false, true },
				{ L"ホオコオ", L"方向", false, true }, { L"ヒジョオ", L"非常", false, true }, { L"ツウジョオ", L"通常", false, true },
				{ L"コオソク", L"高速", false, true }, { L"カノオ", L"可能", false, true }, { L"スイイキ", L"水域", false, true },
				{ L"カイイキ", L"海域", false, true }, { L"オキ", L"沖", false, true }, { L"ミナト", L"港", false, true },
				{ L"シュッコオ", L"出港", false, true }, { L"ニュウコオ", L"入港", false, true }, { L"キコオ", L"帰港", false, true },
				{ L"コオカイ", L"航海", false, true }, { L"ゼンポオ", L"前方", false, true }, { L"コオホオ", L"後方", false, true },
				{ L"ソンショオ", L"損傷", false, true }, { L"シンスイ", L"浸水", false, true },
				{ L"マカセル", L"任せる", false, true }, { L"シキ", L"指揮", false, true }, { L"シュドオ", L"手動", false, true },
				{ L"セッテイ", L"設定", false, true }, { L"ヨテイ", L"予定", false, true }, { L"コオロ", L"航路", false, true },
				// particles and the verbs of the orders: heard right, they stay (を追い is not 方位)
				{ L"ヲ", L"を", false, true }, { L"オイ", L"追い", false, true }, { L"オエ", L"追え", false, true }, { L"ネラエ", L"狙え", false, true }, { L"ウテ", L"撃て", false, true },
			};
			return W;
		}

		/** how far a word of N morae may be from what was heard (capped at 1.0 so 6+ mora words like 潜望鏡 never swallow 潜航＋可能) */
		inline float Allowed(size_t N)
		{
			return N <= 1 ? 0.f : (N <= 3 ? 0.5f : 1.f);
		}
	}

	/** One run of Japanese as the speech engine read it (katakana or hiragana). Words of the orders that were misheard
	 *  but read close enough are put back (オオシンイッパイ -> 後進いっぱい, オリカジ -> 取舵, ヘンシン -> 変針); the rest
	 *  stays as hiragana. bDigitAfter: digits follow this run (エス only counts before a number: デス3 -> S3).
	 *  bChanged tells whether a misheard word was replaced (an exact word does not count). */
	inline std::wstring FixByReading(const std::wstring& Kana, bool bDigitAfter, bool* bChanged = nullptr)
	{
		using namespace Reading;
		// the long-vowel mark as the speech engine writes it, the vowel itself (ヨーソロー -> ヨオソロオ)
		std::wstring K2 = Kana;
		for (size_t I = 1; I < K2.size(); ++I)
		{
			if (K2[I] == L'ー')
			{
				const wchar_t V = SoundOf(K2[I - 1] >= 0x3041 && K2[I - 1] <= 0x3096 ? wchar_t(K2[I - 1] + 0x60) : K2[I - 1]).V;
				const wchar_t* Kv = V == L'a' ? L"ア" : V == L'i' ? L"イ" : V == L'u' ? L"ウ" : V == L'e' ? L"エ" : V == L'o' ? L"オ" : nullptr;
				if (Kv)
				{
					K2[I] = Kv[0];
				}
			}
		}
		const std::vector<std::wstring> In = Morae(K2);
		std::vector<std::vector<std::wstring>> W;
		for (const FWord& Wd : Words())
		{
			W.push_back(Morae(Wd.Kana));
		}
		// the best split of the whole run (not left to right: ゼンジュンコオ is ぜん＋巡航, not 前進＋こお). Each word costs
		// its distance (a hair more, so a heard mora before an exact word stays out of it: ど＋変針), each mora kept as heard
		// costs 1. For each start and length only the closest word counts; two different words equally close are a tie,
		// and a tie that is not exact is not used.
		const size_t NIn = In.size();
		struct FPick { int K = -1; float D = 0.f; };
		std::vector<std::vector<FPick>> Pick(NIn, std::vector<FPick>(NIn + 2));
		for (size_t I = 0; I < NIn; ++I)
		{
			std::vector<bool> Tie(NIn + 2, false);
			std::vector<float> BestD(NIn + 2, 99.f);
			for (size_t K = 0; K < W.size(); ++K)
			{
				const FWord& Wd = Words()[K];
				const size_t N = W[K].size();
				for (size_t L = N > 1 ? N - 1 : 1; L <= N + 1 && I + L <= NIn; ++L)
				{
					if (Wd.bDigitAfter && !(bDigitAfter && I + L == NIn))
					{
						continue;
					}
					const float D = Distance(In, I, L, W[K]);
					if (D > Allowed(N) || (Wd.bExact && D > 0.f))
					{
						continue;
					}
					// a mora heard before the word is not part of it (ンジュンコオ is ん＋巡航): the next start takes it
					if (L > 1 && Distance(In, I + 1, L - 1, W[K]) < D - 1e-4f)
					{
						continue;
					}
					// a mora heard after the word is not part of it (潜航＋か is not swallowed into a longer stretch)
					if (L > 1 && Distance(In, I, L - 1, W[K]) < D - 1e-4f)
					{
						continue;
					}
					if (D < BestD[L] - 1e-4f)
					{
						BestD[L] = D;
						Pick[I][L] = { int(K), D };
						Tie[L] = false;
					}
					else if (std::fabs(D - BestD[L]) < 1e-4f && std::wcscmp(Words()[Pick[I][L].K].Word, Wd.Word) != 0)
					{
						Tie[L] = true;
					}
				}
			}
			for (size_t L = 1; L <= NIn + 1; ++L)
			{
				if (Tie[L] && BestD[L] > 0.f)
				{
					Pick[I][L].K = -1;
				}
			}
		}
		std::vector<float> Cost(NIn + 1, 0.f);
		std::vector<size_t> Step(NIn + 1, 1);
		for (size_t I = NIn; I-- > 0;)
		{
			Cost[I] = Cost[I + 1] + 1.f;
			Step[I] = 0;   // 0 = keep one mora
			for (size_t L = 1; I + L <= NIn; ++L)
			{
				if (Pick[I][L].K >= 0)
				{
					const float C = Cost[I + L] + Pick[I][L].D * 1.01f;
					if (C < Cost[I] - 1e-4f || (std::fabs(C - Cost[I]) < 1e-4f && Step[I] > 0 && L > Step[I]))
					{
						Cost[I] = C;
						Step[I] = L;
					}
				}
			}
		}
		std::wstring Out;
		for (size_t I = 0; I < NIn;)
		{
			if (Step[I] > 0)
			{
				const FPick& P = Pick[I][Step[I]];
				Out += Words()[P.K].Word;
				if (P.D > 0.f && bChanged)
				{
					*bChanged = true;
				}
				I += Step[I];
				continue;
			}
			// not a word of the orders: keep it, as hiragana (particles and endings then read as filler)
			for (wchar_t Ch : In[I])
			{
				Out.push_back(Ch >= 0x30A1 && Ch <= 0x30F6 ? wchar_t(Ch - 0x60) : Ch);
			}
			++I;
		}
		return Out;
	}
	/** True when Fixed brings in an order word the run did not have as written: a misheard word (変身 -> 変針), or a
	 *  word written with other kanji that reads the same (全身 -> 前進, 進路 -> 針路, 要素ロー -> ヨーソロー). */
	inline bool AddsOrderWord(const std::wstring& Original, const std::wstring& Fixed)
	{
		static const wchar_t* Orders[] = {
			L"面舵", L"取舵", L"舵中央", L"ヨーソロー", L"針路", L"方位", L"変針", L"反転", L"深さ", L"潜望鏡深度", L"潜望鏡",
			L"緊急浮上", L"浮上", L"潜航", L"前進", L"後進", L"全速", L"強速", L"半速", L"微速", L"停止", L"魚雷", L"機雷",
			L"発射", L"敷設", L"目標", L"状況", L"報告", L"取り消し", L"距離", L"北東", L"南東", L"南西", L"北西",
			L"護衛艦", L"駆逐艦", L"哨戒", L"追尾", L"回避" };
		for (const wchar_t* W : Orders)
		{
			if (Fixed.find(W) != std::wstring::npos && Original.find(W) == std::wstring::npos)
			{
				// 潜行 is already understood as 潜航 everywhere; do not flatten the rest of the clause's kanji just for 潜行->潜航
				if (std::wcscmp(W, L"潜航") == 0 && Original.find(L"潜行") != std::wstring::npos)
				{
					continue;
				}
				return true;
			}
		}
		return false;
	}

	/** Three-figure bearings said the sailor's way, as digits: マルキュウマル -> 090, ヒトハチマル -> 180 (katakana or hiragana). */
	inline std::wstring SailorDigits(const std::wstring& Text)
	{
		static const wchar_t* Names[] = { L"マル", L"ヒト", L"フタ", L"サン", L"ヨン", L"ゴ", L"ロク", L"ナナ", L"ハチ", L"キュウ" };
		std::wstring K = Text;
		for (wchar_t& C : K)
		{
			if (C >= 0x3041 && C <= 0x3096) { C = wchar_t(C + 0x60); }
		}
		auto DigitAt = [&](size_t I, size_t& Len) -> int
		{
			int Best = -1;
			Len = 0;
			for (int D = 0; D < 10; ++D)
			{
				const size_t N = std::wcslen(Names[D]);
				if (K.compare(I, N, Names[D]) == 0 && N > Len) { Best = D; Len = N; }
			}
			return Best;
		};
		std::wstring Out;
		for (size_t I = 0; I < Text.size();)
		{
			size_t J = I, L = 0;
			std::wstring Digits;
			while (Digits.size() < 3 && J < K.size())
			{
				const int D = DigitAt(J, L);
				if (D < 0) { break; }
				Digits.push_back(wchar_t(L'0' + D));
				J += L;
			}
			size_t L2 = 0;
			if (Digits.size() == 3 && (J >= K.size() || DigitAt(J, L2) < 0))
			{
				Out += Digits;
				I = J;
				continue;
			}
			Out.push_back(Text[I]);
			++I;
		}
		return Out;
	}

	// ------------------------------------------------------------------------------------------ v0.32: the passage to a destination
	/** On the way to a destination the boat is not hiding (unless the captain's standing orders say so): close to the
	 *  coast or among many ships it goes on the surface and keeps clear of the ships; in open, empty water it dives. */
	constexpr float CoastSurfaceKm = 20.f;   // land closer than this: on the surface
	constexpr float CoastDiveKm = 25.f;      // and further than this (with few ships) to dive again
	constexpr int32_t BusyShips = 3;         // this many ships within BusyRadiusKm: on the surface
	constexpr float BusyRadiusKm = 10.f;
	constexpr float CpaSafeM = 1000.f;       // a ship passing closer than this is kept clear of
	constexpr float CpaLookS = 1200.f;       // over the next 20 minutes
	constexpr float TrafficRangeKm = 15.f;   // ships further off are not looked at

	inline bool TransitSurfaced(bool bWasSurfaced, float LandKm, int32_t ShipsNear, bool bStealth)
	{
		if (bStealth)
		{
			return false;
		}
		if (LandKm < CoastSurfaceKm || ShipsNear >= BusyShips)
		{
			return true;
		}
		if (bWasSurfaced)
		{
			return !(LandKm > CoastDiveKm && ShipsNear <= 1);   // a margin: no surfacing and diving at one edge
		}
		return false;
	}

	/** a ship round the boat: where it is from the boat (m) and its velocity (m/s); game axes: X north, Y east */
	struct FTraffic { float X = 0.f, Y = 0.f, VX = 0.f, VY = 0.f; };

	/** closest point of approach of the ship to the boat on heading HeadDeg at OwnMs, within CpaLookS: metres, and when */
	inline float CpaM(const FTraffic& S, float HeadDeg, float OwnMs, float& OutT)
	{
		const float H = HeadDeg * 3.14159265f / 180.f;
		const float RVX = S.VX - std::cos(H) * OwnMs, RVY = S.VY - std::sin(H) * OwnMs;
		const float V2 = RVX * RVX + RVY * RVY;
		float T = V2 > 1e-4f ? -(S.X * RVX + S.Y * RVY) / V2 : 0.f;
		if (T > CpaLookS)
		{
			OutT = T;
			return 1e9f;   // its closest pass is beyond the look ahead: nothing to do yet
		}
		T = T < 0.f ? 0.f : T;
		OutT = T;
		const float X = S.X + RVX * T, Y = S.Y + RVY * T;
		return std::sqrt(X * X + Y * Y);
	}

	/** the closest any ship comes on that heading; OutWho = its index (-1 none), OutT = when */
	inline float WorstCpaM(const FTraffic* S, int32_t N, float HeadDeg, float OwnMs, int32_t* OutWho = nullptr, float* OutT = nullptr)
	{
		float Worst = 1e9f, WT = 0.f;
		int32_t Who = -1;
		for (int32_t I = 0; I < N; ++I)
		{
			if (S[I].X * S[I].X + S[I].Y * S[I].Y > TrafficRangeKm * TrafficRangeKm * 1e6f)
			{
				continue;
			}
			float T = 0.f;
			const float C = CpaM(S[I], HeadDeg, OwnMs, T);
			if (C < Worst)
			{
				Worst = C;
				WT = T;
				Who = I;
			}
		}
		if (OutWho) { *OutWho = Who; }
		if (OutT) { *OutT = WT; }
		return Worst;
	}

	/** the alteration from the course that keeps every ship CpaSafeM off: 0 when the course itself is clear; to
	 *  starboard first (the rules of the road), up to 90; to port up to 60 when starboard will not do; if nothing is
	 *  clear, the one that opens the closest pass most. + = to starboard (right). */
	inline float AvoidOffsetDeg(const FTraffic* S, int32_t N, float CourseDeg, float OwnMs)
	{
		if (N <= 0 || WorstCpaM(S, N, CourseDeg, OwnMs) >= CpaSafeM)
		{
			return 0.f;
		}
		static const float Offs[15] = { 10.f, 20.f, 30.f, 40.f, 50.f, 60.f, 70.f, 80.f, 90.f, -10.f, -20.f, -30.f, -40.f, -50.f, -60.f };
		float Best = 0.f, BestCpa = -1.f;
		for (float O : Offs)
		{
			const float C = WorstCpaM(S, N, CourseDeg + O, OwnMs);
			if (C >= CpaSafeM)
			{
				return O;
			}
			if (C > BestCpa)
			{
				BestCpa = C;
				Best = O;
			}
		}
		return Best;
	}

	/** AvoidOffsetDeg with a margin, so the helm does not swing: back on the course only when it clears with room to
	 *  spare (1.3 x), the alteration held while it still clears (1 x), a larger one otherwise */
	inline float AvoidOffsetHoldDeg(const FTraffic* S, int32_t N, float CourseDeg, float OwnMs, float CurrentOff)
	{
		if (N <= 0 || WorstCpaM(S, N, CourseDeg, OwnMs) >= CpaSafeM * 1.3f)
		{
			return 0.f;
		}
		if (CurrentOff != 0.f && WorstCpaM(S, N, CourseDeg + CurrentOff, OwnMs) >= CpaSafeM)
		{
			return CurrentOff;
		}
		const float O = AvoidOffsetDeg(S, N, CourseDeg, OwnMs);
		return O != 0.f ? O : (CurrentOff != 0.f ? CurrentOff : 0.f);
	}

	/** The heading for the passage among ships, step by step (call it every half second or so):
	 *  - the course itself clears (with 1.3 x room once avoiding): back on it, OutAvoiding false;
	 *  - avoiding: ease back toward the course by at least 10 degrees when that clears with 1.25 x room, else keep the
	 *    heading held while it clears;
	 *  - otherwise the smallest alteration that clears (AvoidOffsetDeg), OutAvoiding true.
	 *  The margins keep the helm from swinging between two headings on a borderline pass. */
	inline float AvoidHeadingDeg(const FTraffic* S, int32_t N, float CourseDeg, float OwnMs, bool bAvoiding, float HoldDeg, bool& OutAvoiding)
	{
		auto Dev = [](float A, float B) { float D = std::fmod(B - A + 540.f, 360.f) - 180.f; return D; };
		auto Norm = [](float A) { float R = std::fmod(A, 360.f); return R < 0.f ? R + 360.f : R; };
		if (N <= 0 || WorstCpaM(S, N, CourseDeg, OwnMs) >= CpaSafeM * (bAvoiding ? 1.3f : 1.f))
		{
			OutAvoiding = false;
			return Norm(CourseDeg);
		}
		OutAvoiding = true;
		if (bAvoiding)
		{
			const float HoldDev = Dev(CourseDeg, HoldDeg);
			const float Side = HoldDev >= 0.f ? 1.f : -1.f;
			for (float A = 10.f; A + 10.f <= std::fabs(HoldDev) + 0.01f; A += 10.f)
			{
				if (WorstCpaM(S, N, CourseDeg + Side * A, OwnMs) >= CpaSafeM * 1.25f)
				{
					return Norm(CourseDeg + Side * A);
				}
			}
			if (WorstCpaM(S, N, HoldDeg, OwnMs) >= CpaSafeM)
			{
				return Norm(HoldDeg);
			}
		}
		return Norm(CourseDeg + AvoidOffsetDeg(S, N, CourseDeg, OwnMs));
	}

	/** standing orders that ask to stay hidden */
	inline bool IntentIsStealth(const std::wstring& Intent)
	{
		static const wchar_t* Words[] = { L"\u96A0\u5BC6", L"\u898B\u3064\u304B\u3089", L"\u9759\u304B", L"\u6F5C\u822A\u3057\u305F\u307E\u307E" };   // 隠密 見つから 静か 潜航したまま
		for (const wchar_t* W : Words)
		{
			if (Intent.find(W) != std::wstring::npos)
			{
				return true;
			}
		}
		return false;
	}
}
