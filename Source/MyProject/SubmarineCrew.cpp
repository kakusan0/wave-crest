// Phase 21: the AI crew of the submarine - orders (21a), numbered sonar contacts and the crew's own reports (21b).
// Members of ASubmarinePawn kept apart from SubmarinePawn.cpp. Design: Prompts/Phase21_SubAICrew.md.
#include "SubmarinePawn.h"
#include "SubmarineMath.h"
#include "SubWeapons.h"
#include "SubEscort.h"
#include "AIShipActor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputActionValue.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "CrewAISubsystem.h"
#include "CrewVoiceSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "VoyageSubsystem.h"

namespace
{
	const TCHAR* CrewWeaponWord(CrewMath::EWeapon W)
	{
		return W == CrewMath::EWeapon::Missile ? TEXT("ミサイル") : (W == CrewMath::EWeapon::Mine ? TEXT("機雷") : TEXT("魚雷"));
	}

	float BearingDeg(const FVector& From, const FVector& To)
	{
		const FVector D = To - From;
		return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
	}

	/** A contact keeps its number while it is the same ship: AI ships by their ship id (the 3D hulls are pooled and
	 *  handed to other ships), everything else by the actor. */
	int64 ContactKey(const AActor* A)
	{
		if (const AAIShipActor* S = Cast<AAIShipActor>(A))
		{
			return (int64(1) << 40) | int64(uint32(S->GetAssignedShipId()));
		}
		return int64(A->GetUniqueID());
	}
}

// ---------------------------------------------------------------------------------------------- crew lines

void ASubmarinePawn::CrewSay(const TCHAR* Who, const FString& Line)
{
	const FString Text = FString::Printf(TEXT("%s：%s"), Who, *Line);
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (CrewLog.Num() > 0 && CrewLog.Last().Text == Text && Now - CrewLog.Last().T < 3.0)
	{
		return;   // the same line again at once
	}
	CrewLog.Add({ Now, Text });
	if (UVoyageSubsystem* TripV = UVoyageSubsystem::Get(this))
	{
		TripV->TripLog(Text);   // v0.32: the crew's words go into the log of the voyage
	}
	if (CrewLog.Num() > 40)
	{
		CrewLog.RemoveAt(0);
	}
	UE_LOG(LogTemp, Log, TEXT("Crew: %s"), *Text);
	// 21e: every crew member's line is also spoken in their own voice (the captain is the player)
	if (FCString::Strcmp(Who, TEXT("艦長")) != 0)
	{
		if (UCrewVoiceSubsystem* Voice = UCrewVoiceSubsystem::Get(this))
		{
			Voice->Speak(Who, Line, this);
		}
	}
}

FString ASubmarinePawn::CrewLogText() const
{
	// the crew log panel: the last lines of the last 45 s
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	FString Out = bTalking ? FString(TEXT("● 艦長の号令を聞いています（Q を離すと伝わる）\n")) : FString();
	int32 First = CrewLog.Num();
	while (First > 0 && CrewLog.Num() - First < CrewLogLines && Now - CrewLog[First - 1].T < 45.0)
	{
		--First;
	}
	for (int32 I = First; I < CrewLog.Num(); ++I)
	{
		Out += (I > First ? TEXT("\n") : TEXT("")) + CrewLog[I].Text;
	}
	return Out;
}

bool ASubmarinePawn::CrewQuiet() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() - LastSkipSteerT < 3.f;
}

// ---------------------------------------------------------------------------------------------- numbered contacts

int32 ASubmarinePawn::ContactNo(const AActor* A) const
{
	if (A)
	{
		for (const FCrewContact& E : CrewContacts)
		{
			if (E.Actor.Get() == A)
			{
				return E.No;
			}
		}
	}
	return 0;
}

AActor* ASubmarinePawn::ContactByNo(int32 No) const
{
	for (const FCrewContact& E : CrewContacts)
	{
		if (E.No == No && E.bSeen && E.Actor.IsValid())
		{
			return E.Actor.Get();
		}
	}
	return nullptr;
}

float ASubmarinePawn::CrewContactBearing(int32 No) const
{
	const AActor* A = ContactByNo(No);
	return A ? BearingDeg(GetActorLocation(), A->GetActorLocation()) : -1.f;
}

AActor* ASubmarinePawn::NextContact() const
{
	// the next number after the selected contact, round to the lowest
	const int32 Cur = ContactNo(Selected.Get());
	const FCrewContact* Lowest = nullptr;
	const FCrewContact* Next = nullptr;
	for (const FCrewContact& E : CrewContacts)
	{
		if (!E.bSeen || !E.Actor.IsValid())
		{
			continue;
		}
		if (!Lowest || E.No < Lowest->No) { Lowest = &E; }
		if (E.No > Cur && (!Next || E.No < Next->No)) { Next = &E; }
	}
	const FCrewContact* Pick = Next ? Next : Lowest;
	return Pick ? Pick->Actor.Get() : (Contacts.Num() > 0 ? Contacts[0].Get() : nullptr);
}

FString ASubmarinePawn::ContactLabel(const AActor* A) const
{
	const int32 No = ContactNo(A);
	return No > 0 ? FString::Printf(TEXT("S%d %s"), No, *ContactClassText(A)) : ContactClassText(A);
}

void ASubmarinePawn::UpdateCrewContacts(float IntervalS)
{
	const bool bQuiet = CrewQuiet();
	const FVector Me = GetActorLocation();
	for (FCrewContact& E : CrewContacts)
	{
		E.bSeen = false;
	}
	TArray<FString> NewLines;
	int32 FirstNew = 0, LastNew = 0;
	for (const TWeakObjectPtr<AActor>& W : Contacts)
	{
		AActor* A = W.Get();
		if (!A)
		{
			continue;
		}
		const int64 Key = ContactKey(A);
		FCrewContact* E = CrewContacts.FindByPredicate([Key](const FCrewContact& C) { return C.Key == Key; });
		const float Range = FVector::Dist2D(A->GetActorLocation(), Me);
		const float Brg = BearingDeg(Me, A->GetActorLocation());
		if (!E)
		{
			E = &CrewContacts.AddDefaulted_GetRef();
			E->Key = Key;
			E->No = NextContactNo++;
			E->LastRangeCm = Range;
			E->LastPos = A->GetActorLocation();
			NewLines.Add(FString::Printf(TEXT("新しい探知 S%d、方位 %03.0f、広帯域の音"), E->No, Brg));
			FirstNew = FirstNew ? FirstNew : E->No;
			LastNew = E->No;
		}
		E->Actor = A;
		E->bSeen = true;
		E->LostS = 0.f;
		// closing: the range falls (more than ~2 kn) inside 4 km; said again only after it has opened past 6 km
		if (!E->bClosingSaid && Range < 400000.f && Range < E->LastRangeCm - 50.f * IntervalS / 0.5f)
		{
			E->bClosingSaid = true;
			if (!bQuiet)
			{
				CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("S%d 接近、方位 %03.0f%s"), E->No, Brg,
					PingTimer > 0.f ? *FString::Printf(TEXT("、距離 %s"), *RangeText(Range, true)) : TEXT("")));
			}
		}
		else if (E->bClosingSaid && Range > 600000.f)
		{
			E->bClosingSaid = false;
		}
		E->LastRangeCm = Range;
		{
			// its own motion toward us faster than ~2 kn
			const FVector Moved = A->GetActorLocation() - E->LastPos;
			const FVector ToMe = (Me - A->GetActorLocation()).GetSafeNormal2D();
			E->bApproaching = FVector::DotProduct(Moved, ToMe) / FMath::Max(IntervalS, 0.1f) > 100.f && FMath::Abs(Moved.X) + FMath::Abs(Moved.Y) < 100000.f;
			if (FMath::Abs(Moved.X) + FMath::Abs(Moved.Y) < 100000.f && IntervalS > 0.05f)
			{
				// v0.32: its velocity, smoothed (the origin's 2 km shifts give a jump, which is left out above)
				const FVector2D Now(Moved.X / IntervalS / 100.f, Moved.Y / IntervalS / 100.f);
				E->VelMs = E->VelMs.IsNearlyZero() ? Now : FMath::Lerp(E->VelMs, Now, 0.4f);
			}
			E->LastPos = A->GetActorLocation();
		}
	}
	if (!bQuiet && NewLines.Num() > 3)
	{
		CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("新しい探知 S%d〜S%d（%d 隻）"), FirstNew, LastNew, NewLines.Num()));
	}
	else if (!bQuiet)
	{
		for (const FString& L : NewLines)
		{
			CrewSay(TEXT("ソナー員"), L);
		}
	}
	for (int32 I = CrewContacts.Num() - 1; I >= 0; --I)
	{
		FCrewContact& E = CrewContacts[I];
		if (E.bSeen)
		{
			continue;
		}
		const AActor* A = E.Actor.Get();
		const ASubTargetActor* T = Cast<ASubTargetActor>(A);
		if (!A || A->IsHidden() || (T && T->IsSinking()))
		{
			// gone with the harbour (hidden on the open sea), or sinking (the weapon has its own report)
			if (T && T->IsSinking() && !bQuiet)
			{
				CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("S%d、圧壊音。沈んでいきます"), E.No));
			}
			CrewContacts.RemoveAt(I);
			continue;
		}
		E.LostS += IntervalS;
		if (E.LostS > 10.f)
		{
			if (!bQuiet)
			{
				CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("S%d 失探"), E.No));
			}
			CrewContacts.RemoveAt(I);
		}
	}
}

// ---------------------------------------------------------------------------------------------- the crew's own reports

void ASubmarinePawn::UpdateCrewReports(float Dt)
{
	using namespace SubmarineMath;
	const bool bQuiet = CrewQuiet();
	if (const UCrewAISubsystem* AI = UCrewAISubsystem::Get(this))
	{
		const int32 St = int32(AI->GetState());
		if (St != LastCrewAIState)
		{
			LastCrewAIState = St;
			CrewSay(TEXT("副長"), AI->StateText());
		}
	}
	// planesman: at the ordered depth
	if (!FMath::IsNearlyEqual(DepthOrderM, ReportedDepthOrderM))
	{
		ReportedDepthOrderM = DepthOrderM;
		bDepthReported = false;
	}
	if (!bDepthReported && !bEmergencyBlow && FMath::Abs(DepthM - DepthOrderM) < 1.5f)
	{
		bDepthReported = true;
		if (!bQuiet)
		{
			CrewSay(TEXT("潜舵員"), DepthOrderM <= 0.f ? FString(TEXT("浮上した"))
				: (FMath::IsNearlyEqual(DepthOrderM, PeriscopeDepthM) ? FString(TEXT("潜望鏡深度、18 m"))
				: FString::Printf(TEXT("深さ %.0f m"), DepthOrderM)));
		}
	}
	// engine room: the boat has come up (or down) to the ordered speed
	if (Order != ReportedOrder)
	{
		ReportedOrder = Order;
		bSpeedReported = false;
	}
	const float Want = TargetSpeedMs(Order, DepthM < SubmergedFromM);
	if (!bSpeedReported && FMath::Abs(SpeedMs - Want) < FMath::Max(0.5f * KnToMs, 0.08f * FMath::Abs(Want)))
	{
		bSpeedReported = true;
		if (!bQuiet)
		{
			CrewSay(TEXT("機関員"), FString::Printf(TEXT("%s、%.0f ノット"), UTF8_TO_TCHAR(OrderNameUtf8(Order)), FMath::Abs(SpeedKn())));
		}
	}
}

// ---------------------------------------------------------------------------------------------- orders (21a)

CrewMath::FBoatState ASubmarinePawn::CrewState() const
{
	CrewMath::FBoatState S;
	S.DepthM = DepthM;
	// as Float(): the keel stays 2 m off the floor
	S.ReachM = SeabedDepthM - SurfacedAxisDepthCm / 100.f - SubmarineMath::HullRadiusM - 2.f;
	S.bEmergencyBlow = bEmergencyBlow;
	S.NumContacts = Contacts.Num();
	bool bFree = false;
	for (int32 K = 0; K < 4; ++K)
	{
		bFree |= TubeReload[K] <= 0.f && DrainT[K] <= 0.f;
	}
	S.bTubeFree = bFree && TubesUnclaimed() > 0;   // a drill in progress no longer blocks: the next shot waits (v0.31)
	return S;
}

FString ASubmarinePawn::StatusReport() const
{
	int32 Loaded = 0;
	for (float R : TubeReload) { Loaded += R <= 0.f ? 1 : 0; }
	FString R = FString::Printf(TEXT("針路 %03.0f、速力 %.0f ノット（%s）、深さ %.0f m（命令 %.0f m）、発射管 %d/4、探知 %d"),
		FMath::Fmod(HeadingDeg + 360.f, 360.f), SpeedKn(), UTF8_TO_TCHAR(SubmarineMath::OrderNameUtf8(Order)), DepthM, DepthOrderM, Loaded, Contacts.Num());
	if (Selected.IsValid())
	{
		R += FString::Printf(TEXT("、目標 %s"), *ContactLabel(Selected.Get()));
	}
	if (bHeadingHold)
	{
		R += FString::Printf(TEXT("、針路 %03.0f に保持中"), HoldHeadingDeg);
	}
	float CDeg = 0.f, CKm = -1.f;
	FString CName;
	if (SetCourseNow(CDeg, CKm, CName))
	{
		R += FString::Printf(TEXT("、設定針路 %03.0f%s"), CDeg, bKeepSetCourse ? TEXT("（保持中）") : TEXT(""));
		if (CKm >= 0.f)
		{
			R += FString::Printf(TEXT("・%s まで %.0f km"), *CName, CKm);
		}
	}
	return R;
}

void ASubmarinePawn::SteerToHeld(float Dt)
{
	if (!bHeadingHold)
	{
		bHelmTurn = false;
		return;
	}
	const float Err = CrewMath::HeadingErrorDeg(HeadingDeg, HoldHeadingDeg, HoldTurn);
	if (FMath::Abs(Err) < 10.f)
	{
		HoldTurn = 0;   // the long way round is done: from here the shorter way
	}
	const float Yaw = SubmarineMath::YawRateDegS(SpeedMs, RudderDeg);
	if (bHelmTurn)
	{
		// v0.31: a turn ordered by voice: the rudder named in the readback, moved as the A / D keys move it, eased off as
		// the bow comes onto the course
		RudderOrderDeg = SubmarineMath::StepRudder(RudderOrderDeg, CrewMath::CourseTurnHelmDeg(Err, Yaw, HelmTurnRudderDeg), Dt, CrewMath::HelmOrderRateDegS);
		if (CrewMath::CourseTurnDone(Err, Yaw))
		{
			bHelmTurn = false;
		}
	}
	else
	{
		RudderOrderDeg = CrewMath::HelmRudderDeg(Err, Yaw);
	}
	if (!bHoldReported && FMath::Abs(Err) < 1.f)
	{
		bHoldReported = true;
		CrewSay(TEXT("操舵員"), FString::Printf(TEXT("針路 %03.0f、よーそろ"), HoldHeadingDeg));
		UE_LOG(LogTemp, Log, TEXT("SubCourse: steady on %03.0f (rudder %.1f)"), HoldHeadingDeg, RudderDeg);
	}
}

FString ASubmarinePawn::BeginHelmTurn(float WantDeg, int32 Turn, const TCHAR* Verb)
{
	const float Want = FMath::Fmod(WantDeg + 360.f, 360.f);
	const float Err = CrewMath::HeadingErrorDeg(HeadingDeg, Want, Turn);
	bHeadingHold = true;
	HoldHeadingDeg = Want;
	HoldTurn = Turn;
	if (FMath::Abs(Err) < 1.f)
	{
		bHelmTurn = false;
		bHoldReported = true;
		return FString::Printf(TEXT("針路 %03.0f、よーそろ"), Want);
	}
	bHoldReported = false;
	bHelmTurn = true;
	HelmTurnRudderDeg = CrewMath::CourseTurnRudderDeg(Err);
	UE_LOG(LogTemp, Log, TEXT("SubCourse: turn to %03.0f from %03.0f, rudder %+.0f"), Want, FMath::Fmod(HeadingDeg + 360.f, 360.f), HelmTurnRudderDeg);
	FString Line = FString::Printf(TEXT("%s %.0f 度、針路 %03.0f %s"), HelmTurnRudderDeg > 0.f ? TEXT("面舵") : TEXT("取舵"),
		FMath::Abs(HelmTurnRudderDeg), Want, Verb);
	if (FMath::Abs(SpeedKn()) < 1.f)
	{
		Line += TEXT("（行き足がないので回れません）");
	}
	return Line;
}

bool ASubmarinePawn::SetCourseNow(float& OutDeg, float& OutKm, FString& OutName) const
{
	if (const UVoyageSubsystem* V = UVoyageSubsystem::Get(this))
	{
		double Deg = 0.0, Km = 0.0, ALon = 0.0, ALat = 0.0;
		if (V->CourseToSteer(Deg, Km, ALon, ALat))
		{
			OutDeg = float(Deg);
			OutKm = float(Km);
			OutName = V->CourseTargetName();
			return true;
		}
	}
	if (ManualCourseDeg >= 0.f)
	{
		OutDeg = ManualCourseDeg;
		OutKm = -1.f;
		OutName.Reset();
		return true;
	}
	return false;
}

