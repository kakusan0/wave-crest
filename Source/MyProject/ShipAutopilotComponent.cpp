#include "ShipAutopilotComponent.h"

#include "RoutePlanner.h"
#include "ShipVoyageComponent.h"
#include "VoyageSubsystem.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr float KnToCms = 51.444f;
	const float StepFrac[] = { -1.f, -0.5f, 0.f, 0.25f, 0.55f, 1.f };

	float Wrap180(float A)
	{
		return FMath::Fmod(A + 540.f, 360.f) - 180.f;
	}

	float BearingOf(FVector2D D)
	{
		return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
	}

	FVector2D DirOf(float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		return FVector2D(FMath::Cos(R), FMath::Sin(R));
	}
}

UShipAutopilotComponent::UShipAutopilotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

// ------------------------------------------------------------------ reflection helpers
float UShipAutopilotComponent::Num(FName Prop, float Default) const
{
	const AActor* O = GetOwner();
	const FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr;
	if (const FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		const void* Ptr = N->ContainerPtrToValuePtr<void>(O);
		return N->IsFloatingPoint() ? float(N->GetFloatingPointPropertyValue(Ptr)) : float(N->GetSignedIntPropertyValue(Ptr));
	}
	if (const FBoolProperty* B = CastField<FBoolProperty>(P))
	{
		return B->GetPropertyValue_InContainer(O) ? 1.f : 0.f;
	}
	return Default;
}

void UShipAutopilotComponent::SetNum(FName Prop, float Value)
{
	AActor* O = GetOwner();
	FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr;
	if (FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		void* Ptr = N->ContainerPtrToValuePtr<void>(O);
		if (N->IsFloatingPoint())
		{
			N->SetFloatingPointPropertyValue(Ptr, double(Value));
		}
		else
		{
			N->SetIntPropertyValue(Ptr, int64(FMath::RoundToInt(Value)));
		}
	}
}

FVector UShipAutopilotComponent::VecProp(FName Prop) const
{
	const AActor* O = GetOwner();
	if (const FStructProperty* S = CastField<FStructProperty>(O ? O->GetClass()->FindPropertyByName(Prop) : nullptr))
	{
		if (S->Struct == TBaseStructure<FVector>::Get())
		{
			return *S->ContainerPtrToValuePtr<FVector>(O);
		}
	}
	return FVector::ZeroVector;
}

UObject* UShipAutopilotComponent::ObjProp(FName Prop) const
{
	const AActor* O = GetOwner();
	if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(O ? O->GetClass()->FindPropertyByName(Prop) : nullptr))
	{
		return P->GetObjectPropertyValue_InContainer(O);
	}
	return nullptr;
}

ARoutePlanner* UShipAutopilotComponent::Route() const
{
	return Cast<ARoutePlanner>(ObjProp(TEXT("Rt")));
}

float UShipAutopilotComponent::HeadingDeg() const
{
	return FMath::Fmod(GetOwner()->GetActorRotation().Yaw + 360.f, 360.f);
}

// ------------------------------------------------------------------ outputs (same channels as the player)
void UShipAutopilotComponent::SetTelegraph(int32 Step)
{
	Step = FMath::Clamp(Step, 0, 5);
	SetNum(TEXT("OrderL"), Step);
	SetNum(TEXT("OrderR"), Step);
	WrittenOrder = Step;
}

void UShipAutopilotComponent::ReleaseRudder()
{
	if (bWroteRudder)
	{
		// hold mode keeps the last rudder order, so centre that order too (or the ship keeps turning)
		SetNum(Num(TEXT("RHold")) > 0.5f ? TEXT("OrderRudder") : TEXT("RudderInput"), 0.f);
	}
	if (WrittenThruster != 0.f)
	{
		SetNum(TEXT("ThrusterInput"), 0.f);
		WrittenThruster = 0.f;
	}
	bWroteRudder = false;
}

