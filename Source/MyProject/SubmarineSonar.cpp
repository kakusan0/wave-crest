// Phase 20k: what the submarine's passive sonar hears - each ship's noise against the sea's and our own, contacts held
// only while they stand above it, identified by their sound over time (unknown -> merchant / warship -> the type), and
// the sonar operator's headphones (L) that play the chosen contact, the sea and our own boat.
// 20l: target motion analysis - bearings every 5 s solved for range, course and speed once our own leg change
// makes the range observable.

#include "SubmarinePawn.h"
#include "SubmarineMath.h"
#include "SubWeapons.h"
#include "SubEscort.h"
#include "AIShipActor.h"
#include "SeaStateDirector.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "InputActionValue.h"

using SubmarineMath::ESonarClass;

namespace
{
	const TCHAR* SoundFor(ESonarClass C)
	{
		switch (C)
		{
		case ESonarClass::Tanker: return TEXT("SW_Sonar_Tanker");
		case ESonarClass::Container: return TEXT("SW_Sonar_Container");
		case ESonarClass::Passenger: return TEXT("SW_Sonar_Passenger");
		case ESonarClass::Warship: return TEXT("SW_Sonar_Warship");
		default: return TEXT("SW_Sonar_SmallCraft");
		}
	}

	const TCHAR* KindWord(ESonarClass C)
	{
		switch (C)
		{
		case ESonarClass::Warship: return TEXT("軍艦");
		case ESonarClass::SmallCraft: return TEXT("小型船");
		default: return TEXT("商船");
		}
	}

	/** what the operator makes of the sound once it is clear (blade rate, shafts, machinery lines) */
	const TCHAR* SignatureWords(ESonarClass C)
	{
		switch (C)
		{
		case ESonarClass::Tanker: return TEXT("1 軸 5 翼、毎分 90 回転、低速ディーゼル");
		case ESonarClass::Container: return TEXT("1 軸 6 翼、毎分 110 回転、強いキャビテーション");
		case ESonarClass::Passenger: return TEXT("2 軸、ディーゼル電気推進の 60 ヘルツ");
		case ESonarClass::Warship: return TEXT("2 軸 5 翼、ガスタービンの高い音");
		default: return TEXT("高速ディーゼル、小さな推進器");
		}
	}

	/** the speed a merchant usually keeps (the traffic does not hand out its speed) */
	float TypicalKn(ESonarClass C)
	{
		switch (C)
		{
		case ESonarClass::Tanker: return 14.f;
		case ESonarClass::Container: return 20.f;
		case ESonarClass::Passenger: return 18.f;
		default: return 10.f;
		}
	}

	UAudioComponent* Loop2D(UObject* Ctx, const TCHAR* Name, float Volume)
	{
		USoundBase* S = SubWeapons::FindSound(Name);
		if (!S)
		{
			return nullptr;
		}
		UAudioComponent* C = UGameplayStatics::SpawnSound2D(Ctx, S, FMath::Max(Volume, 0.01f), 1.f, 0.f, nullptr, false, false);
		return C;
	}

	void StopAudio(TObjectPtr<UAudioComponent>& C)
	{
		if (C)
		{
			C->Stop();
			C->DestroyComponent();
			C = nullptr;
		}
	}
}

ESonarClass ASubmarinePawn::SonarClassOf(const AActor* A, float& OutKn)
{
	if (const ASubEscortActor* E = Cast<ASubEscortActor>(A))
	{
		OutKn = E->SpeedKnNow();
		return ESonarClass::Warship;
	}
	if (const AAIShipActor* S = Cast<AAIShipActor>(A))
	{
		ESonarClass C = ESonarClass::Passenger;
		switch (S->GetShipClass())
		{
		case VoyageTrafficMath::EShipClass::Container: C = ESonarClass::Container; break;
		case VoyageTrafficMath::EShipClass::Tanker: C = ESonarClass::Tanker; break;
		default: break;
		}
		OutKn = TypicalKn(C);
		return C;
	}
	OutKn = 6.f;   // the practice targets idle on station
	return ESonarClass::SmallCraft;
}