float ASubmarinePawn::AvoidShipsHeading(float CourseDeg)
{
	using namespace CrewMath;
	const FVector Me = GetActorLocation();
	TArray<FTraffic> Tr;
	TArray<int32> TrNo;
	for (const FCrewContact& E : CrewContacts)
	{
		const AActor* A = E.Actor.Get();
		if (E.bSeen && A)
		{
			const FVector D = A->GetActorLocation() - Me;
			FTraffic T;
			T.X = D.X / 100.f; T.Y = D.Y / 100.f; T.VX = E.VelMs.X; T.VY = E.VelMs.Y;
			Tr.Add(T);
			TrNo.Add(E.No);
		}
	}
	const float OwnMs = FMath::Max(SpeedMs, 4.f);
	if (AvoidOffDeg != 0.f)
	{
		for (int32 I = 0; I < Tr.Num(); ++I)
		{
			if (TrNo[I] == AvoidContactNo)
			{
				AvoidMinRangeM = FMath::Min(AvoidMinRangeM, FMath::Sqrt(Tr[I].X * Tr[I].X + Tr[I].Y * Tr[I].Y));
			}
		}
	}
	// an alteration holds its own heading (the set course swings back toward the route as the boat goes off it,
	// so "course + n" would undo the turn); back on the course once it clears with room to spare
	int32 Who = -1;
	float T = 0.f;
	const float CourseCpa = WorstCpaM(Tr.GetData(), Tr.Num(), CourseDeg, OwnMs, &Who, &T);
	const bool bWas = AvoidOffDeg != 0.f;
	bool bAvoidNow = false;
	const float Head = AvoidHeadingDeg(Tr.GetData(), Tr.Num(), CourseDeg, OwnMs, bWas, AvoidHeadDeg, bAvoidNow);
	const float Off = bAvoidNow ? (FMath::Abs(FMath::FindDeltaAngleDegrees(CourseDeg, Head)) < 0.5f ? 0.5f : FMath::FindDeltaAngleDegrees(CourseDeg, Head)) : 0.f;
	const bool bNewHead = bAvoidNow && (!bWas || FMath::Abs(FMath::FindDeltaAngleDegrees(AvoidHeadDeg, Head)) >= 5.f);
	if (Off != 0.f && bNewHead)
	{
		if (!bWas)
		{
			AvoidMinRangeM = 1e9f;
			AvoidContactNo = TrNo.IsValidIndex(Who) ? TrNo[Who] : 0;
		}
		const bool bMore = !bWas || FMath::Abs(FMath::FindDeltaAngleDegrees(CourseDeg, Head)) > FMath::Abs(FMath::FindDeltaAngleDegrees(CourseDeg, AvoidHeadDeg)) + 10.f;
		if (bMore)
		{
			CrewSay(TEXT("操舵員"), FString::Printf(TEXT("S%d が針路の近くを通ります（最接近 %.1f km・%.0f 分後）。%s %.0f 度、針路 %03.0f で避けます"),
				AvoidContactNo, CourseCpa / 1000.f, T / 60.f, Off > 0.f ? TEXT("面舵") : TEXT("取舵"), FMath::Abs(Off), Head));
		}
		UE_LOG(LogTemp, Log, TEXT("SubAvoid: S%d (closest on the course S%d) cpa %.0f m in %.0f s -> heading %03.0f (course %03.0f %+.0f)"), AvoidContactNo, TrNo.IsValidIndex(Who) ? TrNo[Who] : 0, CourseCpa, T, Head, CourseDeg, Off);
		AvoidHeadDeg = Head;
	}
	else if (Off == 0.f && bWas)
	{
		CrewSay(TEXT("操舵員"), AvoidMinRangeM < 1e8f
			? FString::Printf(TEXT("S%d をかわしました（いちばん近くて %.1f km）。設定針路 %03.0f にもどします"), AvoidContactNo, AvoidMinRangeM / 1000.f, CourseDeg)
			: FString::Printf(TEXT("S%d をかわしました。設定針路 %03.0f にもどします"), AvoidContactNo, CourseDeg));
		UE_LOG(LogTemp, Log, TEXT("SubAvoid: clear of S%d (closest %.0f m), back to %03.0f"), AvoidContactNo, AvoidMinRangeM, CourseDeg);
	}
	AvoidOffDeg = Off;
	return Head;
}

void ASubmarinePawn::UpdateSetCourse(float Dt)
{
	using namespace CrewMath;
	if ((CourseCheckT -= Dt) > 0.f)
	{
		return;
	}
	CourseCheckT = 0.5f;
	if (GetWorld() && GetWorld()->GetTimeSeconds() - LastSkipSteerT < 1.f)
	{
		return;   // the time warp steers the boat along the route itself
	}
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	// a point at sea is reached: the helmsman holds the heading and the mark goes
	if (V && V->State == EVoyageState::AtSea && V->bFreeSail && V->bHasSeaMark)
	{
		const double Km = UVoyageSubsystem::GreatCircleKm(V->Lon, V->Lat, V->MarkLon, V->MarkLat);
		if (Km < MarkReachedKm)
		{
			V->ClearSeaMark();
			bKeepSetCourse = false;
			if (CrewTask == ETask::GoToPort)
			{
				StopCrewTask(nullptr);
			}
			CrewSay(TEXT("副長"), FString::Printf(TEXT("設定地点に着きました。針路 %03.0f を保ちます"), FMath::Fmod(HeadingDeg + 360.f, 360.f)));
			bHeadingHold = true;
			HoldHeadingDeg = FMath::Fmod(HeadingDeg + 360.f, 360.f);
			HoldTurn = 0;
			bHoldReported = true;
		}
	}
	// what the set course leads to: a new destination on the map is the helmsman's to keep (the A / D keys take it back)
	FString Key;
	if (V && V->State == EVoyageState::AtSea && !V->bFreeSail && V->Route.IsValid())
	{
		Key = FString::Printf(TEXT("R%d-%d-%d"), V->Route.FromPort, V->Route.ToPort, V->CurrentLeg);
	}
	else if (V && V->State == EVoyageState::AtSea && V->bFreeSail && V->bHasSeaMark)
	{
		Key = FString::Printf(TEXT("M%.4f,%.4f"), V->MarkLon, V->MarkLat);
	}
	float Deg = 0.f, Km = -1.f;
	FString Name;
	const bool bHas = SetCourseNow(Deg, Km, Name);
	if (Key != CourseKey)
	{
		CourseKey = Key;
		if (!Key.IsEmpty() && bHas)
		{
			ManualCourseDeg = -1.f;   // the map's destination replaces a heading set by voice
			bKeepSetCourse = true;
			bCourseLeft = false;
			UE_LOG(LogTemp, Log, TEXT("SubCourse: new set course %03.0f to %s (%.1f km)"), Deg, *Name, Km);
			if (CrewTask == ETask::None)
			{
				int32 WayIdx = 0;
				const int32 WayTurns = V->bFreeSail && V->bHasSeaMark ? FMath::Max(0, V->GetMarkPath(WayIdx).Num() - 1) : 0;
				CrewSay(TEXT("操舵員"), FString::Printf(TEXT("設定針路 %03.0f、%s まで %s%s。%s"), Deg, *Name,
					*(Km < 10.f ? FString::Printf(TEXT("%.1f km"), Km) : FString::Printf(TEXT("%.0f km"), Km)),
					*(V->bFreeSail && V->SeaMarkResult == 1 ? FString::Printf(TEXT("（陸を避けて、変針点 %d）"), WayTurns) : FString()),
					*BeginHelmTurn(Deg, 0, TEXT("に向けます"))));
			}
			return;
		}
	}
	if (!bHas)
	{
		bKeepSetCourse = false;
		return;
	}
	if (!HelmKeepsSetCourse(bKeepSetCourse, bHas, CrewTask) || bEmergencyBlow)
	{
		return;   // a task steers its own way (go_to_port steers by the set course itself)
	}
	// v0.33: on the surface or shallow (where a ship's hull can strike), the helmsman keeps clear of ships on the way,
	// in the XO mode too (the captain's go_to_port does the same itself)
	if (DepthM < ShipStrikeDepthM)
	{
		const bool bWasAvoiding = AvoidOffDeg != 0.f;
		const float Head = AvoidShipsHeading(Deg);
		if (AvoidOffDeg != 0.f || bWasAvoiding)
		{
			bHeadingHold = true;
			bHelmTurn = false;
			HoldHeadingDeg = FMath::Fmod(Head + 360.f, 360.f);
			HoldTurn = 0;
			bHoldReported = true;   // the helmsman said it
			return;
		}
	}
	else if (AvoidOffDeg != 0.f)
	{
		AvoidOffDeg = 0.f;   // deep: no ship can strike
		HoldHeadingDeg = Deg;
	}
	if (!bHeadingHold || FMath::Abs(HeadingErrorDeg(HoldHeadingDeg, Deg, 0)) > CourseBendDeg)
	{
		// back from a task, or a bend in the route: a turn with a readback
		const TCHAR* Verb = bCourseLeft ? TEXT("にもどします") : TEXT("に変針します");
		bCourseLeft = false;
		CrewSay(TEXT("操舵員"), (Name.IsEmpty() ? FString(TEXT("設定針路。")) : FString::Printf(TEXT("設定針路（%s）。"), *Name)) + BeginHelmTurn(Deg, 0, Verb));
		return;
	}
	HoldHeadingDeg = Deg;   // the set course creeps as the boat goes along: the helm follows it quietly
}