void UShipAutopilotComponent::SteerTo(float Course, float DeltaTime)
{
	LastCourse = Course;
	const float MaxRudder = Num(TEXT("MaxRudderAngle"), 35.f);
	const float MaxYaw = Num(TEXT("MaxYawRate"), 1.6f);
	const float Flow = FMath::Clamp(Num(TEXT("UFrac")), 0.15f, 1.f);
	const float Err = Wrap180(Course - HeadingDeg());
	const float MaxRate = MaxYaw * Flow * MaxTurnShare;
	const float WantRate = FMath::Clamp(Err * HeadingGain * FMath::Max(Flow, 0.4f) * 2.f, -MaxRate, MaxRate);
	const float FeedForward = WantRate / (MaxYaw * Flow) * MaxRudder;
	const float Feedback = (WantRate - Num(TEXT("YawRate"))) * RateGain;
	const float Rudder = FMath::Clamp(FeedForward + Feedback, -MaxRudder, MaxRudder);
	if (Num(TEXT("RHold")) > 0.5f)
	{
		SetNum(TEXT("OrderRudder"), Rudder);
	}
	else
	{
		SetNum(TEXT("RudderInput"), Rudder / MaxRudder);
	}
	WrittenRudder = Rudder;
	bWroteRudder = true;
}

void UShipAutopilotComponent::HoldSpeed(float Kn)
{
	TargetSpeedKn = Kn;
	const float MaxKn = Num(TEXT("MaxSpeedKnots"), 22.f);
	const float V = SpeedKn();
	int32 Cur = FMath::RoundToInt(Num(TEXT("OrderL"), 2.f));
	int32 Upper = 5, Lower = 0;
	for (int32 s = 0; s <= 5; ++s)
	{
		if (StepFrac[s] * MaxKn >= Kn - 0.05f) { Upper = s; break; }
	}
	for (int32 s = 5; s >= 0; --s)
	{
		if (StepFrac[s] * MaxKn <= Kn + 0.05f) { Lower = s; break; }
	}
	if (V > Kn + 3.f)
	{
		Cur = FMath::Min(Lower, 1);
	}
	else if (V > Kn + 1.2f)
	{
		Cur = FMath::Min(Lower, 2);
	}
	else if (V > Kn + SpeedBandKn)
	{
		Cur = Lower;
	}
	else if (V < Kn - SpeedBandKn)
	{
		Cur = Upper;
	}
	else if (Cur < Lower || Cur > Upper)
	{
		Cur = Upper;
	}
	if (Cur != FMath::RoundToInt(Num(TEXT("OrderL"), 2.f)))
	{
		SetTelegraph(Cur);
	}
	else
	{
		WrittenOrder = Cur;
	}
}

// ------------------------------------------------------------------ tick
void UShipAutopilotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	MsgTimer = FMath::Max(0.f, MsgTimer - DeltaTime);
	const int32 State = MissionState();
	static int32 LastState = -1;
	if (State == 1 && LastState == 0)
	{
		bAutoDockUsed = false;
		RewardMul = 1.1f;
	}
	LastState = State;
	if (State == 1)
	{
		// manual docking pays more; automatic docking is rated lower
		RewardMul = bAutoDockUsed ? 0.8f : 1.1f;
	}

	if (const AActor* O = GetOwner())
	{
		const UShipVoyageComponent* VC = O->FindComponentByClass<UShipVoyageComponent>();
		const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
		if (VC && VC->Stage == EVoyageStage::OpenSea && V && V->GetWarp() >= V->SkipThreshold)
		{
			ReleaseRudder();
			WarnText.Reset();
			UpdateHud();
			return;
		}
	}

	DetectOverride();
	WarnText.Reset();
	if (State != 1 && State != 2)
	{
		UpdateWarp();
		UpdateHud();
		return;
	}

	if (DockStage > 0)
	{
		Dock(DeltaTime);
	}
	else if (bRouteFollow)
	{
		FollowRoute(DeltaTime);
	}
	else if (bHeadingHold)
	{
		SteerTo(TargetHeading, DeltaTime);
	}
	if (bSpeedHold && !bRouteFollow && DockStage == 0)
	{
		HoldSpeed(TargetSpeedKn);
	}
	if (!bRouteFollow && DockStage == 0)
	{
		CheckShoals();
	}
	UpdateWarp();
	UpdateHud();
	if (bDebugDraw)
	{
		DrawDebug(bHeadingHold || bRouteFollow || DockStage > 0 ? LastCourse : HeadingDeg());
	}
}