float ASubmarinePawn::SonarExcessDb(const AActor* A) const
{
	if (!A)
	{
		return -100.f;
	}
	float Kn = 0.f;
	const ESonarClass C = SonarClassOf(A, Kn);
	const float RangeM = float(FVector::Dist2D(A->GetActorLocation(), GetActorLocation())) / 100.f;
	return SubmarineMath::OwnSonarExcessDb(SubmarineMath::ShipSourceDb(C, Kn), RangeM, FMath::Abs(SpeedKn()), DepthM,
		bPatrolSea ? LayerDepthM : 10000.f, ASeaStateDirector::CurrentSeaState(this), ASeaStateDirector::CurrentRain(this));
}

FString ASubmarinePawn::ContactClassText(const AActor* A) const
{
	const FCrewContact* E = nullptr;
	if (A)
	{
		const int32 No = ContactNo(A);
		E = CrewContacts.FindByPredicate([No](const FCrewContact& C) { return C.No == No; });
	}
	const int32 Stage = E ? E->Stage : 0;
	if (Stage >= 2)
	{
		return SubWeapons::TargetName(A);
	}
	if (Stage == 1)
	{
		float Kn = 0.f;
		return KindWord(SonarClassOf(A, Kn));
	}
	return TEXT("不明");
}

void ASubmarinePawn::UpdateClassification(float IntervalS)
{
	const bool bQuiet = CrewQuiet();
	for (FCrewContact& E : CrewContacts)
	{
		const AActor* A = E.Actor.Get();
		if (!E.bSeen || !A)
		{
			continue;
		}
		const float* Ex = SonarExcess.Find(A);
		E.ExcessDb = Ex ? *Ex : E.ExcessDb;
		const bool bEars = bListening && A == Selected.Get();
		const int32 Was = E.Stage;
		const ASubEscortActor* Esc = Cast<ASubEscortActor>(A);
		float Kn = 0.f;
		const ESonarClass C = SonarClassOf(A, Kn);
		if (Esc && Esc->IsAlert())
		{
			// its own active sonar gives it away at once
			E.Stage = 2;
			if (Was < 2 && !bQuiet)
			{
				CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("S%d からアクティブソナーの発信音。軍艦、%s"), E.No, *SubWeapons::TargetName(A)));
			}
			continue;
		}
		E.ClassS += SubmarineMath::ClassifyRate(E.ExcessDb, bEars) * IntervalS;
		E.Stage = SubmarineMath::ClassifyStage(E.ClassS, E.ExcessDb, E.Stage);
		if (E.Stage != Was)
		{
			UE_LOG(LogTemp, Log, TEXT("SubSonar: S%d stage %d (%s) after %.0f s, %+.1f dB%s"), E.No, E.Stage,
				*ContactClassText(A), E.ClassS, E.ExcessDb, bEars ? TEXT(", listening") : TEXT(""));
			if (!bQuiet)
			{
				CrewSay(TEXT("ソナー員"), E.Stage == 1
					? FString::Printf(TEXT("S%d、推進器の音を確認。%sらしい"), E.No, KindWord(C))
					: FString::Printf(TEXT("S%d 識別、%s。%s"), E.No, SignatureWords(C), *SubWeapons::TargetName(A)));
			}
		}
	}
}

void ASubmarinePawn::OnListen(const FInputActionValue&)
{
	bListening = !bListening;
	if (!bListening)
	{
		StopListening();
		Msg = TEXT("聴音おわり");
	}
	else
	{
		Msg = Selected.IsValid()
			? FString::Printf(TEXT("聴音：%s（識別が速くなる。L で外す）"), *ContactLabel(Selected.Get()))
			: FString(TEXT("聴音：海の音（Tab で目標を選ぶと、その音を聞く。L で外す）"));
	}
	MsgTimer = 4.f;
	UE_LOG(LogTemp, Log, TEXT("SubSonar: listening %s"), bListening ? TEXT("on") : TEXT("off"));
}