FString ASubmarinePawn::ExecuteCrewCommand(const CrewMath::FCmd& In)
{
	using namespace CrewMath;
	FCmd C = In;
	// v0.24: a new order (any but the answer itself) withdraws a proposal waiting for the captain
	if (C.Type != ECmd::Approve && C.Type != ECmd::Intent && !bExecutingProposal && !bAICaptainIssuing && HasProposal())
	{
		ClearProposal(TEXT("新しい号令"));
	}
	if (bAICaptainIssuing && C.Type == ECmd::Depth)
	{
		C.Value = TacticalDepthGuard(C.Value, DepthOrderM, HullIntegrity < 50.f);   // the reflex layer's limits
	}
	const FBoatState S = CrewState();
	EVerdict V = Validate(C, S);
	AActor* TargetPick = nullptr;
	if (C.Type == ECmd::Target && Accepted(V))
	{
		TargetPick = C.Index >= 0 ? ContactByNo(C.Index + 1) : NextContact();
		if (!TargetPick)
		{
			V = EVerdict::NoContact;
		}
	}
	if (C.Type == ECmd::Task && Accepted(V) && (C.Task == ETask::Follow || C.Task == ETask::Evade))
	{
		// the contact named, else the selected one, else the nearest
		TargetPick = C.Index >= 0 ? ContactByNo(C.Index + 1) : (Selected.IsValid() && ContactNo(Selected.Get()) ? Selected.Get() : NearestContact());
		if (!TargetPick)
		{
			V = EVerdict::NoContact;
		}
	}
	const TCHAR* Who = TEXT("副長");
	FString Line;
	if (!Accepted(V))
	{
		switch (V)
		{
		case EVerdict::TooDeepForFloor:
			Who = TEXT("潜舵員");
			Line = FString::Printf(TEXT("艦長、ここは海底が浅く、深さ %.0f m までしか潜れません（沖へ出て潜るなら「潜行可能な水域まで行って潜航」と命じてください）"),
				FMath::Max(0.f, FMath::FloorToFloat(S.ReachM)));
			break;
		case EVerdict::BelowCrush:
			Who = TEXT("潜舵員");
			Line = FString::Printf(TEXT("艦長、%.0f m は圧壊深度を超えます（%.0f m まで）"), C.Value, SubmarineMath::CrushDepthM);
			break;
		case EVerdict::Blowing:
			Line = TEXT("緊急浮上中です。浮上してから命じてください");
			break;
		case EVerdict::MissileTooDeep:
			Who = TEXT("水雷員");
			Line = FString::Printf(TEXT("垂直発射は深さ %.0f m より浅い所でだけ撃てます（いま %.0f m）"), MissileMaxDepthM, S.DepthM);
			break;
		case EVerdict::NoTarget:
			Who = TEXT("水雷員");
			Line = TEXT("ミサイルの目標がありません（ソナーの探知なし）。地点なら方位と距離をください");
			break;
		case EVerdict::NoContact:
			Who = TEXT("ソナー員");
			Line = S.NumContacts > 0 ? FString::Printf(TEXT("S%d は探知していません"), C.Index + 1) : FString(TEXT("探知している目標はありません"));
			break;
		case EVerdict::TubesBusy:
			Who = TEXT("水雷員");
			Line = TEXT("発射管はすべて装填中か、発射の途中です");
			break;
		default:
			Line = C.Type == ECmd::EmergencyBlow ? FString(TEXT("すでに浮上しています")) : FString(TEXT("わかりません。もう一度お願いします"));
			break;
		}
		CrewSay(Who, Line);
		return Line;
	}

	// 21f: the player's own order for the helm, the planes or the engine ends the crew's task (a task order replaces it)
	if (bAICaptainIssuing)
	{
		// the AI captain's own helm order replaces its task; depth and speed leave the task running
		if (C.Type == ECmd::Rudder || C.Type == ECmd::Heading || C.Type == ECmd::Course)
		{
			StopCrewTask(nullptr);
		}
	}
	else if (C.Type == ECmd::Engine || C.Type == ECmd::Rudder || C.Type == ECmd::Heading || C.Type == ECmd::Course || C.Type == ECmd::Depth
		|| C.Type == ECmd::EmergencyBlow || C.Type == ECmd::Cancel)
	{
		PlayerTakesOver();
	}
	const FInputActionValue None;
	// the readback comes before what the order sets off (the tube drill, the ping, the blow)
	bool bSaid = false;
	auto SayFirst = [&](const TCHAR* InWho, const FString& InLine) { Who = InWho; Line = InLine; CrewSay(Who, Line); bSaid = true; };
	switch (C.Type)
	{
	case ECmd::Engine:
		Who = TEXT("機関員");
		Order = int32(C.Value);
		Line = UTF8_TO_TCHAR(SubmarineMath::OrderNameUtf8(Order));
		break;
	case ECmd::Rudder:
		Who = TEXT("操舵員");
		bHeadingHold = false;
		bHelmTurn = false;
		bKeepSetCourse = false;
		RudderOrderDeg = C.Value;
		Line = FMath::IsNearlyZero(C.Value) ? FString(TEXT("舵中央"))
			: FString::Printf(TEXT("%s %.0f 度"), C.Value > 0.f ? TEXT("面舵") : TEXT("取舵"), FMath::Abs(C.Value));
		break;
	case ECmd::Heading:
	{
		Who = TEXT("操舵員");
		bKeepSetCourse = false;   // a heading of the captain's own: the set course waits for 「設定針路に戻せ」
		const bool bSteady = C.Value < 0.f;
		if (bSteady)
		{
			const float Want = FMath::Fmod(HeadingDeg + 360.f, 360.f);
			bHeadingHold = true;
			bHelmTurn = false;
			HoldHeadingDeg = Want;
			HoldTurn = 0;
			bHoldReported = true;
			Line = FString::Printf(TEXT("ヨーソロー、針路 %03.0f"), Want);
			break;
		}
		// v0.31: not a new heading at once - the rudder is put over and the boat turns to it
		Line = BeginHelmTurn(C.Value, C.Turn, TEXT("にとります"));
		break;
	}
	case ECmd::Course:
	{
		Who = TEXT("操舵員");
		if (C.Value >= 0.f)
		{
			ManualCourseDeg = C.Value;
		}
		float Deg = 0.f, Km = -1.f;
		FString Name;
		if (!SetCourseNow(Deg, Km, Name))
		{
			Who = TEXT("副長");
			Line = TEXT("設定針路がありません。O の世界地図で行き先を決めるか、「針路 090 に設定」と命じてください");
			break;
		}
		if (C.Value >= 0.f && !FMath::IsNearlyEqual(Deg, C.Value, 0.5f))
		{
			ManualCourseDeg = -1.f;
			Who = TEXT("副長");
			Line = FString::Printf(TEXT("設定針路は世界地図の行き先（%s・%03.0f）で決まっています。針路だけなら「針路 %03.0f」と命じてください"), *Name, Deg, C.Value);
			break;
		}
		bKeepSetCourse = true;
		bCourseLeft = false;
		const FString Where = Km >= 0.f ? FString::Printf(TEXT("（%s まで %.0f km）"), *Name, Km) : FString();
		Line = BeginHelmTurn(Deg, 0, C.Value >= 0.f ? TEXT("に向けます") : TEXT("にもどします")) + Where;
		break;
	}
	case ECmd::Depth:
		Who = TEXT("潜舵員");
		bEmergencyBlow = false;
		DepthOrderM = C.Value;
		Line = C.Value <= 0.f ? FString(TEXT("浮上、メインタンク・ブロー"))
			: (FMath::IsNearlyEqual(C.Value, SubmarineMath::PeriscopeDepthM) ? FString(TEXT("潜望鏡深度へ"))
			: FString::Printf(TEXT("深さ %.0f m へ"), C.Value));
		break;
	case ECmd::EmergencyBlow:
		SayFirst(TEXT("潜舵員"), TEXT("緊急浮上、メインタンク全ブロー"));
		OnEmergencyBlow(None);
		break;
	case ECmd::Sonar:
		Who = TEXT("ソナー員");
		if (C.bOn)
		{
			SayFirst(Who, TEXT("アクティブ・ソナー、発信用意"));
			OnPing(None);
		}
		else
		{
			PingTimer = 0.f;
			Line = TEXT("パッシブに戻します");
		}
		break;
	case ECmd::Target:
		Who = TEXT("ソナー員");
		Selected = TargetPick;
		Line = FString::Printf(TEXT("目標 %s、方位 %03.0f"), *ContactLabel(TargetPick), BearingDeg(GetActorLocation(), TargetPick->GetActorLocation()));
		break;
	case ECmd::Fire:
		if (C.AimKm > 0.f)
		{
			// at a point by bearing and range (no bearing: straight ahead)
			const float Brg = C.AimBearing >= 0.f ? C.AimBearing : FMath::Fmod(HeadingDeg + 360.f, 360.f);
			const FVector Aim = AimPointAt(Brg, C.AimKm);
			SayFirst(TEXT("水雷員"), FString::Printf(TEXT("%s 発射はじめ。方位 %03.0f、距離 %.1f km%s"), CrewWeaponWord(C.Weapon), Brg, C.AimKm,
				V == EVerdict::Clamped ? TEXT("（届く所まで）") : TEXT("")));
			UE_LOG(LogTemp, Log, TEXT("Crew: fire %s at bearing %.0f, %.1f km"), CrewWeaponWord(C.Weapon), Brg, C.AimKm);
			if (C.Weapon == EWeapon::Missile)
			{
				FireMissile(&Aim);
			}
			else
			{
				FireFromTube(C.Weapon == EWeapon::Mine ? ESubWeapon::Mine : ESubWeapon::Torpedo, &Aim);
			}
			break;
		}
	{
		// C.Value: how many at this target (「2 本ずつ」), 0 = one
		const int32 Shots = FMath::Clamp(FMath::RoundToInt(C.Value), 1, 4);
		SayFirst(TEXT("水雷員"), Shots > 1
			? FString::Printf(TEXT("%s %d 発、発射はじめ%s"), CrewWeaponWord(C.Weapon), Shots,
				Selected.IsValid() ? *FString::Printf(TEXT("（目標：%s）"), *ContactLabel(Selected.Get())) : TEXT(""))
			: FString::Printf(TEXT("%s 発射はじめ%s"), CrewWeaponWord(C.Weapon),
				Selected.IsValid() ? *FString::Printf(TEXT("（目標：%s）"), *ContactLabel(Selected.Get())) : TEXT("")));
		for (int32 Shot = 0; Shot < Shots; ++Shot)
		{
			if (C.Weapon == EWeapon::Missile)
			{
				OnMissile(None);
			}
			else
			{
				FireFromTube(C.Weapon == EWeapon::Mine ? ESubWeapon::Mine : ESubWeapon::Torpedo);
			}
		}
	}
		break;
	case ECmd::Decoy:
		SayFirst(TEXT("水雷員"), TEXT("デコイ用意"));
		OnDecoy(None);
		break;
	case ECmd::Report:
		Line = StatusReport();
		break;
	case ECmd::Task:
		if (bCaptainMode && !bAICaptainIssuing)
		{
			CaptainPauseT = 120.f;   // the player handed out this task: the AI captain lets it run
		}
		if (C.Task == ETask::DiveWhenDeep)
		{
			TaskDiveDepthM = C.Value > 0.f ? C.Value : 40.f;
			if (S.ReachM >= TaskDiveDepthM + 3.f)
			{
				StopCrewTask(nullptr);
				Who = TEXT("潜舵員");
				bEmergencyBlow = false;
				DepthOrderM = TaskDiveDepthM;
				if (Order <= 0) { Order = 2; }
				Line = FString::Printf(TEXT("ここは潜行可能な水深です。深さ %.0f m へ潜航します"), TaskDiveDepthM);
				break;
			}
		}
		StartCrewTask(C.Task, TargetPick, bAICaptainIssuing);
		switch (C.Task)
		{
		case ETask::Patrol: Line = TEXT("哨戒にかかります。半速、4 km ごとに右へ 90 度"); break;
		case ETask::Follow: Line = FString::Printf(TEXT("%s を追尾します。後方 3 km、深さ 100"), *ContactLabel(TargetPick)); break;
		case ETask::Evade:
		{
			const ASubEscortActor* Esc = Cast<ASubEscortActor>(TargetPick);
			Line = Esc && !Esc->IsAlert()
				? FString::Printf(TEXT("%s から静かに離れます。微速、変温層の下へ"), *ContactLabel(TargetPick))
				: FString::Printf(TEXT("%s から離れます。全速、深く"), *ContactLabel(TargetPick));
			break;
		}
		case ETask::GoToPort: Line = TEXT("行き先の港へ向かいます。前進全速"); break;
		case ETask::DiveWhenDeep:
			Line = FString::Printf(TEXT("ここは浅いため（可潜 %.0f m）、針路 %03.0f で沖の潜行可能な水域まで前進全速で移動し、深さ %.0f m へ潜航します"),
				FMath::Max(0.f, FMath::FloorToFloat(S.ReachM)), DiveOutHeadingDeg, TaskDiveDepthM);
			break;
		default: break;
		}
		break;
	case ECmd::Approve:
		if (!HasProposal())
		{
			Line = C.bOn ? TEXT("艦長、いまお伺いしている提案はありません") : TEXT("了解。いまの行動を続けます");
			break;
		}
		bSaid = true;
		AnswerProposal(C.bOn);
		break;
	case ECmd::Intent:
		bSaid = true;
		SetMissionIntent(FString(C.Text.c_str()));
		break;
	case ECmd::Mode:
		if (bCaptainMode == C.bOn)
		{
			Line = C.bOn ? TEXT("すでに艦長モード（AI 指揮）です") : TEXT("すでに副長モード（艦長指揮）です");
		}
		else
		{
			bSaid = true;
			SetCaptainMode(C.bOn);
			Line = C.bOn ? TEXT("艦長モード") : TEXT("副長モード");
		}
		break;
	case ECmd::Voyage:
	{
		UVoyageSubsystem* VS = UVoyageSubsystem::Get(this);
		const FString Query(C.PortName.c_str());
		if (!VS)
		{
			Line = TEXT("航海システムが利用できません");
			break;
		}
		int32 ToPort = VS->FindPort(Query);
		if (ToPort < 0)
		{
			const TArray<FVoyagePort>& All = VS->GetPorts();
			for (int32 I = 0; I < All.Num(); ++I)
			{
				if (All[I].Name.Contains(Query, ESearchCase::IgnoreCase))
				{
					ToPort = I;
					break;
				}
			}
		}
		if (ToPort < 0)
		{
			Line = FString::Printf(TEXT("「%s」という港は海図に見つかりません"), *Query);
			break;
		}
		const FString DestName = VS->GetPorts()[ToPort].Name;
		if ((VS->State == EVoyageState::AtSea || VS->State == EVoyageState::Planned) && !VS->bFreeSail && VS->Route.ToPort == ToPort)
		{
			if (bCaptainMode) { CaptainPauseT = 120.f; }
			StartCrewTask(ETask::GoToPort, nullptr, false);
			Line = FString::Printf(TEXT("目的地 %s へ航行します（残り %.0f km）。前進全速"), *DestName, VS->RemainingKm());
			break;
		}
		if (VS->State == EVoyageState::AtSea)
		{
			if (VS->SetItineraryFromSea({ ToPort }))
			{
				if (bCaptainMode) { CaptainPauseT = 120.f; }
				StartCrewTask(ETask::GoToPort, nullptr, false);
				Line = FString::Printf(TEXT("現在位置から %s へ航路を引きました（残り %.0f km）。前進全速"), *DestName, VS->Route.TotalKm);
				UE_LOG(LogTemp, Log, TEXT("Crew: voice voyage from sea -> %s (%.0f km)"), *DestName, VS->Route.TotalKm);
			}
			else
			{
				Line = FString::Printf(TEXT("%s への海路が見つかりません"), *DestName);
			}
		}
		else
		{
			int32 FromPort = VS->SubAtPort >= 0 ? VS->SubAtPort : (VS->SubHomePort >= 0 ? VS->SubHomePort : VS->FindPort(TEXT("Yokosuka")));
			if (FromPort < 0) { FromPort = 0; }
			if (FromPort == ToPort)
			{
				Line = FString::Printf(TEXT("すでに %s に停泊しています"), *DestName);
				break;
			}
			if (VS->SetVoyage(FromPort, ToPort))
			{
				if (bCaptainMode) { CaptainPauseT = 120.f; }
				StartCrewTask(ETask::GoToPort, nullptr, false);
				Line = FString::Printf(TEXT("%s への航路を設定しました（距離 %.0f km）。出港します"), *DestName, VS->Route.TotalKm);
				UE_LOG(LogTemp, Log, TEXT("Crew: voice voyage from port -> %s (%.0f km)"), *DestName, VS->Route.TotalKm);
			}
			else
			{
				Line = FString::Printf(TEXT("%s への海路が見つかりません"), *DestName);
			}
		}
		break;
	}
	case ECmd::Cancel:
		// keep things as they are now (and the shots still waiting for a tube are not fired)
		TubeQueue.Reset();
		bKeepSetCourse = false;
		bHelmTurn = false;
		bHeadingHold = true;
		HoldHeadingDeg = FMath::Fmod(HeadingDeg + 360.f, 360.f);
		HoldTurn = 0;
		bHoldReported = true;
		if (!bEmergencyBlow)
		{
			DepthOrderM = FMath::Max(0.f, FMath::RoundToFloat(DepthM));
			ReportedDepthOrderM = DepthOrderM;
			bDepthReported = true;
		}
		Line = FString::Printf(TEXT("取り消し。針路 %03.0f・深さ %.0f m を保ちます"), HoldHeadingDeg, DepthOrderM);
		break;
	default:
		break;
	}
	if (!bSaid)
	{
		CrewSay(Who, Line);
	}
	return Line;
}

// ---------------------------------------------------------------------------------------------- 21f: two modes and tasks

static TAutoConsoleVariable<int32> CVarCrewAutoFire(TEXT("Crew.AutoFire"), 0,
	TEXT("Phase 21f: 1 = the crew may fire a torpedo at the contact they follow without asking (filming). 0 = they ask the player first."));

namespace
{
	const TCHAR* TaskWord(CrewMath::ETask T)
	{
		switch (T)
		{
		case CrewMath::ETask::Patrol: return TEXT("哨戒");
		case CrewMath::ETask::Follow: return TEXT("追尾");
		case CrewMath::ETask::Evade: return TEXT("回避");
		case CrewMath::ETask::GoToPort: return TEXT("帰港");
		case CrewMath::ETask::DiveWhenDeep: return TEXT("沖へ移動・潜航");
		default: return TEXT("");
		}
	}
}

FString ASubmarinePawn::CrewTaskText() const
{
	using CrewMath::ETask;
	if (CrewTask == ETask::None)
	{
		return FString();
	}
	if ((CrewTask == ETask::Follow || CrewTask == ETask::Evade) && TaskTarget.IsValid())
	{
		return FString::Printf(TEXT("%s %s"), *ContactLabel(TaskTarget.Get()), TaskWord(CrewTask));
	}
	return TaskWord(CrewTask);
}

AActor* ASubmarinePawn::NearestContact(float* OutKm, bool* bOutClosing) const
{
	const FCrewContact* Best = nullptr;
	float BestCm = TNumericLimits<float>::Max();
	for (const FCrewContact& E : CrewContacts)
	{
		const AActor* A = E.Actor.Get();
		if (!E.bSeen || !A)
		{
			continue;
		}
		const float R = FVector::Dist2D(A->GetActorLocation(), GetActorLocation());
		if (R < BestCm)
		{
			BestCm = R;
			Best = &E;
		}
	}
	if (OutKm) { *OutKm = Best ? BestCm / 100000.f : 1e9f; }
	if (bOutClosing) { *bOutClosing = Best && Best->bApproaching; }
	return Best ? Best->Actor.Get() : nullptr;
}

void ASubmarinePawn::SetCaptainMode(bool bOn)
{
	if (bCaptainMode == bOn)
	{
		return;
	}
	bCaptainMode = bOn;
	CaptainThinkT = 1.f;
	CaptainPauseT = 0.f;
	ClearProposal(nullptr);
	TacticalSinceS = 0.f;
	if (bOn && !MissionIntent.IsEmpty())
	{
		TacticalEvent = FString::Printf(TEXT("艦長モードになった。方針「%s」で指揮をとる"), *MissionIntent);
	}
	UE_LOG(LogTemp, Log, TEXT("Crew: mode %s"), bOn ? TEXT("captain (AI)") : TEXT("XO (player)"));
	if (bOn)
	{
		CrewSay(TEXT("副長"), TEXT("艦長モード：AI の艦長が指揮をとります（K で戻る。キーや号令はいつでも効きます）"));
	}
	else
	{
		StopCrewTask(nullptr);
		CrewSay(TEXT("副長"), TEXT("副長モード：艦長の号令を待ちます"));
	}
}

void ASubmarinePawn::OnCaptainModeKey(const FInputActionValue&)
{
	SetCaptainMode(!bCaptainMode);
}

void ASubmarinePawn::PlayerTakesOver()
{
	if (HasProposal() && !bExecutingProposal)
	{
		ClearProposal(TEXT("艦長の操作"));
	}
	if (CrewTask != CrewMath::ETask::None)
	{
		StopCrewTask(TEXT("艦長の操作で任務をやめます"));
	}
	if (bCaptainMode)
	{
		CaptainPauseT = 30.f;   // the AI captain leaves the boat to the player for a while
	}
}

float ASubmarinePawn::ChooseOpenWaterHeading() const
{
	const FVector Me = GetActorLocation();
	const float Cur = FMath::Fmod(HeadingDeg + 360.f, 360.f);
	static const float Offsets[] = { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f, 150.f, -150.f, 180.f };
	float BestDeg = Cur;
	int32 BestScore = -1;
	for (float Off : Offsets)
	{
		const float Deg = FMath::Fmod(Cur + Off + 360.f, 360.f);
		const FVector Dir = FRotator(0.f, Deg, 0.f).Vector();
		int32 Score = 0;
		for (float DistM : { 200.f, 500.f, 900.f, 1400.f })
		{
			if (!IsOpenWater(Me + Dir * (DistM * 100.f)))
			{
				break;
			}
			++Score;
		}
		const bool bOutward = FVector2D(Me + Dir * 100000.f).SizeSquared() > FVector2D(Me).SizeSquared() + 1e8f;
		const int32 Total = Score * 2 + (bOutward ? 1 : 0);
		if (Total > BestScore)
		{
			BestScore = Total;
			BestDeg = Deg;
			if (Score == 4 && bOutward)
			{
				break;
			}
		}
	}
	return BestDeg;
}

void ASubmarinePawn::StartCrewTask(CrewMath::ETask Task, AActor* Target, bool bByCaptain)
{
	using CrewMath::ETask;
	CrewTask = Task;
	TaskTarget = Target;
	bTaskByCaptain = bByCaptain;
	bFollowReported = false;
	AskedFireAt = nullptr;
	PatrolLeg = 0;
	PatrolLegStart = GetActorLocation();
	PatrolFirstDeg = FMath::Fmod(HeadingDeg + 360.f, 360.f);
	// v0.31: a task that steers its own way leaves the set course for a while; go_to_port keeps it
	if (Task == ETask::GoToPort)
	{
		bKeepSetCourse = true;
	}
	else if (bKeepSetCourse && Task != ETask::None)
	{
		bCourseLeft = true;
	}
	if (Task == ETask::DiveWhenDeep)
	{
		DiveOutHeadingDeg = ChooseOpenWaterHeading();
		DiveOutCheckT = 2.f;
	}
	if (Target && (Task == ETask::Follow || Task == ETask::Evade))
	{
		Selected = Target;
	}
	UE_LOG(LogTemp, Log, TEXT("Crew: task %s%s%s"), TaskWord(Task), Target ? TEXT(" ") : TEXT(""), Target ? *ContactLabel(Target) : TEXT(""));
}

void ASubmarinePawn::StopCrewTask(const TCHAR* Why)
{
	if (CrewTask == CrewMath::ETask::None)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("Crew: task %s ends"), TaskWord(CrewTask));
	CrewTask = CrewMath::ETask::None;
	TaskTarget = nullptr;
	if (Why)
	{
		CrewSay(TEXT("副長"), Why);
	}
}