void UShipAutopilotComponent::DetectOverride()
{
	const bool bAnySteer = bHeadingHold || bRouteFollow || DockStage > 0;
	if (bAnySteer && bWroteRudder)
	{
		const bool bHold = Num(TEXT("RHold")) > 0.5f;
		const float In = Num(TEXT("RudderInput"));
		const float MaxRudder = Num(TEXT("MaxRudderAngle"), 35.f);
		const bool bTouched = bHold ? FMath::Abs(In) > 0.01f : FMath::Abs(In - WrittenRudder / MaxRudder) > 0.02f;
		if (bTouched)
		{
			bHeadingHold = bRouteFollow = false;
			DockStage = 0;
			bWroteRudder = false;
			Msg = TEXT("舵を手動で操作したので、針路の自動操船を解除しました");
			MsgTimer = 5.f;
		}
	}
	if ((bSpeedHold || DockStage > 0) && WrittenOrder >= 0 && FMath::RoundToInt(Num(TEXT("OrderL"))) != WrittenOrder)
	{
		bSpeedHold = false;
		DockStage = 0;
		WrittenOrder = -1;
		Msg = TEXT("テレグラフを手動で操作したので、速度の自動操船を解除しました");
		MsgTimer = 5.f;
	}
	if (DockStage > 0 && FMath::Abs(Num(TEXT("ThrusterInput")) - WrittenThruster) > 0.01f)
	{
		DockStage = 0;
		WrittenThruster = 0.f;
		Msg = TEXT("スラスターを手動で操作したので、自動着岸を解除しました");
		MsgTimer = 5.f;
	}
}

void UShipAutopilotComponent::FollowRoute(float DeltaTime)
{
	ARoutePlanner* R = Route();
	if (!R || R->Waypoints.Num() < 2)
	{
		bRouteFollow = false;
		return;
	}
	const TArray<FRouteWaypoint>& W = R->Waypoints;
	const int32 N = W.Num();
	AutoLeg = FMath::Clamp(AutoLeg, 1, N - 1);
	const FVector2D P(GetOwner()->GetActorLocation());
	const FVector2D A = W[AutoLeg - 1].Pos, B = W[AutoLeg].Pos;
	const FVector2D AB = B - A;
	const float Len = FMath::Max(AB.Size(), 1.f);
	const float Along = FVector2D::DotProduct(P - A, AB) / Len;
	const float XteM = FVector2D::CrossProduct(AB, P - A) / Len / 100.f;
	const float Vms = FMath::Max(SpeedKn(), 2.f) * 0.5144f;

	// wheel-over: start the next leg early enough to turn on the planned radius
	if (AutoLeg < N - 1)
	{
		const float Turn = FMath::Abs(Wrap180(BearingOf(W[AutoLeg + 1].Pos - B) - BearingOf(AB)));
		const float Radius = FMath::Max(W[AutoLeg].TurnRadiusM, 300.f);
		const float WheelOver = Radius * FMath::Tan(FMath::DegreesToRadians(FMath::Min(Turn, 170.f) * 0.5f)) + Vms * 10.f;
		if (FVector2D::Distance(P, B) / 100.f < WheelOver || Along > Len)
		{
			++AutoLeg;
			XteIntegral = 0.f;
			return;
		}
	}
	if (FMath::Abs(XteM) > GiveUpXteM)
	{
		bRouteFollow = false;
		Msg = FString::Printf(TEXT("⚠ 航路から %.0f m 外れたため航路追従を解除しました。手動で戻すか、海図で J（引き直す）"), FMath::Abs(XteM));
		MsgTimer = 10.f;
		return;
	}
	XteIntegral = FMath::Clamp(XteIntegral + XteM * DeltaTime, -15.f / CrossTrackIGain, 15.f / CrossTrackIGain);
	const float Corr = FMath::Clamp(-FMath::RadiansToDegrees(FMath::Atan(XteM / LookAheadM)) - CrossTrackIGain * XteIntegral, -35.f, 35.f);
	SteerTo(BearingOf(AB) + Corr, DeltaTime);

	if (bSpeedHold)
	{
		float Kn = W[AutoLeg - 1].SpeedKn;
		if (bEtaMode && R->HasStarted())
		{
			float Remaining = FVector2D::Distance(P, B) / 100.f;
			for (int32 k = AutoLeg; k + 1 < N; ++k)
			{
				Remaining += FVector2D::Distance(W[k].Pos, W[k + 1].Pos) / 100.f;
			}
			const float TimeLeft = FMath::Max(R->TotalTimeS - R->GetElapsedS(), 30.f);
			Kn = FMath::Clamp(Remaining / TimeLeft / 0.5144f, 4.f, Num(TEXT("MaxSpeedKnots"), 22.f));
		}
		TargetSpeedKn = Kn;
		HoldSpeed(Kn);
	}

	const FVector Berth = VecProp(TEXT("BerthLocation"));
	if (bAutoDock && AssistLevel >= 3 && AutoLeg == N - 1 && FVector2D::Distance(P, FVector2D(Berth)) / 100.f < DockStartM)
	{
		DockStage = 1;
		bSpeedHold = true;
		bAutoDockUsed = true;
		Msg = TEXT("自動着岸を始めます");
		MsgTimer = 5.f;
	}
}