void ASubmarinePawn::StopListening()
{
	StopAudio(ListenTarget);
	StopAudio(ListenSea);
	StopAudio(ListenFlow);
	StopAudio(ListenPlant);
	StopAudio(ListenWhale);
	ListenSoundName = NAME_None;
	ListenSeaName = NAME_None;
}

void ASubmarinePawn::UpdateListening(float Dt)
{
	if (!bListening || TimeWarp > 1.f)
	{
		if (ListenFlow || ListenTarget || ListenSea || ListenPlant || ListenWhale)
		{
			StopListening();
		}
		return;
	}
	const float Kn = FMath::Abs(SpeedKn());
	// our own boat: the flow over the hull grows with speed, the plant hums under it
	if (!ListenFlow)
	{
		ListenFlow = Loop2D(this, TEXT("SW_Sonar_OwnFlow"), 0.1f);
	}
	if (!ListenPlant)
	{
		ListenPlant = Loop2D(this, TEXT("SW_Sonar_OwnPlant"), 0.12f);
	}
	if (ListenFlow)
	{
		ListenFlow->SetVolumeMultiplier(0.08f + 0.6f * FMath::Clamp(Kn / 20.f, 0.f, 1.f));
	}
	// the chosen contact: louder as its signal stands out, a faster beat when it goes faster
	const AActor* T = Selected.Get();
	float TKn = 0.f;
	const FName Want = T ? FName(SoundFor(SonarClassOf(T, TKn))) : NAME_None;
	if (Want != ListenSoundName)
	{
		StopAudio(ListenTarget);
		ListenSoundName = Want;
		if (T)
		{
			ListenTarget = Loop2D(this, *Want.ToString(), 0.3f);
			UE_LOG(LogTemp, Log, TEXT("SubSonar: headphones on S%d (%s)"), ContactNo(T), *Want.ToString());
		}
	}
	if (ListenTarget && T)
	{
		const float* Ex = SonarExcess.Find(T);
		const float Db = Ex ? *Ex : -10.f;
		ListenTarget->SetVolumeMultiplier(FMath::Clamp((Db + 4.f) / 20.f, 0.03f, 1.f));
		const float Ref = SonarClassOf(T, TKn) == ESonarClass::Warship ? 11.f : 14.f;
		ListenTarget->SetPitchMultiplier(FMath::Clamp(TKn / Ref, 0.8f, 1.25f));
	}
	// the sea: rain on the surface, snapping shrimp in shallow water, now and then a whale out in the deep
	const float Rain = ASeaStateDirector::CurrentRain(this);
	const FName Sea = Rain > 0.2f ? FName(TEXT("SW_Sonar_Rain")) : (SeabedDepthM < 80.f ? FName(TEXT("SW_Sonar_Shrimp")) : NAME_None);
	if (Sea != ListenSeaName)
	{
		StopAudio(ListenSea);
		ListenSeaName = Sea;
		if (!Sea.IsNone())
		{
			ListenSea = Loop2D(this, *Sea.ToString(), 0.3f);
		}
	}
	if (ListenSea)
	{
		ListenSea->SetVolumeMultiplier(Sea == FName(TEXT("SW_Sonar_Rain")) ? 0.15f + 0.4f * Rain : 0.3f);
	}
	if (ListenWhale)
	{
		if ((WhaleLeftS -= Dt) <= 0.f)
		{
			StopAudio(ListenWhale);
		}
	}
	else if (SeabedDepthM > 200.f && (WhaleT -= Dt) <= 0.f)
	{
		WhaleT = FMath::FRandRange(90.f, 200.f);
		WhaleLeftS = 12.f;
		ListenWhale = Loop2D(this, TEXT("SW_Sonar_Whale"), 0.35f);
		UE_LOG(LogTemp, Log, TEXT("SubSonar: a whale"));
		if (!CrewQuiet() && FMath::FRand() < 0.5f)
		{
			CrewSay(TEXT("ソナー員"), TEXT("生物音、クジラです。目標ではありません"));
		}
	}
}