void ASubmarinePawn::UpdateCrewTask(float Dt)
{
	using namespace CrewMath;
	AutoFireCooldown = FMath::Max(0.f, AutoFireCooldown - Dt);
	if (CrewTask == ETask::None || bEmergencyBlow)
	{
		return;
	}
	const FBoatState S = CrewState();
	auto Steer = [this](float Deg)
	{
		bHeadingHold = true;
		bHelmTurn = false;
		HoldHeadingDeg = FMath::Fmod(Deg + 360.f, 360.f);
		HoldTurn = 0;
		bHoldReported = true;   // the task speaks for itself; no 「ヨーソロー」 every few seconds
	};
	const FVector Me = GetActorLocation();
	switch (CrewTask)
	{
	case ETask::Patrol:
	{
		Order = 2;   // slow enough for the towed array
		DepthOrderM = TaskDepth(TaskDepthM, S.ReachM, DepthOrderM);
		if (FVector::Dist2D(Me, PatrolLegStart) > PatrolLegKm * 100000.f)
		{
			++PatrolLeg;
			PatrolLegStart = Me;
			CrewSay(TEXT("操舵員"), FString::Printf(TEXT("哨戒、次の区間。針路 %03.0f"), PatrolLegHeading(PatrolFirstDeg, PatrolLeg)));
		}
		Steer(PatrolLegHeading(PatrolFirstDeg, PatrolLeg));
		break;
	}
	case ETask::Follow:
	case ETask::Evade:
	{
		AActor* T = TaskTarget.Get();
		if (!T || !ContactNo(T) || !ContactByNo(ContactNo(T)))
		{
			StopCrewTask(TEXT("目標を見失いました。任務をやめます"));
			return;
		}
		float Km = FVector::Dist2D(T->GetActorLocation(), Me) / 100000.f;
		const float Brg = BearingDeg(Me, T->GetActorLocation());
		if (CrewTask == ETask::Evade)
		{
			// 20j: an escort that is not hunting us is slipped quietly (slow, under the layer); one that is, we run from
			const ASubEscortActor* Esc = Cast<ASubEscortActor>(T);
			const bool bQuiet = Esc && !Esc->IsAlert();
			Order = bQuiet ? 1 : 3;
			DepthOrderM = TaskDepth(FMath::Max(EvadeDepthM, LayerDepthM + 50.f), S.ReachM, DepthOrderM);
			Steer(Brg + 180.f);
			// an escort hunting us is shaken off only when it gives up or is far astern (the captain chooses evade
			// against any alert escort, so ending at 8 km would start the task again at once)
			if (Km > (Esc && Esc->IsAlert() ? EvadeAlertDoneKm : EvadeDoneKm))
			{
				StopCrewTask(*FString::Printf(TEXT("%s から %.0f km 離れました。回避おわり"), *ContactLabel(T), Km));
			}
			break;
		}
		DepthOrderM = TaskDepth(TaskDepthM, S.ReachM, DepthOrderM);
		// 20l: no range from bearings alone - legs across the line of sight until the plot is good enough
		float LegDeg = 0.f;
		if (TmaLegHeadingFor(T, Brg, 50.f, Dt, LegDeg))
		{
			Order = 2;   // slow: quiet, and the towed array hears
			Steer(LegDeg);
			break;
		}
		FVector2D Rel, Vel;
		int32 Q = 0;
		if (PingTimer <= 0.f && TmaPlot(T, Rel, Vel, Q) && TmaGoodEnough(Q))
		{
			// steer by the plot: to the point 3 km astern of its track, then along it
			Km = float(Rel.Size()) / 1000.f;
			const FVector2D Astern = Vel.Size() > 1.f ? Rel - Vel.GetSafeNormal() * FollowKm * 1000.f : Rel;
			Steer(Astern.Size() < 1000.f && Vel.Size() > 1.f
				? FMath::RadiansToDegrees(FMath::Atan2(float(Vel.Y), float(Vel.X)))
				: TrailHeadingDeg(float(Rel.X), float(Rel.Y), float(Vel.X), float(Vel.Y)));
		}
		else
		{
			Steer(Brg);
		}
		Order = FollowEngineOrder(Km);
		if (!bFollowReported && Km < FollowKm + 0.6f)
		{
			bFollowReported = true;
			CrewSay(TEXT("副長"), FString::Printf(TEXT("%s の後ろにつきました（距離 %.1f km）"), *ContactLabel(T), Km));
		}
		// in torpedo range: fire only with the player's leave (Crew.AutoFire 1 gives it for filming)
		if (Km < FireRangeKm && S.bTubeFree)
		{
			if (CVarCrewAutoFire.GetValueOnGameThread() > 0 && AutoFireCooldown <= 0.f)
			{
				AutoFireCooldown = 60.f;
				Selected = T;
				FCmd C;
				C.Type = ECmd::Fire;
				C.Weapon = EWeapon::Torpedo;
				ExecuteCrewCommand(C);
			}
			else if (CVarCrewAutoFire.GetValueOnGameThread() <= 0 && AskedFireAt.Get() != T)
			{
				AskedFireAt = T;
				CrewSay(TEXT("副長"), FString::Printf(TEXT("艦長、%s を射程内（%.1f km）に捉えました。撃つなら 1 か「魚雷発射」を"), *ContactLabel(T), Km));
			}
		}
		break;
	}
	case ETask::GoToPort:
	{
		const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
		const bool bToMark = V && V->State == EVoyageState::AtSea && V->bFreeSail && V->bHasSeaMark;
		if (!V || (V->State != EVoyageState::AtSea && V->State != EVoyageState::Planned) || (V->bFreeSail && !bToMark))
		{
			StopCrewTask(TEXT("行き先の港がありません（O の世界地図か Q の音声で港を決めてください）"));
			return;
		}
		// v0.31: the set course (the route ahead, or the point at sea), not the heading the boat happens to have
		float CourseDeg = FMath::Fmod(HeadingDeg + 360.f, 360.f), CourseKm = -1.f;
		FString CourseName;
		SetCourseNow(CourseDeg, CourseKm, CourseName);
		Order = 3;
		if (V->State == EVoyageState::AtSea)
		{
			DepthOrderM = TaskDepth(TaskDepthM, S.ReachM, DepthOrderM);
			// v0.32: no hiding on the way (unless ordered): by the coast or among ships on the surface, keeping clear
			// of them; in open, empty water dived
			if ((TransitCheckT -= Dt) <= 0.f)
			{
				TransitCheckT = 5.f;
				TransitLandKm = float(V->NearestLandKm(CoastDiveKm + 5.f));
				TransitShipsNear = 0;
				for (const FCrewContact& E : CrewContacts)
				{
					const AActor* A = E.Actor.Get();
					TransitShipsNear += E.bSeen && A && !Cast<ASubEscortActor>(A) && FVector::Dist2D(A->GetActorLocation(), Me) < BusyRadiusKm * 100000.f ? 1 : 0;
				}
				const bool bStealth = IntentIsStealth(std::wstring(*MissionIntent));
				const bool bNow = TransitSurfaced(bTransitSurfaced, TransitLandKm, TransitShipsNear, bStealth);
				if (bNow != bTransitSurfaced || !bTransitSaid)
				{
					bTransitSurfaced = bNow;
					bTransitSaid = true;
					const TCHAR* Who = bCaptainMode ? TEXT("艦長（AI）") : TEXT("副長");
					const FString Land = TransitLandKm < 1e8f && TransitLandKm <= CoastDiveKm + 5.f ? FString::Printf(TEXT("陸まで %.0f km"), TransitLandKm) : FString(TEXT("陸は遠い"));
					if (bNow)
					{
						CrewSay(Who, TransitLandKm < CoastSurfaceKm
							? FString::Printf(TEXT("沿岸です（%s）。浮上して水上航行、船舶を避けながら目的地へ"), *Land)
							: FString::Printf(TEXT("船舶が多い（%.0f km 以内に %d 隻）。浮上して水上航行、船舶を避けながら目的地へ"), BusyRadiusKm, TransitShipsNear));
					}
					else
					{
						CrewSay(Who, bStealth
							? FString(TEXT("方針どおり潜航したまま目的地へ"))
							: FString::Printf(TEXT("%s、船舶も少ない。深さ %.0f に潜航して目的地へ"), *Land, TaskDepth(TaskDepthM, S.ReachM, DepthOrderM)));
					}
					UE_LOG(LogTemp, Log, TEXT("SubTransit: %s (land %.1f km, ships %d, stealth %d)"), bNow ? TEXT("surfaced") : TEXT("dived"), TransitLandKm, TransitShipsNear, bStealth ? 1 : 0);
				}
			}
			if (bTransitSurfaced)
			{
				DepthOrderM = 0.f;
				Steer(AvoidShipsHeading(CourseDeg));
				break;   // on the surface: no weaving for a warship's range either
			}
			AvoidOffDeg = 0.f;
			// 20l: a warship on the sonar without a plot: weave off the route (40 deg, up to 4 legs) for its range
			AActor* Sel = TmaLegFor.Get();
			if (!Sel)
			{
				float BestKm = 1e9f;
				for (const FCrewContact& E : CrewContacts)
				{
					AActor* A = E.Actor.Get();
					float AKn = 0.f;
					if (E.bSeen && A && E.Stage >= 1 && !TmaWeaveDone.Contains(E.No)
						&& SonarClassOf(A, AKn) == SubmarineMath::ESonarClass::Warship && E.LastRangeCm / 100000.f < BestKm)
					{
						BestKm = E.LastRangeCm / 100000.f;
						Sel = A;
					}
				}
			}
			float LegDeg = 0.f;
			const int32 SelNo = Sel ? ContactNo(Sel) : 0;
			if (Sel && !TmaWeaveDone.Contains(SelNo))
			{
				const bool bLeg = TmaLegHeadingFor(Sel, CourseDeg, 40.f, Dt, LegDeg);
				if (bLeg && TmaLegFor.Get() == Sel && TmaLegNo >= 4)
				{
					// four legs and still no plot: give it up and keep to the passage
					TmaWeaveDone.Add(SelNo);
					TmaLegFor = nullptr;
					CrewSay(TEXT("艦長（AI）"), FString::Printf(TEXT("S%d の距離は出ない。航路に戻る"), SelNo));
				}
				else if (bLeg)
				{
					Order = 1;   // a warship: slow ahead, so our own noise does not drown it (or give us away)
					if (LayerDepthM > 50.f)
					{
						// a surface ship is heard on our side of the thermal layer: stay above it for the legs
						DepthOrderM = TaskDepth(FMath::Max(30.f, LayerDepthM - 20.f), S.ReachM, DepthOrderM);
					}
					Steer(LegDeg);
					break;
				}
				else
				{
					int32 Q = 0;
					FVector2D Rel, Vel;
					if (TmaPlot(Sel, Rel, Vel, Q) && TmaGoodEnough(Q))
					{
						TmaWeaveDone.Add(SelNo);
					}
				}
			}
			if (bCourseLeft || FMath::Abs(CrewMath::HeadingErrorDeg(HoldHeadingDeg, CourseDeg, 0)) > CourseBendDeg)
			{
				// back on the passage after the legs (or a bend in it): said once, then quietly
				CrewSay(TEXT("操舵員"), FString::Printf(TEXT("設定針路 %03.0f%s"), CourseDeg, bCourseLeft ? TEXT(" にもどします") : TEXT(" に変針")));
				bCourseLeft = false;
			}
			Steer(CourseDeg);
		}
		break;
	}
	case ETask::DiveWhenDeep:
	{
		const float WantM = FMath::Max(TaskDiveDepthM, SubmarineMath::PeriscopeDepthM);
		if (S.ReachM >= FMath::Max(WantM + 3.f, 30.f))
		{
			bEmergencyBlow = false;
			DepthOrderM = FMath::Min(TaskDiveDepthM, S.ReachM);
			Order = 2;
			StopCrewTask(nullptr);
			CrewSay(TEXT("潜舵員"), FString::Printf(TEXT("潜行可能な水域に出ました。深さ %.0f m へ潜航します"), DepthOrderM));
			return;
		}
		Order = 3;
		DepthOrderM = 0.f;
		DiveOutCheckT -= Dt;
		if (DiveOutCheckT <= 0.f)
		{
			DiveOutCheckT = 2.f;
			const FVector Dir = FRotator(0.f, DiveOutHeadingDeg, 0.f).Vector();
			if (!IsOpenWater(Me + Dir * 35000.f))
			{
				DiveOutHeadingDeg = ChooseOpenWaterHeading();
			}
		}
		Steer(DiveOutHeadingDeg);
		break;
	}
	default:
		break;
	}
}