void UShipAutopilotComponent::Dock(float DeltaTime)
{
	const FVector2D Berth(VecProp(TEXT("BerthLocation")));
	const float BH = Num(TEXT("BerthHeading"));
	const FVector2D Dir = DirOf(BH);
	const FVector2D P(GetOwner()->GetActorLocation());
	const FVector2D Rel = P - Berth;
	const float AlongM = FVector2D::DotProduct(Rel, Dir) / 100.f;
	const float LatM = FVector2D::CrossProduct(Dir, Rel) / 100.f;
	const float V = SpeedKn();
	bAutoDockUsed = true;

	if (MissionState() == 2)
	{
		if (DockStage != 4)
		{
			// docked: centre the rudder once, or the last helm order keeps the ship turning at the berth
			ReleaseRudder();
		}
		DockStage = 4;
		SetTelegraph(2);
		if (WrittenThruster != 0.f)
		{
			SetNum(TEXT("ThrusterInput"), 0.f);
			WrittenThruster = 0.f;
		}
		return;
	}
	// keep a few metres off the berth line on the open-water side so the hull does not touch the quay
	const float LatErr = LatM + 6.f;
	if (DockStage == 1)
	{
		// join the berth line at an angle (line-of-sight guidance), then run along it
		// keep steerage (>= 4 kn) until the ship is on the berth line
		SteerTo(BH - FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(LatErr / 200.f)), -60.f, 60.f), DeltaTime);
		HoldSpeed(FMath::Clamp((-AlongM - 30.f) / 90.f, 4.f, 6.f));
		if (FMath::Abs(LatErr) < 40.f && AlongM > -ApproachPointM)
		{
			DockStage = 2;
		}
		else if (AlongM > -100.f)
		{
			// could not get onto the berth line in time: stop and hand back to the player
			DockStage = 0;
			bAutoDock = false;
			bSpeedHold = false;
			SetTelegraph(2);
			ReleaseRudder();
			Msg = FString::Printf(TEXT("⚠ 岸壁の線に乗れなかったため自動着岸を中止しました（横に %.0f m ずれています）。手動で寄せてください"), FMath::Abs(LatErr));
			MsgTimer = 15.f;
			return;
		}
	}
	else if (DockStage == 2)
	{
		SteerTo(BH - FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(LatErr / 150.f)), -30.f, 30.f), DeltaTime);
		HoldSpeed(FMath::Clamp((-AlongM - 30.f) / 90.f, 0.8f, 5.f));
		if (-AlongM < 70.f)
		{
			DockStage = 3;
		}
	}
	else if (DockStage == 3)
	{
		SteerTo(BH - FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(LatErr / 80.f)), -20.f, 20.f), DeltaTime);
		if (AlongM > 15.f)
		{
			// overshot the berth: back up slowly
			SetTelegraph(Num(TEXT("CurrentSpeed")) > -60.f ? 1 : 2);
		}
		else if (V > 1.6f)
		{
			SetTelegraph(V > 2.5f ? 1 : 2);
		}
		else
		{
			SetTelegraph(AlongM < -15.f ? 3 : 2);
		}
		// bow thruster nudges the bow onto the berth heading at low speed
		const float HeadErr = Wrap180(BH - HeadingDeg());
		const float Thr = V < Num(TEXT("ThrusterMaxSpeedKnots"), 4.f) ? FMath::Clamp(HeadErr * 0.25f, -1.f, 1.f) : 0.f;
		SetNum(TEXT("ThrusterInput"), Thr);
		WrittenThruster = Thr;
	}
	const UObject* Wx = ObjProp(TEXT("Wx"));
	float WindKn = 0.f;
	if (Wx)
	{
		const FProperty* PX = Wx->GetClass()->FindPropertyByName(TEXT("CWindX"));
		const FProperty* PY = Wx->GetClass()->FindPropertyByName(TEXT("CWindY"));
		const FNumericProperty* NX = CastField<FNumericProperty>(PX);
		const FNumericProperty* NY = CastField<FNumericProperty>(PY);
		if (NX && NY)
		{
			WindKn = FVector2D(NX->GetFloatingPointPropertyValue(NX->ContainerPtrToValuePtr<void>(Wx)),
				NY->GetFloatingPointPropertyValue(NY->ContainerPtrToValuePtr<void>(Wx))).Size();
		}
	}
	if (WindKn > 35.f)
	{
		WarnText = FString::Printf(TEXT("⚠ 風 %.0f kn：自動着岸の限界に近い状態です。流されたら手動（W/S・A/D・Q/E）で操作してください"), WindKn);
	}
}

