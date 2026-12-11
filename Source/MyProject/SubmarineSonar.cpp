// Phase 20k: what the submarine's passive sonar hears - each ship's noise against the sea's and our own, contacts held
// only while they stand above it, identified by their sound over time (unknown -> merchant / warship -> the type), and
// the sonar operator's headphones (L) that play the chosen contact, the sea and our own boat.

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