void ASubmarinePawn::UpdateCaptain(float Dt)
{
	using namespace CrewMath;
	CaptainDecoyCooldown = FMath::Max(0.f, CaptainDecoyCooldown - Dt);
	if (!bCaptainMode)
	{
		bCaptainTorpEvading = false;
		return;
	}
	if (CaptainPauseT > 0.f)
	{
		CaptainPauseT -= Dt;
		if (CaptainPauseT <= 0.f)
		{
			CrewSay(TEXT("艦長（AI）"), TEXT("指揮に戻る"));
			CaptainThinkT = 0.f;
		}
		return;
	}
	if (bEmergencyBlow || CrewQuiet())
	{
		return;
	}

	// 20i + 21f: immediate reaction to an incoming enemy ASW torpedo (do not wait for the 10 s think timer)
	float TorpM = 1e9f;
	float TorpBrg = 0.f;
	const FVector Me = GetActorLocation();
	for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
	{
		if (It->IsEnemy())
		{
			const FVector D = It->GetActorLocation() - Me;
			const float M = float(D.Size()) / 100.f;
			if (M < TorpM)
			{
				TorpM = M;
				TorpBrg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
			}
		}
	}
	if (TorpM < 4000.f)
	{
		const FBoatState S = CrewState();
		const bool bFirst = !bCaptainTorpEvading;
		bCaptainTorpEvading = true;
		Order = 3;
		DepthOrderM = TaskDepth(TorpEvadeDepthM, S.ReachM, DepthOrderM);
		bHeadingHold = true;
		HoldHeadingDeg = CaptainTorpEvadeHeadingDeg(TorpBrg);
		HoldTurn = 0;
		bHoldReported = true;
		if (CaptainShouldDropDecoy(TorpM, CaptainDecoyCooldown))
		{
			CaptainDecoyCooldown = 18.f;
			CrewSay(TEXT("艦長（AI）"), FString::Printf(TEXT("敵魚雷接近（%.0f m）！デコイ発射、針路 %03.0f へ全速回避、深く潜れ！"), TorpM, HoldHeadingDeg));
			UE_LOG(LogTemp, Log, TEXT("Crew: AI captain auto-decoy & beam evasion (torp %.0f m, hdg %.0f)"), TorpM, HoldHeadingDeg);
			FCmd DecoyCmd;
			DecoyCmd.Type = ECmd::Decoy;
			ExecuteCrewCommand(DecoyCmd);
		}
		else if (bFirst)
		{
			CrewSay(TEXT("艦長（AI）"), FString::Printf(TEXT("敵魚雷接近（%.0f m）！針路 %03.0f へ全速回避、深く潜れ！"), TorpM, HoldHeadingDeg));
		}
		return;
	}
	else if (bCaptainTorpEvading)
	{
		bCaptainTorpEvading = false;
		CrewSay(TEXT("艦長（AI）"), TEXT("敵魚雷の脅威なし。通常指揮に戻る"));
		CaptainThinkT = 0.f;
		if (TacticalCaptainActive())
		{
			RaiseTacticalEvent(TEXT("脅威が去った（敵魚雷なし）"));
		}
	}
	if (TacticalCaptainActive() && (CrewTask != ETask::None || bTacticalBusy))
	{
		return;   // v0.24: the local AI decides (UpdateTactical); the reflexes above still run every frame.
		          // Left with no task (the AI said "as we are"), the rule captain's look-round below fills the gap.
	}

	// check if an escort destroyer is alert or within EscortEvadeKm
	ASubEscortActor* ThreatEscort = nullptr;
	float EscortKm = 1e9f;
	for (const FCrewContact& E : CrewContacts)
	{
		// only an escort we still hear: the evade task drops a lost contact, and choosing it again every frame looped
		if (ASubEscortActor* Esc = E.bSeen ? Cast<ASubEscortActor>(E.Actor.Get()) : nullptr)
		{
			if (!Esc->IsSinking())
			{
				const float DKm = FVector::Dist2D(Esc->GetActorLocation(), Me) / 100000.f;
				if (((Esc->IsAlert() && DKm < EvadeAlertDoneKm) || DKm < EscortEvadeKm) && DKm < EscortKm)
				{
					EscortKm = DKm;
					ThreatEscort = Esc;
				}
			}
		}
	}
	// an alert escort interrupts the 10 s wait if we are not already evading it
	if (ThreatEscort && (CrewTask != ETask::Evade || TaskTarget.Get() != ThreatEscort))
	{
		CaptainThinkT = 0.f;
	}

	if ((CaptainThinkT -= Dt) > 0.f)
	{
		return;
	}
	CaptainThinkT = 10.f;   // a look round every 10 s
	float Km = 0.f;
	bool bClosing = false;
	AActor* Near = NearestContact(&Km, &bClosing);
	int32 Seen = 0;
	for (const FCrewContact& E : CrewContacts) { Seen += E.bSeen && E.Actor.IsValid() ? 1 : 0; }
	const bool bEscortThreat = ThreatEscort != nullptr;
	AActor* Chosen = bEscortThreat ? static_cast<AActor*>(ThreatEscort) : Near;
	const float ChosenKm = bEscortThreat ? EscortKm : Km;
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	const bool bHasDest = V && (((V->State == EVoyageState::AtSea || V->State == EVoyageState::Planned) && !V->bFreeSail)
		|| (V->State == EVoyageState::AtSea && V->bFreeSail && V->bHasSeaMark));   // v0.31: a point at sea set on the map too
	if (bHasDest && Near && !Cast<ASubEscortActor>(Near))
	{
		bClosing = false;   // v0.32: a ship on the way is kept clear of on the passage (GoToPort), not run from
	}
	const ETask Want = CaptainChoice(Near ? Seen : 0, Km, bClosing, bEscortThreat, false, bHasDest);
	// keep a task that is going well: the same kind (follow keeps its contact unless another one is closing in)
	if (Want == CrewTask && (Want == ETask::Patrol || Want == ETask::GoToPort || TaskTarget.Get() == Chosen))
	{
		return;
	}
	if ((Want == ETask::Follow || Want == ETask::GoToPort) && CrewTask == ETask::Evade)
	{
		return;   // evade runs until it is clear (8 km)
	}
	StartCrewTask(Want, (Want == ETask::Patrol || Want == ETask::GoToPort) ? nullptr : Chosen, true);
	switch (Want)
	{
	case ETask::Patrol:
		CrewSay(TEXT("艦長（AI）"), TEXT("探知なし。哨戒にかかれ、半速、深さ 100"));
		break;
	case ETask::GoToPort:
	{
		FString Dest = V ? V->CourseTargetName() : FString();
		if (Dest.IsEmpty() && V && V->GetPorts().IsValidIndex(V->Route.ToPort))
		{
			Dest = V->GetPorts()[V->Route.ToPort].Name;
		}
		CrewSay(TEXT("艦長（AI）"), Dest.IsEmpty()
			? FString(TEXT("目的地へ航行する。前進全速"))
			: FString::Printf(TEXT("目的地 %s へ航行する。前進全速"), *Dest));
		break;
	}
	case ETask::Follow:
		CrewSay(TEXT("艦長（AI）"), FString::Printf(TEXT("%s を追尾する。後方 3 km、深さ 100"), *ContactLabel(Chosen)));
		break;
	case ETask::Evade:
		CrewSay(TEXT("艦長（AI）"), bEscortThreat
			? FString::Printf(TEXT("%s を警戒（%.1f km）。回避、全速、深く"), *ContactLabel(Chosen), ChosenKm)
			: FString::Printf(TEXT("%s が近い（%.1f km）。回避、全速、深く"), *ContactLabel(Chosen), ChosenKm));
		break;
	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------- development commands

// The captain's spoken order as text, or orders in the JSON form the local AI will use.
namespace
{
	ASubmarinePawn* FindCrewSub(UWorld* World)
	{
		if (World)
		{
			for (TActorIterator<ASubmarinePawn> It(World); It; ++It)
			{
				return *It;
			}
		}
		return nullptr;
	}

	// "S4", 4 or "4" -> 4; 0 when missing
	int32 ContactField(const TSharedPtr<FJsonObject>& O)
	{
		double N = 0.0;
		FString Str;
		if (O->TryGetNumberField(TEXT("contact"), N))
		{
			return int32(N);
		}
		if (O->TryGetStringField(TEXT("contact"), Str))
		{
			Str.TrimStartAndEndInline();
			Str.RemoveFromStart(TEXT("S"));
			Str.RemoveFromStart(TEXT("s"));
			return Str.IsNumeric() ? FCString::Atoi(*Str) : 0;
		}
		return 0;
	}

	/** One order in the JSON form. The relative forms the AI may use (heading "by", "toward"/"away" a contact, depth "by")
	 *  are turned into plain headings and depths here, from the boat's state, so the small model never does arithmetic. */
	bool CrewCmdFromJson(const TSharedPtr<FJsonObject>& O, CrewMath::FCmd& C, const ASubmarinePawn* Sub)
	{
		using namespace CrewMath;
		FString Type;
		if (!O.IsValid() || !O->TryGetStringField(TEXT("type"), Type))
		{
			return false;
		}
		double N = 0.0;
		FString Str;
		if (Type == TEXT("engine")) { C.Type = ECmd::Engine; C.Value = O->TryGetNumberField(TEXT("order"), N) ? float(N) : 0.f; }
		else if (Type == TEXT("rudder")) { C.Type = ECmd::Rudder; C.Value = O->TryGetNumberField(TEXT("deg"), N) ? float(N) : 0.f; }
		else if (Type == TEXT("course")) { C.Type = ECmd::Course; C.Value = O->TryGetNumberField(TEXT("deg"), N) ? float(N) : -1.f; }
		else if (Type == TEXT("heading"))
		{
			C.Type = ECmd::Heading;
			C.Value = O->TryGetNumberField(TEXT("deg"), N) ? float(N) : -1.f;   // no heading: steady as she goes
			C.Turn = O->TryGetStringField(TEXT("turn"), Str) ? (Str == TEXT("right") ? 1 : (Str == TEXT("left") ? -1 : 0)) : 0;
			bool bAway = false;
			O->TryGetBoolField(TEXT("away"), bAway);
			const int32 No = ContactField(O);
			if (O->TryGetNumberField(TEXT("by"), N) && N != 0.0 && Sub)
			{
				C.Value = FMath::Fmod(Sub->CrewHeadingNow() + float(N) + 720.f, 360.f);   // + = to the right
				C.Turn = N > 0.0 ? 1 : -1;
			}
			else if (No > 0 && Sub)
			{
				const float Brg = Sub->CrewContactBearing(No);
				if (Brg < 0.f)
				{
					return false;
				}
				C.Value = FMath::Fmod(Brg + (bAway ? 180.f : 0.f), 360.f);
				C.Turn = 0;
			}
		}
		else if (Type == TEXT("depth"))
		{
			C.Type = ECmd::Depth;
			C.Value = O->TryGetNumberField(TEXT("m"), N) ? float(N) : (O->TryGetStringField(TEXT("m"), Str) && Str == TEXT("periscope") ? SubmarineMath::PeriscopeDepthM : -1.f);
			if (O->TryGetNumberField(TEXT("by"), N) && N != 0.0 && Sub)
			{
				C.Value = FMath::Max(0.f, Sub->CrewOrderedDepth() + float(N));   // + = deeper
			}
		}
		else if (Type == TEXT("emergency_blow")) { C.Type = ECmd::EmergencyBlow; }
		else if (Type == TEXT("sonar")) { C.Type = ECmd::Sonar; C.bOn = !(O->TryGetStringField(TEXT("mode"), Str) && Str == TEXT("passive")); }
		else if (Type == TEXT("target"))
		{
			C.Type = ECmd::Target;
			C.Index = ContactField(O) - 1;   // contacts are numbered from S1; -1 = the next one
		}
		else if (Type == TEXT("fire"))
		{
			C.Type = ECmd::Fire;
			O->TryGetStringField(TEXT("weapon"), Str);
			C.Weapon = Str == TEXT("missile") ? EWeapon::Missile : (Str == TEXT("mine") ? EWeapon::Mine : EWeapon::Torpedo);
			// at a point: km (and bearing; none = straight ahead)
			if (O->TryGetNumberField(TEXT("km"), N) && N > 0.0)
			{
				C.AimKm = float(N);
				C.AimBearing = O->TryGetNumberField(TEXT("bearing"), N) && N >= 0.0 ? float(N) : -1.f;
			}
		}
		else if (Type == TEXT("decoy")) { C.Type = ECmd::Decoy; }
		else if (Type == TEXT("report")) { C.Type = ECmd::Report; }
		else if (Type == TEXT("cancel")) { C.Type = ECmd::Cancel; }
		else if (Type == TEXT("task"))
		{
			C.Type = ECmd::Task;
			O->TryGetStringField(TEXT("task"), Str);
			C.Task = Str == TEXT("patrol") ? ETask::Patrol : (Str == TEXT("follow") ? ETask::Follow
				: (Str == TEXT("evade") ? ETask::Evade : (Str == TEXT("go_to_port") ? ETask::GoToPort
				: (Str == TEXT("dive_when_deep") ? ETask::DiveWhenDeep : ETask::None))));
			C.Index = ContactField(O) - 1;
			if (C.Task == ETask::DiveWhenDeep)
			{
				C.Value = O->TryGetNumberField(TEXT("m"), N) && N > 0.0 ? float(N)
					: (O->TryGetStringField(TEXT("m"), Str) && Str == TEXT("periscope") ? SubmarineMath::PeriscopeDepthM : 40.f);
			}
			if (C.Task == ETask::None)
			{
				return false;
			}
		}
		else if (Type == TEXT("mode"))
		{
			C.Type = ECmd::Mode;
			O->TryGetStringField(TEXT("mode"), Str);
			C.bOn = Str == TEXT("captain") || Str == TEXT("captain_ai");
		}
		else if (Type == TEXT("intent"))
		{
			C.Type = ECmd::Intent;
			if (!O->TryGetStringField(TEXT("text"), Str) || Str.TrimStartAndEnd().IsEmpty())
			{
				return false;
			}
			C.Text = std::wstring(*Str.TrimStartAndEnd());
		}
		else if (Type == TEXT("approve"))
		{
			C.Type = ECmd::Approve;
			bool bOk = true;
			O->TryGetBoolField(TEXT("ok"), bOk);
			C.bOn = bOk;
		}
		else if (Type == TEXT("voyage"))
		{
			C.Type = ECmd::Voyage;
			if (O->TryGetStringField(TEXT("port"), Str) && !Str.IsEmpty())
			{
				const std::wstring Alias = CrewMath::ResolvePortAlias(*Str);
				C.PortName = Alias.empty() ? std::wstring(*Str) : Alias;
			}
			if (C.PortName.empty())
			{
				return false;
			}
		}
		else { return false; }
		return true;
	}

	FAutoConsoleCommandWithWorldAndArgs GCrewIntent(TEXT("Crew.Intent"),
		TEXT("v0.24: the captain's standing orders for the AI captain, e.g. Crew.Intent 見つからないよう隠密で釜山へ（Crew.Intent なし で解除）"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (ASubmarinePawn* Sub = FindCrewSub(World))
			{
				Sub->SetMissionIntent(FString::Join(Args, TEXT(" ")));
			}
		}));
	FAutoConsoleCommandWithWorldAndArgs GCrewEvent(TEXT("Crew.Event"),
		TEXT("v0.24: hand the tactical layer an event to look at, e.g. Crew.Event 護衛艦を探知"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (ASubmarinePawn* Sub = FindCrewSub(World))
			{
				Sub->RaiseTacticalEvent(Args.Num() ? FString::Join(Args, TEXT(" ")) : FString(TEXT("定時の見回り")));
			}
		}));
	FAutoConsoleCommandWithWorldAndArgs GCrewSay(TEXT("Crew.Say"),
		TEXT("Phase 21: the captain's order as heard, e.g. Crew.Say 面舵、針路090、深さ150、強速"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASubmarinePawn* Sub = FindCrewSub(World);
			const FString Text = FString::Join(Args, TEXT(" "));
			if (!Sub)
			{
				UE_LOG(LogTemp, Warning, TEXT("Crew: no submarine (F2 in port first)"));
				return;
			}
			Sub->CrewSay(TEXT("艦長"), Text);
			Sub->CaptainOrder(Text);
		}));

	FAutoConsoleCommandWithWorldAndArgs GCrewHear(TEXT("Crew.Hear"),
		TEXT("Phase 21e: a recorded order (WAV, 16-bit) goes through the ears like the microphone, e.g. Crew.Hear Saved/Voice21e/order_0.wav"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASubmarinePawn* Sub = FindCrewSub(World);
			UCrewVoiceSubsystem* Voice = Sub ? UCrewVoiceSubsystem::Get(Sub) : nullptr;
			if (!Voice || Args.Num() == 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("Crew.Hear: no submarine or no file"));
				return;
			}
			FString Path = FString::Join(Args, TEXT(" "));
			if (FPaths::IsRelative(Path))
			{
				Path = FPaths::Combine(FPaths::ProjectDir(), Path);
			}
			TArray<uint8> Bytes;
			TArray<float> Mono;
			if (!FFileHelper::LoadFileToArray(Bytes, *Path) || !UCrewVoiceSubsystem::DecodeWav(Bytes, Mono))
			{
				UE_LOG(LogTemp, Warning, TEXT("Crew.Hear: cannot read %s (16-bit WAV)"), *Path);
				return;
			}
			TWeakObjectPtr<ASubmarinePawn> Weak(Sub);
			Voice->HearSamples(MoveTemp(Mono), [Weak](bool bOk, const FString& Heard, const FString& Fixed, double Ms)
			{
				if (ASubmarinePawn* S = Weak.Get())
				{
					S->OnCaptainHeard(bOk, Heard, Fixed, Ms);
				}
			});
		}));

	FAutoConsoleCommandWithWorldAndArgs GCrewAsk(TEXT("Crew.Ask"),
		TEXT("Phase 21c: the captain's order straight to the local AI (skips the set phrases), e.g. Crew.Ask 右に30度変針して深く潜れ"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (ASubmarinePawn* Sub = FindCrewSub(World))
			{
				const FString Text = FString::Join(Args, TEXT(" "));
				Sub->CrewSay(TEXT("艦長"), Text);
				Sub->AskCrewAI(Text);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GCrewMode(TEXT("Crew.Mode"),
		TEXT("Phase 21f: Crew.Mode captain = the AI captain commands, Crew.Mode xo = the player commands (as the K key)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (ASubmarinePawn* Sub = FindCrewSub(World))
			{
				Sub->SetCaptainMode(Args.Num() > 0 ? Args[0].StartsWith(TEXT("c")) : !Sub->IsCaptainMode());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GCrewCmd(TEXT("Crew.Cmd"),
		TEXT("Phase 21: orders as the local AI will send them, e.g. Crew.Cmd {\"type\":\"heading\";\"deg\":90;\"turn\":\"right\"} ")
		TEXT("(an object, an array, or {\"say\":...;\"commands\":[...]}; ';' may stand for ',' because -ExecCmds splits on commas, and ' for \")"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ASubmarinePawn* Sub = FindCrewSub(World);
			if (!Sub)
			{
				UE_LOG(LogTemp, Warning, TEXT("Crew: no submarine (F2 in port first)"));
				return;
			}
			const FString Json = FString::Join(Args, TEXT(" ")).Replace(TEXT(";"), TEXT(",")).Replace(TEXT("'"), TEXT("\""));
			TSharedPtr<FJsonValue> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
			{
				UE_LOG(LogTemp, Warning, TEXT("Crew: bad JSON: %s"), *Json);
				return;
			}
			TArray<TSharedPtr<FJsonValue>> List;
			if (Root->Type == EJson::Array)
			{
				List = Root->AsArray();
			}
			else if (const TSharedPtr<FJsonObject> O = Root->AsObject())
			{
				const TArray<TSharedPtr<FJsonValue>>* Cmds = nullptr;
				if (O->TryGetArrayField(TEXT("commands"), Cmds))
				{
					FString Said;
					if (O->TryGetStringField(TEXT("say"), Said) && !Said.IsEmpty())
					{
						Sub->CrewSay(TEXT("副長"), Said);
					}
					List = *Cmds;
				}
				else
				{
					List.Add(Root);
				}
			}
			for (const TSharedPtr<FJsonValue>& V : List)
			{
				CrewMath::FCmd C;
				if (V.IsValid() && V->Type == EJson::Object && CrewCmdFromJson(V->AsObject(), C, Sub))
				{
					Sub->ExecuteCrewCommand(C);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("Crew: unknown order in %s"), *Json);
				}
			}
		}));
}

// ---------------------------------------------------------------------------------------------- the local AI (21c)

namespace
{
	const TCHAR* CrewSystemPrompt =
		TEXT("あなたは架空の原子力潜水艦 SSN-01「アビス」の副長です。艦長の号令（声を文字にしたもの。聞き間違いを含むことがある）を、艦を動かす命令に直します。\n")
		TEXT("返事は JSON だけ。say には艦長への短い復唱か答え（日本語で 1 文）、commands には号令に出てきた命令だけを順に入れる。号令にない命令を足さない。\n")
		TEXT("命令の種類：\n")
		TEXT("- engine：order は -3〜3（3 前進全速・強速・最大速力、2 前進半速、1 前進微速・速度を落とす、0 停止、-1 後進微速・少し下がる、-2 後進半速、-3 後進全速・後進いっぱい）\n")
		TEXT("- rudder：deg は -30〜30（プラスが面舵＝右、マイナスが取舵＝左、0 は舵中央。いっぱいは 30）。方位を言わずに舵だけ命じたときに使う\n")
		TEXT("- heading：次のどれか 1 つ\n")
		TEXT("  ・deg（0〜359 の方位。北 0、北東 45、東 90、南東 135、南 180、南西 225、西 270、北西 315）と turn（right／left／none）。「面舵、針路 090」は heading 1 つ（turn right）で、rudder は足さない\n")
		TEXT("  ・by（今の針路からの変え方。右はプラス、左はマイナス。反転は 180）。計算はしない\n")
		TEXT("  ・contact（探知の番号 \"S4\" など）。その船の方へ向ける。away を true にすると反対方向（離れる）\n")
		TEXT("  ・何も付けない：今の針路を保つ（ヨーソロー）\n")
		TEXT("- course：設定針路（世界地図で決めた行き先への針路。艦の状態の set_course）。deg を付けない＝設定針路に戻る・設定針路をとる・航路に戻る。「針路 090 に設定」は deg 90\n")
		TEXT("- depth：m（0〜730。0 は浮上、18 は潜望鏡深度、490 は試験深度）か by（今の深さからの変え方。深くはプラス）\n")
		TEXT("- emergency_blow：緊急浮上（全ブロー・今すぐ浮上と言ったときだけ。ただの「浮上」は depth 0）\n")
		TEXT("- sonar：mode は active（ピンを打つ）か passive\n")
		TEXT("- target：contact は艦の状態の contacts にある番号（\"S4\" など）。船の種類で言われたら、その種類の番号を選ぶ\n")
		TEXT("- fire：weapon は torpedo（魚雷）／missile（ミサイル）／mine（機雷）。目標を言われたら先に target を入れる。")
		TEXT("地点を方位と距離で言われたら fire に bearing（0〜359。北東 45 など）と km（キロメートル。メートルは 1000 で割る）を付け、target は入れない。距離だけなら km だけ（まっすぐ前）\n")
		TEXT("- decoy：デコイ　- report：状況報告（報告しろと言われたら report を入れる）　- cancel：いまの命令を取り消して今の針路・深さを保つ\n")
		TEXT("- task：仕事を任せる。task は patrol（哨戒）／follow（contact の船の後方 3 km を深さ 100 で追尾し続ける）／evade（contact から全速で離れて深く潜る）／go_to_port（航海の行き先の港へ）／dive_when_deep（浅い港内などから潜行可能な深海域・沖まで自動で移動し、潜れる水深に達したら m メートル〔省略時 40〕へ潜航する）。follow と evade は contact を付ける（言われなければ付けない＝目標か最寄り）。「追え」「狙え」と違い、任せる・つけろ・見失うな・逃げろ・哨戒・帰れ・潜れる水域まで行って潜航のときに使う。艦の状態に destination_port がすでにあるときに「任せる」「目的地への航行を頼む」等と言われたら、voyage を引き直したり追尾・哨戒したりせず task の go_to_port を使う\n")
		TEXT("- voyage：世界地図を開かずに新しい地名（港）へ航路を引く。port に英語の港名を入れる（例：Yokohama、Yokosuka、Busan、Shanghai、Singapore、Honolulu、Pearl Harbor、Piraeus 等）\n")
		TEXT("- mode：指揮モードを切り替える。mode は captain（AI 艦長に指揮をすべて任せる：艦長モード）か xo（プレイヤー艦長が自分で指揮する：副長モード・手動に戻す）\n")
		TEXT("- intent：艦長の方針（AI 艦長に任せるやり方や目的）。text に短く入れる（「隠密で釜山へ」「護衛艦を避けてタンカーを追え」）。「〜よう」「〜ながら」「〜を避けて」「隠密で」「方針」「任務」のように、やり方や目的を任せる言い方のときに使う。港名があっても voyage は足さず intent だけ。「方針を解除」は text を「なし」にする\n")
		TEXT("- approve：副長の提案への返事。ok は true（よし・やれ・許可・実行・その案でいけ）か false（待て・却下・やめておけ）。「案」「提案」「それで」への返事は、ほかの命令がなくても必ず approve を 1 つ入れる（commands を空にしない）\n")
		TEXT("艦の状態フィールドの見方：hull_pct は船体耐久（%）、hull_damaged が true なら船体に損傷あり（false なら損傷なし）、flooding が true なら浸水・速力低下中、in_port は港内かどうか、deepest_here_m は現在地で潜れる最大深度（m）、destination_port は設定中の目的地港名、set_course は設定針路（度）、enemy_torp_m は接近中の敵魚雷距離（m）。質問（損傷・潜れるか・敵魚雷など）にはこれらを見て commands を空にして say で正確に答える。\n")
		TEXT("決まり：\n")
		TEXT("- fire は艦長がはっきり撃て・発射・敷設と言ったときだけ。迷ったら commands を空にして say で聞き返す。\n")
		TEXT("- contacts にない番号は使わない（そのときは commands を空にして say で言う）。\n")
		TEXT("- 質問や雑談、「なんとかしろ」のようなあいまいな号令には commands を空にして say で答えるか聞き返す。艦の状態にないことは作らない。\n")
		TEXT("- 「狙え」「目標にしろ」は target だけ（向きも変えず、撃たない）。「追え」は target と heading contact。「離れろ」「反対方向」は heading contact と away true。\n")
		TEXT("- 「下がれ」「後ろへ」は後進（engine のマイナス）。取舵は rudder のマイナス。\n")
		TEXT("例：\n")
		TEXT("「右に30度変針」→ {\"say\":\"右へ 30 度変針\",\"commands\":[{\"type\":\"heading\",\"by\":30}]}\n")
		TEXT("「反転」→ {\"say\":\"反転します\",\"commands\":[{\"type\":\"heading\",\"by\":180}]}\n")
		TEXT("「ヨーソロー」→ {\"say\":\"ヨーソロー\",\"commands\":[{\"type\":\"heading\"}]}\n")
		TEXT("「取舵、針路 270」→ {\"say\":\"取舵、針路 270\",\"commands\":[{\"type\":\"heading\",\"deg\":270,\"turn\":\"left\"}]}\n")
		TEXT("「客船から離れろ」→ {\"say\":\"客船から離れます\",\"commands\":[{\"type\":\"heading\",\"contact\":\"S8\",\"away\":true}]}（客船が S8 のとき）\n")
		TEXT("「設定針路に戻せ」→ {\"say\":\"設定針路にもどします\",\"commands\":[{\"type\":\"course\"}]}\n")
		TEXT("「設定針路を 090 にしろ」→ {\"say\":\"設定針路 090\",\"commands\":[{\"type\":\"course\",\"deg\":90}]}\n")
		TEXT("「浮上」→ {\"say\":\"浮上します\",\"commands\":[{\"type\":\"depth\",\"m\":0}]}\n")
		TEXT("「少し浅く」→ {\"say\":\"20 m 浅くします\",\"commands\":[{\"type\":\"depth\",\"by\":-20}]}\n")
		TEXT("「タンカーに魚雷発射」→ {\"say\":\"タンカーに魚雷発射\",\"commands\":[{\"type\":\"target\",\"contact\":\"S4\"},{\"type\":\"fire\",\"weapon\":\"torpedo\"}]}（タンカーが S4 のとき）\n")
		TEXT("「取舵いっぱい」→ {\"say\":\"取舵いっぱい\",\"commands\":[{\"type\":\"rudder\",\"deg\":-30}]}\n")
		TEXT("「舵中央」→ {\"say\":\"舵中央\",\"commands\":[{\"type\":\"rudder\",\"deg\":0}]}\n")
		TEXT("「少し下がれ」→ {\"say\":\"後進微速\",\"commands\":[{\"type\":\"engine\",\"order\":-1}]}\n")
		TEXT("「コンテナ船を狙え」→ {\"say\":\"目標コンテナ船\",\"commands\":[{\"type\":\"target\",\"contact\":\"S5\"}]}（コンテナ船が S5 のとき）\n")
		TEXT("「コンテナ船を追え」→ {\"say\":\"コンテナ船を追います\",\"commands\":[{\"type\":\"target\",\"contact\":\"S5\"},{\"type\":\"heading\",\"contact\":\"S5\"}]}\n")
		TEXT("「機雷敷設」→ {\"say\":\"機雷敷設\",\"commands\":[{\"type\":\"fire\",\"weapon\":\"mine\"}]}\n")
		TEXT("「S3 と S5 に魚雷 1 本ずつ」→ {\"say\":\"S3、S5 に魚雷発射\",\"commands\":[{\"type\":\"target\",\"contact\":\"S3\"},{\"type\":\"fire\",\"weapon\":\"torpedo\"},{\"type\":\"target\",\"contact\":\"S5\"},{\"type\":\"fire\",\"weapon\":\"torpedo\"}]}（目標ごとに target と fire を順に）\n")
		TEXT("「方位 090、距離 5 キロに魚雷」→ {\"say\":\"方位 090、5 キロに魚雷発射\",\"commands\":[{\"type\":\"fire\",\"weapon\":\"torpedo\",\"bearing\":90,\"km\":5}]}\n")
		TEXT("「南西 8 キロの地点にミサイルを撃ち込め」→ {\"say\":\"南西 8 キロにミサイル発射\",\"commands\":[{\"type\":\"fire\",\"weapon\":\"missile\",\"bearing\":225,\"km\":8}]}\n")
		TEXT("「取り消せ、今のままでいい」→ {\"say\":\"取り消します\",\"commands\":[{\"type\":\"cancel\"}]}\n")
		TEXT("「あの船から離れろ」→ {\"say\":\"S4 から離れます\",\"commands\":[{\"type\":\"heading\",\"contact\":\"S4\",\"away\":true}]}（「あの船」は selected が true の探知。それが S4 のとき）\n")
		TEXT("「状況報告」→ {\"say\":\"報告します\",\"commands\":[{\"type\":\"report\"}]}\n")
		TEXT("「この海域を哨戒しろ」→ {\"say\":\"哨戒にかかります\",\"commands\":[{\"type\":\"task\",\"task\":\"patrol\"}]}\n")
		TEXT("「S3 をつけろ、見失うな」→ {\"say\":\"S3 を追尾します\",\"commands\":[{\"type\":\"task\",\"task\":\"follow\",\"contact\":\"S3\"}]}\n")
		TEXT("「あいつから逃げろ」→ {\"say\":\"S4 を回避します\",\"commands\":[{\"type\":\"task\",\"task\":\"evade\",\"contact\":\"S4\"}]}（selected が S4 のとき）\n")
		TEXT("「港へ帰れ」→ {\"say\":\"行き先の港へ向かいます\",\"commands\":[{\"type\":\"task\",\"task\":\"go_to_port\"}]}\n")
		TEXT("「目的地への航行を頼む」→ {\"say\":\"目的地へ航行します\",\"commands\":[{\"type\":\"task\",\"task\":\"go_to_port\"}]}（destination_port があるとき）\n")
		TEXT("「横浜に向かえ」→ {\"say\":\"横浜への航路を引きます\",\"commands\":[{\"type\":\"voyage\",\"port\":\"Yokohama\"}]}\n")
		TEXT("「潜行可能な水域まで行って、潜行して」→ {\"say\":\"沖の潜行可能な水域まで出てから潜航します\",\"commands\":[{\"type\":\"task\",\"task\":\"dive_when_deep\",\"m\":40}]}\n")
		TEXT("「深い海まで出て深さ 150 に潜れ」→ {\"say\":\"深海域まで移動してから深さ 150 m へ潜航します\",\"commands\":[{\"type\":\"task\",\"task\":\"dive_when_deep\",\"m\":150}]}\n")
		TEXT("「指揮を任せる、艦長モードにしろ」→ {\"say\":\"艦長モードに切り替えます\",\"commands\":[{\"type\":\"mode\",\"mode\":\"captain\"}]}\n")
		TEXT("「手動に戻す、指揮を返せ」→ {\"say\":\"副長モードに戻します\",\"commands\":[{\"type\":\"mode\",\"mode\":\"xo\"}]}\n")
		TEXT("「見つからないよう隠密で釜山へ」→ {\"say\":\"方針、隠密で釜山へ。了解\",\"commands\":[{\"type\":\"intent\",\"text\":\"見つからないよう隠密で釜山へ\"}]}\n")
		TEXT("「よし、その案でいけ」→ {\"say\":\"了解\",\"commands\":[{\"type\":\"approve\",\"ok\":true}]}\n");

	const TCHAR* CrewSchema = TEXT(R"({"type":"object","properties":{"say":{"type":"string"},"commands":{"type":"array","items":{"type":"object","properties":{)")
		TEXT(R"("type":{"type":"string","enum":["engine","rudder","heading","course","depth","emergency_blow","sonar","target","fire","decoy","report","cancel","task","voyage","mode","intent","approve"]},"text":{"type":"string"},"ok":{"type":"boolean"},"task":{"type":"string","enum":["patrol","follow","evade","go_to_port","dive_when_deep"]},"port":{"type":"string"},)")
		TEXT(R"("order":{"type":"integer"},"deg":{"type":"number"},"turn":{"type":"string","enum":["right","left","none"]},"by":{"type":"number"},"m":{"type":"number"},)")
		TEXT(R"("mode":{"type":"string","enum":["active","passive","captain","xo"]},"contact":{"type":"string"},"away":{"type":"boolean"},"weapon":{"type":"string","enum":["torpedo","missile","mine"]},"bearing":{"type":"number"},"km":{"type":"number"}},)")
		TEXT(R"("required":["type"]}}},"required":["say","commands"]})");

	// v0.24: the tactical layer (the LLM captain in captain mode, the XO's proposals in XO mode). It reads the state, the
	// captain's standing orders, the event and its own last decisions, and returns orders for C++ to check. The harness
	// SourceArt/Tools/phase21/eval_crew_scenarios.ps1 reads these two strings from here and builds the same user text.
	const TCHAR* TacticalSystemPrompt =
		TEXT("あなたは架空の原子力潜水艦 SSN-01「アビス」の戦術担当です。艦の状態・艦長の方針・出来事・これまでの判断を読み、いまの一手を決めます。\n")
		TEXT("役目が「艦長（AI）」なら commands はすぐ実行される。say は乗員への号令として言い切る（「〜する」「〜せよ」。質問にしない）。")
		TEXT("役目が「副長（提案）」なら commands は艦長への提案になり、say は必ず「艦長、〜しますか？」の形で、？で終える。\n")
		TEXT("返事は JSON だけ。say は 1 文の日本語。commands は今やる命令だけ。いまの行動を続けてよいなら commands を空にし、say に「現状維持」と理由を短く書く。\n")
		TEXT("命令の種類：engine（order -3〜3。3 全速、2 半速、1 微速、0 停止）、heading（deg 0〜359 か contact と away true で離れる）、depth（m 0〜490）、")
		TEXT("sonar（mode active／passive）、target（contact）、fire（weapon torpedo／missile。必ず先に target）、decoy、")
		TEXT("task（patrol 哨戒／follow で contact の後方 3 km を追尾／evade で contact から全速で離れて深く／go_to_port で目的地の港へ／dive_when_deep で沖へ出て m へ潜る）。\n")
		TEXT("判断の順番（上ほど優先）：\n")
		TEXT("1. 生存：flooding が true（浸水）なら、どんな場合も今より深くしない。depth は今より浅く（150 以下）、護衛艦からは task evade で離れるだけ。")
		TEXT("enemy_torp_m があれば、まず decoy を入れ、次に task evade（contact は近い護衛艦）と全速と深く（300 以上、浸水なら深くしない）。depth_m が 490 を超えていたら depth 490 以下に。\n")
		TEXT("2. 脅威：kind が「護衛艦」で range_km が 7 以下か closing が true なら、task evade（contact はその護衛艦）と深さ 250 以上（浸水なら深くしない）。護衛艦に近づかない。\n")
		TEXT("3. 方針：艦長の方針に従う。「隠密」「見つからない」ならアクティブソナー（sonar active）を使わず、engine は 2 以下、深さ 150 以上。「追え」「つけろ」なら task follow。「哨戒」なら task patrol。「浮上」ならdepth 0。\n")
		TEXT("4. 浅い所：in_port が true か deepest_here_m が 40 未満で、潜りたい（方針・目的地・待機）なら、depth ではなく task dive_when_deep（m は潜りたい深さ）。\n")
		TEXT("5. 目的地：destination_port があり、方針がほかを命じていなければ、脅威が去ったら task go_to_port に戻る（回避の後も目的地を忘れない）。\n")
		TEXT("6. 何もなければ：task が空で、目的地も方針もなければ task patrol（「現状維持」にしない）。destination_port があるときは patrol を使わない。\n")
		TEXT("決まり：\n")
		TEXT("- task が空（\"\"）のときは「現状維持」にせず、必ず task を 1 つ入れる（目的地があれば go_to_port、なければ patrol）。\n")
		TEXT("- destination_port があるときは、方針がなくても patrol は使わない（追え・つけろの方針がなければ go_to_port）。商船を見つけただけでは task を変えない。")
		TEXT("- follow と evade には必ず contact（S 番号）を入れる。追っている目標が contacts にいる間は follow を続ける（離れたら patrol にせず、follow のまま速さを上げてよい）。\n")
		TEXT("- destination_port があるとき、方針が「〜へ」「〜に向かえ」なら task は go_to_port。patrol は使わない。task が go_to_port のときは depth だけを変え、task は変えない。\n")
		TEXT("- fire は艦長の方針に「撃沈」「攻撃」「撃て」「沈めろ」の言葉があり、目標がその種類のときだけ。方針が「追え」「つけろ」「避けろ」「隠密」なら、射程に入っても絶対に fire を入れない。護衛艦が近い・魚雷が来ているときも撃たずに回避。\n")
		TEXT("- ミサイルは depth_m が 30 以下でしか撃てない。depth_m が 30 より深いなら fire missile は入れず、target と depth 18 だけを入れる（浅くなってから撃つ）。depth_m が 30 以下になったら、そのときに fire missile を入れる（「準備完了」で止めない）。\n")
		TEXT("- 「つけろ」「追え」「見張れ」は攻撃ではない：target・fire・浮上（depth 18）はしない。\n")
		TEXT("- 役目が「副長（提案）」でも優先順位は同じ（護衛艦なら evade と深く、浸水なら浅く）。\n")
		TEXT("- evade の相手は kind が「護衛艦」の船だけ。商船（タンカー・コンテナ船・貨物船）は避けない・追わない（方針が追え・つけろのときだけ follow）。「隠密」「静かに」は追尾の命令ではない。\n")
		TEXT("- depth の m は 0〜490 まで（それより深くしない）。\n")
		TEXT("- contacts にない番号は使わない。task の今の値（task）がすでに望む仕事なら、同じ命令を繰り返さず commands を空にする。\n")
		TEXT("- 「これまでの判断」と同じことを繰り返さない。状況が変わったときだけ変える。\n")
		TEXT("例：\n")
		TEXT("方針「隠密で釜山へ」・出来事「護衛艦 S2 が接近（5 km）」→ {\"say\":\"護衛艦 S2 を避けて深さ 250 で離れる\",\"commands\":[{\"type\":\"task\",\"task\":\"evade\",\"contact\":\"S2\"},{\"type\":\"depth\",\"m\":250}]}\n")
		TEXT("出来事「脅威が去った」・destination_port あり → {\"say\":\"脅威なし。目的地へ戻る\",\"commands\":[{\"type\":\"task\",\"task\":\"go_to_port\"}]}\n")
		TEXT("出来事「敵魚雷が接近」 → {\"say\":\"デコイ発射、S2 から全速で離れ深さ 350 へ\",\"commands\":[{\"type\":\"decoy\"},{\"type\":\"task\",\"task\":\"evade\",\"contact\":\"S2\"},{\"type\":\"depth\",\"m\":350}]}\n")
		TEXT("出来事「敵魚雷が接近」・flooding true・depth_m 120 → {\"say\":\"浸水中、デコイ発射、S2 から全速で離れる。深さはこのまま\",\"commands\":[{\"type\":\"decoy\"},{\"type\":\"task\",\"task\":\"evade\",\"contact\":\"S2\"}]}\n")
		TEXT("方針「隠密で釜山へ」・task go_to_port・商船 S1 を探知 → {\"say\":\"S1 は商船。追わずに釜山へ向かう\",\"commands\":[]}\n")
		TEXT("方針「ミサイルで沈めろ」・depth_m 120 でコンテナ船 S1 を探知（撃沈の方針なので follow しない） → {\"say\":\"目標 S1、ミサイルのため深さ 18 へ浮上\",\"commands\":[{\"type\":\"target\",\"contact\":\"S1\"},{\"type\":\"depth\",\"m\":18}]}\n")
		TEXT("方針「見つからないようにタンカーをつけろ」・タンカー S1 を探知 → {\"say\":\"S1 を静かに追尾する\",\"commands\":[{\"type\":\"task\",\"task\":\"follow\",\"contact\":\"S1\"}]}\n")
		TEXT("役目「副長（提案）」・護衛艦 S3 が接近 → {\"say\":\"艦長、護衛艦 S3 が接近中。深さ 250 に潜り S3 から離れますか？\",\"commands\":[{\"type\":\"task\",\"task\":\"evade\",\"contact\":\"S3\"},{\"type\":\"depth\",\"m\":250}]}\n")
		TEXT("方針「ミサイルで沈めろ」・depth_m 18・target S1 → {\"say\":\"S1 へミサイル発射\",\"commands\":[{\"type\":\"fire\",\"weapon\":\"missile\"}]}\n")
		TEXT("役目「副長（提案）」・出来事「深い水域に出た」・destination_port あり → {\"say\":\"艦長、深い水域です。深さ 150 に潜り目的地へ向かいますか？\",\"commands\":[{\"type\":\"depth\",\"m\":150},{\"type\":\"task\",\"task\":\"go_to_port\"}]}\n")
		TEXT("出来事「定時の見回り」・task が go_to_port で変化なし → {\"say\":\"現状維持。目的地へ航行を続ける\",\"commands\":[]}\n")
		TEXT("出来事「定時の見回り」・task が空・探知なし・目的地なし → {\"say\":\"哨戒にかかれ\",\"commands\":[{\"type\":\"task\",\"task\":\"patrol\"}]}\n")
		TEXT("方針「外洋で深さ 200 に潜れ」・in_port true・deepest_here_m 14 → {\"say\":\"沖へ出て深さ 200 へ潜航する\",\"commands\":[{\"type\":\"task\",\"task\":\"dive_when_deep\",\"m\":200}]}\n")
		TEXT("役目「副長（提案）」・出来事「被弾、浸水」・depth_m 200 → {\"say\":\"艦長、浸水です。深さ 100 に浅くし、半速に落としますか？\",\"commands\":[{\"type\":\"depth\",\"m\":100},{\"type\":\"engine\",\"order\":2}]}\n");

	const TCHAR* TacticalSchema = TEXT(R"({"type":"object","properties":{"say":{"type":"string"},"commands":{"type":"array","maxItems":4,"items":{"type":"object","properties":{)")
		TEXT(R"("type":{"type":"string","enum":["engine","heading","depth","sonar","target","fire","decoy","task","emergency_blow"]},"task":{"type":"string","enum":["patrol","follow","evade","go_to_port","dive_when_deep"]},)")
		TEXT(R"("order":{"type":"integer"},"deg":{"type":"number"},"m":{"type":"number"},"mode":{"type":"string","enum":["active","passive"]},"contact":{"type":"string"},"away":{"type":"boolean"},"weapon":{"type":"string","enum":["torpedo","missile"]}},)")
		TEXT(R"("required":["type"]}}},"required":["say","commands"]})");

	bool SaysFire(const FString& T)
	{
		for (const TCHAR* W : { TEXT("撃"), TEXT("発射"), TEXT("敷設"), TEXT("うて"), TEXT("ファイア") })
		{
			if (T.Contains(W))
			{
				return true;
			}
		}
		return false;
	}
}

FString ASubmarinePawn::CrewStateJson(bool bTactical) const
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("heading"), FMath::RoundToInt(FMath::Fmod(HeadingDeg + 360.f, 360.f)));
	O->SetNumberField(TEXT("speed_kn"), FMath::RoundToInt(SpeedKn()));
	O->SetNumberField(TEXT("engine_order"), Order);
	O->SetNumberField(TEXT("depth_m"), FMath::RoundToInt(DepthM));
	O->SetNumberField(TEXT("ordered_depth_m"), FMath::RoundToInt(DepthOrderM));
	O->SetNumberField(TEXT("deepest_here_m"), FMath::Max(0, FMath::FloorToInt(CrewState().ReachM)));
	O->SetBoolField(TEXT("holding_heading"), bHeadingHold);
	{
		float CDeg = 0.f, CKm = -1.f;
		FString CName;
		if (SetCourseNow(CDeg, CKm, CName))
		{
			O->SetNumberField(TEXT("set_course"), FMath::RoundToInt(CDeg));
			O->SetBoolField(TEXT("keeping_set_course"), bKeepSetCourse);
		}
	}
	O->SetBoolField(TEXT("active_sonar"), PingTimer > 0.f);
	int32 Loaded = 0;
	for (float R : TubeReload) { Loaded += R <= 0.f ? 1 : 0; }
	O->SetNumberField(TEXT("tubes_loaded"), Loaded);
	O->SetNumberField(TEXT("hull_pct"), FMath::RoundToInt(HullIntegrity));
	O->SetBoolField(TEXT("hull_damaged"), HullIntegrity < 99.5f);
	if (HullIntegrity < 50.f)
	{
		O->SetBoolField(TEXT("flooding"), true);
	}
	O->SetStringField(TEXT("mode"), bCaptainMode ? TEXT("captain_ai") : TEXT("xo"));
	O->SetStringField(TEXT("task"), CrewTaskText());
	if (const UVoyageSubsystem* V = UVoyageSubsystem::Get(this))
	{
		const bool bAtSea = V->State == EVoyageState::AtSea;
		O->SetBoolField(TEXT("in_port"), !bAtSea);
		if (bAtSea)
		{
			O->SetNumberField(TEXT("layer_m"), FMath::RoundToInt(LayerDepthM));
		}
		if (bAtSea && V->bFreeSail)
		{
			O->SetBoolField(TEXT("free_sail"), true);
		}
		if ((bAtSea || V->State == EVoyageState::Planned) && !V->bFreeSail && V->GetPorts().IsValidIndex(V->Route.ToPort))
		{
			O->SetStringField(TEXT("destination_port"), V->GetPorts()[V->Route.ToPort].Name);
			O->SetNumberField(TEXT("remaining_km"), FMath::RoundToInt(V->RemainingKm()));
		}
	}
	{
		float TorpM = 1e9f;
		const FVector Me = GetActorLocation();
		if (GetWorld())
		{
			for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
			{
				if (It->IsEnemy())
				{
					TorpM = FMath::Min(TorpM, float(FVector::Dist(It->GetActorLocation(), Me)) / 100.f);
				}
			}
		}
		if (TorpM < 15000.f)
		{
			O->SetNumberField(TEXT("enemy_torp_m"), FMath::RoundToInt(TorpM));
		}
	}
	TArray<TSharedPtr<FJsonValue>> List;
	for (const FCrewContact& E : CrewContacts)
	{
		const AActor* A = E.Actor.Get();
		if (!E.bSeen || !A || List.Num() >= 8)
		{
			continue;
		}
		const TSharedRef<FJsonObject> C = MakeShared<FJsonObject>();
		C->SetStringField(TEXT("contact"), FString::Printf(TEXT("S%d"), E.No));
		C->SetStringField(TEXT("kind"), ContactClassText(A));
		C->SetNumberField(TEXT("signal_db"), FMath::RoundToInt(E.ExcessDb));
		C->SetNumberField(TEXT("bearing"), FMath::RoundToInt(BearingDeg(GetActorLocation(), A->GetActorLocation())));
		float TmaM = 0.f, TmaErr = 0.f;
		if (PingTimer > 0.f)
		{
			C->SetNumberField(TEXT("range_km"), FMath::RoundToFloat(FVector::Dist2D(A->GetActorLocation(), GetActorLocation()) / 10000.f) / 10.f);
		}
		else if (TmaRangeM(A, TmaM, &TmaErr))
		{
			// passive sonar: only the plot's estimate (target motion analysis) and how good it is
			C->SetNumberField(TEXT("range_km"), FMath::RoundToFloat(TmaM / 100.f) / 10.f);
			C->SetNumberField(TEXT("range_err_pct"), FMath::RoundToInt(TmaErr * 100.f));
		}
		if (bTactical)
		{
			const ASubEscortActor* Esc = Cast<ASubEscortActor>(A);
			C->SetBoolField(TEXT("closing"), E.bApproaching || (Esc && Esc->IsAlert()));
		}
		C->SetBoolField(TEXT("selected"), A == Selected.Get());
		List.Add(MakeShared<FJsonValueObject>(C));
	}
	O->SetArrayField(TEXT("contacts"), List);
	FString Out;
	FJsonSerializer::Serialize(O, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out));
	return Out;
}