void UShipAutopilotComponent::CheckShoals()
{
	ARoutePlanner* R = Route();
	const float V = SpeedKn();
	if (!R || V < 2.f)
	{
		return;
	}
	const float Need = R->Draft + R->UnderKeelClearance;
	auto FirstShallow = [&](float Course, float& OutDist, float& OutDepth)
	{
		const FVector2D P(GetOwner()->GetActorLocation());
		const FVector2D D = DirOf(Course);
		for (float t = 10.f; t <= LookAheadS; t += 10.f)
		{
			const float DistCm = V * KnToCms * t;
			const float Depth = R->DepthAt(P + D * DistCm);
			if (Depth < Need)
			{
				OutDist = DistCm / 100.f;
				OutDepth = Depth;
				return true;
			}
		}
		return false;
	};
	float Dist = 0.f, Depth = 0.f;
	const float H = HeadingDeg();
	if (!FirstShallow(H, Dist, Depth))
	{
		return;
	}
	float Suggest = H;
	bool bFound = false;
	for (float Off = 10.f; Off <= 90.f && !bFound; Off += 10.f)
	{
		for (float Sgn : { 1.f, -1.f })
		{
			float d2, z2;
			if (!FirstShallow(H + Sgn * Off, d2, z2))
			{
				Suggest = FMath::Fmod(H + Sgn * Off + 360.f, 360.f);
				bFound = true;
				break;
			}
		}
	}
	WarnText = Depth < 0.f
		? FString::Printf(TEXT("⚠ 前方 %.0f m に陸地"), Dist)
		: FString::Printf(TEXT("⚠ 前方 %.0f m に浅瀬（水深 %.0f m）"), Dist, Depth);
	WarnText += bFound ? FString::Printf(TEXT("　回避針路 %03.0f°"), Suggest) : TEXT("　減速してください");
	if (bAutoAvoid && bFound && AssistLevel >= 1)
	{
		bHeadingHold = true;
		TargetHeading = Suggest;
		WarnText += TEXT("（自動で回避中）");
	}
}

void UShipAutopilotComponent::UpdateWarp()
{
	// the submarine (or anything else) has the controls: its own fast-forward owns the time dilation
	if (const APawn* P = Cast<APawn>(GetOwner()))
	{
		if (!P->IsPlayerControlled())
		{
			return;
		}
	}
	ARoutePlanner* R = Route();
	const bool bAllowed = MissionState() == 1 && DockStage == 0 && WarnText.IsEmpty() && (bHeadingHold || bRouteFollow) && SpeedKn() > 4.f
		&& !(R && R->bOpen);
	// TimeWarp is the requested factor; it only applies while it is safe (warnings, docking, chart or low speed pause it)
	if (MissionState() != 1 && TimeWarp > 1.f)
	{
		TimeWarp = 1.f;
	}
	UGameplayStatics::SetGlobalTimeDilation(this, bAllowed ? TimeWarp : 1.f);
}