// ---------------------------------------------------------------------------------------- 20l: target motion analysis
namespace
{
	/** a standard normal draw (Box-Muller) */
	float Gauss()
	{
		const float U1 = FMath::Max(FMath::FRand(), 1e-6f);
		const float U2 = FMath::FRand();
		return FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
	}

	/** course in the game's bearing convention (atan2(y, x), 0..360) */
	float CourseOf(float Vx, float Vy)
	{
		return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Vy, Vx)) + 360.f, 360.f);
	}
}

void ASubmarinePawn::UpdateTma(float IntervalS)
{
	// our own track in metres: the voyage's 2 km re-centring jumps the actor, so a jump is replaced by dead reckoning
	const FVector Loc = GetActorLocation();
	if (bHaveTrack)
	{
		FVector2D D = FVector2D(Loc - LastTrackLoc) / 100.f;
		const float MaxM = FMath::Max(FMath::Abs(SpeedMs) * IntervalS * 3.f, 50.f);
		if (D.Size() > MaxM)
		{
			const float H = FMath::DegreesToRadians(HeadingDeg);
			D = FVector2D(FMath::Cos(H), FMath::Sin(H)) * SpeedMs * IntervalS;
		}
		TrackPos += D;
	}
	LastTrackLoc = Loc;
	bHaveTrack = true;
	TmaClock += IntervalS;

	const bool bQuiet = CrewQuiet();
	for (FCrewContact& E : CrewContacts)
	{
		const AActor* A = E.Actor.Get();
		if (!E.bSeen || !A)
		{
			continue;
		}
		E.HeldS += IntervalS;
		if (TmaClock < E.TmaNextT)
		{
			continue;
		}
		E.TmaNextT = TmaClock + 5.f;
		const FVector D = A->GetActorLocation() - Loc;
		const FVector2D Rel = FVector2D(D) / 100.f;
		if (E.Tma.Num() > 0 && (Rel - E.LastRel).Size() > 1500.f)
		{
			// the contact jumped (a different ship took its place): start the plot again
			E.Tma.Reset();
			E.TmaQ = 0;
			E.LowCount = 0;
			E.PrevRawRangeM = 0.f;
		}
		E.LastRel = Rel;
		const bool bEars = bListening && A == Selected.Get();
		const float SigDeg = SubmarineMath::BearingSigmaDeg(E.ExcessDb) * (bEars ? 0.7f : 1.f);
		SubmarineMath::FTmaObs O;
		O.T = TmaClock;
		O.Ox = float(TrackPos.X);
		O.Oy = float(TrackPos.Y);
		O.BrgRad = FMath::Atan2(float(D.Y), float(D.X)) + FMath::DegreesToRadians(SigDeg) * Gauss();
		O.SigmaRad = FMath::DegreesToRadians(SigDeg);
		E.Tma.Add(O);
		if (E.Tma.Num() > 120)   // the last 10 minutes
		{
			E.Tma.RemoveAt(0, E.Tma.Num() - 120);
		}
		if (E.Tma.Num() < 12 || E.Tma.Last().T - E.Tma[0].T < 60.f)
		{
			continue;
		}
		const SubmarineMath::FTmaSolution Raw = SubmarineMath::SolveTma(E.Tma.GetData(), E.Tma.Num(), TmaClock, float(TrackPos.X), float(TrackPos.Y));
		int32 RawQ = SubmarineMath::TmaQuality(Raw);
		// a solution that still jumps about (more than 25 % since the last bearing) is only "rough"
		if (RawQ > 1 && E.PrevRawRangeM > 0.f && FMath::Abs(Raw.RangeM - E.PrevRawRangeM) > 0.25f * Raw.RangeM)
		{
			RawQ = 1;
		}
		E.PrevRawRangeM = Raw.bOk ? Raw.RangeM : 0.f;
		const int32 WasQ = E.TmaQ;
		if (RawQ >= E.TmaQ && RawQ >= 1)
		{
			E.TmaQ = RawQ;
			E.TmaSol = Raw;
			E.TmaSolT = TmaClock;
			E.LowCount = 0;
		}
		else if (++E.LowCount >= 3)
		{
			// three worse fits in a row: take the worse one (or drop the range)
			E.TmaQ = RawQ;
			E.LowCount = 0;
			if (RawQ >= 1)
			{
				E.TmaSol = Raw;
				E.TmaSolT = TmaClock;
			}
		}
		if (E.TmaQ != WasQ)
		{
			const float TrueKm = float(D.Size2D()) / 100000.f;
			UE_LOG(LogTemp, Log, TEXT("SubTma: S%d quality %d, %.1f km +-%.0f%% (true %.1f km), course %.0f, %.1f kn, %d bearings"),
				E.No, E.TmaQ, E.TmaSol.RangeM / 1000.f, E.TmaSol.RelErr() * 100.f, TrueKm,
				CourseOf(E.TmaSol.Vx, E.TmaSol.Vy), FVector2D(E.TmaSol.Vx, E.TmaSol.Vy).Size() / SubmarineMath::KnToMs, E.Tma.Num());
		}
		if (E.TmaQ >= 1 && E.TmaQ > E.TmaQSaid && (E.TmaQ >= 2 || E.TmaQSaid == 0))
		{
			E.TmaQSaid = E.TmaQ;
			if (!bQuiet)
			{
				const float Kn = FVector2D(E.TmaSol.Vx, E.TmaSol.Vy).Size() / SubmarineMath::KnToMs;
				CrewSay(TEXT("副長"), E.TmaQ >= 2
					? FString::Printf(TEXT("S%d の TMA 解、距離 約 %.1f km（誤差 %.0f%%）、針路 %03.0f、速力 %.0f ノット"), E.No,
						E.TmaSol.RangeM / 1000.f, E.TmaSol.RelErr() * 100.f, CourseOf(E.TmaSol.Vx, E.TmaSol.Vy), Kn)
					: FString::Printf(TEXT("S%d の TMA、距離 約 %.0f km。まだ粗い（誤差 %.0f%%）"), E.No, E.TmaSol.RangeM / 1000.f, E.TmaSol.RelErr() * 100.f));
			}
		}
		// one straight leg cannot give the range: the XO asks for a leg change on the chosen contact
		if (!E.bLegHintSaid && E.TmaQ == 0 && E.HeldS > 150.f && A == Selected.Get() && !bQuiet && CrewTask != CrewMath::ETask::Follow && TmaLegFor.Get() != A)
		{
			E.bLegHintSaid = true;
			CrewSay(TEXT("副長"), FString::Printf(TEXT("艦長、S%d の距離を出すには変針が要ります（40° 以上変えて、数分走る）"), E.No));
		}
	}
}