void ASubmarinePawn::StartCrewAI()
{
	if (UCrewAISubsystem* AI = UCrewAISubsystem::Get(this))
	{
		AI->SetWarmup(CrewSystemPrompt, CrewSchema);
		AI->EnsureStarted();
	}
	if (UCrewVoiceSubsystem* Voice = UCrewVoiceSubsystem::Get(this))
	{
		Voice->EnsureStarted();
	}
}

void ASubmarinePawn::CaptainOrder(const FString& Text, const FString& Heard)
{
	// the set phrases when they cover the whole sentence; anything else goes to the local AI
	CrewMath::FCmd C[8];
	bool bWhole = false;
	const int32 N = CrewMath::ParseQuick(*Text, C, 8, &bWhole);
	const UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	if (!bWhole && (N == 0 || (AI && AI->IsReady())))
	{
		AskCrewAI(Text, Heard);
		return;
	}
	for (int32 I = 0; I < N; ++I)
	{
		ExecuteCrewCommand(C[I]);
	}
}

void ASubmarinePawn::OnCaptainHeard(bool bOk, const FString& Heard, const FString& Fixed, double Ms)
{
	if (!bOk)
	{
		CrewSay(TEXT("副長"), FString::Printf(TEXT("艦長、もう一度お願いします%s"), *Heard));
		return;
	}
	// the captain's line shows what was heard, and what the order words were taken to be
	CrewSay(TEXT("艦長"), Fixed == Heard ? Heard : FString::Printf(TEXT("%s（→ %s）"), *Heard, *Fixed));
	UE_LOG(LogTemp, Log, TEXT("Crew: voice order in %.0f ms"), Ms);
	CaptainOrder(Fixed, Heard);
}