void UShipAutopilotComponent::UpdateHud()
{
	static const TCHAR* Levels[] = { TEXT("すべて手動"), TEXT("針路・速度だけ自動"), TEXT("航路まで自動"), TEXT("着岸まで自動") };
	static const TCHAR* Stages[] = { TEXT(""), TEXT("接近"), TEXT("減速・岸壁と平行にそろえる"), TEXT("横に寄せて停止"), TEXT("着岸完了") };
	TArray<FString> Parts;
	if (DockStage > 0)
	{
		Parts.Add(FString::Printf(TEXT("自動着岸：%s"), Stages[FMath::Clamp(DockStage, 0, 4)]));
	}
	else if (bRouteFollow)
	{
		ARoutePlanner* R = Route();
		float Dist = 0.f;
		if (R && R->Waypoints.IsValidIndex(AutoLeg))
		{
			Dist = FVector2D::Distance(FVector2D(GetOwner()->GetActorLocation()), R->Waypoints[AutoLeg].Pos) / 100000.f;
		}
		Parts.Add(FString::Printf(TEXT("航路追従 WP%d まで %.1f km・目標針路 %03.0f°"), AutoLeg, Dist, FMath::Fmod(LastCourse + 360.f, 360.f)));
	}
	else if (bHeadingHold)
	{
		Parts.Add(FString::Printf(TEXT("針路保持 %03.0f°"), TargetHeading));
	}
	if (bSpeedHold || DockStage > 0)
	{
		Parts.Add(FString::Printf(TEXT("速度保持 %.1f kn%s"), TargetSpeedKn, bEtaMode && bRouteFollow ? TEXT("（到着予定に合わせる）") : TEXT("")));
	}
	if (bAutoDock && DockStage == 0)
	{
		Parts.Add(TEXT("自動着岸 待機"));
	}
	if (TimeWarp > 1.f)
	{
		const bool bActive = UGameplayStatics::GetGlobalTimeDilation(this) > 1.01f;
		Parts.Add(FString::Printf(TEXT("早送り ×%.0f%s"), TimeWarp, bActive ? TEXT("") : TEXT("（一時停止中）")));
	}
	FString S = Parts.Num() ? TEXT("自動操船：") + FString::Join(Parts, TEXT("　｜　"))
		: FString::Printf(TEXT("自動操船：オフ（%s）　1 針路 2 速度 3 航路 4 着岸 0 解除 9 早送り P 段階"), Levels[FMath::Clamp(AssistLevel, 0, 3)]);
	if (!WarnText.IsEmpty())
	{
		S += TEXT("\n") + WarnText;
	}
	if (MsgTimer > 0.f && !Msg.IsEmpty())
	{
		S += TEXT("\n") + Msg;
	}
	StatusText = S;
	if (UObject* Hud = ObjProp(TEXT("HUD")))
	{
		if (UFunction* F = Hud->FindFunction(TEXT("UpdateAutoHUD")))
		{
			struct FParams
			{
				FString Info;
			} Params{ S };
			Hud->ProcessEvent(F, &Params);
		}
	}
}

void UShipAutopilotComponent::DrawDebug(float Course) const
{
	const UWorld* World = GetWorld();
	const FVector P = GetOwner()->GetActorLocation() + FVector(0, 0, 3000);
	const FVector2D D = DirOf(Course);
	DrawDebugLine(World, P, P + FVector(D * 150000.f, 0.f), FColor::Green, false, 0.f, 0, 60.f);
	// predicted track for 90 s at the current speed and turn rate
	const float V = Num(TEXT("CurrentSpeed"));
	const float Rate = Num(TEXT("YawRate"));
	float H = HeadingDeg();
	FVector Prev = P;
	for (int32 i = 1; i <= 18; ++i)
	{
		H += Rate * 5.f;
		const FVector Next = Prev + FVector(DirOf(H) * V * 5.f, 0.f);
		DrawDebugLine(World, Prev, Next, FColor::Yellow, false, 0.f, 0, 50.f);
		Prev = Next;
	}
	if (DockStage > 0)
	{
		const FVector Berth = VecProp(TEXT("BerthLocation"));
		DrawDebugSphere(World, Berth + FVector(0, 0, 2000), 2500.f, 12, FColor::Cyan, false, 0.f, 0, 40.f);
	}
}

// ------------------------------------------------------------------ commands
void UShipAutopilotComponent::ToggleHeadingHold()
{
	if (AssistLevel < 1)
	{
		Msg = TEXT("アシスト段階が「すべて手動」です（港で P）"); MsgTimer = 4.f; return;
	}
	bHeadingHold = !bHeadingHold;
	bRouteFollow = false;
	DockStage = 0;
	if (bHeadingHold)
	{
		TargetHeading = FMath::RoundToFloat(HeadingDeg());
	}
	else
	{
		ReleaseRudder();
	}
}