bool ASubmarinePawn::TmaRangeM(const AActor* A, float& OutM, float* OutErr) const
{
	if (!A)
	{
		return false;
	}
	const int32 No = ContactNo(A);
	const FCrewContact* E = CrewContacts.FindByPredicate([No](const FCrewContact& C) { return C.No == No; });
	if (!E || E->TmaQ < 1)
	{
		return false;
	}
	// the solution moved on along its track since it was solved
	const float Dt = TmaClock - E->TmaSolT;
	const FVector2D P(E->TmaSol.X + E->TmaSol.Vx * Dt, E->TmaSol.Y + E->TmaSol.Vy * Dt);
	OutM = float((P - TrackPos).Size());
	if (OutErr)
	{
		*OutErr = E->TmaSol.RelErr();
	}
	return true;
}

FString ASubmarinePawn::PassiveRangeText(const AActor* A) const
{
	float M = 0.f, Err = 0.f;
	if (TmaRangeM(A, M, &Err))
	{
		return M < 1000.f ? FString::Printf(TEXT("約 %.0f m（TMA ±%.0f%%）"), FMath::RoundToFloat(M / 100.f) * 100.f, Err * 100.f)
			: FString::Printf(TEXT("約 %.1f km（TMA ±%.0f%%）"), M / 1000.f, Err * 100.f);
	}
	const int32 No = ContactNo(A);
	const FCrewContact* E = CrewContacts.FindByPredicate([No](const FCrewContact& C) { return C.No == No; });
	return E && E->Tma.Num() >= 12 ? FString(TEXT("距離 ―（変針で TMA）")) : FString(TEXT("距離 ―（TMA 中）"));
}