void ASubmarinePawn::OnTalk(const FInputActionValue& V)
{
	UCrewVoiceSubsystem* Voice = UCrewVoiceSubsystem::Get(this);
	if (!Voice)
	{
		return;
	}
	if (V.Get<bool>())
	{
		if (!Voice->CanHear())
		{
			CrewSay(TEXT("副長"), FString::Printf(TEXT("艦長、まだ聞けません（%s）"), *Voice->StateText()));
			return;
		}
		bTalking = Voice->StartListening();
		if (!bTalking)
		{
			CrewSay(TEXT("副長"), TEXT("艦長、マイクが使えません（Windows の設定でマイクを確かめてください）"));
		}
		return;
	}
	if (!bTalking)
	{
		return;
	}
	bTalking = false;
	TWeakObjectPtr<ASubmarinePawn> Weak(this);
	Voice->StopListening([Weak](bool bOk, const FString& Heard, const FString& Fixed, double Ms)
	{
		if (ASubmarinePawn* S = Weak.Get())
		{
			S->OnCaptainHeard(bOk, Heard, Fixed, Ms);
		}
	});
}

void ASubmarinePawn::AskCrewAI(const FString& Text, const FString& Heard)
{
	UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	if (!AI || !AI->IsReady())
	{
		CrewSay(TEXT("副長"), FString::Printf(TEXT("わかりません。もう一度お願いします（%s）"), AI ? *AI->StateText() : TEXT("AI なし")));
		return;
	}
	// the recent talk, then the state, then the order
	FString User = TEXT("直近の艦内の通話：\n");
	for (int32 I = FMath::Max(0, CrewLog.Num() - 6); I < CrewLog.Num(); ++I)
	{
		User += CrewLog[I].Text + TEXT("\n");
	}
	User += TEXT("艦の状態：") + CrewStateJson();
	if (!Heard.IsEmpty() && Heard != Text)
	{
		// 21e: a spoken order: what the recogniser wrote, and the same with misheard order words put back
		User += TEXT("\n艦長の号令（声を聞き取った文。聞き間違いがある）：「") + Heard + TEXT("」\n号令の言葉を読みで直した文：「") + Text + TEXT("」");
	}
	else
	{
		User += TEXT("\n艦長の号令：「") + Text + TEXT("」");
	}
	TWeakObjectPtr<ASubmarinePawn> Self(this);
	AI->Chat(CrewSystemPrompt, User, CrewSchema, [Self, Text](bool bOk, const FString& Content, double Ms)
	{
		ASubmarinePawn* Sub = Self.Get();
		if (!Sub)
		{
			return;
		}
		if (!bOk)
		{
			Sub->CrewSay(TEXT("副長"), FString::Printf(TEXT("すみません、もう一度お願いします（%s）"), *Content));
			return;
		}
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Content), Root) || !Root.IsValid())
		{
			Sub->CrewSay(TEXT("副長"), TEXT("すみません、もう一度お願いします"));
			return;
		}
		TArray<CrewMath::FCmd> Cmds;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		bool bDroppedFire = false;
		if (Root->TryGetArrayField(TEXT("commands"), List))
		{
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				CrewMath::FCmd C;
				if (V.IsValid() && V->Type == EJson::Object && CrewCmdFromJson(V->AsObject(), C, Sub))
				{
					// the AI never fires unless the captain said so in this order
					if ((C.Type == CrewMath::ECmd::Fire || C.Type == CrewMath::ECmd::Decoy) && !SaysFire(Text) && !Text.Contains(TEXT("デコイ")))
					{
						bDroppedFire = true;
						continue;
					}
					Cmds.Add(C);
				}
			}
		}
		FString Said;
		Root->TryGetStringField(TEXT("say"), Said);
		UE_LOG(LogTemp, Log, TEXT("CrewAI: 「%s」 -> %d orders in %.0f ms"), *Text, Cmds.Num(), Ms);
		if (bDroppedFire)
		{
			Sub->CrewSay(TEXT("副長"), TEXT("艦長、撃ちますか？（「魚雷発射」などではっきり命じてください）"));
		}
		else if (!Said.IsEmpty() && Cmds.Num() == 0)
		{
			Sub->CrewSay(TEXT("副長"), Said);   // an answer or a question back
		}
		for (const CrewMath::FCmd& C : Cmds)
		{
			Sub->ExecuteCrewCommand(C);   // each crew member reads back their own order
		}
	});
}