void UShipAutopilotComponent::ToggleSpeedHold()
{
	if (AssistLevel < 1)
	{
		Msg = TEXT("アシスト段階が「すべて手動」です（港で P）"); MsgTimer = 4.f; return;
	}
	bSpeedHold = !bSpeedHold;
	if (bSpeedHold)
	{
		const float V = SpeedKn();
		TargetSpeedKn = V < 1.f ? 12.f : FMath::RoundToFloat(V);
		WrittenOrder = FMath::RoundToInt(Num(TEXT("OrderL"), 2.f));
	}
}

void UShipAutopilotComponent::ToggleRouteFollow()
{
	if (AssistLevel < 2)
	{
		Msg = TEXT("航路追従はアシスト段階「航路まで自動」以上で使えます（港で P）"); MsgTimer = 4.f; return;
	}
	ARoutePlanner* R = Route();
	if (!bRouteFollow && (!R || R->Waypoints.Num() < 2))
	{
		Msg = TEXT("航路がありません（M で海図）"); MsgTimer = 4.f; return;
	}
	bRouteFollow = !bRouteFollow;
	DockStage = 0;
	if (bRouteFollow)
	{
		bHeadingHold = false;
		bSpeedHold = true;
		WrittenOrder = FMath::RoundToInt(Num(TEXT("OrderL"), 2.f));
		AutoLeg = FMath::Max(1, R->ActiveLeg);
		XteIntegral = 0.f;
	}
	else
	{
		ReleaseRudder();
	}
}

void UShipAutopilotComponent::ToggleAutoDock()
{
	if (AssistLevel < 3)
	{
		Msg = TEXT("自動着岸はアシスト段階「着岸まで自動」で使えます（港で P）"); MsgTimer = 4.f; return;
	}
	bAutoDock = !bAutoDock;
	if (!bAutoDock)
	{
		DockStage = 0;
		ReleaseRudder();
		return;
	}
	const FVector2D P(GetOwner()->GetActorLocation());
	if (MissionState() == 1 && FVector2D::Distance(P, FVector2D(VecProp(TEXT("BerthLocation")))) / 100.f < DockStartM)
	{
		DockStage = 1;
		bSpeedHold = true;
		WrittenOrder = FMath::RoundToInt(Num(TEXT("OrderL"), 2.f));
		bAutoDockUsed = true;
	}
	Msg = DockStage > 0 ? TEXT("自動着岸を始めます") : TEXT("自動着岸を予約しました（航路追従で港に近づくと始まります）");
	MsgTimer = 5.f;
}

void UShipAutopilotComponent::ToggleEtaMode()
{
	bEtaMode = !bEtaMode;
	Msg = bEtaMode ? TEXT("到着予定に合わせて速度を決めます") : TEXT("航路の予定速度で進みます");
	MsgTimer = 4.f;
}

void UShipAutopilotComponent::AllOff()
{
	bHeadingHold = bSpeedHold = bRouteFollow = bAutoDock = false;
	DockStage = 0;
	TimeWarp = 1.f;
	ReleaseRudder();
	WrittenOrder = -1;
	Msg = TEXT("自動操船をすべて解除しました");
	MsgTimer = 4.f;
}

void UShipAutopilotComponent::CycleAssistLevel()
{
	if (MissionState() != 0)
	{
		Msg = TEXT("アシスト段階は港で変えられます"); MsgTimer = 4.f; return;
	}
	AssistLevel = (AssistLevel + 1) % 4;
	if (AssistLevel < 3) bAutoDock = false;
	if (AssistLevel < 2) bRouteFollow = false;
	if (AssistLevel < 1) bHeadingHold = bSpeedHold = false;
}

void UShipAutopilotComponent::CycleTimeWarp()
{
	TimeWarp = TimeWarp >= 8.f ? 1.f : TimeWarp * 2.f;
	Msg = TimeWarp > 1.f ? FString::Printf(TEXT("早送り ×%.0f（警告・着岸・海図を開くと等速に戻ります）"), TimeWarp) : TEXT("等速");
	MsgTimer = 4.f;
}

void UShipAutopilotComponent::ToggleDebug()
{
	bDebugDraw = !bDebugDraw;
}