bool ASubmarinePawn::TmaPlot(const AActor* A, FVector2D& OutRel, FVector2D& OutVel, int32& OutQ) const
{
	if (!A)
	{
		return false;
	}
	const int32 No = ContactNo(A);
	const FCrewContact* E = CrewContacts.FindByPredicate([No](const FCrewContact& C) { return C.No == No; });
	if (!E || E->TmaQ < 1)
	{
		return false;
	}
	const float Dt = TmaClock - E->TmaSolT;
	OutRel = FVector2D(E->TmaSol.X + E->TmaSol.Vx * Dt, E->TmaSol.Y + E->TmaSol.Vy * Dt) - TrackPos;
	OutVel = FVector2D(E->TmaSol.Vx, E->TmaSol.Vy);
	OutQ = E->TmaQ;
	return true;
}

bool ASubmarinePawn::TmaLegHeadingFor(AActor* A, float BaseDeg, float OffsetDeg, float Dt, float& OutDeg)
{
	const int32 No = A ? ContactNo(A) : 0;
	const FCrewContact* E = No ? CrewContacts.FindByPredicate([No](const FCrewContact& C) { return C.No == No; }) : nullptr;
	if (!E || !E->bSeen || PingTimer > 0.f)
	{
		if (A && TmaLegFor.Get() == A)
		{
			TmaLegFor = nullptr;   // lost it: no legs for a contact we cannot hear
		}
		return false;   // no contact, or the active sonar gives the range anyway
	}
	if (CrewMath::TmaGoodEnough(E->TmaQ))
	{
		if (TmaLegFor.Get() == A)
		{
			TmaLegFor = nullptr;
			float M = 0.f;
			TmaRangeM(A, M);
			CrewSay(bCaptainMode ? TEXT("艦長（AI）") : TEXT("副長"), FString::Printf(TEXT("S%d の TMA 解よし（約 %.1f km）。変針おわり"), E->No, M / 1000.f));
			UE_LOG(LogTemp, Log, TEXT("SubTma: captain legs done for S%d after %d legs"), E->No, TmaLegNo + 1);
		}
		return false;
	}
	if (E->HeldS < 30.f)
	{
		return false;   // the first bearings first
	}
	if (TmaLegFor.Get() != A)
	{
		TmaLegFor = A;
		TmaLegNo = 0;
		TmaLegLeftS = CrewMath::TmaLegS;
		TmaLegBaseDeg = BaseDeg;
		OutDeg = CrewMath::TmaLegHeading(TmaLegBaseDeg, TmaLegNo, OffsetDeg);
		CrewSay(bCaptainMode ? TEXT("艦長（AI）") : TEXT("副長"), FString::Printf(TEXT("S%d の距離を出す。TMA のため変針、針路 %03.0f、3 分"), E->No, OutDeg));
		UE_LOG(LogTemp, Log, TEXT("SubTma: captain leg 1 for S%d, heading %.0f"), E->No, OutDeg);
		return true;
	}
	if ((TmaLegLeftS -= Dt) <= 0.f)
	{
		++TmaLegNo;
		TmaLegLeftS = CrewMath::TmaLegS;
		TmaLegBaseDeg = BaseDeg;   // the next leg is laid off the bearing (or the route) as it is now
		OutDeg = CrewMath::TmaLegHeading(TmaLegBaseDeg, TmaLegNo, OffsetDeg);
		CrewSay(TEXT("操舵員"), FString::Printf(TEXT("TMA、次のレグ。針路 %03.0f"), OutDeg));
		UE_LOG(LogTemp, Log, TEXT("SubTma: captain leg %d for S%d, heading %.0f"), TmaLegNo + 1, E->No, OutDeg);
		return true;
	}
	OutDeg = CrewMath::TmaLegHeading(TmaLegBaseDeg, TmaLegNo, OffsetDeg);
	return true;
}