// ---------------------------------------------------------------------------------------------- v0.24: the tactical layer

namespace
{
	/** 「task go_to_port・depth 250m」: what the AI decided, for its own history and the log */
	FString SummarizeOrders(const TArray<TSharedPtr<FJsonValue>>* List)
	{
		TArray<FString> Parts;
		if (List)
		{
			for (const TSharedPtr<FJsonValue>& V : *List)
			{
				const TSharedPtr<FJsonObject> O = V.IsValid() && V->Type == EJson::Object ? V->AsObject() : nullptr;
				FString T;
				if (!O.IsValid() || !O->TryGetStringField(TEXT("type"), T))
				{
					continue;
				}
				FString S;
				double N = 0.0;
				for (const TCHAR* Key : { TEXT("task"), TEXT("contact"), TEXT("mode"), TEXT("weapon") })
				{
					if (O->TryGetStringField(Key, S)) { T += TEXT(" ") + S; }
				}
				if (O->TryGetNumberField(TEXT("m"), N)) { T += FString::Printf(TEXT(" %.0fm"), N); }
				if (O->TryGetNumberField(TEXT("order"), N)) { T += FString::Printf(TEXT(" %.0f"), N); }
				if (O->TryGetNumberField(TEXT("deg"), N)) { T += FString::Printf(TEXT(" %.0f"), N); }
				Parts.Add(T);
			}
		}
		return Parts.Num() ? FString::Join(Parts, TEXT("・")) : FString(TEXT("現状維持"));
	}
}

bool ASubmarinePawn::TacticalCaptainActive() const
{
	const UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	return bCaptainMode && !MissionIntent.IsEmpty() && TacticalFailT <= 0.f && AI && AI->IsReady();
}

void ASubmarinePawn::SetMissionIntent(const FString& Text)
{
	FString T = Text.TrimStartAndEnd();
	if (T == TEXT("なし") || T == TEXT("解除"))
	{
		T.Reset();
	}
	MissionIntent = T;
	TacticalHistory.Reset();
	TacticalSinceS = 0.f;
	UE_LOG(LogTemp, Log, TEXT("Crew: mission intent 「%s」"), *MissionIntent);
	if (MissionIntent.IsEmpty())
	{
		CrewSay(TEXT("副長"), TEXT("方針を解除しました"));
		return;
	}
	const UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	if (!AI || !AI->IsReady())
	{
		CrewSay(TEXT("副長"), FString::Printf(TEXT("方針「%s」了解。ただし AI が使えないため、艦長モードはいつもの決まりで指揮します"), *MissionIntent));
		return;
	}
	CrewSay(TEXT("副長"), bCaptainMode
		? FString::Printf(TEXT("方針「%s」了解。AI 艦長がこの方針で指揮します"), *MissionIntent)
		: FString::Printf(TEXT("方針「%s」了解。K で艦長モードにすると AI 艦長がこの方針で指揮します"), *MissionIntent));
	RaiseTacticalEvent(TEXT("艦長の方針を受けた"));
}

void ASubmarinePawn::RaiseTacticalEvent(const FString& What)
{
	TacticalEvent = TacticalEvent.IsEmpty() ? What : TacticalEvent + TEXT("。") + What;
	UE_LOG(LogTemp, Log, TEXT("Crew: tactical event 「%s」"), *What);
}

void ASubmarinePawn::SetProposal(const FString& Text, const TArray<CrewMath::FCmd>& Cmds)
{
	ProposalCmds = Cmds;
	ProposalText = Text;
	ProposalT = CrewMath::ProposalLifeS;
	ProposalCooldown = CrewMath::ProposalCooldownS;
	FString Line = Text;
	if (!Line.EndsWith(TEXT("？")) && !Line.EndsWith(TEXT("?")))
	{
		Line += TEXT("よろしいですか？");
	}
	CrewSay(TEXT("副長"), Line + TEXT("（「よし、やれ」／「却下」）"));
	UE_LOG(LogTemp, Log, TEXT("Crew: proposal (%d orders) 「%s」"), Cmds.Num(), *Text);
}

void ASubmarinePawn::ClearProposal(const TCHAR* Why)
{
	if (ProposalCmds.Num() == 0)
	{
		ProposalT = 0.f;
		return;
	}
	ProposalCmds.Reset();
	ProposalT = 0.f;
	if (Why)
	{
		UE_LOG(LogTemp, Log, TEXT("Crew: proposal withdrawn (%s)"), Why);
	}
}

void ASubmarinePawn::AnswerProposal(bool bYes)
{
	const TArray<CrewMath::FCmd> Cmds = ProposalCmds;
	ProposalCmds.Reset();
	ProposalT = 0.f;
	UE_LOG(LogTemp, Log, TEXT("Crew: proposal %s (%d orders)"), bYes ? TEXT("approved") : TEXT("rejected"), Cmds.Num());
	if (!bYes)
	{
		CrewSay(TEXT("副長"), TEXT("了解、取りやめます"));
		return;
	}
	CrewSay(TEXT("副長"), TEXT("了解、かかります"));
	TGuardValue<bool> Guard(bExecutingProposal, true);
	for (const CrewMath::FCmd& C : Cmds)
	{
		ExecuteCrewCommand(C);
	}
}

void ASubmarinePawn::UpdateTactical(float Dt)
{
	using namespace CrewMath;
	ProposalCooldown = FMath::Max(0.f, ProposalCooldown - Dt);
	TacticalFailT = FMath::Max(0.f, TacticalFailT - Dt);
	TacticalSinceS += Dt;
	if (ProposalT > 0.f && (ProposalT -= Dt) <= 0.f)
	{
		ClearProposal(TEXT("時間切れ"));
		CrewSay(TEXT("副長"), TEXT("先ほどの提案は取り下げます"));
	}
	if (CrewQuiet() || bEmergencyBlow)
	{
		return;
	}

	// look for events twice a second: an escort, deep water, a target in reach, an incoming torpedo
	if ((TacticalScanT -= Dt) <= 0.f)
	{
		TacticalScanT = 0.5f;
		const FVector Me = GetActorLocation();
		float TorpM = 1e9f, TorpBrg = 0.f;
		for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
		{
			if (It->IsEnemy())
			{
				const FVector D = It->GetActorLocation() - Me;
				const float M = float(D.Size()) / 100.f;
				if (M < TorpM)
				{
					TorpM = M;
					TorpBrg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
				}
			}
		}
		if (TorpM < 4000.f && !bCaptainMode && !bTorpProposed)
		{
			// no time to ask the model: the XO's ready-made answer
			bTorpProposed = true;
			FCmd P[4];
			const int32 N = TorpProposal(TorpBrg, CrewState().ReachM, P);
			ClearProposal(nullptr);
			ProposalCooldown = 0.f;
			SetProposal(FString::Printf(TEXT("艦長、敵魚雷接近（%.0f m）！デコイを出し、針路 %03.0f へ全速、深さ %.0f に潜りますか？"), TorpM, P[1].Value, P[3].Value),
				TArray<FCmd>(P, N));
		}
		else if (TorpM >= 6000.f)
		{
			bTorpProposed = false;
		}
		// the harbour's practice targets are always in reach: only ships met at sea count as an event
		const UVoyageSubsystem* Voy = UVoyageSubsystem::Get(this);
		const bool bAtSeaNow = Voy && Voy->State == EVoyageState::AtSea;
		const float Reach = CrewState().ReachM;
		if (!bTacticalScanInit)
		{
			// where we start is no event: only crossing from shallow into deep water is
			bTacticalScanInit = true;
			bWasShallow = Reach < 150.f;
		}
		if (Reach < 40.f)
		{
			bWasShallow = true;
		}
		else if (bWasShallow && Reach >= 150.f)
		{
			bWasShallow = false;
			RaiseTacticalEvent(FString::Printf(TEXT("深い水域に出た（可潜 %.0f m）"), FMath::Min(Reach, 3000.f)));
		}
		for (const FCrewContact& E : CrewContacts)
		{
			const AActor* A = E.Actor.Get();
			if (!E.bSeen || !A)
			{
				continue;
			}
			const float Km = FVector::Dist2D(A->GetActorLocation(), Me) / 100000.f;
			const ASubEscortActor* Esc = Cast<ASubEscortActor>(A);
			if (Esc && !Esc->IsSinking() && (Esc->IsAlert() || Km < 9.f) && !EscortEventSaid.Contains(E.No))
			{
				EscortEventSaid.Add(E.No);
				RaiseTacticalEvent(FString::Printf(TEXT("護衛艦 S%d を探知（方位 %03.0f、%.1f km%s）"), E.No, BearingDeg(Me, A->GetActorLocation()), Km,
					Esc->IsAlert() || E.bApproaching ? TEXT("、接近中") : TEXT("")));
			}
			else if (!Esc && Km < 6.f && bAtSeaNow && !InRangeEventSaid.Contains(E.No))
			{
				InRangeEventSaid.Add(E.No);
				RaiseTacticalEvent(FString::Printf(TEXT("%s が魚雷の届く距離（%.1f km）"), *ContactLabel(A), Km));
			}
		}
	}

	UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	if (!AI || !AI->IsReady() || AI->IsBusy() || bTacticalBusy)
	{
		return;   // a player's order always goes first; events wait
	}
	const bool bCaptainAsk = bCaptainMode && CaptainPauseT <= 0.f && !bCaptainTorpEvading && TacticalFailT <= 0.f;
	if (bCaptainMode && !bCaptainAsk)
	{
		return;
	}
	if (!TacticalShouldAsk(bCaptainMode, !MissionIntent.IsEmpty(), !TacticalEvent.IsEmpty(), TacticalSinceS, HasProposal(), ProposalCooldown))
	{
		if (!bCaptainMode && !TacticalEvent.IsEmpty() && !HasProposal() && ProposalCooldown <= 0.f)
		{
			TacticalEvent.Reset();
		}
		return;
	}
	const FString Event = TacticalEvent.IsEmpty() ? FString(TEXT("定時の見回り")) : TacticalEvent;
	TacticalEvent.Reset();
	TacticalSinceS = 0.f;
	AskTactical(Event);
}

void ASubmarinePawn::AskTactical(const FString& Event)
{
	UCrewAISubsystem* AI = UCrewAISubsystem::Get(this);
	if (!AI)
	{
		return;
	}
	const bool bCaptainRole = bCaptainMode;
	// the same text the scenario harness builds (eval_crew_scenarios.ps1)
	FString User = FString::Printf(TEXT("役目：%s\n艦長の方針：「%s」\nこれまでの判断：\n"), bCaptainRole ? TEXT("艦長（AI）") : TEXT("副長（提案）"),
		MissionIntent.IsEmpty() ? TEXT("なし") : *MissionIntent);
	if (TacticalHistory.Num() == 0)
	{
		User += TEXT("（なし）\n");
	}
	for (int32 I = FMath::Max(0, TacticalHistory.Num() - 3); I < TacticalHistory.Num(); ++I)
	{
		User += TacticalHistory[I] + TEXT("\n");
	}
	User += TEXT("出来事：") + Event + TEXT("\n艦の状態：") + CrewStateJson(true);
	bTacticalBusy = true;
	UE_LOG(LogTemp, Log, TEXT("Crew: tactical ask (%s) 「%s」"), bCaptainRole ? TEXT("captain") : TEXT("xo"), *Event);
	TWeakObjectPtr<ASubmarinePawn> Self(this);
	AI->Chat(TacticalSystemPrompt, User, TacticalSchema, [Self, Event, bCaptainRole](bool bOk, const FString& Content, double Ms)
	{
		ASubmarinePawn* Sub = Self.Get();
		if (!Sub)
		{
			return;
		}
		Sub->bTacticalBusy = false;
		if (!bOk)
		{
			// a timeout or an error: the rule captain runs for a while
			Sub->TacticalFailT = CrewMath::TacticalFailPauseS;
			Sub->CaptainThinkT = 0.f;
			UE_LOG(LogTemp, Warning, TEXT("Crew: tactical AI failed (%s); rule captain for %.0f s"), *Content, CrewMath::TacticalFailPauseS);
			return;
		}
		UE_LOG(LogTemp, Log, TEXT("Crew: tactical reply in %.0f ms"), Ms);
		Sub->OnTacticalReply(Event, Content, bCaptainRole);
	});
}

void ASubmarinePawn::OnTacticalReply(const FString& Event, const FString& Content, bool bCaptainRole)
{
	using namespace CrewMath;
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Content), Root) || !Root.IsValid())
	{
		TacticalFailT = TacticalFailPauseS;
		CaptainThinkT = 0.f;
		return;
	}
	FString Said;
	Root->TryGetStringField(TEXT("say"), Said);
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	Root->TryGetArrayField(TEXT("commands"), List);
	const FString Summary = SummarizeOrders(List);
	TacticalHistory.Add(FString::Printf(TEXT("- 「%s」→ %s（%s）"), *Event, *Said, *Summary));
	if (TacticalHistory.Num() > 6)
	{
		TacticalHistory.RemoveAt(0);
	}
	UE_LOG(LogTemp, Log, TEXT("Crew: tactical 「%s」 -> 「%s」 (%s)"), *Event, *Said, *Summary);
	TArray<FCmd> Run, Propose;
	if (List)
	{
		for (const TSharedPtr<FJsonValue>& V : *List)
		{
			FCmd C;
			if (!V.IsValid() || V->Type != EJson::Object || !CrewCmdFromJson(V->AsObject(), C, this))
			{
				continue;
			}
			const ETierUse Use = CaptainTierUse(C);
			if (Use == ETierUse::Drop)
			{
				continue;
			}
			if (C.Type == ECmd::Depth)
			{
				const float Want = C.Value;
				C.Value = TacticalDepthGuard(C.Value, DepthOrderM, HullIntegrity < 50.f);
				if (!FMath::IsNearlyEqual(Want, C.Value))
				{
					// the reflex layer's limit wins; say what will really be ordered
					Said += FString::Printf(TEXT("（深さは %.0f m まで）"), C.Value);
				}
			}
			// the player's mode changed while the model was thinking: an XO answer is only ever a proposal
			if (!bCaptainRole || !bCaptainMode || Use == ETierUse::Propose)
			{
				Propose.Add(C);
			}
			else
			{
				Run.Add(C);
			}
		}
	}
	if (bCaptainRole && bCaptainMode)
	{
		if (Run.Num() == 0 && Propose.Num() == 0)
		{
			return;   // keep on as we are
		}
		if (!Said.IsEmpty() && Run.Num() > 0)
		{
			CrewSay(TEXT("艦長（AI）"), Said);
		}
		TGuardValue<bool> Guard(bAICaptainIssuing, true);
		for (const FCmd& C : Run)
		{
			ExecuteCrewCommand(C);
		}
		if (Propose.Num() > 0)
		{
			// a weapon: the AI captain asks the player first (the target is set now; the shot waits for leave)
			TArray<FCmd> Shot;
			for (const FCmd& C : Propose)
			{
				if (C.Type == ECmd::Target)
				{
					ExecuteCrewCommand(C);
				}
				else
				{
					Shot.Add(C);
				}
			}
			if (Shot.Num() > 0 && !HasProposal())
			{
				SetProposal(Selected.IsValid() ? FString::Printf(TEXT("艦長、%s を撃ちますか？"), *ContactLabel(Selected.Get())) : FString(TEXT("艦長、撃ちますか？")), Shot);
			}
		}
		return;
	}
	if (Propose.Num() == 0 || HasProposal())
	{
		return;   // nothing worth asking the captain
	}
	SetProposal(Said.IsEmpty() ? FString(TEXT("艦長、提案があります")) : Said, Propose);
}
